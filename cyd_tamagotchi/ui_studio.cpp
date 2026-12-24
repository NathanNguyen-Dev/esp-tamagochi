// STUDIO page (320x204): her stream room. A focus session on the timer is a stream, and it happens here:
// go-live countdown, ON AIR room, chat bubbles, superchats, the stream-end party and raids, fan mail, fan goals.
// Nothing on this page ever needs the player during a session: rewards that are not tapped are banked by pet.cpp.
//
// Layout: top row = fans pill, fan-goal bar, status pill; "Next goal" caption under it; she stands on the rug;
// the status line sits under her feet; Go live / Fan mail / Shop along the bottom edge.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "sound.h"

#define PET_X 162     // on the rug, between the ring light and the desk
#define FEET_Y 158
#define RAID_MS 5000

static lv_obj_t *page, *room, *airPill, *airDot, *airLbl, *fansLbl, *subLbl, *goalBar, *goalLbl, *petImg;
static lv_obj_t *liveBtn, *mailBtn, *mailBadge, *mailBadgeLbl, *msgChip, *msgIcon, *msgLbl;
static lv_obj_t *scChip, *scIcon, *scLbl, *flash, *envelope[3], *chatLine[4];
static int8_t roomLive = -1;
static uint32_t msgUntil = 0, nextChat = 0, poseUntil = 0, scUntil = 0, flashT0 = 0;
static uint32_t countT0 = 0;         // go-live countdown running since (0 = not counting)
static int countType = 0, countShown = -1;
static uint32_t raidT0 = 0;          // raid banner showing since (0 = none)
static bool raidAfterParty = false, goalPending = false;
static int8_t curPose = -1, curNight = -1;

