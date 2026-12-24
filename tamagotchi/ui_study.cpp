// STUDY tile (DESIGN.md 4.11)
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include <math.h>

static lv_obj_t *tile, *ring, *knob, *modeLbl;
static lv_obj_t *pips[6];
static PetView pet;
static Digits timeD;
static lv_obj_t *presetChip, *presetLbl, *subRow, *subIcon, *subLbl;
static lv_obj_t *btnPrimary, *primaryIcon;
static lv_obj_t *streakLbl, *todayLbl;
static uint32_t nextTimeUntil = 0;
static uint8_t lastMode = 255;

static const char *TIPS[] = {"Stretch & sip water", "Look far away for 20 s", "Roll your shoulders"};

void study_show_next_time() { nextTimeUntil = millis() + 3000; }

static void on_primary(lv_event_t *) { sound_play(SND_TAP); study_primary(); study_ui_refresh(); }
static void on_reset(lv_event_t *) {
  sound_play(SND_TAP);
  if (T.state == T_FOCUS || (T.state == T_PAUSED && T.pausedFrom == T_FOCUS)) { ov_open_alert(AL_STOP); return; }
  study_reset();
  study_ui_refresh();
}
static void on_skip(lv_event_t *) {
  sound_play(SND_TAP);
  if (T.state == T_FOCUS || (T.state == T_PAUSED && T.pausedFrom == T_FOCUS)) ov_open_alert(AL_SKIP);
  else { study_skip(); study_ui_refresh(); }
}
static void on_preset(lv_event_t *) { sound_play(SND_TAP); study_cycle_preset(); study_ui_refresh(); }

