// Overlays on lv_layer_top: CARE, FEED pantry, GAMES picker, ALERT/LEAVES, SESSION DONE, GROW UP, WELCOME.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include "power.h"
#include <math.h>

static lv_obj_t *root = nullptr;
static OvKind kind = OV_NONE;
static uint32_t ovT0 = 0;

OvKind ov_kind() { return kind; }
lv_obj_t *ov_root() { return root; }
uint32_t ov_t0() { return ovT0; }
const char *ov_name() {
  static const char *n[] = {"none", "care", "feed", "games", "plant", "market", "kitchen", "cooking", "catch", "pull",
                            "shake", "result", "done", "growup", "alert", "welcome", "goodnight"};
  return n[kind];
}

static void gesture_cb(lv_event_t *) {
  if (lv_indev_get_gesture_dir(lv_indev_get_act()) == LV_DIR_BOTTOM) ov_close();
}

lv_obj_t *ov_begin(OvKind k, lv_opa_t backdrop, bool swipeClose) {
  if (root) lv_obj_del_async(root);
  root = mk_box(lv_layer_top());
  lv_obj_set_size(root, 466, 466);
  lv_obj_set_pos(root, 0, 0);
  lv_obj_set_style_bg_color(root, COL(0), 0);
  lv_obj_set_style_bg_opa(root, backdrop, 0);
  lv_obj_add_flag(root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(root, LV_OBJ_FLAG_GESTURE_BUBBLE);
  if (swipeClose) lv_obj_add_event_cb(root, gesture_cb, LV_EVENT_GESTURE, NULL);
  kind = k;
  ovT0 = millis();
  ui_lock_scroll(true);
  hw_block_input((k == OV_CARE || k == OV_GAMES || k == OV_PLANT) ? 450 : 250);
  return root;
}

void ov_close() {
  if (root) lv_obj_del_async(root);
  root = nullptr;
  kind = OV_NONE;
  ui_lock_scroll(false);
}

static lv_obj_t *child_img(lv_obj_t *p, const lv_img_dsc_t *s, int scale, int dx, int dy) {
  lv_obj_t *i = lv_img_create(p);
  lv_img_set_src(i, sx(s, scale));
  lv_obj_clear_flag(i, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_align(i, LV_ALIGN_CENTER, dx, dy);
  return i;
}
static lv_obj_t *child_lbl(lv_obj_t *p, const lv_font_t *f, uint32_t col, const char *t, int dx, int dy) {
  lv_obj_t *l = lv_label_create(p);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(col), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(l, t);
  lv_obj_align(l, LV_ALIGN_CENTER, dx, dy);
  return l;
}
static void close_on_root(lv_obj_t *r) {
  lv_obj_add_event_cb(r, [](lv_event_t *e) { if (lv_event_get_target(e) == root) ov_close(); }, LV_EVENT_CLICKED, NULL);
}

// hub reason text (shared by radial pickers)
static lv_obj_t *hubTitle, *hubClose, *hubReason;
static uint32_t reasonUntil = 0;
void ov_hub_reason(const char *txt) {
  if (!hubReason) return;
  lv_label_set_text(hubReason, txt);
  show(hubReason, true);
  if (hubTitle) show(hubTitle, false);
  if (hubClose) show(hubClose, false);
  reasonUntil = millis() + 1500;
}
static void hub_reason_tick(uint32_t ms) {
  if (reasonUntil && (int32_t)(ms - reasonUntil) > 0) {
    reasonUntil = 0;
    show(hubReason, false);
    if (hubTitle) show(hubTitle, true);
    if (hubClose) show(hubClose, true);
  }
}
static lv_obj_t *yellow_hub(lv_obj_t *r, const char *title) {
  lv_obj_t *hub = mk_circle(r, 104, C_YELLOW, 233, 233, 3, C_INK);
  make_pressable(hub, 0xF2C230);
  lv_obj_add_event_cb(hub, [](lv_event_t *) { sound_play(SND_TAP); ov_close(); }, LV_EVENT_CLICKED, NULL);
  hubTitle = child_lbl(hub, F_M20, C_INK, title, 0, -14);
  hubClose = child_img(hub, &spr_g_close, 2, 0, 18);
  tint(hubClose, C_INK);
  hubReason = child_lbl(hub, F_M16, C_INK, "", 0, 0);
  lv_obj_set_width(hubReason, 92);
  lv_label_set_long_mode(hubReason, LV_LABEL_LONG_WRAP);
  show(hubReason, false);
  reasonUntil = 0;
  return hub;
}
static void disable_btn(lv_obj_t *b) { style_disabled(b, true); }

// ================================================================== CARE
struct CareItem { int cx, cy; const lv_img_dsc_t *icon; const char *label; };
static const CareItem CARE[6] = {
  {233, 85, &spr_ic_feed, "FEED"}, {361, 159, &spr_ic_play, "GAMES"}, {361, 307, &spr_ic_bath, "BATH"},
  {233, 381, &spr_ic_sleep, "SLEEP"}, {105, 307, &spr_ic_med, "MEDS"}, {105, 159, &spr_ic_kitchen, "COOK"},
};
static const char *careWhy[6];

static void care_item_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (careWhy[i]) { shake_obj(lv_event_get_current_target(e)); ov_hub_reason(careWhy[i]); return; }
  sound_play(SND_TAP);
  switch (i) {
    case 0: ov_open_feed(); break;
    case 1: ov_open_games(); break;
    case 2: ov_close(); ui_goto(TILE_HOME, false); home_action(ACT_BATH); pet_bath(); break;
    case 3: {
      ov_close();
      ui_goto(TILE_HOME, false);
      bool off = !P.lightsOff;
      pet_set_lights(off);
      home_action(off ? ACT_LIGHTS_OFF : ACT_LIGHTS_ON);
      break;
    }
    case 4: {
      ov_close();
      ui_goto(TILE_HOME, false);
      int r = pet_med();
      if (r == 0) home_action(ACT_REFUSE); else home_action(ACT_MED, r);
      break;
    }
    case 5: ov_open_kitchen(); break;
  }
}

void ov_open_care() {
  lv_obj_t *r = ov_begin(OV_CARE, 165, true);
  close_on_root(r);
  const char *why = nullptr;
  for (int i = 0; i < 6; i++) {
    careWhy[i] = nullptr;
    if ((i == 0 || i == 5) && pet_asleep()) careWhy[i] = "Asleep";
    if (i == 1 && !pet_can_play(&why)) careWhy[i] = why;
    if (i == 4 && !P.sick) careWhy[i] = "Not sick";
    const CareItem &c = CARE[i];
    lv_obj_t *b = mk_round_btn(r, 88, c.cx, c.cy, c.icon, 2, care_item_cb, (void *)(intptr_t)i,
                               i == 3 && P.lightsOff ? "WAKE" : c.label);
    if (careWhy[i]) disable_btn(b);
    anim_pop(b, 30 * i);
  }
  yellow_hub(r, "Care");
}

// ================================================================== FEED pantry
static const Item FEED_ORDER[IT_N] = {IT_SOUP, IT_PIE, IT_SALAD, IT_JAM, IT_CARROT, IT_STRAWBERRY, IT_APPLE, IT_TURNIP, IT_PUMPKIN};
static Item feedItems[6];
static lv_obj_t *feedSlots[6], *feedName, *feedEff, *feedEat;
static int feedSel = -1;

static void feed_eat_enable(bool on) {  // disabled = opaque PAPER3 + dim text (same as other disabled pills)
  g_bg_col(feedEat, on ? C_RED : C_PAPER3);
  g_text_col(lv_obj_get_child(feedEat, 0), on ? C_PAPER : C_DIM);
}

static void feed_update() {
  for (int i = 0; i < 6; i++) {
    bool sel = i == feedSel;
    g_border_col(feedSlots[i], sel ? C_RED : C_INK);
    g_border_w(feedSlots[i], sel ? 4 : 3);
  }
  if (feedSel < 0) {
    set_text(feedName, "Pantry");
    set_text(feedEff, "grow or cook food");
    feed_eat_enable(false);
  } else {
    const ItemInfo &f = ITEMS[feedItems[feedSel]];
    set_text(feedName, f.name);
    set_text(feedEff, f.effect);
    feed_eat_enable(true);
  }
}

static void feed_slot_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (P.pantry[feedItems[i]] == 0) {
    shake_obj(lv_event_get_current_target(e));
    set_text(feedName, "None left");
    Item it = feedItems[i];
    set_text(feedEff, ITEMS[it].dish ? "cook it in the kitchen" : it == IT_APPLE ? "play Shake in Games" : "grow it in the garden");
    feedSel = -1;
    for (int k = 0; k < 6; k++) { g_border_col(feedSlots[k], C_INK); g_border_w(feedSlots[k], 3); }  // ring leaves too
    feed_eat_enable(false);
    sound_play(SND_MISS);
    return;
  }
  sound_play(SND_TAP);
  feedSel = i;
  feed_update();
}

