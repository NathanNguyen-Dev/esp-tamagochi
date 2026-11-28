// STUDY tile (DESIGN.md 4.5)
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include <math.h>

static lv_obj_t *tile, *ring, *comet, *cometGlow, *cometMid, *modeLbl;
static lv_obj_t *pips[6];
static PetView pet;
static Digits timeD;
static lv_obj_t *presetChip, *presetLbl, *subLbl;
static lv_obj_t *btnReset, *btnPrimary, *btnSkip, *primaryIcon;
static lv_obj_t *todayRow, *streakLbl, *todayLbl;
static uint32_t nextTimeUntil = 0;
static uint8_t lastMode = 255;

static const char *TIPS[] = {"Stretch & sip water", "Look far away for 20 s", "Roll your shoulders"};

void study_show_next_time() { nextTimeUntil = millis() + 3000; }

static void on_primary(lv_event_t *) { sound_play(SND_TAP); study_primary(); study_ui_refresh(); }
static void on_reset(lv_event_t *) { sound_play(SND_TAP); study_reset(); study_ui_refresh(); }
static void on_skip(lv_event_t *) {
  sound_play(SND_TAP);
  if (T.state == T_FOCUS || (T.state == T_PAUSED && T.pausedFrom == T_FOCUS)) ov_open_alert(AL_SKIP);
  else { study_skip(); study_ui_refresh(); }
}
static void on_preset(lv_event_t *) { sound_play(SND_TAP); study_cycle_preset(); study_ui_refresh(); }

static lv_obj_t *round_btn(int d, int cx, uint32_t fill, int bw, const lv_img_dsc_t *g, int gs, uint32_t gcol, lv_obj_t **iconOut,
                           lv_event_cb_t cb) {
  lv_obj_t *b = mk_circle(tile, d, fill, cx, 352, bw, C_STROKE);
  make_pressable(b, bw ? C_SURF_HI : 0);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
  lv_obj_t *i = lv_img_create(b);
  lv_img_set_src(i, sx(g, gs));
  tint(i, gcol);
  lv_obj_center(i);
  if (iconOut) *iconOut = i;
  return b;
}

