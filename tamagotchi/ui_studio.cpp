// STUDIO tile (DESIGN.md 4.4 to 4.6): her stream room. A focus session on the timer is a stream, and it happens here:
// go-live countdown, ON AIR room, chat bubbles, superchats, the stream-end party and raids, fan mail, fan goals.
// Nothing on this page ever needs the player during a session: rewards that are not tapped are banked by pet.cpp.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include <math.h>

static lv_obj_t *tile, *sceneImg, *airPill, *airDot, *airLbl, *fansLbl, *subLbl, *barFill, *goalLbl, *petImg;
static lv_obj_t *toolbar[3], *toolLbl[3], *mailBadge, *mailBadgeLbl, *msgChip, *msgIcon, *msgLbl;
static lv_obj_t *scChip, *scIcon, *scLbl, *flash, *envelope[3], *chatLine[4];
static SceneKind curScene = SC_STUDIO;
static uint32_t msgUntil = 0, nextChat = 0, poseUntil = 0, scUntil = 0, flashT0 = 0;
static uint32_t countT0 = 0;         // go-live countdown running since (0 = not counting)
static int countType = 0, countShown = -1;
static uint32_t raidT0 = 0;          // raid banner showing since (0 = none)
static bool raidAfterParty = false, goalPending = false;
static int8_t curPose = -1, curNight = -1;
static const int BAR_W = 200;
#define RAID_MS 5000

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

// The room is "on air" for the whole focus phase, also while it is paused (BRB).
static bool on_air() { return T.state == T_FOCUS || (T.state == T_PAUSED && T.pausedFrom == T_FOCUS); }
static bool live() { return study_focus_running(); }
static bool visible() { return ui_tile() == TILE_STUDIO && ov_kind() == OV_NONE; }

static void float_up(const lv_img_dsc_t *spr, int x, int y, uint32_t delay) {
  lv_obj_t *o = mk_img(tile, spr, 2, x, y);
  anim_float_fade(o, 0, 46, 800, delay, true);
}

// a pose that overrides the state pose for a moment (wave, hearts, cheer)
static void temp_pose(uint8_t ps, uint32_t ms) {
  poseUntil = millis() + ms;
  curPose = ps;
  pet_img_pose(petImg, ps, on_air() ? 1 : 0);
}

// ------------------------------------------------------------------ chat
static const char *const CHAT_ANY[] = {"hi Sim!", "first!", "moe moe kyun!", "robot noises", "cute!", "lol", "nice to meet u", "clover gang"};
static const char *const CHAT_TYPE[ST_N][4] = {
  {"studying too!", "focus time", "good luck!", "so cozy"},
  {"encore!", "sing more!", "8888888", "angel voice"},
  {"nice aim", "GG", "clutch!", "one more game"},
  {"tell us more", "lol what", "rule us pls", "so true"},
};
static void chat_bubble(const char *txt) {
  static uint8_t side = 0;
  side ^= 1;
  lv_obj_t *b = mk_rect(tile, 0, 0, 10, 24, 12, C_PAPER, 2);
  lv_obj_set_size(b, LV_SIZE_CONTENT, 24);
  lv_obj_set_style_pad_hor(b, 9, 0);
  lv_obj_t *l = lv_label_create(b);
  lv_obj_set_style_text_font(l, F_M12, 0);
  lv_obj_set_style_text_color(l, COL(C_INK), 0);
  lv_label_set_text(l, txt);
  lv_obj_center(l);
  lv_obj_update_layout(b);
  int w = lv_obj_get_width(b);
  int cx = side ? 346 : 120, y = 232 - (int)(esp_random() % 50);
  lv_obj_set_pos(b, constrain(cx - w / 2, 58, 408 - w), y);
  anim_float_fade(b, 0, 40, 2800, 0, true);
}
static void chat_tick(uint32_t ms) {
  static bool wasLive = false;
  if (!live()) { wasLive = false; return; }
  if (!wasLive) { wasLive = true; nextChat = ms + 2500; }   // chat needs a moment to notice she is live
  if (!visible() || countT0 || (int32_t)(ms - nextChat) < 0) return;
  nextChat = ms + 6000 + esp_random() % 4000;
  const char *t;
  uint32_t r = esp_random() % 10;
  if (pet_asleep() && r < 6) t = "sleep stream lol";
  else if (studio_quality() == 0 && r < 5) t = "she's buffering";
  else if (P.hunger < 25 && r < 5) t = "tummy noises?";
  else if (g_lastPrize == IT_BEEF && r < 1) t = "burnt again?!";
  else if (r < 5) t = CHAT_TYPE[P.streamType < ST_N ? P.streamType : 0][esp_random() % 4];
  else t = CHAT_ANY[esp_random() % (sizeof(CHAT_ANY) / sizeof(CHAT_ANY[0]))];
  chat_bubble(t);
}

