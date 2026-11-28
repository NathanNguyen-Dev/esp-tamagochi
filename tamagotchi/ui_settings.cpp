// SETTINGS tile (DESIGN.md 4.7)
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"

static lv_obj_t *list, *slider, *swSound, *swAuto, *nameLbl, *resetBar, *resetRow;
static lv_obj_t *stepVal[4];
static uint32_t holdT0 = 0;
static bool holding = false;

struct StepDef { const char *label; const lv_img_dsc_t *icon; uint8_t *val; int lo, hi, step; };
static StepDef STEPS[4];

static lv_obj_t *mk_row(const lv_img_dsc_t *icon, const char *label, bool labelTop = false) {
  lv_obj_t *r = mk_box(list);
  lv_obj_set_size(r, 300, 60);
  lv_obj_set_style_radius(r, 16, 0);
  lv_obj_set_style_bg_color(r, COL(C_SURF), 0);
  lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
  lv_obj_add_flag(r, LV_OBJ_FLAG_SNAPPABLE);
  lv_obj_t *i = lv_img_create(r);
  lv_img_set_src(i, sx(icon, 2));
  lv_obj_align(i, LV_ALIGN_LEFT_MID, 10, 0);
  if (label) {
    lv_obj_t *l = lv_label_create(r);
    lv_obj_set_style_text_font(l, F_M16, 0);
    lv_obj_set_style_text_color(l, COL(C_TEXT), 0);
    lv_label_set_text(l, label);
    if (labelTop) lv_obj_set_pos(l, 50, 18 - 10);
    else lv_obj_align(l, LV_ALIGN_LEFT_MID, 50, 0);
  }
  return r;
}

