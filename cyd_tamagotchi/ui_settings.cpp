// SETTINGS page (scrollable rows): brightness, sound, timer lengths, auto breaks, name, clock, WiFi sync,
// screen timeout, touch calibration, reset (hold 3 s).
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "sound.h"

static lv_obj_t *page, *scroll, *slider, *soundSw, *autoSw, *nameLbl, *clockLbl, *clockLbl2, *scrLbl, *syncLbl;
static lv_obj_t *stepVal[4];
static lv_obj_t *resetRow, *resetBar;
static uint32_t holdT0 = 0;
static bool holding = false;

struct Step { const char *name; const lv_img_dsc_t *icon; uint8_t *v; int lo, hi, step; };
static Step STEPS[4];

#define ROW_W 300
#define ROW_H 40
#define ROW_STEP 46

static lv_obj_t *mk_row_card(int y, const lv_img_dsc_t *icon, const char *label) {
  lv_obj_t *r = mk_rect(scroll, 10, y, ROW_W, ROW_H, 14, C_PAPER2, 2);
  mk_img(r, icon, 18, ROW_H / 2 - 2);
  mk_label_left(r, F_M14, C_INK, label, 36, ROW_H / 2 - 2);
  return r;
}

static void step_cb(lv_event_t *e) {
  uint32_t v = ud_int(e);
  int i = v >> 1, dir = (v & 1) ? 1 : -1;
  Step &s = STEPS[i];
  int nv = constrain((int)*s.v + dir * s.step, s.lo, s.hi);
  if (nv == *s.v) { shake_obj(lv_event_get_current_target(e), 3); return; }
  *s.v = nv;
  if (T.state == T_IDLE) S.preset = 3;  // editing timer lengths selects the Custom preset
  store_save_settings();
  sound_play(SND_TAP);
  settings_refresh();
  study_ui_refresh();
}

static void clock_cb(lv_event_t *e) {
  uint32_t v = ud_int(e);  // 0 h-, 1 h+, 2 m-, 3 m+
  uint32_t t = now_s();
  int h = hw_hour(t), m = hw_minute(t);
  if (v == 0) h = (h + 23) % 24;
  if (v == 1) h = (h + 1) % 24;
  if (v == 2) m = (m + 59) % 60;
  if (v == 3) m = (m + 1) % 60;
  int32_t d = hw_set_clock(h, m);
  pet_time_shift(d);   // a clock correction is not elapsed time
  study_time_shift(d);
  store_save();
  sound_play(SND_TAP);
  settings_refresh();
}

static void sync_cb(lv_event_t *) {
  if (!hw_wifi_configured()) { ov_open_msg("WiFi not set", "Put your WiFi name and password in config.h (WIFI_SSID / WIFI_PASS), then flash again."); return; }
  set_text(syncLbl, "Syncing...");
  lv_refr_now(NULL);
  int32_t d = hw_ntp_sync(12000);
  if (d == INT32_MIN) {
    set_text(syncLbl, "Failed");
    sound_play(SND_MISS);
  } else {
    pet_time_shift(d);
    study_time_shift(d);
    store_save();
    set_text(syncLbl, "Synced!");
    sound_play(SND_COIN);
  }
  settings_refresh();
}

static void slider_cb(lv_event_t *) {
  S.bright = lv_slider_get_value(slider);
  hw_set_bright_level(S.bright);
  store_save_settings();
}
static void switch_cb(lv_event_t *e) {
  lv_obj_t *sw = lv_event_get_current_target(e);
  bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
  if (sw == soundSw) { S.sound = on; sound_enable(on); }
  else S.autoBreaks = on;
  store_save_settings();
  sound_play(SND_TAP);
}
static void name_cb(lv_event_t *) {
  pet_next_name();
  store_save();
  sound_play(SND_TAP);
  settings_refresh();
}
static void scr_cb(lv_event_t *) {
  hw_set_screen_timeout_idx(hw_screen_timeout_idx() + 1);
  sound_play(SND_TAP);
  settings_refresh();
}
static void cal_cb(lv_event_t *) {
  hw_touch_calibrate();
  ui_refresh();
}