// ------------------------------------------------------------------ taps
static void golive_cb(lv_event_t *) {
  sound_play(SND_TAP);
  if (countT0) return;
  if (study_phase_active() || T.state == T_DONE) { ui_goto(TILE_STUDY, true); return; }   // the timer page controls a running session
  ov_open_golive();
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
    g_lastPrize = it;
  } else {
    snprintf(b, sizeof(b), "Fan letter: +%d coins", coins);
    float_up(&spr_ic_coin, 233, 240, 0);
  }
  for (int k = 0; k < 2; k++) float_up(&spr_ic_heart, 176 + k * 114, 230, 120 + k * 120);
  studio_msg(&spr_ic_heart, C_PINK, b, 2600);
  temp_pose(PS_CHEER, 1600);
  sound_play(SND_HAPPY);
  studio_ui_refresh();
  home_refresh();
}

static void shop_cb(lv_event_t *) { sound_play(SND_TAP); ov_open_shop(); }

static void raid_end(bool welcomed) {
  raidT0 = 0;
  show(scChip, false);
  if (welcomed && studio_raid_welcome()) {
    studio_msg(&spr_it_clover, C_GREEN, "Welcome, raiders! +15 fans", 3000);
    temp_pose(PS_HI, 2000);
    for (int k = 0; k < 5; k++) float_up(&spr_ic_heart, 130 + k * 52, 262 - (k % 2) * 26, k * 90);
    sound_play(SND_HAPPY);
  } else {
    studio_raid_dismiss();
    studio_msg(&spr_it_clover, C_DIM, "Raiders stayed: +10 fans", 2600);
  }
  studio_ui_refresh();
}

static bool thank_superchat() {
  if (!studio_superchat_thanks()) return false;
  char b[40];
  snprintf(b, sizeof(b), "Thanks, human! +%d", g_lastSuperchat);
  chip_set(scChip, scIcon, scLbl, &spr_ic_coin, C_INK, b);
  scUntil = millis() + 2200;
  temp_pose(PS_HI, 1800);
  for (int k = 0; k < 3; k++) float_up(&spr_ic_coin, 190 + k * 43, 250, k * 100);
  sound_play(SND_COIN);
  home_refresh();
  return true;
}

static void banner_cb(lv_event_t *) {
  if (raidT0) raid_end(true);
  else thank_superchat();
}

// Tapping her while she is live: she reads chat (a fan now and then). A fresh superchat is thanked instead.
static void pet_cb(lv_event_t *) {
  if (raidT0) { raid_end(true); return; }
  if (scUntil && thank_superchat()) return;
  if (countT0) return;
  if (pet_asleep()) { studio_msg(&spr_ic_zzz, C_BLUE, live() ? "Zzz... sleep stream" : "Zzz...", 1800); return; }
  if (!live()) {
    temp_pose(PS_HI, 1900);
    bool brk = T.state == T_BREAK || T.state == T_LONG || T.state == T_PAUSED;
    studio_msg(&spr_ic_live, C_DIM, on_air() ? "BRB! Stream paused" : brk ? "Break time~ back soon" : "Offline. Tap Go live!", 1800);
    return;
  }
  bool fan = studio_read_chat();
  temp_pose(PS_LOVE, 1500);
  studio_msg(&spr_ic_chat, C_PINK, fan ? "Reading chat~ +1 fan" : "Reading chat~", 1600);
  if (fan) float_up(&spr_ic_heart, 233, 150, 0);
  sound_play(SND_TAP);
  studio_ui_refresh();
}

