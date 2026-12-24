// STUDY page (320x204): the stream timer (pomodoro ring + time) on the left, the character + controls on the right.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "sound.h"

#define RING_X 82
#define RING_Y 92
static lv_obj_t *page, *arc, *modeLbl, *timeLbl, *pips[6], *presetBtn, *presetLbl, *subLbl, *todayLbl;
static lv_obj_t *primary, *primaryIcon, *resetBtn, *skipBtn;
static PetView pet;
static uint8_t lastMode = 255;

static uint32_t mode_col(uint8_t m) {
  uint8_t base = m == T_PAUSED ? T.pausedFrom : m;
  return base == T_BREAK ? C_GREEN : base == T_LONG ? C_BLUE : C_RED;
}

static void on_primary(lv_event_t *) {
  sound_play(SND_TAP);
  if (T.state == T_DONE) { ov_open_done(); return; }
  study_primary();
  study_ui_refresh();
}
static void on_reset(lv_event_t *) {
  sound_play(SND_TAP);
  bool focusing = T.state == T_FOCUS || (T.state == T_PAUSED && T.pausedFrom == T_FOCUS);
  if (focusing) { ov_open_alert(AL_STOP); return; }
  study_reset();
  study_ui_refresh();
}
static void on_skip(lv_event_t *) {
  sound_play(SND_TAP);
  bool focusing = T.state == T_FOCUS || (T.state == T_PAUSED && T.pausedFrom == T_FOCUS);
  if (focusing) { ov_open_alert(AL_SKIP); return; }
  study_skip();
  study_ui_refresh();
}
static void on_preset(lv_event_t *) {
  if (T.state != T_IDLE) return;
  sound_play(SND_TAP);
  study_cycle_preset();
  study_ui_refresh();
}

