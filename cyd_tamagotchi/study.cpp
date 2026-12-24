#include "study.h"
#include "pet.h"
#include "hw.h"
#include "sound.h"

#define TMR_MAGIC 0x544D5203u
Timer T;
static uint32_t events = 0;
uint32_t study_take_events() { uint32_t e = events; events = 0; return e; }

static const uint8_t PRESETS[3][3] = {{25, 5, 4}, {50, 10, 2}, {15, 3, 4}};

void study_defaults() {
  memset(&T, 0, sizeof(T));
  T.magic = TMR_MAGIC;
  T.state = T_IDLE;
}

int study_focus_min() { return S.preset < 3 ? PRESETS[S.preset][0] : S.focus; }
int study_break_min() { return S.preset < 3 ? PRESETS[S.preset][1] : S.brk; }
int study_long_min() { return S.longBrk; }
int study_long_every() { return S.preset < 3 ? PRESETS[S.preset][2] : S.longEvery; }

const char *study_preset_label() {
  static char b[40];
  if (S.preset < 3)
    snprintf(b, sizeof(b), "%d / %d  \xE2\x80\xA2  x%d", study_focus_min(), study_break_min(), study_long_every());
  else
    snprintf(b, sizeof(b), "Custom  %d / %d  \xE2\x80\xA2  x%d", study_focus_min(), study_break_min(), study_long_every());
  return b;
}

static void changed() {
  events |= TEV_CHANGED;
  store_save();
}

void study_set_preset(int p) {
  if (T.state != T_IDLE) return;
  S.preset = constrain(p, 0, 3);
  if (T.done >= study_long_every()) T.done = 0;
  store_save_settings();
  changed();
}
void study_cycle_preset() { study_set_preset((S.preset + 1) % 4); }

static void start_phase(uint8_t st, uint32_t secs) {
  T.state = st;
  T.phaseLen = secs;
  T.phaseEndMs = now_ms() + (int64_t)secs * 1000;
  T.pending = 0;
  changed();
}

void study_start_focus() {
  studio_stream_begin();   // a focus session is her stream
  start_phase(T_FOCUS, study_focus_min() * 60);
}
void study_start_break(bool lng) { start_phase(lng ? T_LONG : T_BREAK, (lng ? study_long_min() : study_break_min()) * 60); }

void study_go_idle() {
  if (T.state == T_LONG || (T.state == T_PAUSED && T.pausedFrom == T_LONG) || T.done >= study_long_every()) T.done = 0;
  T.state = T_IDLE;
  T.pending = 0;
  changed();
}

uint8_t study_mode() { return T.state; }
bool study_focus_running() { return T.state == T_FOCUS; }
bool study_phase_active() { return T.state == T_FOCUS || T.state == T_PAUSED || T.state == T_BREAK || T.state == T_LONG; }

static int64_t remain_ms() {
  switch (T.state) {
    case T_FOCUS: case T_BREAK: case T_LONG: {
      int64_t r = T.phaseEndMs - now_ms();
      return r < 0 ? 0 : r;
    }
    case T_PAUSED: return T.pausedRemainMs;
    case T_DONE: return 0;
    default:
      if (T.pending == 1) return (int64_t)study_break_min() * 60000;
      if (T.pending == 2) return (int64_t)study_long_min() * 60000;
      return (int64_t)study_focus_min() * 60000;
  }
}
uint32_t study_remain_s() { return (uint32_t)((remain_ms() + 999) / 1000); }
float study_frac() {
  if (T.state == T_IDLE) return 0;
  if (T.state == T_DONE) return 1;
  if (!T.phaseLen) return 0;
  float f = 1.0f - (float)remain_ms() / (T.phaseLen * 1000.0f);
  return f < 0 ? 0 : (f > 1 ? 1 : f);
}

void study_primary() {
  switch (T.state) {
    case T_IDLE:
      if (T.pending) study_start_break(T.pending == 2);
      else study_start_focus();
      break;
    case T_FOCUS: case T_BREAK: case T_LONG:
      T.pausedFrom = T.state;
      T.pausedRemainMs = (uint32_t)remain_ms();
      T.state = T_PAUSED;
      changed();
      break;
    case T_PAUSED:
      T.state = T.pausedFrom ? T.pausedFrom : T_FOCUS;
      T.phaseEndMs = now_ms() + T.pausedRemainMs;
      changed();
      break;
    default: break;
  }
}