// ------------------------------------------------------------------ small widgets
// content-sized pill with an icon and a line of text, centred on the page
static lv_obj_t *mk_chip(int y, uint32_t fill, lv_obj_t **icon, lv_obj_t **label) {
  lv_obj_t *c = mk_rect(page, 0, 0, 10, 24, 12, fill, 2);
  lv_obj_set_size(c, LV_SIZE_CONTENT, 24);
  lv_obj_set_style_pad_hor(c, 8, 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(c, 4, 0);
  *icon = lv_img_create(c);
  lv_img_set_src(*icon, &spr_ic_heart);
  *label = row_lbl(c, F_M12, C_INK, "");
  lv_obj_set_style_max_width(*label, 236, 0);
  lv_label_set_long_mode(*label, LV_LABEL_LONG_DOT);
  lv_obj_align(c, LV_ALIGN_TOP_MID, 0, y);
  return c;
}
static void chip_set(lv_obj_t *icon, lv_obj_t *label, const lv_img_dsc_t *ic, uint32_t col, const char *txt) {
  img_set(icon, ic);
  g_text_col(label, col);
  set_text(label, txt);
}

// white caption on the busy room picture, on a soft dark plate
static lv_obj_t *mk_caption(int x, int y, int maxW) {
  lv_obj_t *l = lv_label_create(page);
  lv_obj_set_style_text_font(l, F_M12, 0);
  lv_obj_set_style_text_color(l, COL(C_PAPER), 0);
  lv_obj_set_style_bg_color(l, COL(C_INK), 0);
  lv_obj_set_style_bg_opa(l, 150, 0);
  lv_obj_set_style_radius(l, 8, 0);
  lv_obj_set_style_pad_hor(l, 6, 0);
  lv_obj_set_style_pad_ver(l, 1, 0);
  lv_obj_set_style_max_width(l, maxW, 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
  lv_label_set_text(l, "");
  lv_obj_set_pos(l, x, y);
  return l;
}

static void studio_msg(const lv_img_dsc_t *ic, uint32_t col, const char *t, uint32_t ms = 2200) {
  chip_set(msgIcon, msgLbl, ic, col, t);
  show(msgChip, true);
  msgUntil = millis() + ms;
}

// The room is "on air" for the whole focus phase, also while it is paused (BRB).
static bool on_air() { return T.state == T_FOCUS || (T.state == T_PAUSED && T.pausedFrom == T_FOCUS); }
static bool live() { return study_focus_running(); }
static bool visible() { return ui_tile() == TILE_STUDIO && ov_kind() == OV_NONE; }

// "12,345"
static void fmt_fans(char *b, size_t n, uint32_t v) {
  if (v >= 1000000) snprintf(b, n, "%lu,%03lu,%03lu", (unsigned long)(v / 1000000), (unsigned long)(v / 1000 % 1000), (unsigned long)(v % 1000));
  else if (v >= 1000) snprintf(b, n, "%lu,%03lu", (unsigned long)(v / 1000), (unsigned long)(v % 1000));
  else snprintf(b, n, "%lu", (unsigned long)v);
}

static void float_up(const lv_img_dsc_t *spr, int x, int y, uint32_t delay) {
  lv_obj_t *o = mk_img(page, spr, x, y);
  anim_float_fade(o, 30, 800, delay, true);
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
// a chat message drifts up beside her: left and right of her take turns
static void chat_bubble(const char *txt) {
  static uint8_t side = 0;
  side ^= 1;
  lv_obj_t *b = mk_rect(page, 0, 0, 10, 20, 10, C_PAPER, 2);
  lv_obj_set_size(b, LV_SIZE_CONTENT, 20);
  lv_obj_set_style_pad_hor(b, 7, 0);
  lv_obj_t *l = lv_label_create(b);
  lv_obj_set_style_text_font(l, F_M12, 0);
  lv_obj_set_style_text_color(l, COL(C_INK), 0);
  lv_label_set_text(l, txt);
  lv_obj_center(l);
  lv_obj_update_layout(b);
  int w = lv_obj_get_width(b);
  int cx = side ? 262 : 58, y = 124 - (int)(esp_random() % 36);
  lv_obj_set_pos(b, constrain(cx - w / 2, 4, SCR_W - 4 - w), y);
  anim_float_fade(b, 30, 2800, 0, true);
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
  if (study_phase_active() || T.state == T_DONE) { ui_goto(TILE_STUDY); return; }   // the timer page controls a running session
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
    float_up(ITEMS[it].spr, PET_X, 104, 0);
    g_lastPrize = it;
  } else {
    snprintf(b, sizeof(b), "Fan letter: +%d coins", coins);
    float_up(&spr_ic_coin, PET_X, 104, 0);
  }
  for (int k = 0; k < 2; k++) float_up(&spr_ic_heart, PET_X - 52 + k * 104, 116, 120 + k * 120);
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
    for (int k = 0; k < 5; k++) float_up(&spr_ic_heart, 60 + k * 50, 132 - (k % 2) * 22, k * 90);
    sound_play(SND_HAPPY);
  } else {
    studio_raid_dismiss();
    studio_msg(&spr_it_clover, C_DIM, "Raiders stayed: +10 fans", 2600);
  }
  studio_ui_refresh();
}

// a fresh superchat is thanked within 8 s: it doubles
static bool thank_superchat(bool coins) {
  if (!studio_superchat_thanks()) return false;
  char b[40];
  snprintf(b, sizeof(b), "Thanks, human! +%d", g_lastSuperchat);
  chip_set(scIcon, scLbl, &spr_ic_coin, C_INK, b);
  scUntil = millis() + 2200;
  temp_pose(PS_HI, 1800);
  if (coins) for (int k = 0; k < 3; k++) float_up(&spr_ic_coin, PET_X - 40 + k * 40, 112, k * 100);
  sound_play(SND_COIN);
  home_refresh();
  return true;
}

static void banner_cb(lv_event_t *) {
  if (raidT0) raid_end(true);
  else thank_superchat(true);
}

// Tapping her while she is live: she reads chat (a fan now and then). A fresh superchat is thanked instead,
// and waiting raiders are welcomed (the CYD has no motion sensor: a tap is the only way).
static void pet_cb(lv_event_t *) {
  if (raidT0) { raid_end(true); return; }
  if (scUntil && thank_superchat(false)) return;
  if (countT0) return;
  if (pet_asleep()) { studio_msg(&spr_ic_zzz, C_BLUE, live() ? "Zzz... sleep stream" : "Zzz...", 1800); return; }
  if (!live()) {
    temp_pose(PS_HI, 1900);
    bool brk = T.state == T_BREAK || T.state == T_LONG || T.state == T_PAUSED;
    studio_msg(&spr_ic_live, C_DIM, on_air() ? "BRB! Stream paused" : brk ? "Break time~ back soon" : "Offline. Tap Go live!", 1800);
    return;
  }
  bool fan = studio_read_chat();
  temp_pose(PS_HAPPY, 1500);
  studio_msg(&spr_ic_chat, C_PINK, fan ? "Reading chat~ +1 fan" : "Reading chat~", 1600);
  if (fan) float_up(&spr_ic_heart, PET_X + 34, 64, 0);
  sound_play(SND_TAP);
  studio_ui_refresh();
}

// ------------------------------------------------------------------ build
void studio_build(lv_obj_t *t) {
  page = t;
  room = lv_img_create(page);
  lv_obj_set_pos(room, 0, 0);
  roomLive = on_air() ? 1 : 0;
  lv_img_set_src(room, roomLive ? &pix_room_studio_live : &pix_room_studio);

  // chat monitor: lines crawl up the little screen while she is live
  static const uint32_t LINE_COL[4] = {0xFFFFFF, 0xFFFFC2, 0x7CE8D8, 0xFFFFFF};
  for (int i = 0; i < 4; i++) {
    chatLine[i] = mk_rect(page, 0, 0, 9, 3, 0, LINE_COL[i]);
    show(chatLine[i], false);
  }
  // envelopes sticking out of the fan-mail crate (one per waiting piece of mail, up to three)
  static const int CR[4] = {STUDIO_CRATE_RECT};
  for (int i = 0; i < 3; i++) {
    envelope[i] = mk_rect(page, room_sx(CR[0] + 1) + i * 13, room_sy(CR[1]) - i * 2, 12, 11, 2, C_PAPER, 1);
    lv_obj_t *seal = mk_rect(envelope[i], 0, 0, 4, 4, 2, C_PINK);
    lv_obj_center(seal);
    show(envelope[i], false);
  }

  lv_obj_t *shadow = mk_rect(page, PET_X - 34, FEET_Y - 6, 68, 10, 5, C_INK);
  lv_obj_set_style_bg_opa(shadow, 46, 0);
  petImg = mk_pet(page, PS_IDLE, pet_px(2), PET_X, FEET_Y, 0);
  lv_obj_add_flag(petImg, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(petImg, pet_cb, LV_EVENT_CLICKED, NULL);

  // top row: fans, the fan-goal bar, the ON AIR status (right above the sign on the wall)
  goalBar = mk_bar(page, 122, 8, 74, 10, C_PINK);
  lv_obj_t *fp = mk_rect(page, 4, 2, 10, 22, 11, C_PAPER, 2);
  lv_obj_set_size(fp, LV_SIZE_CONTENT, 22);
  lv_obj_set_style_pad_left(fp, 4, 0);
  lv_obj_set_style_pad_right(fp, 8, 0);
  lv_obj_set_flex_flow(fp, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(fp, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(fp, 3, 0);
  row_img(fp, &spr_ic_heart);
  fansLbl = row_lbl(fp, F_M12, C_INK, "0 fans");
  airPill = mk_rect(page, 202, 2, 114, 22, 11, C_PAPER, 2);
  airDot = mk_circle(airPill, 8, C_MUTE, 0, 0);
  lv_obj_align(airDot, LV_ALIGN_LEFT_MID, 6, 0);
  airLbl = lv_label_create(airPill);
  lv_obj_set_style_text_font(airLbl, F_M12, 0);
  lv_obj_set_style_text_color(airLbl, COL(C_INK), 0);
  lv_label_set_text(airLbl, "OFFLINE");
  lv_obj_align(airLbl, LV_ALIGN_CENTER, 6, 0);
  goalLbl = mk_caption(4, 27, 180);
  subLbl = mk_caption(4, 160, 222);   // stops short of the fan-mail crate

  liveBtn = mk_btn(page, 6, 179, 100, 24, C_RED, "Go live", C_PAPER, golive_cb, nullptr, F_M14);
  mailBtn = mk_btn(page, 110, 179, 100, 24, C_YELLOW, "Fan mail", C_INK, mail_cb, nullptr, F_M14);
  mk_btn(page, 214, 179, 100, 24, C_PAPER, "Shop", C_INK, shop_cb, nullptr, F_M14);
  mailBadge = mk_circle(mailBtn, 16, C_RED, 0, 0);
  lv_obj_align(mailBadge, LV_ALIGN_RIGHT_MID, -3, 0);
  mailBadgeLbl = lv_label_create(mailBadge);
  lv_obj_set_style_text_font(mailBadgeLbl, F_M12, 0);
  lv_obj_set_style_text_color(mailBadgeLbl, COL(C_PAPER), 0);
  lv_label_set_text(mailBadgeLbl, "1");
  lv_obj_center(mailBadgeLbl);
  show(mailBadge, false);

  // superchat flash: a yellow frame around the room
  flash = mk_box(page);
  lv_obj_set_size(flash, SCR_W, PAGE_H);
  lv_obj_set_pos(flash, 0, 0);
  lv_obj_set_style_border_width(flash, 6, 0);
  lv_obj_set_style_border_color(flash, COL(C_YELLOW), 0);
  lv_obj_set_style_border_opa(flash, LV_OPA_COVER, 0);
  show(flash, false);

  msgChip = mk_chip(155, C_PAPER, &msgIcon, &msgLbl);   // below her feet, over the status line while it shows
  show(msgChip, false);
  // superchat / raid banner: tap it (or her) to answer
  scChip = mk_chip(26, C_YELLOW, &scIcon, &scLbl);
  lv_obj_align(scChip, LV_ALIGN_TOP_LEFT, 4, 26);   // over the goal caption: clear of the ON AIR sign and her face
  lv_obj_add_flag(scChip, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(scChip, 10);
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
  chip_set(scIcon, scLbl, &spr_it_clover, C_INK, b);
  show(scChip, true);
  scUntil = 0;
  studio_msg(&spr_ic_heart, C_PINK, "Tap to welcome them!", RAID_MS);
  for (int k = 0; k < 8; k++) float_up(&spr_it_clover, 30 + k * 37, 140 - (k % 3) * 26, k * 130);
  sound_play(SND_RAID);
}

// The stream just ended and its summary card was closed: she thanks chat, fans cheer. A waiting raid follows.
void studio_party() {
  g_lastFans = 0;
  studio_msg(&spr_ic_heart, C_PINK, "Thanks for watching!", 3000);
  for (int k = 0; k < 6; k++) float_up(&spr_ic_heart, 50 + k * 44, 132 - (k % 2) * 24, k * 110);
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
    chip_set(scIcon, scLbl, &spr_ic_coin, C_INK, b);
    show(scChip, true);
    scUntil = millis() + 8000;      // tap within 8 s and it doubles
    flashT0 = millis() | 1;
    if (visible()) { temp_pose(PS_HAPPY, 1600); float_up(&spr_ic_coin, PET_X + 34, 64, 0); }
    else if (ui_tile() == TILE_HOME) home_feedback(b, &spr_ic_coin, C_COIN_TXT, 3000);
    sound_play(SND_SUPERCHAT);
  }
  if (pe & PEV_GOAL) goalPending = true;   // shown by the tick once nothing else is in the way
}

// a fan goal was reached: one step closer to ruling humanity
static void goal_moment() {
  char b[40], f[16];
  fmt_fans(f, sizeof(f), g_goalHit);
  snprintf(b, sizeof(b), "%s fans! Rule day nears", f);
  if (ui_tile() == TILE_STUDIO) {
    studio_msg(&spr_ic_trophy, C_GREEN, b, 3600);
    temp_pose(PS_CHEER, 2400);
    for (int k = 0; k < 4; k++) float_up(&spr_ic_heart, 80 + k * 54, 120, 200 + k * 110);
  } else home_feedback(b, &spr_ic_trophy, C_GREEN, 3600);
  sound_play(SND_GROW);
}

// ------------------------------------------------------------------ refresh / tick
void studio_ui_refresh() {
  if (!page) return;
  char b[48], f[16];
  bool air = on_air(), on = live();
  if ((int8_t)air != roomLive) {
    roomLive = air;
    lv_img_set_src(room, air ? &pix_room_studio_live : &pix_room_studio);
  }

  uint32_t col = C_PAPER, dot = C_MUTE, txt = C_INK;
  if (countT0) {
    int left = 3 - max(0, (int)(int32_t)(millis() - countT0)) / 1000;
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
  } else snprintf(b, sizeof(b), "OFFLINE");
  g_bg_col(airPill, col);
  g_bg_col(airDot, dot);
  g_text_col(airLbl, txt);
  set_text(airLbl, b);

  fmt_fans(f, sizeof(f), studio_fans());
  snprintf(b, sizeof(b), "%s fan%s", f, studio_fans() == 1 ? "" : "s");
  set_text(fansLbl, b);

  if (on) {
    int q = studio_quality();
    bool alt = (millis() / 4000) & 1;      // the status line takes turns with the viewer count
    if (alt && q == 0) snprintf(b, sizeof(b), P.sick ? "Glitching on stream..." : "Low battery... lagging");
    else if (alt && P.hunger < 25) snprintf(b, sizeof(b), "Tummy noises on mic");
    else if (alt && q == 2) snprintf(b, sizeof(b), "Great stream!");
    else snprintf(b, sizeof(b), "%d watching " BULLET " %s", studio_viewers(), studio_type_name(P.streamType));
  } else if (air) snprintf(b, sizeof(b), "Be right back!");
  else snprintf(b, sizeof(b), "Humans conquered: %s", f);
  set_text(subLbl, b);

  uint32_t from, goal = studio_goal(&from);
  if (goal) {
    bar_set(goalBar, (int)((uint64_t)(studio_fans() - from) * 100 / (goal - from)), C_PINK);
    fmt_fans(f, sizeof(f), goal);
    snprintf(b, sizeof(b), "Next goal: %s fans", f);
  } else {
    bar_set(goalBar, 100, C_PINK);
    snprintf(b, sizeof(b), "Humanity is yours!");
  }
  set_text(goalLbl, b);

  int g = studio_gifts();
  if (lv_obj_has_flag(mailBadge, LV_OBJ_FLAG_HIDDEN) == (g > 0)) {
    show(mailBadge, g > 0);
    lv_obj_align(lv_obj_get_child(mailBtn, 0), LV_ALIGN_CENTER, g > 0 ? -8 : 0, 0);   // the label makes room for the badge
  }
  if (g > 0) { snprintf(b, sizeof(b), "%d", g); set_text(mailBadgeLbl, b); }
  for (int i = 0; i < 3; i++) show(envelope[i], i < g);
  set_text(lv_obj_get_child(liveBtn, 0), (study_phase_active() || T.state == T_DONE) ? "Timer" : "Go live");
  for (int i = 0; i < 4; i++) show(chatLine[i], air);
}

void studio_ui_tick(uint32_t) {
  static uint32_t last = 0, lastScroll = 0;
  if (!page) return;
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
      if (!study_phase_active() && T.state != T_DONE) {
        studio_set_next_type(countType);
        study_start_focus();          // raises PEV_LIVE: the room lights up and she greets chat
      }
      study_ui_refresh();
    }
  }

  if (ms - last > 1000) { last = ms; studio_ui_refresh(); }

  // superchat flash (a few coarse steps: the frame spans the whole page)
  if (flashT0) {
    uint32_t e = (uint32_t)max<int32_t>(0, (int32_t)(ms - flashT0));
    if (e > 700) { flashT0 = 0; show(flash, false); }
    else {
      lv_opa_t o = (lv_opa_t)(220 - 55 * (e / 175));
      show(flash, true);
      if (lv_obj_get_style_border_opa(flash, 0) != o) lv_obj_set_style_border_opa(flash, o, 0);
    }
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

  // pose: a momentary one, else what she is doing. She follows her size (v1.0 / v2.0).
  if (pix_pet_get_scale(petImg) != pet_px(2)) pet_img_place(petImg, pet_px(2), PET_X, FEET_Y);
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
    static uint8_t step = 0, wdt[4] = {9, 12, 6, 12};
    int x0 = room_sx(CH[0]), y0 = room_sy(CH[1]), h = (CH[3] - CH[1] + 1) * 3, wmax = (CH[2] - CH[0] + 1) * 3;
    if (live()) step = (step + 1) % 12;      // paused: the chat stands still
    for (int i = 0; i < 4; i++) {
      int y = (i * 9 + (12 - step) * 3) % h;   // 9 px apart, moving up 3 px a step
      if (y == h - 3 && live()) wdt[i] = 6 + 3 * (esp_random() % 3);
      lv_obj_set_pos(chatLine[i], x0, y0 + y);
      if (lv_obj_get_width(chatLine[i]) != min<int>(wdt[i], wmax)) lv_obj_set_width(chatLine[i], min<int>(wdt[i], wmax));
    }
  }
  chat_tick(ms);
}
