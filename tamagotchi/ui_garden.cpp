// STUDIO tile (DESIGN.md 11.2): her streaming room. It replaced the garden, so the file and the garden_*
// function names are historical. A focus session on the Study tile is a stream: it brings fans and fan mail.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include <math.h>

static lv_obj_t *tile, *airPill, *airDot, *airLbl, *fansLbl, *subLbl, *barFill, *goalLbl, *petImg;
static lv_obj_t *toolbar[3], *toolLbl[3], *mailBadge, *mailBadgeLbl, *msgChip, *msgIcon, *msgLbl;
static uint32_t msgUntil = 0, lastChat = 0, partyUntil = 0;
static bool wasLive = false;
static const int BAR_W = 200;

static void studio_msg(const lv_img_dsc_t *ic, uint32_t col, const char *t, uint32_t ms = 2200) {
  chip_set(msgChip, msgIcon, msgLbl, ic, col, t);
  show(msgChip, true);
  msgUntil = millis() + ms;
}

// white caption on the busy room picture: give it a soft dark plate
static void dark_back(lv_obj_t *l) {
  lv_obj_set_style_bg_color(l, COL(C_INK), 0);
  lv_obj_set_style_bg_opa(l, 150, 0);
  lv_obj_set_style_radius(l, 9, 0);
  lv_obj_set_style_pad_hor(l, 8, 0);
  lv_obj_set_style_pad_ver(l, 2, 0);
}

static bool live() { return study_focus_running(); }

// "12,345"
static void fmt_fans(char *b, size_t n, uint32_t v) {
  if (v >= 1000000) snprintf(b, n, "%lu,%03lu,%03lu", (unsigned long)(v / 1000000), (unsigned long)(v / 1000 % 1000), (unsigned long)(v % 1000));
  else if (v >= 1000) snprintf(b, n, "%lu,%03lu", (unsigned long)(v / 1000), (unsigned long)(v % 1000));
  else snprintf(b, n, "%lu", (unsigned long)v);
}

static void float_up(const lv_img_dsc_t *spr, int x, int y, uint32_t delay) {
  lv_obj_t *o = mk_img(tile, spr, 2, x, y);
  anim_float_fade(o, 0, 46, 800, delay, true);
}

static void go_live_cb(lv_event_t *) {
  sound_play(SND_TAP);
  if (!study_phase_active()) study_start_focus();   // going live starts the focus timer
  ui_goto(TILE_STUDY, true);
}

static void mail_cb(lv_event_t *e) {
  Item it;
  int coins;
  if (!studio_open_gift(&it, &coins)) {
    shake_obj(lv_event_get_current_target(e));
    studio_msg(&spr_ic_mail, C_DIM, "No fan mail. Go live!");
    sound_play(SND_MISS);
    return;
  }
  char b[40];
  if (it < IT_N) {
    snprintf(b, sizeof(b), "Got %s!", ITEMS[it].name);
    float_up(ITEMS[it].spr, 233, 240, 0);
    g_lastHarvest = it;
  } else {
    snprintf(b, sizeof(b), "Superchat! +%d coins", coins);
    float_up(&spr_ic_coin, 233, 240, 0);
  }
  for (int k = 0; k < 2; k++) float_up(&spr_ic_heart, 176 + k * 114, 230, 120 + k * 120);
  studio_msg(&spr_ic_heart, C_PINK, b, 2600);
  pet_img_pose(petImg, PS_CHEER, 1);
  partyUntil = millis() + 1600;
  sound_play(SND_HAPPY);
  garden_refresh();
  home_refresh();
}

static void market_cb(lv_event_t *) { sound_play(SND_TAP); ov_open_market(true); }