void study_build(lv_obj_t *t) {
  tile = t;
  scene_img(tile, SC_PAPER);
  ring = lv_arc_create(tile);
  lv_obj_remove_style_all(ring);
  lv_obj_set_size(ring, 438, 438);
  place(ring, 233, 233);
  lv_arc_set_rotation(ring, 270);
  lv_arc_set_bg_angles(ring, 0, 360);
  lv_arc_set_range(ring, 0, 1000);
  lv_arc_set_value(ring, 0);
  lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(ring, 12, LV_PART_MAIN);
  lv_obj_set_style_arc_width(ring, 12, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(ring, COL(C_TRACK), LV_PART_MAIN);
  lv_obj_set_style_arc_opa(ring, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(ring, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(ring, true, LV_PART_INDICATOR);
  knob = mk_circle(tile, 22, C_RED, 233, 20, 4, C_PAPER);

  for (int i = 0; i < 6; i++) pips[i] = mk_circle(tile, 12, C_PAPER3, 206 + 18 * i, 52, 2, C_INK);
  modeLbl = mk_label(tile, F_M20, C_DIM, "Ready to go live?", 233, 80);
  pet.night = 0;   // paper page: always her day colours
  pet.create(tile, 2, 233, 160);
  pet.holdItem = IT_CUPCAKE;
  timeD.create(tile, 3, 233, 252, C_INK, 5);
  timeD.set("25:00");

  presetChip = mk_rect(tile, 0, 0, 148, 32, 16, C_PAPER2, 2);
  lv_obj_set_size(presetChip, LV_SIZE_CONTENT, 32);
  lv_obj_set_style_min_width(presetChip, 148, 0);
  lv_obj_set_style_pad_hor(presetChip, 16, 0);
  place(presetChip, 233, 300);
  make_pressable(presetChip, C_PAPER3);
  lv_obj_set_ext_click_area(presetChip, 12);
  lv_obj_add_event_cb(presetChip, on_preset, LV_EVENT_CLICKED, NULL);
  presetLbl = lv_label_create(presetChip);
  lv_obj_set_style_text_font(presetLbl, F_M14, 0);
  lv_obj_set_style_text_color(presetLbl, COL(C_INK), 0);
  lv_obj_center(presetLbl);
  subRow = mk_row(tile, 6);
  place(subRow, 233, 300);
  subIcon = row_img(subRow, &spr_ic_live);
  subLbl = row_lbl(subRow, F_M14, C_DIM, "");

  mk_round_btn(tile, 60, 147, 346, &spr_g_reset, 2, on_reset);
  btnPrimary = mk_circle(tile, 76, C_RED, 233, 346, 3, C_INK);
  make_pressable(btnPrimary, 0);
  lv_obj_add_event_cb(btnPrimary, on_primary, LV_EVENT_CLICKED, NULL);
  primaryIcon = lv_img_create(btnPrimary);
  lv_img_set_src(primaryIcon, sx(&spr_g_play, 3));
  tint(primaryIcon, C_PAPER);
  lv_obj_center(primaryIcon);
  mk_round_btn(tile, 60, 319, 346, &spr_g_skip, 2, on_skip);

  lv_obj_t *row = mk_row(tile, 6);
  place(row, 233, 394);
  row_img(row, &spr_ic_flame);
  streakLbl = row_lbl(row, F_M16, C_INK, "0");
  todayLbl = row_lbl(row, F_M14, C_DIM, "");
  study_ui_refresh();
}

static uint32_t mode_col(uint8_t m) {
  if (m == T_PAUSED) m = T.pausedFrom;
  return m == T_BREAK ? C_GREEN : m == T_LONG ? C_BLUE : C_RED;
}

void study_ui_refresh() {
  uint8_t m = study_mode();
  uint32_t col = mode_col(m);
  if (m == T_IDLE && T.pending) col = T.pending == 2 ? C_BLUE : C_GREEN;
  const char *lab = "Ready to go live?";
  uint32_t lc = C_DIM;
  switch (m) {
    case T_IDLE:
      if (T.pending == 1) { lab = "Break time?"; lc = C_GREEN; }
      else if (T.pending == 2) { lab = "Long break?"; lc = C_BLUE; }
      break;
    case T_FOCUS: lab = "Focus"; lc = C_RED; break;
    case T_PAUSED: lab = "Paused"; lc = C_DIM; break;
    case T_BREAK: lab = "Break"; lc = C_GREEN; break;
    case T_LONG: lab = "Long break"; lc = C_BLUE; break;
    case T_DONE: lab = "Done!"; lc = C_RED; break;
  }
  set_text(modeLbl, lab);
  g_text_col(modeLbl, lc);
  g_arc_col(ring, col, LV_PART_INDICATOR);
  g_bg_col(knob, col);
  static uint32_t lastPrimCol = 1;
  if (col != lastPrimCol) {
    lastPrimCol = col;
    lv_obj_set_style_bg_color(btnPrimary, COL(col), 0);
    lv_obj_set_style_bg_color(btnPrimary, lv_color_darken(COL(col), 30), LV_STATE_PRESSED);
  }
  bool running = m == T_FOCUS || m == T_BREAK || m == T_LONG;
  set_img(primaryIcon, running ? &spr_g_pause : &spr_g_play, 3);
  g_translate_x(primaryIcon, running ? 0 : 2);

  int n = study_long_every();
  bool focusing = m == T_FOCUS || (m == T_PAUSED && T.pausedFrom == T_FOCUS);
  for (int i = 0; i < 6; i++) {
    if (i >= n) { show(pips[i], false); continue; }
    show(pips[i], true);
    int x = 233 - (n - 1) * 9 + 18 * i - 233;
    if (lv_obj_get_style_x(pips[i], 0) != x) place(pips[i], x + 233, 52);
    bool done = i < T.done || m == T_LONG;
    bool cur = focusing && i == T.done;
    g_bg_col(pips[i], done ? C_RED : cur ? 0xF7B3AD : C_PAPER3);
    g_border_col(pips[i], cur ? C_RED : C_INK);
  }

  char b[48];
  bool showChip = m == T_IDLE && !T.pending && (int32_t)(nextTimeUntil - millis()) <= 0;
  show(presetChip, showChip);
  show(subRow, !showChip);
  show(subIcon, focusing);
  if (showChip) {
    set_text(presetLbl, study_preset_label());
  } else if ((int32_t)(nextTimeUntil - millis()) > 0) {
    set_text(subLbl, "Next time!");
  } else if (m == T_IDLE) {
    set_text(subLbl, T.pending == 2 ? "Long break ready " BULLET " tap play" : "Break ready " BULLET " tap play");
  } else if (focusing || m == T_DONE) {
    snprintf(b, sizeof(b), "%s " BULLET " %d of %d", studio_type_name(P.streamType), min(T.done + (m == T_DONE ? 0 : 1), n), n);
    set_text(subLbl, b);
  } else if (m == T_BREAK || (m == T_PAUSED && T.pausedFrom == T_BREAK)) {
    set_text(subLbl, TIPS[(now_s() / 20) % 3]);
  } else {
    snprintf(b, sizeof(b), "%d streams done!", n);
    set_text(subLbl, b);
  }
  snprintf(b, sizeof(b), "%u", P.streak);
  set_text(streakLbl, b);
  snprintf(b, sizeof(b), BULLET "  %u min today", P.todayMin);
  set_text(todayLbl, b);
  lastMode = m;
}

void study_ui_tick(uint32_t ms) {
  uint8_t m = study_mode();
  static uint32_t lastRefresh = 0;
  if (m != lastMode || ms - lastRefresh > 500) { lastRefresh = ms; study_ui_refresh(); }
  uint32_t r = study_remain_s();
  char b[8];
  snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)min<uint32_t>(r / 60, 99), (unsigned long)(r % 60));
  timeD.set(b);
  bool blinkOff = m == T_PAUSED && (ms % 1000) >= 500;
  timeD.color(m == T_PAUSED ? C_MUTE : C_INK);
  g_text_opa(modeLbl, blinkOff ? 0 : LV_OPA_COVER);

  float f = study_frac();
  int v = (int)(f * 1000);
  if (lv_arc_get_value(ring) != v) lv_arc_set_value(ring, v);
  bool runningPhase = m == T_FOCUS || m == T_BREAK || m == T_LONG || m == T_PAUSED;
  if (f <= 0.001f && !runningPhase) {
    show(knob, false);
    g_arc_opa(ring, LV_OPA_TRANSP, LV_PART_INDICATOR);
  } else {
    show(knob, true);
    g_arc_opa(ring, m == T_PAUSED ? 120 : LV_OPA_COVER, LV_PART_INDICATOR);
    g_opa(knob, m == T_PAUSED ? 160 : LV_OPA_COVER);
    float a = (270.0f + 360.0f * f) * 0.0174533f;
    int x = 233 + (int)lroundf(213 * cosf(a)), y = 233 + (int)lroundf(213 * sinf(a));
    static int lx = -1, ly = -1;
    if (x != lx || y != ly) { lx = x; ly = y; place(knob, x, y); }
  }
  if (m == T_FOCUS && T.done < 6) {
    bool on = (ms / 600) & 1;
    g_bg_col(pips[T.done], on ? 0xF7B3AD : C_PAPER);
  }

  uint8_t ps = PS_IDLE;
  if ((int32_t)(nextTimeUntil - ms) > 0) ps = PS_SAD;
  else if (pet_asleep() && m != T_FOCUS) ps = PS_SLEEP;
  else switch (m) {
    case T_FOCUS: ps = stream_pose(); break;
    case T_PAUSED: ps = PS_STATIC; pet.staticPose = PS_IDLE; break;
    case T_BREAK: ps = PS_EAT_SLOW; break;
    case T_LONG: ps = PS_SLEEP; break;
    case T_DONE: ps = PS_PRIZE; break;
    default: ps = P.sick ? PS_SICK : PS_IDLE;
  }
  pet.set_pose(ps);
  pet.update(ms);
}