void study_reset() {
  bool focusing = T.state == T_FOCUS || (T.state == T_PAUSED && T.pausedFrom == T_FOCUS);
  if (focusing) {
    uint32_t elapsed = T.phaseLen - (uint32_t)(remain_ms() / 1000);
    if (elapsed >= 5 * 60) {
      pet_reset_penalty();
      events |= TEV_RESET_PENALTY;
    }
    study_go_idle();
  } else if (T.state == T_BREAK || T.state == T_LONG || T.state == T_PAUSED) {
    if (T.state == T_LONG || T.pausedFrom == T_LONG) T.done = 0;
    study_go_idle();
  } else if (T.state == T_IDLE) {
    T.pending = 0;
    T.done = 0;
    changed();
  }
}

static void after_focus(bool counted) {
  bool lng = counted && T.done >= study_long_every();
  if (!counted) lng = false;
  if (S.autoBreaks) study_start_break(lng);
  else { T.state = T_IDLE; T.pending = lng ? 2 : 1; changed(); }
}

void study_skip() {
  if (T.state == T_BREAK || T.state == T_LONG || (T.state == T_PAUSED && T.pausedFrom != T_FOCUS)) {
    bool lng = T.state == T_LONG || T.pausedFrom == T_LONG;
    if (lng) T.done = 0;
    study_go_idle();
  } else if (T.state == T_IDLE && T.pending) {
    if (T.pending == 2) T.done = 0;
    T.pending = 0;
    changed();
  }
}

void study_skip_confirmed() {
  if (T.state == T_FOCUS || T.state == T_PAUSED) {
    pet_log("Skipped a session");
    after_focus(false);
  }
}

static void complete_focus() {
  int L = (T.phaseLen + 30) / 60;
  if (L < 1) L = 1;
  T.done++;
  bool setDone = T.done >= study_long_every();
  T.lastFocusMin = L;
  T.lastSetDone = setDone;
  pet_focus_done(L, setDone);
  T.state = T_DONE;
  events |= TEV_FOCUS_DONE;
  sound_play(SND_FOCUS_DONE);
  changed();
}

void study_after_done(bool userTap) {
  if (T.state != T_DONE) return;
  bool lng = T.done >= study_long_every();
  if (S.autoBreaks || userTap) study_start_break(lng);
  else { T.state = T_IDLE; T.pending = lng ? 2 : 1; changed(); }
}

static void complete_break() {
  bool lng = T.state == T_LONG;
  pet_break_done();
  if (lng) T.done = 0;
  T.state = T_IDLE;
  T.pending = 0;
  events |= TEV_BREAK_DONE;
  sound_play(SND_BREAK_DONE);
  pet_log(lng ? "Long break done" : "Break done");
  changed();
}

void study_finish_now() {
  if (T.state == T_FOCUS || (T.state == T_PAUSED && T.pausedFrom == T_FOCUS)) {
    T.state = T_FOCUS;
    complete_focus();
  } else if (T.state == T_BREAK || T.state == T_LONG) complete_break();
  else if (T.state == T_PAUSED) { T.state = T.pausedFrom; complete_break(); }
}

void study_set_remain(uint32_t s) {
  if (T.state == T_PAUSED) T.pausedRemainMs = s * 1000;
  else if (T.state == T_FOCUS || T.state == T_BREAK || T.state == T_LONG) T.phaseEndMs = now_ms() + (int64_t)s * 1000;
  if (s > T.phaseLen) T.phaseLen = s;
  changed();
}

void study_time_shift(int32_t d) {
  if (T.state == T_FOCUS || T.state == T_BREAK || T.state == T_LONG) T.phaseEndMs += (int64_t)d * 1000;
}

void study_tick() {
  if (T.magic != 0x544D5203u) study_defaults();
  if (T.state == T_FOCUS && now_ms() >= T.phaseEndMs) complete_focus();
  else if ((T.state == T_BREAK || T.state == T_LONG) && now_ms() >= T.phaseEndMs) complete_break();
  // a phase restored after reboot can't be longer than its own length
  if ((T.state == T_FOCUS || T.state == T_BREAK || T.state == T_LONG) && T.phaseEndMs - now_ms() > (int64_t)T.phaseLen * 1000 + 2000)
    T.phaseEndMs = now_ms() + (int64_t)T.phaseLen * 1000;
}
