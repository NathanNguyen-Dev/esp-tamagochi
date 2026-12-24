// SETTINGS tile (DESIGN.md 4.10)
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include "power.h"
#include <math.h>

static lv_obj_t *list, *slider, *swSound, *swAuto, *nameLbl, *resetBar, *resetRow;
static lv_obj_t *stepVal[4], *powVal[2];
static uint32_t holdT0 = 0;
static bool holding = false;

struct StepDef { const char *label; const lv_img_dsc_t *icon; uint8_t *val; int lo, hi, step; };
static StepDef STEPS[4];

static lv_obj_t *mk_srow(const lv_img_dsc_t *icon, const char *label, bool labelTop = false) {
  lv_obj_t *r = mk_rect(list, 0, 0, 300, 58, 16, C_PAPER2, 2);
  lv_obj_add_flag(r, LV_OBJ_FLAG_SNAPPABLE);
  lv_obj_t *i = lv_img_create(r);
  lv_img_set_src(i, sx(icon, 1));
  lv_obj_align(i, LV_ALIGN_LEFT_MID, 26 - 10 - 2, 0);
  if (label) {
    lv_obj_t *l = lv_label_create(r);
    lv_obj_set_style_text_font(l, F_M16, 0);
    lv_obj_set_style_text_color(l, COL(C_INK), 0);
    lv_label_set_text(l, label);
    if (labelTop) lv_obj_set_pos(l, 48, 17 - 10 - 2);
    else lv_obj_align(l, LV_ALIGN_LEFT_MID, 48, 0);
  }
  return r;
}

