// Navigation (5 pages + bottom tab bar), 50 ms UI clock, event routing between the game model and the UI.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "sound.h"
#include <math.h>

static lv_obj_t *pages[5];
static lv_obj_t *navBtn[5];
static int cur = TILE_HOME;
static bool pendDone = false;
static int pendAlert = -1;
static uint32_t shakeCool = 0;
static bool shakeUsed = false;
bool g_shakeEvent = false;

int ui_tile() { return cur; }

int sky_now() {
  if (P.lightsOff) return 2;
  int h = hw_hour(now_s());
  if (h >= 7 && h < 17) return 0;
  if (h >= 17 && h < 19) return 1;
  return 2;
}

static void nav_style() {
  for (int i = 0; i < 5; i++) {
    g_bg_col(navBtn[i], i == cur ? C_YELLOW : C_PAPER2);
    lv_obj_set_style_border_width(navBtn[i], i == cur ? 2 : 0, 0);
  }
}

void ui_goto(int t) {
  if (t < 0 || t > 4) return;
  cur = t;
  for (int i = 0; i < 5; i++) show(pages[i], i == t);
  nav_style();
  if (t == TILE_HOME) home_refresh();
  if (t == TILE_STATS) stats_refresh();
  if (t == TILE_SETTINGS) settings_refresh();
  if (t == TILE_STUDY) study_ui_refresh();
  if (t == TILE_STUDIO) studio_enter();
}

static void nav_cb(lv_event_t *e) {
  int t = ud_int(e);
  if (t != cur) { sound_play(SND_TAP); ui_goto(t); }
}

static void timer_cb(lv_timer_t *) { ui_tick(); }

void ui_init() {
  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, COL(C_PAPER), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_text_color(scr, COL(C_INK), 0);

  for (int i = 0; i < 5; i++) {
    pages[i] = mk_box(scr);
    lv_obj_set_pos(pages[i], 0, 0);
    lv_obj_set_size(pages[i], SCR_W, PAGE_H);
    lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
  }
  // tab bar
  lv_obj_t *nav = mk_rect(scr, 0, PAGE_H, SCR_W, NAV_H, 0, C_PAPER2);
  lv_obj_set_style_border_width(nav, 2, 0);
  lv_obj_set_style_border_side(nav, LV_BORDER_SIDE_TOP, 0);
  lv_obj_set_style_border_color(nav, COL(C_INK), 0);
  static const lv_img_dsc_t *const ICONS[5] = {&spr_ic_stats, &spr_ic_heart, &spr_ic_live, &spr_ic_study, &spr_ic_settings};
  for (int i = 0; i < 5; i++) {
    navBtn[i] = mk_rect(nav, 4 + i * 63, 4, 60, NAV_H - 8, 12, C_PAPER2);
    lv_obj_set_style_border_color(navBtn[i], COL(C_INK), 0);
    lv_obj_t *ic = lv_img_create(navBtn[i]);
    lv_img_set_src(ic, ICONS[i]);
    lv_obj_center(ic);
    lv_obj_add_flag(navBtn[i], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(navBtn[i], 4);
    lv_obj_add_event_cb(navBtn[i], nav_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
  }

  stats_build(pages[TILE_STATS]);
  home_build(pages[TILE_HOME]);
  studio_build(pages[TILE_STUDIO]);
  study_build(pages[TILE_STUDY]);
  settings_build(pages[TILE_SETTINGS]);
  ui_goto(TILE_HOME);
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
  if (ov_kind() == OV_GACHA) return;  // the game consumes BOOT presses itself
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

void ui_tick() {
  uint32_t ms = millis();
  static uint32_t lastPet = 0, lastSave = 0;
  study_tick();
  if (ms - lastPet >= 1000) { lastPet = ms; pet_tick(); }
  // persist: debounced after any stat change (2 s) and at least every 30 s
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
  if (te & TEV_FOCUS_DONE) { pendDone = true; hw_wake(); }
  if ((te & TEV_BREAK_DONE) && cur != TILE_STUDY && cur != TILE_STUDIO && ov_kind() == OV_NONE) { ui_goto(TILE_STUDY); hw_wake(); }
  if (te & TEV_CHANGED) study_ui_refresh();
  if (pe & PEV_DUST) sound_play(SND_DUST);
  if (pe & PEV_SICK) sound_play(SND_SICK);
  if (pe & (PEV_LIVE | PEV_SUPERCHAT | PEV_GOAL)) studio_ui_events(pe);
  if (pe & PEV_LEAVES) pendAlert = AL_LEAVES;
  else if ((pe & PEV_NEGLECT) && pendAlert < 0) pendAlert = AL_NEGLECT;

  OvKind k = ov_kind();
  bool soft = k == OV_NONE || k == OV_CARE || k == OV_FEED || k == OV_GAMES || k == OV_GOLIVE || k == OV_SHOP ||
              k == OV_KITCHEN || k == OV_MSG;
  if (soft) {
    if (pendDone) {
      pendDone = false;
      if (T.state == T_DONE) {
        ov_close();
        if (cur != TILE_STUDIO) ui_goto(TILE_STUDIO);   // the stream ends where it ran: in her room
        ov_open_done();
      }
    } else if (pendAlert >= 0 && !(pendAlert == AL_NEGLECT && P.neglectH < 12)) {
      int a = pendAlert;
      pendAlert = -1;
      ov_close();
      ov_open_alert((AlertKind)a);
      hw_wake();
    } else if (k == OV_NONE && !P.welcomed) {
      ui_goto(TILE_HOME);
      ov_open_welcome();
    } else if (k == OV_NONE && cur == TILE_HOME && !home_busy() && !pet_asleep() && !P.sick && !study_focus_running() &&
               pet_grow_ready()) {
      ov_open_growup();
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
    g_shakeEvent = true;
    handle_shake(ms);
  }

  if (cur == TILE_HOME) home_tick(ms);
  studio_ui_tick(ms);   // always: the go-live countdown and banners must not stall on another page
  if (cur == TILE_STUDY) study_ui_tick(ms);
  static uint32_t lastSet = 0;
  if (cur == TILE_SETTINGS && ov_kind() == OV_NONE && ms - lastSet > 5000) { lastSet = ms; settings_refresh(); }
  ov_tick(ms);

  bool alert = P.sick || P.hunger < 15 || P.neglectH >= 12;
  bool brk = T.state == T_BREAK || T.state == T_LONG;
  hw_led_update(alert && !pet_asleep(), brk);
}