void study_build(lv_obj_t *t) {
  tile = t;
  ring = lv_arc_create(tile);
  lv_obj_remove_style_all(ring);
  lv_obj_set_size(ring, 444, 444);
  place(ring, 233, 233);
  lv_arc_set_rotation(ring, 270);
  lv_arc_set_bg_angles(ring, 0, 360);
  lv_arc_set_range(ring, 0, 1000);
  lv_arc_set_value(ring, 0);
  lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(ring, 14, LV_PART_MAIN);
  lv_obj_set_style_arc_width(ring, 14, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(ring, COL(C_TRACK), LV_PART_MAIN);
  lv_obj_set_style_arc_opa(ring, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(ring, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(ring, true, LV_PART_INDICATOR);

  comet = mk_box(tile);
  lv_obj_set_size(comet, 30, 30);
  cometGlow = mk_box(comet);
  lv_obj_set_size(cometGlow, 30, 30);
  lv_obj_set_style_radius(cometGlow, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(cometGlow, 60, 0);
  cometMid = mk_box(comet);
  lv_obj_set_size(cometMid, 18, 18);
  lv_obj_set_style_radius(cometMid, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(cometMid, LV_OPA_COVER, 0);
  lv_obj_center(cometMid);
  lv_obj_t *core = mk_box(comet);
  lv_obj_set_size(core, 8, 8);
  lv_obj_set_style_radius(core, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(core, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(core, COL(C_TEXT), 0);
  lv_obj_center(core);

  for (int i = 0; i < 6; i++) {
    pips[i] = mk_circle(tile, 10, C_STROKE, 206 + 18 * i, 46);
    lv_obj_set_style_border_color(pips[i], COL(C_FOCUS), 0);
  }
  modeLbl = mk_label(tile, F_U16, C_DIM, "READY?", 233, 72);
  pet.create(tile, 4, 233, 154);
  timeD.create(tile, 5, 233, 252, C_TEXT, 5);
  timeD.set("25:00");

  presetChip = mk_box(tile);
  lv_obj_set_size(presetChip, LV_SIZE_CONTENT, 30);
  lv_obj_set_style_min_width(presetChip, 140, 0);
  lv_obj_set_style_pad_hor(presetChip, 16, 0);
  lv_obj_set_style_radius(presetChip, 15, 0);
  lv_obj_set_style_bg_color(presetChip, COL(C_SURF), 0);
  lv_obj_set_style_bg_opa(presetChip, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(presetChip, 2, 0);
  lv_obj_set_style_border_color(presetChip, COL(C_STROKE), 0);
  lv_obj_set_style_border_opa(presetChip, LV_OPA_COVER, 0);
  place(presetChip, 233, 305);
  make_pressable(presetChip, C_SURF_HI);
  lv_obj_set_ext_click_area(presetChip, 12);
  lv_obj_add_event_cb(presetChip, on_preset, LV_EVENT_CLICKED, NULL);
  presetLbl = lv_label_create(presetChip);
  lv_obj_set_style_text_font(presetLbl, F_M14, 0);
  lv_obj_set_style_text_color(presetLbl, COL(C_DIM), 0);
  lv_obj_center(presetLbl);
  subLbl = mk_label(tile, F_M14, C_DIM, "", 233, 305);

  btnReset = round_btn(60, 145, C_SURF, 2, &spr_g_reset, 2, C_DIM, nullptr, on_reset);
  btnPrimary = round_btn(76, 233, C_FOCUS, 0, &spr_g_play, 3, C_INK, &primaryIcon, on_primary);
  btnSkip = round_btn(60, 321, C_SURF, 2, &spr_g_skip, 2, C_DIM, nullptr, on_skip);

  todayRow = mk_box(tile);
  lv_obj_set_size(todayRow, LV_SIZE_CONTENT, 24);
  lv_obj_set_flex_flow(todayRow, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(todayRow, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(todayRow, 6, 0);
  place(todayRow, 233, 400);
  lv_obj_t *fl = lv_img_create(todayRow);
  lv_img_set_src(fl, &spr_ic_flame);
  streakLbl = lv_label_create(todayRow);
  lv_obj_set_style_text_font(streakLbl, F_M16, 0);
  lv_obj_set_style_text_color(streakLbl, COL(C_TEXT), 0);
  todayLbl = lv_label_create(todayRow);
  lv_obj_set_style_text_font(todayLbl, F_M14, 0);
  lv_obj_set_style_text_color(todayLbl, COL(C_DIM), 0);
  study_ui_refresh();
}

static void set_text(lv_obj_t *l, const char *s) {
  if (strcmp(lv_label_get_text(l), s)) lv_label_set_text(l, s);
}

static uint32_t mode_col(uint8_t m) {
  if (m == T_PAUSED) m = T.pausedFrom;
  return m == T_BREAK ? C_BREAK : m == T_LONG ? C_LONG : C_FOCUS;
}

void study_ui_refresh() {
  uint8_t m = study_mode();
  uint32_t col = mode_col(m);
  if (m == T_IDLE && T.pending) col = T.pending == 2 ? C_LONG : C_BREAK;
  // label
  const char *lab = "READY?";
  uint32_t lc = C_DIM;
  switch (m) {
    case T_IDLE:
      if (T.pending == 1) { lab = "BREAK?"; lc = C_BREAK; }
      else if (T.pending == 2) { lab = "LONG BREAK?"; lc = C_LONG; }
      break;
    case T_FOCUS: lab = "FOCUS"; lc = C_FOCUS; break;
    case T_PAUSED: lab = "PAUSED"; lc = C_DIM; break;
    case T_BREAK: lab = "BREAK"; lc = C_BREAK; break;
    case T_LONG: lab = "LONG BREAK"; lc = C_LONG; break;
    case T_DONE: lab = "DONE!"; lc = C_FOCUS; break;
  }
  set_text(modeLbl, lab);
  g_text_col(modeLbl, lc);
  g_arc_col(ring, col, LV_PART_INDICATOR);
  g_bg_col(cometGlow, col);
  g_bg_col(cometMid, col);
  g_opa(comet, m == T_PAUSED ? 110 : LV_OPA_COVER);
  static uint32_t lastPrimCol = 1;
  if (col != lastPrimCol) {
    lastPrimCol = col;
    lv_obj_set_style_bg_color(btnPrimary, COL(col), 0);
    lv_obj_set_style_bg_color(btnPrimary, lv_color_darken(COL(col), 40), LV_STATE_PRESSED);
  }
  bool running = m == T_FOCUS || m == T_BREAK || m == T_LONG;
  set_img(primaryIcon, running ? &spr_g_pause : &spr_g_play, 3);
  g_translate_x(primaryIcon, running ? 0 : 2);

  // pips
  int n = study_long_every();
  bool focusing = m == T_FOCUS || (m == T_PAUSED && T.pausedFrom == T_FOCUS);
  for (int i = 0; i < 6; i++) {
    if (i >= n) { show(pips[i], false); continue; }
    show(pips[i], true);
    if (lv_obj_get_style_x(pips[i], 0) != 233 - (n - 1) * 9 + 18 * i - 233) place(pips[i], 233 - (n - 1) * 9 + 18 * i, 46);
    bool done = i < T.done || m == T_LONG;
    bool cur = focusing && i == T.done;
    g_bg_col(pips[i], done || cur ? C_FOCUS : C_STROKE);
    if (lv_obj_get_style_border_width(pips[i], 0) != (cur ? 2 : 0)) lv_obj_set_style_border_width(pips[i], cur ? 2 : 0, 0);
    g_bg_opa(pips[i], cur ? 70 : LV_OPA_COVER);
  }

  // sub-line
  char b[48];
  bool showChip = m == T_IDLE && !T.pending && (int32_t)(nextTimeUntil - millis()) <= 0;
  if (showChip) {
    show(presetChip, true);
    show(subLbl, false);
    set_text(presetLbl, study_preset_label());
  } else {
    show(presetChip, false);
    show(subLbl, true);
    if ((int32_t)(nextTimeUntil - millis()) > 0) { set_text(subLbl, "Next time!"); }
    else if (m == T_IDLE) {
      snprintf(b, sizeof(b), "%s ready " BULLET " tap play", T.pending == 2 ? "Long break" : "Break");
      set_text(subLbl, b);
    } else if (focusing || m == T_DONE) {
      snprintf(b, sizeof(b), "Session %d of %d", min(T.done + (m == T_DONE ? 0 : 1), n), n);
      set_text(subLbl, b);
    } else if (m == T_BREAK || (m == T_PAUSED && T.pausedFrom == T_BREAK)) {
      set_text(subLbl, TIPS[(now_s() / 20) % 3]);
    } else {
      snprintf(b, sizeof(b), "%d sessions done!", n);
      set_text(subLbl, b);
    }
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
  // time + ring
  uint32_t r = study_remain_s();
  char b[8];
  snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)min<uint32_t>(r / 60, 99), (unsigned long)(r % 60));
  timeD.set(b);
  bool blinkOff = m == T_PAUSED && (ms % 1000) >= 500;
  timeD.color(m == T_PAUSED ? C_MUTE : (m == T_DONE ? C_FOCUS : C_TEXT));
  g_opa(timeD.cont, blinkOff ? 90 : LV_OPA_COVER);
  g_text_opa(modeLbl, blinkOff ? 0 : LV_OPA_COVER);

  float f = study_frac();
  int v = (int)(f * 1000);
  if (lv_arc_get_value(ring) != v) lv_arc_set_value(ring, v);
  if (f <= 0.001f) {
    show(comet, false);
    g_arc_opa(ring, LV_OPA_TRANSP, LV_PART_INDICATOR);
  } else {
    show(comet, true);
    g_arc_opa(ring, m == T_PAUSED ? 110 : LV_OPA_COVER, LV_PART_INDICATOR);
    float a = (270.0f + 360.0f * f) * 0.0174533f;
    int x = 233 + (int)lroundf(215 * cosf(a)), y = 233 + (int)lroundf(215 * sinf(a));
    static int lx = -1, ly = -1;
    if (x != lx || y != ly) { lx = x; ly = y; place(comet, x, y); }
  }
  // current pip pulse
  if (m == T_FOCUS) {
    int i = T.done;
    if (i < 6) g_bg_opa(pips[i], (lv_opa_t)(40 + 60 * (0.5f + 0.5f * sinf(ms * 0.0063f))));
  }

  // pet
  uint8_t ps = PS_IDLE;
  if ((int32_t)(nextTimeUntil - ms) > 0) ps = PS_SAD;
  else if (P.form == F_EGG) ps = PS_EGG;
  else if (pet_asleep() && m != T_FOCUS) ps = PS_SLEEP;
  else switch (m) {
    case T_FOCUS: ps = PS_STUDY; break;
    case T_PAUSED: ps = PS_STATIC; pet.staticPose = POSE_IDLE_1; break;
    case T_BREAK: ps = PS_EAT_SLOW; break;
    case T_LONG: ps = PS_SLEEP; break;
    case T_DONE: ps = PS_HAPPY; break;
    default: ps = P.sick ? PS_SICK : PS_IDLE;
  }
  pet.set_pose(ps);
  pet.update(ms);
}
