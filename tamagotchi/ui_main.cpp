// Navigation (5-tile tileview), 50 ms animation clock, event routing between model and UI.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include "snap.h"
#include <math.h>

static lv_obj_t *tv;
static lv_obj_t *tiles[5];
static int cur = TILE_HOME;
// Swipe acceleration: each tile = live content box + a full-page snapshot "cover". While the tileview slides,
// the live content is hidden and only the covers (plain RGB565 blits from PSRAM) are drawn.
static lv_obj_t *content[5], *cover[5];
static lv_img_dsc_t *coverSnap[5];
static uint32_t coverT[5];
static bool sliding = false;

static void cover_take(int i) {
  if (coverSnap[i] && snap_retake(content[i], LV_IMG_CF_TRUE_COLOR, coverSnap[i])) {
    lv_obj_invalidate(cover[i]);
    coverT[i] = millis();
    return;
  }
  lv_img_dsc_t *snap = snap_take(content[i], LV_IMG_CF_TRUE_COLOR);  // allocated once per tile, then reused
  if (!snap) return;
  lv_img_set_src(cover[i], snap);
  if (coverSnap[i]) snap_free(coverSnap[i]);
  coverSnap[i] = snap;
  coverT[i] = millis();
}

static void tv_scroll(lv_event_t *e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_SCROLL_BEGIN && !sliding) {
    sliding = true;
    for (int i = 0; i < 5; i++) {
      if (abs(i - cur) > 1) continue;
      if (i == cur || !coverSnap[i]) cover_take(i);
      if (!coverSnap[i]) continue;  // no memory for a cover: slide the live page instead
      lv_obj_clear_flag(cover[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(content[i], LV_OBJ_FLAG_HIDDEN);
    }
  } else if (c == LV_EVENT_SCROLL_END && sliding) {
    sliding = false;
    for (int i = 0; i < 5; i++) {
      lv_obj_add_flag(cover[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(content[i], LV_OBJ_FLAG_HIDDEN);
    }
  }
}

// keep the neighbours' covers fresh while idle (one snapshot every ~2 s)
static void covers_idle_refresh(uint32_t ms) {
  static uint32_t last = 0;
  if (sliding || ov_kind() != OV_NONE || ms - last < 2000) return;
  last = ms;
  int best = -1;
  uint32_t oldest = 0xFFFFFFFF;
  for (int i = cur - 1; i <= cur + 1; i += 2) {
    if (i < 0 || i > 4) continue;
    if (!coverSnap[i]) { best = i; break; }
    if (coverT[i] < oldest) { oldest = coverT[i]; best = i; }
  }
  if (best >= 0) cover_take(best);
}
static bool pendDone = false;
static int pendAlert = -1;
static uint32_t shakeCool = 0;
static bool shakeUsed = false;

int ui_tile() { return cur; }

const char *ui_screen_name() {
  if (ov_kind() != OV_NONE) return ov_name();
  static const char *n[] = {"stats", "home", "studio", "study", "settings"};
  return n[cur];
}

void ui_lock_scroll(bool lock) {
  if (!tv) return;
  if (lock) lv_obj_clear_flag(tv, LV_OBJ_FLAG_SCROLLABLE);
  else lv_obj_add_flag(tv, LV_OBJ_FLAG_SCROLLABLE);
}

static void on_tile(int t) {
  cur = t;
  if (sliding) { /* SCROLL_END restores the live content */ }
  dots_set(t, t == TILE_STUDY ? 422 : 446, t == TILE_STUDY);
  if (t == TILE_STATS) stats_refresh();
  if (t == TILE_SETTINGS) settings_refresh();
  if (t == TILE_STUDY) study_ui_refresh();
  if (t == TILE_STUDIO) studio_enter();
}

void ui_goto(int t, bool anim) {
  if (t < 0 || t > 4) return;
  lv_obj_set_tile_id(tv, t, 0, anim ? LV_ANIM_ON : LV_ANIM_OFF);
  on_tile(t);
}

static void tv_changed(lv_event_t *) {
  lv_obj_t *act = lv_tileview_get_tile_act(tv);
  for (int i = 0; i < 5; i++)
    if (tiles[i] == act && i != cur) on_tile(i);
}

static void timer_cb(lv_timer_t *) { ui_tick(); }

void ui_init() {
  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, COL(0), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_text_color(scr, COL(C_INK), 0);

  tv = lv_tileview_create(scr);
  lv_obj_set_size(tv, 466, 466);
  lv_obj_set_style_bg_opa(tv, LV_OPA_TRANSP, 0);
  lv_obj_set_scrollbar_mode(tv, LV_SCROLLBAR_MODE_OFF);
  for (int i = 0; i < 5; i++) {
    lv_dir_t d = (lv_dir_t)((i > 0 ? LV_DIR_LEFT : 0) | (i < 4 ? LV_DIR_RIGHT : 0));
    tiles[i] = lv_tileview_add_tile(tv, i, 0, d);
    lv_obj_set_style_bg_opa(tiles[i], LV_OPA_TRANSP, 0);
    lv_obj_set_scrollbar_mode(tiles[i], LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(tiles[i], LV_OBJ_FLAG_SCROLLABLE);
    content[i] = mk_box(tiles[i]);
    lv_obj_set_size(content[i], 466, 466);
    lv_obj_add_flag(content[i], LV_OBJ_FLAG_CLICKABLE);  // taps on empty areas reach the page (Home lights-off)
    cover[i] = lv_img_create(tiles[i]);
    lv_obj_set_pos(cover[i], 0, 0);
    lv_obj_clear_flag(cover[i], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(cover[i], LV_OBJ_FLAG_HIDDEN);
  }
  stats_build(content[TILE_STATS]);
  home_build(content[TILE_HOME]);
  studio_build(content[TILE_STUDIO]);
  study_build(content[TILE_STUDY]);
  settings_build(content[TILE_SETTINGS]);
  lv_obj_add_event_cb(tv, tv_scroll, LV_EVENT_SCROLL_BEGIN, NULL);
  lv_obj_add_event_cb(tv, tv_scroll, LV_EVENT_SCROLL_END, NULL);
  lv_obj_add_event_cb(tv, tv_changed, LV_EVENT_VALUE_CHANGED, NULL);
  dots_create(scr);
  ui_goto(TILE_HOME, false);
  if (T.state == T_DONE) pendDone = true;
  lv_timer_create(timer_cb, 50, NULL);
}

void ui_refresh() {
  home_refresh();
  studio_ui_refresh();
  study_ui_refresh();
  stats_refresh();
  settings_refresh();
}

static void handle_shake(uint32_t ms) {
  if (ov_kind() == OV_GACHA) return;  // the game consumes shakes itself
  if (ov_kind() == OV_NONE && studio_shake()) return;   // welcoming raiders on the Studio page
  if (cur != TILE_HOME || ov_kind() != OV_NONE || home_busy()) return;
  if (pet_asleep()) {
    P.lightsOff = 0;
    P.dozing = 0;
    P.happy = clamp100(P.happy - 5);
    pet_log("Shaken awake (grumpy)");
    home_action(ACT_LIGHTS_ON, 1);
    home_feedback("Grumpy wake-up!", &spr_ic_warn, C_RED);
    store_save();
  } else if (!shakeUsed || ms - shakeCool > 120000) {
    shakeUsed = true;
    shakeCool = ms;
    pet_shake();
    home_action(ACT_HI, 2);   // a jump and a wave: "Wheee!"
  }
}

bool g_shakeEvent = false;  // read by the Shake game
void ui_dev_shake() { handle_shake(millis()); }   // SHAKE dev command: same path as a real IMU shake

void ui_tick() {
  uint32_t ms = millis();
  static uint32_t lastPet = 0, lastSave = 0;
  study_tick();
  if (ms - lastPet >= 1000) { lastPet = ms; pet_tick(); }
  // persist: debounced after any stat change (2 s) and at least every 30 s, so a reboot loses only seconds
  static float lastSum = -1;
  static uint32_t dirtyAt = 0;
  float sum = P.hunger + P.happy + P.energy + P.hygiene + P.coins + P.xp + P.mess + P.sick + P.lightsOff;
  if (lastSum >= 0 && fabsf(sum - lastSum) >= 0.5f && !dirtyAt) dirtyAt = ms;
  if ((dirtyAt && ms - dirtyAt >= 2000) || ms - lastSave >= 30000) {
    lastSave = ms;
    dirtyAt = 0;
    lastSum = sum;
    store_save();
  }
  if (lastSum < 0) lastSum = sum;

  uint32_t te = study_take_events();
  uint32_t pe = pet_take_events();
  if (te & TEV_FOCUS_DONE) pendDone = true;
  if (te & TEV_RESET_PENALTY) study_show_next_time();
  if ((te & TEV_BREAK_DONE) && cur != TILE_STUDY && cur != TILE_STUDIO && ov_kind() == OV_NONE) ui_goto(TILE_STUDY, true);
  if (te & TEV_CHANGED) study_ui_refresh();
  if (pe & PEV_DUST) sound_play(SND_DUST);
  if (pe & PEV_SICK) sound_play(SND_SICK);
  if (pe & (PEV_LIVE | PEV_SUPERCHAT | PEV_GOAL)) studio_ui_events(pe);
  if (pe & PEV_LEAVES) pendAlert = AL_LEAVES;
  else if ((pe & PEV_NEGLECT) && pendAlert < 0) pendAlert = AL_NEGLECT;

  OvKind k = ov_kind();
  bool soft = k == OV_NONE || k == OV_CARE || k == OV_FEED || k == OV_GAMES || k == OV_GOLIVE || k == OV_SHOP ||
              k == OV_KITCHEN;
  if (soft) {
    if (pendDone) {
      pendDone = false;
      if (T.state == T_DONE) {
        ov_close();
        if (cur != TILE_STUDIO) ui_goto(TILE_STUDIO, false);   // the stream ends where it ran: in her room
        ov_open_done(false);
      }
    } else if (pendAlert >= 0 && !(pendAlert == AL_NEGLECT && P.neglectH < 12)) {
      int a = pendAlert;
      pendAlert = -1;
      ov_open_alert((AlertKind)a);
    } else if (k == OV_NONE && !P.welcomed) {
      ui_goto(TILE_HOME, false);
      ov_open_welcome();
    } else if (k == OV_NONE && cur == TILE_HOME && !home_busy() && !pet_asleep() && !P.sick && !study_focus_running() &&
               pet_grow_ready()) {
      ov_open_growup(true);
    }
  }
  if (pendAlert == AL_NEGLECT && P.neglectH < 12) pendAlert = -1;

  static int lastLevel = 0;
  int lv = pet_level();
  if (lastLevel && lv > lastLevel) {
    char b[32];
    snprintf(b, sizeof(b), "Level up! Now Lv %d", lv);
    home_feedback(b, &spr_ic_star, C_GREEN, 3500);
    sound_play(SND_GROW);
    pet_log("Reached Lv %d", lv);
  }
  lastLevel = lv;

  if (hw_shake_event()) {
    hw_wake();
    g_shakeEvent = true;
    handle_shake(ms);
  }

  if (cur == TILE_HOME || cur == TILE_STATS || cur == TILE_STUDIO) home_tick(ms);
  studio_ui_tick(ms);   // always: the go-live countdown and banners must not stall on another page
  if (cur == TILE_STUDY || cur == TILE_STUDIO || cur == TILE_SETTINGS) study_ui_tick(ms);
  if (cur == TILE_STATS) stats_tick(ms);
  ov_tick(ms);
  covers_idle_refresh(ms);
}