static void feed_eat_cb(lv_event_t *e) {
  if (feedSel < 0) { shake_obj(lv_event_get_current_target(e)); return; }
  Item it = feedItems[feedSel];
  bool again = false;
  FeedRes r = pet_eat(it, false, &again);
  ov_close();
  ui_goto(TILE_HOME, false);
  if (r == FEED_OK) home_action(ACT_EAT, it | (again ? 0x100 : 0));
  else home_action(ACT_REFUSE);
}

void ov_open_feed() {
  lv_obj_t *r = ov_begin(OV_FEED, 255, true);
  scene_img(r, SC_SHOP);
  close_on_root(r);
  int n = 0;
  for (int k = 0; k < IT_N && n < 6; k++) if (P.pantry[FEED_ORDER[k]] > 0) feedItems[n++] = FEED_ORDER[k];
  static const Item STAPLES[] = {IT_SOUP, IT_CARROT, IT_STRAWBERRY, IT_APPLE, IT_SALAD, IT_PIE, IT_TURNIP, IT_JAM, IT_PUMPKIN};
  for (int k = 0; k < IT_N && n < 6; k++) {
    bool dup = false;
    for (int j = 0; j < n; j++) if (feedItems[j] == STAPLES[k]) dup = true;
    if (!dup) feedItems[n++] = STAPLES[k];
  }
  feedSel = -1;
  for (int i = 0; i < 6; i++) {
    float a = (-90 + i * 60) * 0.0174533f;
    int x = 233 + (int)lroundf(142 * cosf(a)), y = 233 + (int)lroundf(142 * sinf(a));
    int cnt = P.pantry[feedItems[i]];
    lv_obj_t *b = mk_circle(r, 92, cnt ? C_PAPER : C_PAPER3, x, y, 3);
    make_pressable(b, C_PAPER2);
    lv_obj_add_event_cb(b, feed_slot_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    lv_obj_t *im = child_img(b, ITEMS[feedItems[i]].spr, 3, 0, -4);
    if (!cnt) lv_obj_set_style_img_opa(im, 90, 0);
    feedSlots[i] = b;
    lv_obj_t *badge = mk_rect(r, x + 14, y + 22, 34, 22, 11, cnt ? C_INK : C_MUTE);
    lv_obj_t *bl = lv_label_create(badge);
    lv_obj_set_style_text_font(bl, F_M14, 0);
    lv_obj_set_style_text_color(bl, COL(C_PAPER), 0);
    lv_label_set_text_fmt(bl, "x%d", min(cnt, 99));
    lv_obj_center(bl);
    if (feedSel < 0 && cnt) feedSel = i;
    anim_pop(b, 25 * i);
  }
  lv_obj_t *hub = mk_circle(r, 150, C_PAPER, 233, 233, 3);
  lv_obj_add_flag(hub, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(hub, [](lv_event_t *e) {
    if (lv_event_get_target(e) == lv_event_get_current_target(e)) ov_close();
  }, LV_EVENT_CLICKED, NULL);
  feedName = child_lbl(hub, F_M16, C_INK, "", 0, -44);
  feedEff = child_lbl(hub, F_M12, C_DIM, "", 0, -22);
  feedEat = mk_pill_btn(hub, 0, 0, 96, 40, C_RED, "Eat", C_PAPER, feed_eat_cb);
  lv_obj_align(feedEat, LV_ALIGN_CENTER, 0, 14);
  lv_obj_set_ext_click_area(feedEat, 8);
  child_lbl(hub, F_M12, C_DIM, "tap a dish", 0, 52);
  hubTitle = hubClose = nullptr;
  hubReason = nullptr;
  feed_update();
}

// ================================================================== GAMES picker
static const char *gameWhy = nullptr;
static void game_pick_cb(lv_event_t *e) {
  int g = (int)(intptr_t)lv_event_get_user_data(e);
  if (gameWhy) { shake_obj(lv_event_get_current_target(e)); ov_hub_reason(gameWhy); return; }
  sound_play(SND_TAP);
  ov_open_game(g);
}

void ov_open_games() {
  lv_obj_t *r = ov_begin(OV_GAMES, 165, true);
  close_on_root(r);
  gameWhy = nullptr;
  pet_can_play(&gameWhy);
  if (pet_can_play(nullptr)) gameWhy = nullptr;
  static const int ANG[3] = {-90, 30, 150};
  static const char *LBL[3] = {"Catch", "Pull", "Shake"};
  const lv_img_dsc_t *ICO[3] = {&spr_gm_basket, &spr_gm_turnip_pull_0, &spr_gm_tree};
  static const int SC[3] = {2, 2, 1};
  for (int i = 0; i < 3; i++) {
    float a = ANG[i] * 0.0174533f;
    int x = 233 + (int)lroundf(120 * cosf(a)), y = 233 + (int)lroundf(120 * sinf(a));
    lv_obj_t *b = mk_circle(r, 96, C_PAPER, x, y, 3);
    make_pressable(b, C_PAPER2);
    lv_obj_add_event_cb(b, game_pick_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    child_img(b, ICO[i], SC[i], 0, -10);
    child_lbl(b, F_M12, C_INK, LBL[i], 0, 28);
    if (gameWhy) disable_btn(b);
    anim_pop(b, 40 * i);
  }
  yellow_hub(r, "Games");
}

// ================================================================== ALERT / LEAVES / confirms
static AlertKind alKind;

static void alert_primary(lv_event_t *) {
  sound_play(SND_TAP);
  switch (alKind) {
    case AL_NEGLECT: ov_close(); ui_goto(TILE_HOME, false); ov_open_care(); break;
    case AL_LEAVES: pet_new_kit(1); ov_close(); ui_goto(TILE_HOME, false); ui_refresh(); break;
    case AL_RESET: pet_reset_all(); ov_close(); ui_goto(TILE_HOME, false); ui_refresh(); break;
    case AL_SKIP: study_skip_confirmed(); ov_close(); study_ui_refresh(); break;
    case AL_STOP: study_reset(); ov_close(); study_ui_refresh(); break;
    case AL_POWER: ov_close(); power_sleep_now(); break;
    case AL_OFF: ov_close(); power_off_now(); break;
  }
}
static void alert_secondary(lv_event_t *) { sound_play(SND_TAP); ov_close(); }

void ov_open_alert(AlertKind k) {
  alKind = k;
  lv_obj_t *r = ov_begin(OV_ALERT, 150, k != AL_LEAVES);
  if (k == AL_POWER) close_on_root(r);  // tap outside = cancel
  uint32_t col = k == AL_LEAVES ? C_MUTE : k == AL_POWER ? C_BLUE : C_RED;
  mk_circle(r, 372, C_PAPER, 233, 233, 4, col);
  char title[32], body[180], cap[48] = "";
  const char *n = nick();
  const lv_img_dsc_t *ps = pet_sprite(P.form, P.sick ? POSE_SICK : POSE_SAD);
  switch (k) {
    case AL_NEGLECT:
      snprintf(title, sizeof(title), "%s needs you", n);
      snprintf(body, sizeof(body), "%s has been hungry and lonely for a long time. Care for her soon or she may go to stay at Grandma's farm.", n);
      snprintf(cap, sizeof(cap), "Leaves in %d h", max(1, (int)ceilf(48 - max(12.0f, P.neglectH))));
      pet_mark_warned(P.neglectH >= 36 ? 2 : 1);
      sound_play(SND_WARN);
      break;
    case AL_LEAVES:
      snprintf(title, sizeof(title), "See you soon, %s", n);
      snprintf(body, sizeof(body), "%s went to stay at Grandma's farm for a while. A new kit has arrived to look after your garden!", n);
      snprintf(cap, sizeof(cap), "Your garden, pantry and coins are kept");
      ps = &spr_kit_idle_0;
      sound_play(SND_SICK);
      break;
    case AL_RESET:
      snprintf(title, sizeof(title), "Start over?");
      snprintf(body, sizeof(body), "Begin again with a new kit and a fresh garden? %s moves to Past bunnies.", n);
      ps = pet_sprite(P.form, POSE_SAD);
      break;
    case AL_POWER:
      snprintf(title, sizeof(title), "Power");
      snprintf(body, sizeof(body), "Sleep rests the screen and chip; a running timer still wakes %s. Turn off saves and powers down.", n);
      snprintf(cap, sizeof(cap), "Tap the screen or BOOT to wake  " BULLET "  PWR to turn on");
      ps = pet_sprite(P.form, POSE_SLEEP_0);
      break;
    case AL_OFF:
      snprintf(title, sizeof(title), "Turn off?");
      snprintf(body, sizeof(body), "%s saves her day and the board powers down. Press PWR to turn it on again.", n);
      ps = pet_sprite(P.form, POSE_SLEEP_0);
      break;
    case AL_STOP:
      snprintf(title, sizeof(title), "Stop this session?");
      snprintf(body, sizeof(body), "The timer resets and this session won't count. %s will be a little sad.", n);
      ps = pet_sprite(P.form, POSE_STUDY_0);
      break;
    case AL_SKIP:
      snprintf(title, sizeof(title), "Skip this session?");
      snprintf(body, sizeof(body), "Skipped focus gives no rewards and no study rain for the garden.");
      ps = pet_sprite(P.form, POSE_STUDY_0);
      break;
  }
  lv_obj_t *pi = lv_img_create(r);
  lv_img_set_src(pi, sz(ps, 90, 96));
  place(pi, 233, 124);
  mk_label(r, F_M20, (k == AL_LEAVES || k == AL_POWER) ? C_INK : C_RED, title, 233, 192);
  lv_obj_t *bl = lv_label_create(r);
  lv_obj_set_width(bl, 286);
  lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_font(bl, F_M14, 0);
  lv_obj_set_style_text_color(bl, COL(C_INK), 0);
  lv_obj_set_style_text_align(bl, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_line_space(bl, 20 - lv_font_get_line_height(F_M14), 0);
  lv_label_set_text(bl, body);
  lv_obj_align(bl, LV_ALIGN_TOP_MID, 0, 214);
  if (k == AL_NEGLECT) mk_pill_btn(r, 233, 322, 180, 52, C_RED, "Care now", C_PAPER, alert_primary);
  else if (k == AL_LEAVES) mk_pill_btn(r, 233, 322, 180, 52, C_GREEN, "Meet the kit", C_INK, alert_primary);
  else if (k == AL_RESET) {
    mk_pill_btn(r, 171, 322, 120, 52, C_PAPER, "Cancel", C_INK, alert_secondary);
    mk_pill_btn(r, 295, 322, 120, 52, C_RED, "Reset", C_PAPER, alert_primary);
  } else if (k == AL_POWER) {
    mk_pill_btn(r, 171, 322, 120, 52, C_BLUE, "Sleep", C_PAPER, alert_primary);
    mk_pill_btn(r, 295, 322, 120, 52, C_RED, "Turn off", C_PAPER, [](lv_event_t *) { sound_play(SND_TAP); ov_open_alert(AL_OFF); }, nullptr, F_M16);
  } else if (k == AL_OFF) {
    mk_pill_btn(r, 171, 322, 120, 52, C_PAPER, "Cancel", C_INK, alert_secondary);
    mk_pill_btn(r, 295, 322, 120, 52, C_RED, "Turn off", C_PAPER, alert_primary, nullptr, F_M16);
  } else {
    mk_pill_btn(r, 171, 322, 120, 52, C_PAPER, "Keep", C_INK, alert_secondary);
    mk_pill_btn(r, 295, 322, 120, 52, C_RED, k == AL_STOP ? "Stop" : "Skip", C_PAPER, alert_primary);
  }
  if (cap[0]) mk_label(r, F_M12, C_DIM, cap, 233, 370);
}

// ================================================================== SESSION DONE
static lv_obj_t *dDrops[4], *dPill, *dPillSet;
static bool dDemo = false, dSet = false;

static void done_finish(bool user) {
  bool demo = dDemo;
  ov_close();
  if (!demo) study_after_done(user);
  study_ui_refresh();
}

static lv_obj_t *reward_pill(lv_obj_t *parent) {
  lv_obj_t *p = mk_rect(parent, 0, 0, 264, 40, 20, C_PAPER, 2);
  lv_obj_set_size(p, LV_SIZE_CONTENT, 40);
  lv_obj_set_style_min_width(p, 264, 0);
  lv_obj_set_style_pad_hor(p, 18, 0);
  lv_obj_set_flex_flow(p, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(p, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(p, 6, 0);
  place(p, 233, 320);
  return p;
}

void ov_open_done(bool demo) {
  lv_obj_t *r = ov_begin(OV_DONE, 255, false);
  dDemo = demo;
  int L = demo ? 25 : T.lastFocusMin;
  dSet = demo ? false : T.lastSetDone;
  scene_img(r, SC_DONE);
  lv_obj_add_event_cb(r, [](lv_event_t *e) {
    if (lv_event_get_target(e) == root && millis() - ovT0 > 400) done_finish(false);
  }, LV_EVENT_CLICKED, NULL);
  lv_obj_t *ring = lv_arc_create(r);
  lv_obj_remove_style_all(ring);
  lv_obj_set_size(ring, 438, 438);
  place(ring, 233, 233);
  lv_arc_set_bg_angles(ring, 0, 360);
  lv_obj_set_style_arc_width(ring, 12, LV_PART_MAIN);
  lv_obj_set_style_arc_color(ring, COL(C_RED), LV_PART_MAIN);
  lv_obj_set_style_arc_opa(ring, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE);
  mk_img(r, &spr_gm_sun_big, 2, 356, 132);
  mk_img(r, &spr_gm_cloud_big, 2, 106, 128);
  static const int DR[4][2] = {{84, 160}, {106, 184}, {128, 160}, {96, 206}};
  for (int i = 0; i < 4; i++) dDrops[i] = mk_img(r, &spr_gm_raindrop, 2, DR[i][0], DR[i][1]);
  mk_label(r, F_M24, C_INK, dSet ? "Set complete!" : "Session done!", 233, 64);
  lv_obj_t *pe = mk_img(r, pet_sprite(P.form, POSE_HARVEST), 3, 233, 198);
  pet_hold_add(pe, P.form, 3, &spr_it_carrot);
  anim_hop(pe, 12, 220, LV_ANIM_REPEAT_INFINITE);

  char b[32];
  dPill = reward_pill(r);
  snprintf(b, sizeof(b), "+%d XP", L);
  lv_obj_t *l = row_lbl(dPill, F_M16, C_BLUE, b);
  lv_obj_set_style_pad_right(l, 10, 0);
  row_img(dPill, &spr_ic_coin);
  snprintf(b, sizeof(b), "+%d", L / 5);
  l = row_lbl(dPill, F_M16, C_COIN_TXT, b);
  lv_obj_set_style_pad_right(l, 10, 0);
  row_img(dPill, &spr_ic_rain);
  row_lbl(dPill, F_M16, C_BLUE, "watered");
  dPillSet = nullptr;
  if (dSet) {
    dPillSet = reward_pill(r);
    row_img(dPillSet, &spr_ic_trophy);
    row_lbl(dPillSet, F_M14, C_INK, "Set bonus: +20 XP  +10 coins");
    show(dPillSet, false);
  }
  bool lng = demo ? false : (T.done >= study_long_every());
  int bm = lng ? study_long_min() : study_break_min();
  snprintf(b, sizeof(b), "%s %d:00", lng ? "Long break" : "Break", bm);
  mk_pill_btn(r, 233, 374, lng ? 196 : 176, 48, lng ? C_BLUE : C_GREEN, b, lng ? C_PAPER : C_INK,
              [](lv_event_t *) { done_finish(true); });
}

static void done_tick(uint32_t ms) {
  uint32_t e = ms - ovT0;
  for (int i = 0; i < 4; i++) {
    int y = (int)((e / 16 + i * 17) % 60);
    g_translate_y(dDrops[i], y);
    g_img_opa(dDrops[i], y > 45 ? (lv_opa_t)(255 - (y - 45) * 17) : LV_OPA_COVER);
  }
  if (dPillSet && e > 2000) { show(dPill, false); show(dPillSet, true); }
  uint32_t dur = dSet ? 6000 : 4500;
  if (!dDemo && e > dur) done_finish(false);
}

// ================================================================== GROW UP
static lv_obj_t *gPet, *gFlash, *gCard, *gSpark[5];
static uint8_t gPhase;
static bool gShowNew;
static uint32_t gNextSwap;

void ov_open_growup(bool apply) {
  lv_obj_t *r = ov_begin(OV_GROWUP, 255, false);
  scene_img(r, SC_GROWUP);
  gPhase = 0;
  gShowNew = false;
  gNextSwap = millis() + 300;
  lv_obj_add_event_cb(r, [](lv_event_t *) {
    if (gPhase >= 2 && millis() - ovT0 > 4500) { ov_close(); ui_goto(TILE_HOME, false); }
  }, LV_EVENT_CLICKED, NULL);
  gPet = mk_img(r, &spr_kit_idle_0, 3, 233, 196);
  tint(gPet, C_PAPER);
  static const int SP[5][3] = {{110, 140, 2}, {356, 150, 2}, {340, 270, 1}, {120, 270, 1}, {233, 70, 2}};
  for (int i = 0; i < 5; i++) { gSpark[i] = mk_img(r, &spr_ic_sparkle, SP[i][2], SP[i][0], SP[i][1]); show(gSpark[i], false); }
  gCard = mk_rect(r, 233 - 140, 318, 280, 76, 24, C_PAPER, 3);
  char b[40];
  snprintf(b, sizeof(b), "%s is growing!", nick());
  child_lbl(gCard, F_M24, C_INK, b, 0, -14);
  child_lbl(gCard, F_M14, C_DIM, "Something special is happening...", 0, 14);
  gFlash = mk_rect(r, 0, 0, 466, 466, 0, C_PAPER);
  show(gFlash, false);
  if (apply) {
    pet_set_form(F_BUN);
    pet_log("Grew up! Got a straw hat");
    store_save();
  }
  sound_play(SND_HAPPY);
}

static void growup_tick(uint32_t ms) {
  uint32_t e = ms - ovT0;
  if (gPhase == 0) {
    if ((int32_t)(ms - gNextSwap) >= 0) {
      gShowNew = !gShowNew;
      set_img(gPet, gShowNew ? &spr_bun_idle_0 : &spr_kit_idle_0, 3);
      gNextSwap = ms + (e < 1300 ? 300 : e < 2400 ? 150 : 80);
    }
    if (e >= 3000) { gPhase = 1; show(gFlash, true); lv_obj_set_style_bg_opa(gFlash, LV_OPA_COVER, 0); }
  } else if (gPhase == 1) {
    if (e >= 3200) {
      gPhase = 2;
      set_img(gPet, &spr_bun_happy, 3);
      lv_obj_set_style_img_recolor_opa(gPet, LV_OPA_TRANSP, 0);
      for (auto s : gSpark) show(s, true);
      char b[40];
      snprintf(b, sizeof(b), "%s grew up!", nick());
      lv_label_set_text(lv_obj_get_child(gCard, 0), b);
      lv_label_set_text(lv_obj_get_child(gCard, 1), "She earned a gardener's straw hat");
      anim_hop(gPet, 12, 180, 2);
      sound_play(SND_GROW);
    }
  } else {
    int o = 255 - 255 * (int)(e - 3200) / 300;
    if (o <= 0) show(gFlash, false);
    else g_bg_opa(gFlash, o);
    for (int i = 0; i < 5; i++) g_img_opa(gSpark[i], ((ms / 300 + i) % 3) ? LV_OPA_COVER : 70);
    if (e > 12000) { ov_close(); ui_goto(TILE_HOME, false); }
  }
}

// ================================================================== WELCOME
void ov_open_welcome() {
  lv_obj_t *r = ov_begin(OV_WELCOME, 255, false);
  int sky = sky_now();
  scene_img(r, (SceneKind)(SC_MEADOW_DAY + sky));
  if (sky == 0) mk_img(r, &spr_gm_sun_big, 2, 352, 150);
  mk_img(r, &spr_dc_gnome_pot, 2, 100, 262);
  mk_rect(r, 233 - 60, 314 - 8, 120, 16, 8, sky == 2 ? 0x33572F : C_HILL_SHADOW);
  lv_obj_t *pe = mk_img(r, pet_sprite(P.form, POSE_HAPPY), 3, 233, 222);
  anim_hop(pe, 10, 260, LV_ANIM_REPEAT_INFINITE);
  lv_obj_t *card = mk_rect(r, 233 - 150, 328, 300, 84, 24, C_PAPER, 3);
  char b[32];
  snprintf(b, sizeof(b), "Meet %s!", nick());
  child_lbl(card, F_M20, C_INK, b, 0, -20);
  child_lbl(card, F_M14, C_DIM, P.form == F_KIT ? "A little garden bunny kit." : "Your garden bunny is home.", 0, 4);
  child_lbl(card, F_M14, C_RED, "Tap to say hi", 0, 24);
  lv_obj_add_event_cb(r, [](lv_event_t *) {
    if (millis() - ovT0 < 500) return;
    P.welcomed = 1;
    store_save();
    sound_play(SND_HAPPY);
    ov_close();
    ui_goto(TILE_HOME, false);
    home_action(ACT_HAPPY);
  }, LV_EVENT_CLICKED, NULL);
}

// ================================================================== GOOD NIGHT (before deep sleep / power off)
void ov_open_goodnight(bool off) {
  lv_obj_t *r = ov_begin(OV_GOODNIGHT, 255, false);
  scene_img(r, SC_MEADOW_NIGHT);
  lv_obj_t *pe = mk_img(r, pet_sprite(P.form, POSE_SLEEP_0), 3, 233, 222);
  tint(pe, 0x1A2350, 110);
  lv_obj_t *z = mk_img(r, &spr_ic_zzz, 2, 300, 150);
  anim_float_fade(z, 0, 30, 1400, 0, false);
  lv_obj_t *card = mk_rect(r, 233 - 140, 330, 280, 70, 24, C_PAPER, 3);
  char b[40];
  snprintf(b, sizeof(b), "Good night, %s", nick());
  child_lbl(card, F_M20, C_INK, b, 0, -12);
  child_lbl(card, F_M14, C_DIM, off ? "Turning off... press PWR to wake" : "Sleeping... tap to wake", 0, 14);
  sound_play(SND_BREAK_DONE);
}

// ================================================================== dispatcher
void ov_tick(uint32_t) {
  uint32_t ms = millis();  // overlays may have been opened after the caller sampled millis()
  switch (kind) {
    case OV_CARE: case OV_GAMES: hub_reason_tick(ms); break;
    case OV_RESULT: break;  // games run on their own 20 ms timer (ui_games.cpp)
    case OV_PLANT: case OV_MARKET: case OV_KITCHEN: case OV_COOKING: ov_farm_tick(ms); break;
    case OV_DONE: done_tick(ms); break;
    case OV_GROWUP: growup_tick(ms); break;
    default: break;
  }
}
