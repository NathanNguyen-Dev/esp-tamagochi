// STUDIO page (320x204): her streaming room. It replaced the garden, so the file and the garden_* function names
// are historical. A focus session on the Study page is a stream: it brings fans and fan mail.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "sound.h"

static lv_obj_t *page, *airPill, *airLbl, *fansLbl, *subLbl, *goalBar, *goalLbl, *petImg, *mailBtn, *liveBtn, *msgLbl, *msgTxt;
static uint32_t msgUntil = 0, partyUntil = 0, lastChat = 0;
static bool wasLive = false;

static void studio_msg(const char *t, uint32_t ms = 2400) {
  set_text(msgTxt, t);
  show(msgLbl, true);
  msgUntil = millis() + ms;
}
static bool live() { return study_focus_running(); }

static void fmt_fans(char *b, size_t n, uint32_t v) {
  if (v >= 1000000) snprintf(b, n, "%lu,%03lu,%03lu", (unsigned long)(v / 1000000), (unsigned long)(v / 1000 % 1000), (unsigned long)(v % 1000));
  else if (v >= 1000) snprintf(b, n, "%lu,%03lu", (unsigned long)(v / 1000), (unsigned long)(v % 1000));
  else snprintf(b, n, "%lu", (unsigned long)v);
}
static void float_up(const lv_img_dsc_t *spr, int x, int y, uint32_t delay) {
  lv_obj_t *o = mk_img(page, spr, x, y);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
  anim_float_fade(o, 30, 800, delay, true);
}

static void go_live_cb(lv_event_t *) {
  sound_play(SND_TAP);
  if (!study_phase_active()) study_start_focus();   // going live starts the focus timer
  ui_goto(TILE_STUDY);
}
static void mail_cb(lv_event_t *e) {
  Item it;
  int coins;
  if (!studio_open_gift(&it, &coins)) {
    shake_obj(lv_event_get_current_target(e));
    studio_msg("No fan mail. Go live!");
    sound_play(SND_MISS);
    return;
  }
  char b[40];
  if (it < IT_N) {
    snprintf(b, sizeof(b), "Got %s!", ITEMS[it].name);
    float_up(ITEMS[it].spr, 70, 70, 0);
    g_lastHarvest = it;
  } else {
    snprintf(b, sizeof(b), "Superchat! +%d coins", coins);
    float_up(&spr_ic_coin, 70, 70, 0);
  }
  float_up(&spr_ic_heart, 40, 90, 120);
  float_up(&spr_ic_heart, 104, 90, 240);
  studio_msg(b, 2800);
  pet_img_pose(petImg, PS_CHEER, 1);
  partyUntil = millis() + 1600;
  sound_play(SND_HAPPY);
  garden_refresh();
  home_refresh();
}
static void market_cb(lv_event_t *) { sound_play(SND_TAP); ov_open_market(true); }

void garden_build(lv_obj_t *t) {
  page = t;
  mk_rect(page, 0, 0, SCR_W, PAGE_H, 0, C_SKY_NIGHT);       // her room at night
  mk_rect(page, 0, 150, SCR_W, PAGE_H - 150, 0, 0x4A3F78);  // floor
  mk_label_left(page, F_M16, C_PAPER, "Studio", 8, 14);
  airPill = mk_rect(page, 220, 3, 94, 22, 11, C_PAPER, 2);
  airLbl = lv_label_create(airPill);
  lv_obj_set_style_text_font(airLbl, F_M12, 0);
  lv_label_set_text(airLbl, "OFFLINE");
  lv_obj_center(airLbl);

  petImg = mk_pet(page, PS_IDLE, 2, 70, 156, 1);

  lv_obj_t *row = mk_row(page, 5);
  lv_obj_set_pos(row, 140, 34);
  row_img(row, &spr_ic_heart);
  fansLbl = row_lbl(row, F_M20, C_PAPER, "0 fans");
  subLbl = mk_label_left(page, F_M12, C_PAPER2, "", 140, 70);
  goalBar = mk_bar(page, 140, 84, 168, 10, C_PINK);
  goalLbl = mk_label_left(page, F_M12, C_PAPER2, "", 140, 106);

  msgLbl = mk_rect(page, 132, 120, 182, 24, 12, C_PAPER, 2);
  msgTxt = lv_label_create(msgLbl);
  lv_obj_set_style_text_font(msgTxt, F_M12, 0);
  lv_label_set_text(msgTxt, "");
  lv_obj_center(msgTxt);
  show(msgLbl, false);

  const int ty = 172;
  liveBtn = mk_btn(page, 6, ty, 100, 28, C_RED, "Go live", C_PAPER, go_live_cb, nullptr, F_M14);
  mailBtn = mk_btn(page, 110, ty, 100, 28, C_YELLOW, "Fan mail", C_INK, mail_cb, nullptr, F_M14);
  mk_btn(page, 214, ty, 100, 28, C_PAPER, "Market", C_INK, market_cb, nullptr, F_M14);
  garden_refresh();
}