void garden_build(lv_obj_t *t) {
  tile = t;
  scene_img(tile, SC_MEADOW_NIGHT);   // her room at night: where the streams happen

  airPill = mk_rect(tile, 233 - 62, 60 - 15, 124, 30, 15, C_PAPER, 2);
  airDot = mk_circle(airPill, 12, C_MUTE, 0, 0);
  lv_obj_align(airDot, LV_ALIGN_LEFT_MID, 12, 0);
  airLbl = lv_label_create(airPill);
  lv_obj_set_style_text_font(airLbl, F_M14, 0);
  lv_obj_set_style_text_color(airLbl, COL(C_INK), 0);
  lv_label_set_text(airLbl, "OFFLINE");
  lv_obj_align(airLbl, LV_ALIGN_CENTER, 8, 0);

  lv_obj_t *fp = mk_rect(tile, 233 - 76, 98 - 15, 152, 30, 15, C_PAPER, 2);
  lv_obj_t *row = mk_row(fp, 6);
  lv_obj_center(row);
  row_img(row, &spr_ic_heart);
  fansLbl = row_lbl(row, F_M16, C_INK, "0 fans");
  subLbl = mk_label(tile, F_M12, C_PAPER, "", 233, 128);
  dark_back(subLbl);

  petImg = mk_pet(tile, PS_IDLE, 3, 233, 222, 1);

  mk_rect(tile, 233 - BAR_W / 2 - 3, 304 - 8, BAR_W + 6, 16, 8, C_PAPER, 2);
  barFill = mk_rect(tile, 233 - BAR_W / 2, 304 - 5, 10, 10, 5, C_PINK);
  goalLbl = mk_label(tile, F_M12, C_PAPER, "", 233, 324);
  dark_back(goalLbl);

  toolbar[0] = mk_round_btn(tile, 60, 165, 364, &spr_ic_live, 2, go_live_cb);
  toolbar[1] = mk_round_btn(tile, 60, 233, 370, &spr_ic_mail, 2, mail_cb);
  toolbar[2] = mk_round_btn(tile, 60, 301, 364, &spr_ic_market, 2, market_cb);
  static const char *TL[3] = {"Go live", "Fan mail", "Market"};
  static const int TX[3] = {165, 233, 301}, TY[3] = {404, 410, 404};
  for (int i = 0; i < 3; i++) { toolLbl[i] = mk_label(tile, F_M12, C_PAPER, TL[i], TX[i], TY[i]); dark_back(toolLbl[i]); }
  mailBadge = mk_circle(tile, 24, C_RED, 256, 348, 2);
  mailBadgeLbl = lv_label_create(mailBadge);
  lv_obj_set_style_text_font(mailBadgeLbl, F_M12, 0);
  lv_obj_set_style_text_color(mailBadgeLbl, COL(C_PAPER), 0);
  lv_label_set_text(mailBadgeLbl, "1");
  lv_obj_center(mailBadgeLbl);

  msgChip = mk_chip(tile, 270, &msgIcon, &msgLbl);
  show(msgChip, false);
  garden_refresh();
}

// The stream just ended (called when the tile is next shown): fans cheer.
void garden_rain() {
  char b[40];
  snprintf(b, sizeof(b), "Stream ended! +%d fans", g_lastFans);
  g_lastFans = 0;
  studio_msg(&spr_ic_heart, C_PINK, b, 3200);
  for (int k = 0; k < 6; k++) float_up(&spr_ic_heart, 120 + k * 45, 270 - (k % 2) * 30, k * 110);
  pet_img_pose(petImg, PS_CHEER, 1);
  partyUntil = millis() + 3000;
  sound_play(SND_HAPPY);
}

void garden_refresh() {
  char b[40], f[16];
  bool on = live();
  g_bg_col(airPill, on ? C_RED : C_PAPER);
  g_bg_col(airDot, on ? C_PAPER : C_MUTE);
  g_text_col(airLbl, on ? C_PAPER : C_INK);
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
    int w = (int)((uint64_t)(studio_fans() - from) * BAR_W / (goal - from));
    g_width(barFill, max(10, w));
    fmt_fans(f, sizeof(f), goal);
    snprintf(b, sizeof(b), "Next goal: %s fans", f);
  } else {
    g_width(barFill, BAR_W);
    snprintf(b, sizeof(b), "Every fan goal reached!");
  }
  set_text(goalLbl, b);
  int g = studio_gifts();
  show(mailBadge, g > 0);
  if (g > 0) { snprintf(b, sizeof(b), "%d", g); set_text(mailBadgeLbl, b); }
  set_text(toolLbl[0], on ? "Live now" : "Go live");
}

void garden_tick(uint32_t ms) {
  static uint32_t last = 0;
  if (msgUntil && (int32_t)(ms - msgUntil) > 0) { msgUntil = 0; show(msgChip, false); }
  if (ms - last > 1000) { last = ms; garden_refresh(); }
  bool on = live();
  if (partyUntil && (int32_t)(ms - partyUntil) > 0) { partyUntil = 0; wasLive = !on; }   // force a pose refresh below
  if (!partyUntil && on != wasLive) {
    wasLive = on;
    pet_img_pose(petImg, on ? PS_HAPPY : PS_IDLE, 1);
  }
  // chat reactions float up beside her while she is live
  if (on && ui_tile() == TILE_GARDEN && ms - lastChat > 1300) {
    lastChat = ms;
    static const lv_img_dsc_t *const REACT[4] = {&spr_ic_heart, &spr_it_clover, &spr_ic_note, &spr_ic_sparkle};
    int side = (ms / 1300) & 1;
    float_up(REACT[esp_random() % 4], side ? 330 + esp_random() % 30 : 106 + esp_random() % 30, 250 - esp_random() % 40, 0);
  }
}