static void style_switch(lv_obj_t *s) {
  lv_obj_remove_style_all(s);
  lv_obj_set_size(s, 60, 30);
  lv_obj_set_style_radius(s, 15, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(s, COL(C_PAPER3), LV_PART_MAIN);
  lv_obj_set_style_border_width(s, 2, LV_PART_MAIN);
  lv_obj_set_style_border_color(s, COL(C_INK), LV_PART_MAIN);
  lv_obj_set_style_border_opa(s, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(s, 15, LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(s, LV_OPA_TRANSP, LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(s, COL(C_GREEN), LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, LV_PART_KNOB);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_bg_color(s, COL(C_PAPER), LV_PART_KNOB);
  lv_obj_set_style_border_width(s, 2, LV_PART_KNOB);
  lv_obj_set_style_border_color(s, COL(C_INK), LV_PART_KNOB);
  lv_obj_set_style_border_opa(s, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_pad_all(s, 0, LV_PART_KNOB);
  lv_obj_set_style_anim_time(s, 150, 0);
  lv_obj_set_ext_click_area(s, 12);
  lv_obj_clear_flag(s, LV_OBJ_FLAG_PRESS_LOCK | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
}

static void step_cb(lv_event_t *e) {
  int idx = (int)(intptr_t)lv_event_get_user_data(e);
  int k = idx & 3, dir = (idx & 4) ? 1 : -1;
  StepDef &d = STEPS[k];
  int v = *d.val + dir * d.step;
  if (v < d.lo || v > d.hi) { shake_obj(lv_event_get_target(e)); return; }
  *d.val = v;
  S.preset = 3;  // editing timer lengths selects the Custom preset
  sound_play(SND_TAP);
  store_save_settings();
  settings_refresh();
  study_ui_refresh();
}

static void mk_step_btn(lv_obj_t *row, int cx, const lv_img_dsc_t *g, int idx) {
  lv_obj_t *b = mk_rect(row, 0, 0, 38, 38, LV_RADIUS_CIRCLE, C_PAPER, 2);
  lv_obj_align(b, LV_ALIGN_LEFT_MID, cx - 19, 0);
  make_pressable(b, C_PAPER3);
  lv_obj_set_ext_click_area(b, 10);
  lv_obj_add_event_cb(b, step_cb, LV_EVENT_CLICKED, (void *)(intptr_t)idx);
  lv_obj_t *i = lv_img_create(b);
  lv_img_set_src(i, sx(g, 1));
  tint(i, C_INK);
  lv_obj_center(i);
}

static void pow_step_cb(lv_event_t *e) {  // Screen off / Auto sleep choice steppers
  int v = (int)(intptr_t)lv_event_get_user_data(e);
  int k = v & 1, dir = (v & 2) ? 1 : -1;
  uint8_t *f = k == 0 ? &PC.screenIdx : &PC.deepIdx;
  int nv = *f + dir;
  if (nv < 0 || nv > 3) { shake_obj(lv_event_get_target(e)); return; }
  *f = nv;
  sound_play(SND_TAP);
  power_save_cfg();
  power_apply_cfg();
  settings_refresh();
}

static void pow_step_btn(lv_obj_t *row, int cx, const lv_img_dsc_t *g, int v) {
  lv_obj_t *b = mk_rect(row, 0, 0, 38, 38, LV_RADIUS_CIRCLE, C_PAPER, 2);
  lv_obj_align(b, LV_ALIGN_LEFT_MID, cx - 19, 0);
  make_pressable(b, C_PAPER3);
  lv_obj_set_ext_click_area(b, 10);
  lv_obj_add_event_cb(b, pow_step_cb, LV_EVENT_CLICKED, (void *)(intptr_t)v);
  lv_obj_t *i = lv_img_create(b);
  lv_img_set_src(i, sx(g, 1));
  tint(i, C_INK);
  lv_obj_center(i);
}

static void reset_cb(lv_event_t *e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_PRESSED) {
    holding = true;
    holdT0 = millis();
  } else if (c == LV_EVENT_PRESSING) {
    if (!holding) return;
    uint32_t el = millis() - holdT0;
    g_width(resetBar, min<int>(294, 294 * el / 3000));
    if (el >= 3000) {
      holding = false;
      g_width(resetBar, 0);
      lv_indev_wait_release(lv_indev_get_act());
      sound_play(SND_WARN);
      ov_open_alert(AL_RESET);
    }
  } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
    holding = false;
    g_width(resetBar, 0);
  }
}

void settings_build(lv_obj_t *t) {
  scene_img(t, SC_PAPER);
  mk_label(t, F_M20, C_INK, "Settings", 233, 64);
  list = mk_box(t);
  lv_obj_set_pos(list, 83, 88);
  lv_obj_set_size(list, 300, 292);
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_set_style_pad_top(list, 3, 0);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
  lv_obj_clear_flag(list, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(list, 8, 0);
  lv_obj_set_style_pad_bottom(list, 60, 0);

  lv_obj_t *r = mk_srow(&spr_ic_sun, "Brightness", true);
  slider = lv_slider_create(r);
  lv_obj_remove_style_all(slider);
  lv_obj_set_size(slider, 226, 10);
  lv_obj_set_pos(slider, 48, 34 - 2);
  lv_slider_set_range(slider, 1, 5);
  lv_obj_set_style_radius(slider, 5, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(slider, COL(C_PAPER3), LV_PART_MAIN);
  lv_obj_set_style_border_width(slider, 2, LV_PART_MAIN);
  lv_obj_set_style_border_color(slider, COL(C_INK), LV_PART_MAIN);
  lv_obj_set_style_border_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(slider, 5, LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(slider, COL(C_YELLOW), LV_PART_INDICATOR);
  lv_obj_set_style_border_width(slider, 2, LV_PART_INDICATOR);
  lv_obj_set_style_border_color(slider, COL(C_INK), LV_PART_INDICATOR);
  lv_obj_set_style_border_opa(slider, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
  lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_bg_color(slider, COL(C_PAPER), LV_PART_KNOB);
  lv_obj_set_style_border_width(slider, 3, LV_PART_KNOB);
  lv_obj_set_style_border_color(slider, COL(C_INK), LV_PART_KNOB);
  lv_obj_set_style_border_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_pad_all(slider, 6, LV_PART_KNOB);
  lv_obj_set_ext_click_area(slider, 16);
  lv_obj_clear_flag(slider, LV_OBJ_FLAG_SCROLL_CHAIN | LV_OBJ_FLAG_SCROLL_ON_FOCUS);  // drags on the slider stay on it
  lv_obj_add_event_cb(slider, [](lv_event_t *) {
    S.bright = lv_slider_get_value(slider);
    hw_set_bright_level(S.bright);
    store_save_settings();
  }, LV_EVENT_VALUE_CHANGED, NULL);

  r = mk_srow(&spr_ic_note, "Sound");
  swSound = lv_switch_create(r);
  style_switch(swSound);
  lv_obj_align(swSound, LV_ALIGN_LEFT_MID, 218 - 2, 0);
  lv_obj_add_event_cb(swSound, [](lv_event_t *) {
    S.sound = lv_obj_has_state(swSound, LV_STATE_CHECKED);
    sound_enable(S.sound);
    sound_play(SND_TAP);
    store_save_settings();
  }, LV_EVENT_VALUE_CHANGED, NULL);

  STEPS[0] = {"Focus", &spr_ic_timer, &S.focus, 5, 90, 5};
  STEPS[1] = {"Break", &spr_ic_sleep, &S.brk, 1, 20, 1};
  STEPS[2] = {"Long break", &spr_ic_flame, &S.longBrk, 5, 40, 5};
  STEPS[3] = {"Long every", &spr_ic_coin, &S.longEvery, 2, 6, 1};
  for (int k = 0; k < 4; k++) {
    r = mk_srow(STEPS[k].icon, STEPS[k].label);
    mk_step_btn(r, 263 - 83 - 2, &spr_g_minus, k);
    mk_step_btn(r, 361 - 83 - 2, &spr_g_plus, k | 4);
    stepVal[k] = lv_label_create(r);
    lv_obj_set_style_text_font(stepVal[k], F_M14, 0);
    lv_obj_set_style_text_color(stepVal[k], COL(C_INK), 0);
    lv_obj_align(stepVal[k], LV_ALIGN_CENTER, 312 - 83 - 150, 0);
  }

  r = mk_srow(&spr_ic_play, "Auto breaks");
  swAuto = lv_switch_create(r);
  style_switch(swAuto);
  lv_obj_align(swAuto, LV_ALIGN_LEFT_MID, 218 - 2, 0);
  lv_obj_add_event_cb(swAuto, [](lv_event_t *) {
    S.autoBreaks = lv_obj_has_state(swAuto, LV_STATE_CHECKED);
    sound_play(SND_TAP);
    store_save_settings();
  }, LV_EVENT_VALUE_CHANGED, NULL);

  // ---- Power
  lv_obj_t *ph = lv_label_create(list);
  lv_obj_set_style_text_font(ph, F_M14, 0);
  lv_obj_set_style_text_color(ph, COL(C_DIM), 0);
  lv_obj_set_style_pad_top(ph, 4, 0);
  lv_label_set_text(ph, "Power");
  static const char *PL[2] = {"Screen off", "Auto sleep"};
  static const lv_img_dsc_t *PWR_ICONS[2] = {&spr_ic_sun, &spr_ic_sleep};
  for (int k = 0; k < 2; k++) {
    r = mk_srow(PWR_ICONS[k], PL[k]);
    pow_step_btn(r, 263 - 83 - 2, &spr_g_minus, k);
    pow_step_btn(r, 361 - 83 - 2, &spr_g_plus, k | 2);
    powVal[k] = lv_label_create(r);
    lv_obj_set_style_text_font(powVal[k], F_M14, 0);
    lv_obj_set_style_text_color(powVal[k], COL(C_INK), 0);
    lv_obj_align(powVal[k], LV_ALIGN_CENTER, 312 - 83 - 150, 0);
  }
  r = mk_srow(&spr_ic_sleep, "Sleep now");
  make_pressable(r, C_PAPER3);
  lv_obj_set_style_transform_zoom(r, 252, LV_STATE_PRESSED);
  lv_obj_add_event_cb(r, [](lv_event_t *) { sound_play(SND_TAP); power_sleep_now(); }, LV_EVENT_CLICKED, NULL);
  r = mk_srow(&spr_ic_bolt, "Turn off");
  make_pressable(r, C_PAPER3);
  lv_obj_set_style_transform_zoom(r, 252, LV_STATE_PRESSED);
  lv_obj_add_event_cb(r, [](lv_event_t *) { sound_play(SND_TAP); ov_open_alert(AL_OFF); }, LV_EVENT_CLICKED, NULL);

  r = mk_srow(&spr_ic_heart, nullptr);
  nameLbl = lv_label_create(r);
  lv_obj_set_style_text_font(nameLbl, F_M16, 0);
  lv_obj_set_style_text_color(nameLbl, COL(C_INK), 0);
  lv_obj_align(nameLbl, LV_ALIGN_LEFT_MID, 48, 0);
  lv_obj_t *rn = lv_label_create(r);
  lv_obj_set_style_text_font(rn, F_M14, 0);
  lv_obj_set_style_text_color(rn, COL(C_DIM), 0);
  lv_label_set_text(rn, "Rename");
  lv_obj_align(rn, LV_ALIGN_RIGHT_MID, -22, 0);
  make_pressable(r, C_PAPER3);
  lv_obj_set_style_transform_zoom(r, 252, LV_STATE_PRESSED);
  lv_obj_add_event_cb(r, [](lv_event_t *) {
    pet_next_name();
    sound_play(SND_TAP);
    store_save();
    settings_refresh();
  }, LV_EVENT_CLICKED, NULL);

  resetRow = mk_rect(list, 0, 0, 300, 58, 16, 0xFBD9D4, 3, C_RED);
  lv_obj_add_flag(resetRow, LV_OBJ_FLAG_SNAPPABLE | LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(resetRow, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
  lv_obj_set_style_pad_all(resetRow, 0, 0);
  resetBar = mk_rect(resetRow, 0, 0, 0, 52, 13, 0xF6A79E);
  lv_obj_t *wi = lv_img_create(resetRow);
  lv_img_set_src(wi, sx(&spr_ic_warn, 1));
  lv_obj_align(wi, LV_ALIGN_LEFT_MID, 26 - 10 - 3, 0);
  lv_obj_t *wl = lv_label_create(resetRow);
  lv_obj_set_style_text_font(wl, F_M16, 0);
  lv_obj_set_style_text_color(wl, COL(C_RED), 0);
  lv_label_set_text(wl, "Hold to reset");
  lv_obj_align(wl, LV_ALIGN_LEFT_MID, 47, 0);
  lv_obj_add_event_cb(resetRow, reset_cb, LV_EVENT_ALL, NULL);

  lv_obj_t *foot = lv_label_create(list);
  lv_obj_set_width(foot, 300);
  lv_obj_set_style_text_align(foot, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_font(foot, F_M12, 0);
  lv_obj_set_style_text_color(foot, COL(C_DIM), 0);
  lv_obj_set_style_pad_top(foot, 12, 0);
  lv_label_set_text(foot, "Tuffet's Garden v3.0  " BULLET "  ESP32-S3");

  // bottom fade (paper) + masks that keep the list inside the picture
  auto band = [&](int y, int h, lv_opa_t opa) {  // paper band clipped to the disc chord (never paints the rim)
    int dy = max(abs(y - 233), abs(y + h - 233));
    int half = dy < 198 ? (int)sqrtf(198.0f * 198 - dy * dy) : 0;
    lv_obj_t *b = mk_rect(t, 233 - half, y, 2 * half, h, 0, C_PAPER);
    lv_obj_set_style_bg_opa(b, opa, 0);
  };
  for (int i = 0; i < 4; i++) band(88 + i * 3, 3, (lv_opa_t)(230 - i * 60));
  for (int i = 0; i < 6; i++) band(352 + i * 5, 5, (lv_opa_t)(40 * (i + 1)));
  for (int y = 382; y < 432; y += 10) band(y, 10, LV_OPA_COVER);
  static lv_obj_t *hint;
  hint = mk_label(t, F_M12, C_DIM, "swipe up for more", 233, 398);
  lv_obj_add_event_cb(list, [](lv_event_t *) { show(hint, lv_obj_get_scroll_bottom(list) > 12); }, LV_EVENT_SCROLL, NULL);
  static lv_obj_t *rim, *fr;
  rim = mk_box(t);
  lv_obj_set_size(rim, 520, 520);
  place(rim, 233, 233);
  lv_obj_set_style_radius(rim, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(rim, 260 - 204, 0);
  lv_obj_set_style_border_color(rim, COL(0), 0);
  lv_obj_set_style_border_opa(rim, LV_OPA_COVER, 0);
  fr = mk_box(t);
  lv_obj_set_size(fr, 408, 408);
  place(fr, 233, 233);
  lv_obj_set_style_radius(fr, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(fr, 6, 0);
  lv_obj_set_style_border_color(fr, COL(C_PAPER), 0);
  lv_obj_set_style_border_opa(fr, LV_OPA_COVER, 0);
  show(rim, false);
  show(fr, false);
  lv_obj_add_event_cb(list, [](lv_event_t *) {
    bool need = lv_obj_get_scroll_y(list) > 4;
    show(rim, need);
    show(fr, need);
  }, LV_EVENT_SCROLL, NULL);
  // nothing in the list may scroll itself into view on focus (taps would land on the wrong row)
  struct W { static void clear(lv_obj_t *o) {
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(o); i++) clear(lv_obj_get_child(o, i));
  } };
  W::clear(list);
  settings_refresh();
}

void settings_refresh() {
  if (powVal[0]) { set_text(powVal[0], power_screen_label()); set_text(powVal[1], power_deep_label()); }
  if (lv_slider_get_value(slider) != S.bright) lv_slider_set_value(slider, S.bright, LV_ANIM_OFF);
  if (S.sound != lv_obj_has_state(swSound, LV_STATE_CHECKED)) {
    if (S.sound) lv_obj_add_state(swSound, LV_STATE_CHECKED); else lv_obj_clear_state(swSound, LV_STATE_CHECKED);
  }
  if (S.autoBreaks != lv_obj_has_state(swAuto, LV_STATE_CHECKED)) {
    if (S.autoBreaks) lv_obj_add_state(swAuto, LV_STATE_CHECKED); else lv_obj_clear_state(swAuto, LV_STATE_CHECKED);
  }
  char b[32];
  for (int k = 0; k < 4; k++) {
    if (k == 3) snprintf(b, sizeof(b), "%d", *STEPS[k].val);
    else snprintf(b, sizeof(b), "%d min", *STEPS[k].val);
    set_text(stepVal[k], b);
  }
  snprintf(b, sizeof(b), "Name: %s", nick());
  set_text(nameLbl, b);
}

void settings_scroll(int dy) {
  if (dy == 0) lv_obj_scroll_to_y(list, 0, LV_ANIM_OFF);
  else lv_obj_scroll_by_bounded(list, 0, -dy, LV_ANIM_OFF);
}