void garden_refresh() {
  if (!page) return;
  char b[48], f[16];
  bool on = live();
  g_bg_col(airPill, on ? C_RED : C_PAPER);
  lv_obj_set_style_text_color(airLbl, COL(on ? C_PAPER : C_INK), 0);
  set_text(airLbl, on ? "ON AIR" : study_mode() == T_PAUSED ? "PAUSED" : "OFFLINE");
  fmt_fans(f, sizeof(f), studio_fans());
  snprintf(b, sizeof(b), "%s fan%s", f, studio_fans() == 1 ? "" : "s");
  set_text(fansLbl, b);
  if (on) {
    uint32_t r = study_remain_s();
    snprintf(b, sizeof(b), "%lu watching " BULLET " %lu:%02lu left", (unsigned long)(12 + studio_fans() / 8 + (millis() / 4000) % 5),
             (unsigned long)(r / 60), (unsigned long)(r % 60));
  } else snprintf(b, sizeof(b), "%lu streams so far", (unsigned long)P.sessions);
  set_text(subLbl, b);
  uint32_t from, goal = studio_goal(&from);
  if (goal) {
    bar_set(goalBar, (int)((uint64_t)(studio_fans() - from) * 100 / (goal - from)), C_PINK);
    fmt_fans(f, sizeof(f), goal);
    snprintf(b, sizeof(b), "Next goal: %s fans", f);
  } else {
    bar_set(goalBar, 100, C_PINK);
    snprintf(b, sizeof(b), "Every fan goal reached!");
  }
  set_text(goalLbl, b);
  int g = studio_gifts();
  if (g) snprintf(b, sizeof(b), "Fan mail (%d)", g);
  else snprintf(b, sizeof(b), "Fan mail");
  set_text(lv_obj_get_child(mailBtn, 0), b);
  g_opa(mailBtn, g ? 255 : 150);
  set_text(lv_obj_get_child(liveBtn, 0), on ? "Live now" : "Go live");
}

// The stream just ended (called when the page is next shown): fans cheer.
void garden_rain() {
  char b[40];
  snprintf(b, sizeof(b), "Stream ended! +%d fans", g_lastFans);
  g_lastFans = 0;
  studio_msg(b, 3200);
  for (int k = 0; k < 5; k++) float_up(&spr_ic_heart, 20 + k * 26, 100 - (k % 2) * 20, k * 110);
  pet_img_pose(petImg, PS_CHEER, 1);
  partyUntil = millis() + 3000;
  sound_play(SND_HAPPY);
  garden_refresh();
}

void garden_tick(uint32_t ms) {
  static uint32_t lastRefresh = 0;
  if (msgUntil && ms > msgUntil) { msgUntil = 0; show(msgLbl, false); }
  if (ms - lastRefresh > 1000) { lastRefresh = ms; garden_refresh(); }
  bool on = live();
  if (partyUntil && ms > partyUntil) { partyUntil = 0; wasLive = !on; }
  if (!partyUntil && on != wasLive) {
    wasLive = on;
    pet_img_pose(petImg, on ? PS_HAPPY : PS_IDLE, 1);
  }
  if (on && ms - lastChat > 1300) {   // chat reactions float up beside her
    lastChat = ms;
    static const lv_img_dsc_t *const REACT[4] = {&spr_ic_heart, &spr_it_clover, &spr_ic_note, &spr_ic_sparkle};
    float_up(REACT[esp_random() % 4], ((ms / 1300) & 1) ? 112 + esp_random() % 12 : 18 + esp_random() % 12, 110 - esp_random() % 30, 0);
  }
}