void study_build(lv_obj_t *t) {
  page = t;
  mk_rect(page, 0, 0, SCR_W, PAGE_H, 0, C_PAPER);
  arc = lv_arc_create(page);
  lv_obj_set_size(arc, 156, 156);
  lv_obj_set_pos(arc, RING_X - 78, RING_Y - 78);
  lv_arc_set_rotation(arc, 270);
  lv_arc_set_bg_angles(arc, 0, 360);
  lv_arc_set_range(arc, 0, 1000);
  lv_arc_set_value(arc, 0);
  lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
  lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(arc, 10, LV_PART_MAIN);
  lv_obj_set_style_arc_color(arc, COL(C_PAPER3), LV_PART_MAIN);
  lv_obj_set_style_arc_width(arc, 10, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(arc, COL(C_RED), LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);

  modeLbl = mk_label(page, F_M14, C_DIM, "Ready to focus?", RING_X, RING_Y - 34, 120);
  timeLbl = mk_label(page, F_M32, C_INK, "25:00", RING_X, RING_Y + 2, 130);
  for (int i = 0; i < 6; i++) pips[i] = mk_circle(page, 10, C_PAPER3, RING_X - 30 + i * 12, RING_Y + 34, 2);
  todayLbl = mk_label(page, F_M12, C_DIM, "", RING_X, 186, 160);

  pet.night = 0;                 // the paper page is always lit: day art
  pet.create(page, 240, 100, 1);  // x1 little / x2 grown, feet on y 100
  presetBtn = mk_rect(page, 168, 108, 144, 26, 13, C_PAPER2, 2);
  presetLbl = lv_label_create(presetBtn);
  lv_obj_set_style_text_font(presetLbl, F_M14, 0);
  lv_obj_center(presetLbl);
  make_pressable(presetBtn);
  lv_obj_add_event_cb(presetBtn, on_preset, LV_EVENT_CLICKED, NULL);
  subLbl = mk_label(page, F_M12, C_DIM, "", 240, 121, 150);

  resetBtn = mk_icon_btn(page, 192, 160, 36, C_PAPER, &spr_g_reset, on_reset);
  primary = mk_circle(page, 48, C_RED, 240, 160, 3);
  primaryIcon = lv_img_create(primary);
  lv_img_set_src(primaryIcon, &spr_g_play);
  lv_obj_center(primaryIcon);
  make_pressable(primary);
  lv_obj_add_event_cb(primary, on_primary, LV_EVENT_CLICKED, NULL);
  skipBtn = mk_icon_btn(page, 288, 160, 36, C_PAPER, &spr_g_skip, on_skip);
  study_ui_refresh();
}

void study_ui_refresh() {
  if (!page) return;
  uint8_t m = study_mode();
  uint32_t col = mode_col(m);
  char b[48];
  // label
  const char *ml = "Ready to focus?";
  uint32_t mc = C_DIM;
  switch (m) {
    case T_FOCUS: ml = "Focus"; mc = C_RED; break;
    case T_PAUSED: ml = "Paused"; mc = C_DIM; break;
    case T_BREAK: ml = "Break"; mc = C_GREEN; break;
    case T_LONG: ml = "Long break"; mc = C_BLUE; break;
    case T_DONE: ml = "Done!"; mc = C_GREEN; break;
    default:
      if (T.pending == 1) { ml = "Break time"; mc = C_GREEN; }
      else if (T.pending == 2) { ml = "Long break"; mc = C_BLUE; }
  }
  set_text(modeLbl, ml);
  g_text_col(modeLbl, mc);
  uint32_t r = study_remain_s();
  snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)(r / 60), (unsigned long)(r % 60));
  set_text(timeLbl, b);
  g_text_col(timeLbl, m == T_PAUSED ? C_MUTE : C_INK);
  lv_arc_set_value(arc, (int)(study_frac() * 1000));
  lv_obj_set_style_arc_color(arc, COL(col), LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(arc, m == T_PAUSED ? 120 : 255, LV_PART_INDICATOR);
  int n = study_long_every();
  for (int i = 0; i < 6; i++) {
    show(pips[i], i < n);
    lv_obj_set_x(pips[i], RING_X - (n * 12) / 2 + i * 12 + 1);
    uint32_t pc = i < T.done ? C_RED : (i == T.done && (m == T_FOCUS || m == T_PAUSED)) ? 0xF7B3AD : C_PAPER3;
    g_bg_col(pips[i], pc);
  }
  // primary button
  bool running = m == T_FOCUS || m == T_BREAK || m == T_LONG;
  g_bg_col(primary, T.state == T_IDLE ? (T.pending ? (T.pending == 2 ? C_BLUE : C_GREEN) : C_RED) : col);
  lv_img_set_src(primaryIcon, running ? &spr_g_pause : &spr_g_play);
  // sub-line
  bool idle = m == T_IDLE;
  show(presetBtn, idle && !T.pending);
  show(subLbl, !(idle && !T.pending));
  set_text(presetLbl, study_preset_label());
  if (idle && T.pending) snprintf(b, sizeof(b), "Tap play to start the break");
  else if (m == T_FOCUS || (m == T_PAUSED && T.pausedFrom == T_FOCUS))
    snprintf(b, sizeof(b), "%s " BULLET " %d of %d", studio_type_name(P.streamType), min(T.done + 1, n), n);
  else if (m == T_BREAK) snprintf(b, sizeof(b), "Stretch & sip water");
  else if (m == T_LONG) snprintf(b, sizeof(b), "%d streams done!", n);
  else if (m == T_DONE) snprintf(b, sizeof(b), "Tap play for results");
  else b[0] = 0;
  set_text(subLbl, b);
  snprintf(b, sizeof(b), "Streak %u " BULLET " %u min today", P.streak, P.todayMin);
  set_text(todayLbl, b);
  // character
  uint8_t ps = PS_IDLE;
  if (m == T_FOCUS) ps = stream_pose();
  else if (m == T_DONE) ps = PS_PRIZE;
  else if (m == T_PAUSED) ps = PS_PAUSED;
  else if (m == T_BREAK) ps = PS_CHEW;   // snack break
  else if (m == T_LONG) ps = PS_SLEEP;
  else if (pet_asleep()) ps = PS_SLEEP;
  pet.set_pose(ps);
  lastMode = m;
}

void study_ui_tick(uint32_t ms) {
  static uint32_t last = 0;
  pet.update(ms);
  uint8_t m = study_mode();
  if (m != lastMode || ms - last > 500) { last = ms; study_ui_refresh(); }
}
