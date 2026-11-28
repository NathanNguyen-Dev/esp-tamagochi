// Navigation (tileview), animation clock, event routing between game model and UI.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"

static lv_obj_t *tv;
static lv_obj_t *tiles[4];
static int cur = TILE_HOME;
static bool pendDone = false;
static int pendAlert = -1;
static uint32_t shakeCool = 0;
static bool shakeUsed = false;

int ui_tile() { return cur; }

const char *ui_screen_name() {
  if (ov_kind() != OV_NONE) return ov_name();
  static const char *n[] = {"stats", "home", "study", "settings"};
  return n[cur];
}

void ui_lock_scroll(bool lock) {
  if (!tv) return;
  if (lock) lv_obj_clear_flag(tv, LV_OBJ_FLAG_SCROLLABLE);
  else lv_obj_add_flag(tv, LV_OBJ_FLAG_SCROLLABLE);
}

static void on_tile(int t) {
  cur = t;
  dots_set(t, t == TILE_STUDY ? 426 : 444);
  if (t == TILE_STATS) stats_refresh();
  if (t == TILE_SETTINGS) settings_refresh();
  if (t == TILE_STUDY) study_ui_refresh();
}

void ui_goto(int t, bool anim) {
  if (t < 0 || t > 3) return;
  lv_obj_set_tile_id(tv, t, 0, anim ? LV_ANIM_ON : LV_ANIM_OFF);
  on_tile(t);
}

static void tv_changed(lv_event_t *) {
  lv_obj_t *act = lv_tileview_get_tile_act(tv);
  for (int i = 0; i < 4; i++)
    if (tiles[i] == act && i != cur) on_tile(i);
}

static void timer_cb(lv_timer_t *) { ui_tick(); }

void ui_init() {
  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, COL(0), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_text_color(scr, COL(C_TEXT), 0);

  tv = lv_tileview_create(scr);
  lv_obj_set_size(tv, 466, 466);
  lv_obj_set_style_bg_opa(tv, LV_OPA_TRANSP, 0);
  lv_obj_set_scrollbar_mode(tv, LV_SCROLLBAR_MODE_OFF);
  for (int i = 0; i < 4; i++) {
    lv_dir_t d = (lv_dir_t)((i > 0 ? LV_DIR_LEFT : 0) | (i < 3 ? LV_DIR_RIGHT : 0));
    tiles[i] = lv_tileview_add_tile(tv, i, 0, d);
    lv_obj_set_style_bg_opa(tiles[i], LV_OPA_TRANSP, 0);
    lv_obj_set_scrollbar_mode(tiles[i], LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(tiles[i], LV_OBJ_FLAG_SCROLLABLE);
  }
  stats_build(tiles[TILE_STATS]);
  home_build(tiles[TILE_HOME]);
  study_build(tiles[TILE_STUDY]);
  settings_build(tiles[TILE_SETTINGS]);
  lv_obj_add_event_cb(tv, tv_changed, LV_EVENT_VALUE_CHANGED, NULL);
  dots_create(scr);
  ui_goto(TILE_HOME, false);
  if (T.state == T_DONE) pendDone = true;
  lv_timer_create(timer_cb, 50, NULL);
}

void ui_refresh() {
  home_refresh();
  study_ui_refresh();
  stats_refresh();
  settings_refresh();
}

static void handle_shake(uint32_t ms) {
  if (cur != TILE_HOME || ov_kind() != OV_NONE || P.form == F_EGG || home_busy()) return;
  if (pet_asleep()) {
    P.lightsOff = 0;
    P.dozing = 0;
    P.happy = clamp100(P.happy - 5);
    pet_log("Shaken awake (grumpy)");
    home_action(ACT_LIGHTS_ON);
    home_feedback("Grumpy wake-up!", &spr_ic_warn, C_DANGER);
    store_save();
  } else if (!shakeUsed || ms - shakeCool > 120000) {
    shakeUsed = true;
    shakeCool = ms;
    pet_shake();
    home_action(ACT_HAPPY);
    home_feedback("Wheee!", &spr_ic_heart, C_HAPPY);
  }
}

void ui_tick() {
  uint32_t ms = millis();
  static uint32_t lastPet = 0, lastSave = 0;
  study_tick();
  if (ms - lastPet >= 1000) { lastPet = ms; pet_tick(); }
  if (ms - lastSave >= 60000) { lastSave = ms; store_save(); }

  uint32_t te = study_take_events();
  uint32_t pe = pet_take_events();
  if (te & TEV_FOCUS_DONE) pendDone = true;
  if (te & TEV_RESET_PENALTY) study_show_next_time();
  if ((te & TEV_BREAK_DONE) && cur != TILE_STUDY && (ov_kind() == OV_NONE)) ui_goto(TILE_STUDY, true);
  if (te & TEV_CHANGED) study_ui_refresh();
  if (pe & PEV_POOP) sound_play(SND_POOP);
  if (pe & PEV_SICK) sound_play(SND_SICK);
  if (pe & PEV_RUNAWAY) pendAlert = AL_RUNAWAY;
  else if ((pe & PEV_NEGLECT) && pendAlert < 0) pendAlert = AL_NEGLECT;

  OvKind k = ov_kind();
  bool soft = k == OV_NONE || k == OV_CARE || k == OV_FEED;
  if (soft) {
    if (pendDone) {
      pendDone = false;
      if (T.state == T_DONE) {
        ov_close();
        if (cur != TILE_STUDY) ui_goto(TILE_STUDY, true);
        ov_open_done(false);
      }
    } else if (pendAlert >= 0 && !(pendAlert == AL_NEGLECT && P.neglectH < 12)) {
      int a = pendAlert;
      pendAlert = -1;
      ov_open_alert((AlertKind)a);
    } else if (P.form == F_EGG && k == OV_NONE) {
      ov_open_hatch(false);
    } else if (k == OV_NONE && cur == TILE_HOME && !home_busy() && !pet_asleep() && !P.sick && !study_focus_running() &&
               P.form != F_EGG) {
      int t = pet_evo_target();
      if (t >= 0) ov_open_evolve(P.form, t, true);
    }
  }
  if (pendAlert == AL_NEGLECT && P.neglectH < 12) pendAlert = -1;

  if (hw_shake_event()) {
    hw_wake();
    handle_shake(ms);
  }

  home_tick(ms);
  study_ui_tick(ms);
  if (cur == TILE_STATS) stats_tick(ms);
  ov_tick(ms);
}