static void style_switch(lv_obj_t *s) {
  lv_obj_remove_style_all(s);
  lv_obj_set_size(s, 60, 30);
  lv_obj_set_style_radius(s, 15, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(s, COL(C_TRACK), LV_PART_MAIN);
  lv_obj_set_style_radius(s, 15, LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(s, COL(C_BREAK), LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_opa(s, LV_OPA_TRANSP, LV_PART_INDICATOR);
  lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, LV_PART_KNOB);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_bg_color(s, COL(C_TEXT), LV_PART_KNOB);
  lv_obj_set_style_pad_all(s, -3, LV_PART_KNOB);
  lv_obj_set_style_anim_time(s, 150, 0);
  lv_obj_set_ext_click_area(s, 12);
}

static void step_cb(lv_event_t *e) {
  int idx = (int)(intptr_t)lv_event_get_user_data(e);
  int k = idx & 3, dir = (idx & 4) ? 1 : -1;
  StepDef &d = STEPS[k];
  int v = *d.val + dir * d.step;
  if (v < d.lo || v > d.hi) { shake_obj(lv_event_get_target(e), 0); return; }
  *d.val = v;
  sound_play(SND_TAP);
  store_save_settings();
  settings_refresh();
  study_ui_refresh();
}

static lv_obj_t *mk_small_btn(lv_obj_t *row, int cx, const lv_img_dsc_t *g, int idx) {
  lv_obj_t *b = mk_box(row);
  lv_obj_set_size(b, 40, 40);
  lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(b, COL(C_SURF_HI), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_align(b, LV_ALIGN_LEFT_MID, cx - 20, 0);
  make_pressable(b, C_STROKE);
  lv_obj_set_ext_click_area(b, 10);
  lv_obj_add_event_cb(b, step_cb, LV_EVENT_CLICKED, (void *)(intptr_t)idx);
  lv_obj_t *i = lv_img_create(b);
  lv_img_set_src(i, g);
  tint(i, C_DIM);
  lv_obj_center(i);
  return b;
}

static void reset_cb(lv_event_t *e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_PRESSED) {
    holding = true;
    holdT0 = millis();
  } else if (c == LV_EVENT_PRESSING) {
    if (!holding) return;
    uint32_t el = millis() - holdT0;
    int w = min<int>(296, 296 * el / 3000);
    lv_obj_set_width(resetBar, max(0, w));
    if (el >= 3000) {
      holding = false;
      lv_obj_set_width(resetBar, 0);
      lv_indev_wait_release(lv_indev_get_act());
      sound_play(SND_WARN);
      ov_open_alert(AL_RESET);
    }
  } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
    holding = false;
    lv_obj_set_width(resetBar, 0);
  }
}

void settings_build(lv_obj_t *t) {
  mk_label(t, F_U16, C_TEXT, "SETTINGS", 233, 60);
  list = mk_box(t);
  lv_obj_set_pos(list, 83, 88);
  lv_obj_set_size(list, 300, 342);
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_scroll_snap_y(list, LV_SCROLL_SNAP_START);
  lv_obj_clear_flag(list, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(list, 8, 0);
  lv_obj_set_style_pad_bottom(list, 40, 0);

  // 1 brightness
  lv_obj_t *r = mk_row(&spr_ic_sun, "Brightness", true);
  slider = lv_slider_create(r);
  lv_obj_remove_style_all(slider);
  lv_obj_set_size(slider, 230, 8);
  lv_obj_set_pos(slider, 50, 36);
  lv_slider_set_range(slider, 1, 5);
  lv_obj_set_style_radius(slider, 4, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(slider, COL(C_TRACK), LV_PART_MAIN);
  lv_obj_set_style_radius(slider, 4, LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(slider, COL(C_FOCUS), LV_PART_INDICATOR);
  lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
  lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_bg_color(slider, COL(C_TEXT), LV_PART_KNOB);
  lv_obj_set_style_pad_all(slider, 7, LV_PART_KNOB);
  lv_obj_set_ext_click_area(slider, 16);
  lv_obj_add_event_cb(slider, [](lv_event_t *) {
    S.bright = lv_slider_get_value(slider);
    hw_set_bright_level(S.bright);
    store_save_settings();
  }, LV_EVENT_VALUE_CHANGED, NULL);

  // 2 sound
  r = mk_row(&spr_ic_note, "Sound");
  swSound = lv_switch_create(r);
  style_switch(swSound);
  lv_obj_align(swSound, LV_ALIGN_LEFT_MID, 220, 0);
  lv_obj_add_event_cb(swSound, [](lv_event_t *) {
    S.sound = lv_obj_has_state(swSound, LV_STATE_CHECKED);
    sound_enable(S.sound);
    sound_play(SND_TAP);
    store_save_settings();
  }, LV_EVENT_VALUE_CHANGED, NULL);

  // 3-6 steppers
  STEPS[0] = {"Focus", &spr_ic_timer, &S.focus, 5, 90, 5};
  STEPS[1] = {"Break", &spr_ic_sleep, &S.brk, 1, 20, 1};
  STEPS[2] = {"Long break", &spr_ic_flame, &S.longBrk, 5, 40, 5};
  STEPS[3] = {"Long every", &spr_ic_coin, &S.longEvery, 2, 6, 1};
  for (int k = 0; k < 4; k++) {
    r = mk_row(STEPS[k].icon, STEPS[k].label);
    mk_small_btn(r, 263 - 83, &spr_g_minus, k);
    mk_small_btn(r, 361 - 83, &spr_g_plus, k | 4);
    stepVal[k] = lv_label_create(r);
    lv_obj_set_style_text_font(stepVal[k], F_M14, 0);
    lv_obj_set_style_text_color(stepVal[k], COL(C_TEXT), 0);
    lv_obj_align(stepVal[k], LV_ALIGN_CENTER, 312 - 83 - 150, 0);
  }

  // 7 auto breaks
  r = mk_row(&spr_ic_play, "Auto breaks");
  swAuto = lv_switch_create(r);
  style_switch(swAuto);
  lv_obj_align(swAuto, LV_ALIGN_LEFT_MID, 220, 0);
  lv_obj_add_event_cb(swAuto, [](lv_event_t *) {
    S.autoBreaks = lv_obj_has_state(swAuto, LV_STATE_CHECKED);
    sound_play(SND_TAP);
    store_save_settings();
  }, LV_EVENT_VALUE_CHANGED, NULL);

  // 8 name
  r = mk_row(&spr_ic_heart, nullptr);
  nameLbl = lv_label_create(r);
  lv_obj_set_style_text_font(nameLbl, F_M16, 0);
  lv_obj_set_style_text_color(nameLbl, COL(C_TEXT), 0);
  lv_obj_align(nameLbl, LV_ALIGN_LEFT_MID, 50, 0);
  lv_obj_t *rn = lv_label_create(r);
  lv_obj_set_style_text_font(rn, F_M14, 0);
  lv_obj_set_style_text_color(rn, COL(C_DIM), 0);
  lv_label_set_text(rn, "Rename");
  lv_obj_align(rn, LV_ALIGN_RIGHT_MID, -23, 0);
  make_pressable(r, C_SURF_HI);
  lv_obj_set_style_transform_zoom(r, 252, LV_STATE_PRESSED);
  lv_obj_add_event_cb(r, [](lv_event_t *) {
    pet_next_name();
    sound_play(SND_TAP);
    store_save();
    settings_refresh();
  }, LV_EVENT_CLICKED, NULL);

  // 9 reset (hold 3 s)
  resetRow = mk_box(list);
  lv_obj_set_size(resetRow, 300, 60);
  lv_obj_set_style_radius(resetRow, 16, 0);
  lv_obj_set_style_bg_color(resetRow, COL(0x3A1020), 0);
  lv_obj_set_style_bg_opa(resetRow, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(resetRow, 2, 0);
  lv_obj_set_style_border_color(resetRow, COL(C_DANGER), 0);
  lv_obj_set_style_border_opa(resetRow, LV_OPA_COVER, 0);
  lv_obj_add_flag(resetRow, LV_OBJ_FLAG_SNAPPABLE | LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(resetRow, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
  resetBar = mk_box(resetRow);
  lv_obj_set_size(resetBar, 0, 56);
  lv_obj_set_pos(resetBar, 0, 0);
  lv_obj_set_style_radius(resetBar, 14, 0);
  lv_obj_set_style_bg_color(resetBar, COL(0x6A1A30), 0);
  lv_obj_set_style_bg_opa(resetBar, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_all(resetRow, 0, 0);
  lv_obj_t *wi = lv_img_create(resetRow);
  lv_img_set_src(wi, sx(&spr_ic_warn, 2));
  lv_obj_align(wi, LV_ALIGN_LEFT_MID, 8, 0);
  lv_obj_t *wl = lv_label_create(resetRow);
  lv_obj_set_style_text_font(wl, F_M16, 0);
  lv_obj_set_style_text_color(wl, COL(C_DANGER), 0);
  lv_label_set_text(wl, "Hold to reset pet");
  lv_obj_align(wl, LV_ALIGN_LEFT_MID, 48, 0);
  lv_obj_add_event_cb(resetRow, reset_cb, LV_EVENT_ALL, NULL);

  lv_obj_t *foot = lv_label_create(list);
  lv_obj_set_width(foot, 300);
  lv_obj_set_style_text_align(foot, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_font(foot, F_M12, 0);
  lv_obj_set_style_text_color(foot, COL(C_MUTE), 0);
  lv_obj_set_style_pad_top(foot, 6, 0);
  lv_label_set_text(foot, "Lumbit v1.0  " BULLET "  ESP32-S3");

  // bottom fade (scroll hint)
  lv_obj_t *fade = mk_box(t);
  lv_obj_set_size(fade, 320, 30);
  lv_obj_set_pos(fade, 73, 400);
  lv_obj_set_style_bg_opa(fade, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(fade, COL(0), 0);
  lv_obj_set_style_bg_grad_color(fade, COL(0), 0);
  lv_obj_set_style_bg_main_stop(fade, 0, 0);
  lv_obj_set_style_bg_grad_stop(fade, 255, 0);
  lv_obj_set_style_bg_grad_dir(fade, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_opa(fade, LV_OPA_COVER, 0);
  // gradient alpha: emulate with a stack of bands (LVGL 8 gradients have no per-stop alpha)
  lv_obj_set_style_bg_opa(fade, LV_OPA_TRANSP, 0);
  for (int i = 0; i < 6; i++) {
    lv_obj_t *band = mk_box(fade);
    lv_obj_set_size(band, 320, 5);
    lv_obj_set_pos(band, 0, i * 5);
    lv_obj_set_style_bg_color(band, COL(0), 0);
    lv_obj_set_style_bg_opa(band, (lv_opa_t)(40 + i * 43), 0);
  }
  lv_obj_t *cover = mk_rect(t, 73, 430, 320, 36, 0, 0);
  (void)cover;
  settings_refresh();
}

void settings_refresh() {
  lv_slider_set_value(slider, S.bright, LV_ANIM_OFF);
  if (S.sound) lv_obj_add_state(swSound, LV_STATE_CHECKED);
  else lv_obj_clear_state(swSound, LV_STATE_CHECKED);
  if (S.autoBreaks) lv_obj_add_state(swAuto, LV_STATE_CHECKED);
  else lv_obj_clear_state(swAuto, LV_STATE_CHECKED);
  char b[32];
  for (int k = 0; k < 4; k++) {
    if (k == 3) snprintf(b, sizeof(b), "%d", *STEPS[k].val);
    else snprintf(b, sizeof(b), "%d min", *STEPS[k].val);
    if (strcmp(lv_label_get_text(stepVal[k]), b)) lv_label_set_text(stepVal[k], b);
  }
  char nm[12];
  strlcpy(nm, P.name, sizeof(nm));
  for (int i = 1; nm[i]; i++) nm[i] = tolower(nm[i]);
  snprintf(b, sizeof(b), "Name: %s", nm);
  if (strcmp(lv_label_get_text(nameLbl), b)) lv_label_set_text(nameLbl, b);
}

void settings_scroll(int dy) {
  if (dy == 0) lv_obj_scroll_to_y(list, 0, LV_ANIM_OFF);
  else lv_obj_scroll_by_bounded(list, 0, -dy, LV_ANIM_OFF);
  lv_obj_update_snap(list, LV_ANIM_OFF);
}