static void reset_cb(lv_event_t *e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_PRESSED) {
    holding = true;
    holdT0 = millis();
    g_bg_col(resetRow, 0xFBD9D4);
    g_border_col(resetRow, C_RED);
  } else if (c == LV_EVENT_PRESSING) {
    if (!holding) return;
    uint32_t el = millis() - holdT0;
    lv_obj_set_width(resetBar, min<int>(ROW_W - 4, (ROW_W - 4) * el / 3000));
    if (el >= 3000) {
      holding = false;
      lv_obj_set_width(resetBar, 0);
      g_bg_col(resetRow, C_PAPER2);
      g_border_col(resetRow, C_INK);
      ov_open_alert(AL_RESET);
    }
  } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
    holding = false;
    lv_obj_set_width(resetBar, 0);
    g_bg_col(resetRow, C_PAPER2);
    g_border_col(resetRow, C_INK);
  }
}

static lv_obj_t *mk_switch(lv_obj_t *row) {
  lv_obj_t *sw = lv_switch_create(row);
  lv_obj_set_size(sw, 50, 26);
  lv_obj_set_pos(sw, ROW_W - 64, (ROW_H - 4 - 26) / 2);
  lv_obj_set_style_bg_color(sw, COL(C_PAPER3), 0);
  lv_obj_set_style_bg_color(sw, COL(C_GREEN), (lv_style_selector_t)LV_PART_INDICATOR | (lv_style_selector_t)LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(sw, COL(C_PAPER), LV_PART_KNOB);
  lv_obj_set_style_border_width(sw, 2, LV_PART_KNOB);
  lv_obj_set_style_border_color(sw, COL(C_INK), LV_PART_KNOB);
  lv_obj_add_event_cb(sw, switch_cb, LV_EVENT_VALUE_CHANGED, NULL);
  return sw;
}

static lv_obj_t *mk_stepper(lv_obj_t *row, lv_event_cb_t cb, uint32_t udMinus, uint32_t udPlus, int valW = 56) {
  int cy = ROW_H / 2 - 2;
  int xr = ROW_W - 24;
  mk_icon_btn(row, xr, cy, 30, C_PAPER, &spr_g_plus, cb, (void *)(uintptr_t)udPlus);
  lv_obj_t *v = mk_label(row, F_M14, C_INK, "", xr - 17 - valW / 2, cy, valW);
  mk_icon_btn(row, xr - 34 - valW, cy, 30, C_PAPER, &spr_g_minus, cb, (void *)(uintptr_t)udMinus);
  return v;
}

void settings_build(lv_obj_t *t) {
  page = t;
  scroll = lv_obj_create(page);
  lv_obj_remove_style_all(scroll);
  lv_obj_set_size(scroll, SCR_W, PAGE_H);
  lv_obj_set_style_bg_color(scroll, COL(C_PAPER), 0);
  lv_obj_set_style_bg_opa(scroll, LV_OPA_COVER, 0);
  lv_obj_set_scroll_dir(scroll, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(scroll, LV_SCROLLBAR_MODE_ACTIVE);
  lv_obj_set_style_pad_bottom(scroll, 8, 0);

  STEPS[0] = {"Focus (min)", &spr_ic_timer, &S.focus, 5, 90, 5};
  STEPS[1] = {"Break (min)", &spr_ic_sleep, &S.brk, 1, 20, 1};
  STEPS[2] = {"Long break", &spr_ic_flame, &S.longBrk, 5, 40, 5};
  STEPS[3] = {"Long every", &spr_ic_coin, &S.longEvery, 2, 6, 1};

  int y = 6;
  mk_label(scroll, F_M20, C_INK, "Settings", SCR_W / 2, y + 10);
  y += 26;
  lv_obj_t *r = mk_row_card(y, &spr_ic_sun, "Brightness");
  slider = lv_slider_create(r);
  lv_obj_set_size(slider, 120, 10);
  lv_obj_set_pos(slider, ROW_W - 150, ROW_H / 2 - 7);
  lv_slider_set_range(slider, 1, 5);
  lv_obj_set_style_bg_color(slider, COL(C_PAPER3), 0);
  lv_obj_set_style_bg_color(slider, COL(C_YELLOW), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(slider, COL(C_PAPER), LV_PART_KNOB);
  lv_obj_set_style_border_width(slider, 2, LV_PART_KNOB);
  lv_obj_set_style_border_color(slider, COL(C_INK), LV_PART_KNOB);
  lv_obj_set_ext_click_area(slider, 12);
  lv_obj_add_event_cb(slider, slider_cb, LV_EVENT_VALUE_CHANGED, NULL);
  y += ROW_STEP;
  r = mk_row_card(y, &spr_ic_note, "Sound");
  soundSw = mk_switch(r);
  y += ROW_STEP;
  for (int i = 0; i < 4; i++) {
    r = mk_row_card(y, STEPS[i].icon, STEPS[i].name);
    stepVal[i] = mk_stepper(r, step_cb, i << 1, (i << 1) | 1, 40);
    y += ROW_STEP;
  }
  r = mk_row_card(y, &spr_ic_play, "Auto breaks");
  autoSw = mk_switch(r);
  y += ROW_STEP;
  r = mk_row_card(y, &spr_ic_heart, "Name");
  nameLbl = mk_label(r, F_M14, C_PINK, "", ROW_W - 70, ROW_H / 2 - 2, 120);
  make_pressable(r);
  lv_obj_add_event_cb(r, name_cb, LV_EVENT_CLICKED, NULL);
  y += ROW_STEP;
  r = mk_row_card(y, &spr_ic_timer, "Hour");
  clockLbl = mk_stepper(r, clock_cb, 0, 1, 50);
  y += ROW_STEP;
  r = mk_row_card(y, &spr_ic_timer, "Minute");
  clockLbl2 = mk_stepper(r, clock_cb, 2, 3, 50);
  y += ROW_STEP;
  r = mk_row_card(y, &spr_ic_cloud, "Sync time (WiFi)");
  syncLbl = mk_label(r, F_M14, C_BLUE, "", ROW_W - 56, ROW_H / 2 - 2, 100);
  make_pressable(r);
  lv_obj_add_event_cb(r, sync_cb, LV_EVENT_CLICKED, NULL);
  y += ROW_STEP;
  r = mk_row_card(y, &spr_ic_zzz, "Screen off after");
  scrLbl = mk_label(r, F_M14, C_BLUE, "", ROW_W - 50, ROW_H / 2 - 2, 90);
  make_pressable(r);
  lv_obj_add_event_cb(r, scr_cb, LV_EVENT_CLICKED, NULL);
  y += ROW_STEP;
  r = mk_row_card(y, &spr_g_check, "Calibrate touch");
  make_pressable(r);
  lv_obj_add_event_cb(r, cal_cb, LV_EVENT_CLICKED, NULL);
  y += ROW_STEP;
  resetRow = mk_row_card(y, &spr_ic_warn, "Reset game (hold 3 s)");
  resetBar = mk_rect(resetRow, 0, 0, 0, ROW_H - 4, 12, 0xF6A79E);
  lv_obj_move_to_index(resetBar, 0);
  lv_obj_add_flag(resetRow, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(resetRow, reset_cb, LV_EVENT_ALL, NULL);
  y += ROW_STEP;
  mk_label(scroll, F_M12, C_DIM, "Tuffet's Garden v2.0 " BULLET " CYD ESP32-2432S028", SCR_W / 2, y + 6);
  settings_refresh();
}

void settings_refresh() {
  if (!page) return;
  char b[24];
  if (!lv_obj_has_state(slider, LV_STATE_PRESSED)) lv_slider_set_value(slider, S.bright, LV_ANIM_OFF);
  if (S.sound) lv_obj_add_state(soundSw, LV_STATE_CHECKED); else lv_obj_clear_state(soundSw, LV_STATE_CHECKED);
  if (S.autoBreaks) lv_obj_add_state(autoSw, LV_STATE_CHECKED); else lv_obj_clear_state(autoSw, LV_STATE_CHECKED);
  for (int i = 0; i < 4; i++) {
    snprintf(b, sizeof(b), "%d", *STEPS[i].v);
    set_text(stepVal[i], b);
  }
  set_text(nameLbl, nick());
  uint32_t t = now_s();
  snprintf(b, sizeof(b), "%02d:%02d", hw_hour(t), hw_minute(t));
  set_text(clockLbl, b);
  set_text(clockLbl2, b);
  set_text(scrLbl, hw_screen_timeout_label());
  if (!strcmp(lv_label_get_text(syncLbl), "")) set_text(syncLbl, hw_wifi_configured() ? "Tap" : "Not set");
}