// ------------------------------------------------------------------ build
void studio_build(lv_obj_t *t) {
  tile = t;
  curScene = on_air() ? SC_STUDIO_LIVE : SC_STUDIO;
  sceneImg = scene_img(tile, curScene);

  // chat monitor: lines scroll while she is live
  static const uint32_t LINE_COL[4] = {0xFFFFFF, 0xFFFFC2, 0x7CE8D8, 0xFFFFFF};
  for (int i = 0; i < 4; i++) {
    chatLine[i] = mk_rect(tile, 0, 0, 12, 4, 0, LINE_COL[i]);
    show(chatLine[i], false);
  }
  // envelopes sticking out of the fan-mail crate (one per waiting piece of mail, up to three)
  static const int CR[4] = {STUDIO_CRATE_RECT};
  for (int i = 0; i < 3; i++) {
    envelope[i] = mk_rect(tile, room_sx(CR[0] + 1) + i * 17, room_sy(CR[1]) - i * 3, 16, 14, 2, C_PAPER, 2);
    lv_obj_t *seal = mk_rect(envelope[i], 0, 0, 4, 4, 2, C_PINK);
    lv_obj_center(seal);
    show(envelope[i], false);
  }

  airPill = mk_rect(tile, 233 - 76, 60 - 15, 152, 30, 15, C_PAPER, 2);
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

  petImg = mk_pet(tile, PS_IDLE, 3, 233, 222, 0);
  lv_obj_add_flag(petImg, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(petImg, pet_cb, LV_EVENT_CLICKED, NULL);

  mk_rect(tile, 233 - BAR_W / 2 - 3, 304 - 8, BAR_W + 6, 16, 8, C_PAPER, 2);
  barFill = mk_rect(tile, 233 - BAR_W / 2, 304 - 5, 10, 10, 5, C_PINK);
  goalLbl = mk_label(tile, F_M12, C_PAPER, "", 233, 324);
  dark_back(goalLbl);

  toolbar[0] = mk_round_btn(tile, 60, 165, 364, &spr_ic_live, 2, golive_cb);
  toolbar[1] = mk_round_btn(tile, 60, 233, 370, &spr_ic_mail, 2, mail_cb);
  toolbar[2] = mk_round_btn(tile, 60, 301, 364, &spr_ic_shop, 2, shop_cb);
  static const char *TL[3] = {"Go live", "Fan mail", "Shop"};
  static const int TX[3] = {165, 233, 301}, TY[3] = {404, 410, 404};
  for (int i = 0; i < 3; i++) { toolLbl[i] = mk_label(tile, F_M12, C_PAPER, TL[i], TX[i], TY[i]); dark_back(toolLbl[i]); }
  mailBadge = mk_circle(tile, 24, C_RED, 256, 348, 2);
  mailBadgeLbl = lv_label_create(mailBadge);
  lv_obj_set_style_text_font(mailBadgeLbl, F_M12, 0);
  lv_obj_set_style_text_color(mailBadgeLbl, COL(C_PAPER), 0);
  lv_label_set_text(mailBadgeLbl, "1");
  lv_obj_center(mailBadgeLbl);

  // superchat flash: a soft yellow ring over the room
  flash = mk_box(tile);
  lv_obj_set_size(flash, 396, 396);
  lv_obj_set_pos(flash, 35, 35);
  lv_obj_set_style_radius(flash, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(flash, 14, 0);
  lv_obj_set_style_border_color(flash, COL(C_YELLOW), 0);
  lv_obj_set_style_border_opa(flash, LV_OPA_COVER, 0);
  show(flash, false);

  msgChip = mk_chip(tile, 314, &msgIcon, &msgLbl);   // below her feet, over the goal bar while it shows
  lv_obj_set_style_max_width(msgLbl, 232, 0);   // the room is wide here: longer lines than a Home chip
  show(msgChip, false);
  // superchat / raid banner: tap it (or her) to answer
  scChip = mk_chip(tile, 160, &scIcon, &scLbl);
  lv_obj_set_style_bg_color(scChip, COL(C_YELLOW), 0);
  lv_obj_set_style_max_width(scLbl, 232, 0);
  lv_obj_add_flag(scChip, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(scChip, 14);
  lv_obj_add_event_cb(scChip, banner_cb, LV_EVENT_CLICKED, NULL);
  show(scChip, false);
  studio_ui_refresh();
}

// ------------------------------------------------------------------ moments
void studio_go_live(int type) {
  if (countT0 || study_phase_active()) return;
  countType = constrain(type, 0, ST_N - 1);
  studio_set_next_type(countType);   // also if the session gets started on the Timer page during the countdown
  countT0 = millis() | 1;
  countShown = -1;
  char b[40];
  snprintf(b, sizeof(b), "Starting: %s", studio_type_name(countType));
  studio_msg(&spr_ic_live, C_RED, b, 3200);
  pet_img_pose(petImg, stream_pose(countType), 0);   // she picks up the mic / headset / book
  curPose = -1;
  poseUntil = millis() + 3000;
}

static void start_raid() {
  raidT0 = millis() | 1;
  char b[40];
  snprintf(b, sizeof(b), "RAID! +%d viewers", 30 + (int)(esp_random() % 30));
  chip_set(scChip, scIcon, scLbl, &spr_it_clover, C_INK, b);
  show(scChip, true);
  scUntil = 0;
  studio_msg(&spr_ic_heart, C_PINK, "Shake or tap to welcome!", RAID_MS);
  for (int k = 0; k < 8; k++) float_up(&spr_it_clover, 96 + k * 40, 280 - (k % 3) * 34, k * 130);
  sound_play(SND_RAID);
}

bool studio_shake() {
  if (!raidT0 || ui_tile() != TILE_STUDIO) return false;
  raid_end(true);
  return true;
}

// The stream just ended and its summary card was closed: she thanks chat, fans cheer. A waiting raid follows.
void studio_party() {
  g_lastFans = 0;
  studio_msg(&spr_ic_heart, C_PINK, "Thanks for watching!", 3000);
  for (int k = 0; k < 6; k++) float_up(&spr_ic_heart, 120 + k * 45, 270 - (k % 2) * 30, k * 110);
  temp_pose(PS_HI, 2600);
  sound_play(SND_HAPPY);
  raidAfterParty = P.raid;
}

void studio_enter() {
  studio_ui_refresh();
  if (T.state == T_DONE) return;      // the summary card comes first (ov_open_done); it calls back here
  if (g_lastFans) studio_party();
  else if (P.raid && !raidT0) raidAfterParty = true;
}

void studio_ui_events(uint32_t pe) {
  char b[40];
  if (pe & PEV_LIVE) {
    countT0 = 0;
    nextChat = millis() + 2500;
    studio_ui_refresh();
    if (visible()) {
      temp_pose(PS_HI, 2000);
      studio_msg(&spr_ic_live, C_RED, "Nice to meet you!", 2600);
    }
    sound_play(SND_GO_LIVE);
  }
  if (pe & PEV_SUPERCHAT) {
    snprintf(b, sizeof(b), "Superchat! +%d coins", g_lastSuperchat);
    chip_set(scChip, scIcon, scLbl, &spr_ic_coin, C_INK, b);
    show(scChip, true);
    ov_shop_refresh();
    scUntil = millis() + 8000;      // tap within 8 s and it doubles
    flashT0 = millis() | 1;
    if (visible()) { temp_pose(PS_LOVE, 1600); float_up(&spr_ic_coin, 233, 150, 0); }
    else if (ui_tile() == TILE_HOME) home_feedback(b, &spr_ic_coin, C_COIN_TXT, 3000);
    sound_play(SND_SUPERCHAT);
  }
  if (pe & PEV_GOAL) goalPending = true;   // shown by the tick once nothing else is in the way
}

// a fan goal was reached: one step closer to ruling humanity
static void goal_moment() {
  char b[40], f[16];
  fmt_count(f, sizeof(f), g_goalHit);
  snprintf(b, sizeof(b), "%s fans! Rule day nears", f);
  if (ui_tile() == TILE_STUDIO) {
    studio_msg(&spr_ic_trophy, C_GREEN, b, 3600);
    temp_pose(PS_CHEER, 2400);
    for (int k = 0; k < 4; k++) float_up(&spr_ic_heart, 150 + k * 56, 250, 200 + k * 110);
  } else home_feedback(b, &spr_ic_trophy, C_GREEN, 3600);
  sound_play(SND_GROW);
}

// ------------------------------------------------------------------ refresh / tick
void studio_ui_refresh() {
  char b[48], f[16];
  bool air = on_air(), on = live();
  SceneKind want = air ? SC_STUDIO_LIVE : SC_STUDIO;
  if (want != curScene) { scene_swap(sceneImg, curScene, want); curScene = want; }

  uint32_t col = C_PAPER, dot = C_MUTE, txt = C_INK;
  if (countT0) {
    int left = 3 - (int)((millis() - countT0) / 1000);
    snprintf(b, sizeof(b), "LIVE IN %d", max(1, left));
    col = C_YELLOW; dot = C_RED;
  } else if (on) {
    uint32_t r = study_remain_s();
    snprintf(b, sizeof(b), "ON AIR %lu:%02lu", (unsigned long)(r / 60), (unsigned long)(r % 60));
    col = C_RED; dot = C_PAPER; txt = C_PAPER;
  } else if (air) {
    snprintf(b, sizeof(b), "BRB " BULLET " paused");
    dot = C_RED;
  } else if (T.state == T_BREAK || T.state == T_LONG) {
    uint32_t r = study_remain_s();
    snprintf(b, sizeof(b), "BREAK %lu:%02lu", (unsigned long)(r / 60), (unsigned long)(r % 60));
    dot = C_GREEN;
  } else if (T.state == T_PAUSED) {
    snprintf(b, sizeof(b), "BREAK " BULLET " paused");
    dot = C_GREEN;
  } else snprintf(b, sizeof(b), "OFFLINE");
  g_bg_col(airPill, col);
  g_bg_col(airDot, dot);
  g_text_col(airLbl, txt);
  set_text(airLbl, b);

  fmt_count(f, sizeof(f), studio_fans());
  snprintf(b, sizeof(b), "%s fan%s", f, studio_fans() == 1 ? "" : "s");
  set_text(fansLbl, b);

  if (on) {
    int q = studio_quality();
    bool alt = (millis() / 4000) & 1;      // the status line takes turns with the viewer count
    if (alt && q == 0) snprintf(b, sizeof(b), P.sick ? "Glitching on stream..." : "Low battery... lagging");
    else if (alt && P.hunger < 25) snprintf(b, sizeof(b), "Tummy noises on mic");
    else if (alt && q == 2) snprintf(b, sizeof(b), "Great stream!");
    else {
      fmt_count(f, sizeof(f), studio_viewers());
      snprintf(b, sizeof(b), "%s watching " BULLET " %s", f, studio_type_name(P.streamType));
      fmt_count(f, sizeof(f), studio_fans());
    }
  } else if (air) snprintf(b, sizeof(b), "Be right back!");
  else snprintf(b, sizeof(b), "Humans conquered: %s", f);
  set_text(subLbl, b);

  uint32_t from, goal = studio_goal(&from);
  if (goal) {
    int w = (int)((uint64_t)(studio_fans() - from) * BAR_W / (goal - from));
    g_width(barFill, max(10, w));
    fmt_count(f, sizeof(f), goal);
    snprintf(b, sizeof(b), "Next goal: %s fans", f);
  } else {
    g_width(barFill, BAR_W);
    snprintf(b, sizeof(b), "Humanity is yours!");
  }
  set_text(goalLbl, b);
  int g = studio_gifts();
  show(mailBadge, g > 0);
  if (g > 0) { snprintf(b, sizeof(b), "%d", g); set_text(mailBadgeLbl, b); }
  for (int i = 0; i < 3; i++) show(envelope[i], i < g);
  set_text(toolLbl[0], (study_phase_active() || T.state == T_DONE) ? "Timer" : "Go live");
  for (int i = 0; i < 4; i++) show(chatLine[i], air);
}

void studio_ui_tick(uint32_t) {
  static uint32_t last = 0, lastScroll = 0;
  uint32_t ms = millis();   // not the caller's sample: moments started this very tick must not look like the past
  if (msgUntil && (int32_t)(ms - msgUntil) > 0) { msgUntil = 0; show(msgChip, false); }
  // a superchat banner goes with its stream: gone when its time is up or the stream is no longer on air
  if (scUntil && !raidT0 && ((int32_t)(ms - scUntil) > 0 || !on_air())) { scUntil = 0; show(scChip, false); }

  // go-live countdown: 3, 2, 1, then the timer (= the stream) starts
  if (countT0) {
    int sec = max(0, (int)(int32_t)(ms - countT0)) / 1000;
    if (sec != countShown) {
      countShown = sec;
      if (sec < 3) sound_play(SND_TAP);
      studio_ui_refresh();
    }
    if (sec >= 3) {
      countT0 = 0;
      if (!study_phase_active()) {    // unless a session was started on the Timer page meanwhile
        studio_set_next_type(countType);
        study_start_focus();          // raises PEV_LIVE: the room lights up and she greets chat
      }
      study_ui_refresh();
    }
  }

  if (ms - last > 1000) { last = ms; studio_ui_refresh(); }

  // superchat flash
  if (flashT0) {
    uint32_t e = (uint32_t)max<int32_t>(0, (int32_t)(ms - flashT0));
    if (e > 700) { flashT0 = 0; show(flash, false); }
    else { show(flash, true); lv_obj_set_style_border_opa(flash, (lv_opa_t)(220 - 220 * e / 700), 0); }
  }

  if (goalPending && ov_kind() == OV_NONE && !msgUntil && !poseUntil && !raidT0 && !raidAfterParty &&
      (ui_tile() == TILE_STUDIO || ui_tile() == TILE_HOME)) {
    goalPending = false;
    goal_moment();
  }

  // the stream-end party, then the raiders arrive
  if (raidAfterParty && !poseUntil && visible()) { raidAfterParty = false; if (P.raid) start_raid(); }
  // signed: raidT0 is "now | 1" and may be a millisecond ahead of this tick's sample
  if (raidT0 && !P.raid) { raidT0 = 0; show(scChip, false); }   // settled elsewhere (a new stream began)
  if (raidT0 && (int32_t)(ms - raidT0) > RAID_MS) raid_end(false);

  // pose: a momentary one, else what she is doing
  if (poseUntil && (int32_t)(ms - poseUntil) > 0) { poseUntil = 0; curPose = -1; }
  if (!poseUntil) {
    bool air = on_air();
    // asleep or glitching wins, on air too (a sleep stream is still a stream)
    uint8_t ps = pet_asleep() ? PS_SLEEP : P.sick ? PS_SICK
                 : !air || !live() ? PS_IDLE : studio_quality() == 0 ? PS_TIRED : stream_pose();
    if (ps != curPose || (int8_t)air != curNight) {
      curPose = ps;
      curNight = air;
      pet_img_pose(petImg, ps, air ? 1 : 0);
    }
  }

  // chat monitor: four lines crawl up the little screen
  if (on_air() && ui_tile() == TILE_STUDIO && ms - lastScroll > 450) {
    lastScroll = ms;
    static const int CH[4] = {STUDIO_CHAT_RECT};
    static uint8_t step = 0, wdt[4] = {12, 16, 8, 16};
    int x0 = room_sx(CH[0]), y0 = room_sy(CH[1]), h = (CH[3] - CH[1] + 1) * 4, wmax = (CH[2] - CH[0] + 1) * 4;
    if (live()) step = (step + 1) % 12;      // paused: the chat stands still
    for (int i = 0; i < 4; i++) {
      int y = (i * 12 + (12 - step) * 4) % h;   // 12 px apart, moving up 4 px a step
      if (y == h - 4 && live()) wdt[i] = 8 + 4 * (esp_random() % 3);
      lv_obj_set_pos(chatLine[i], x0, y0 + y);
      g_width(chatLine[i], min<int>(wdt[i], wmax));
    }
  }
  chat_tick(ms);
}
