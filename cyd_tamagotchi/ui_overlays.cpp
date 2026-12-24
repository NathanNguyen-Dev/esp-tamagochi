// Overlays on lv_layer_top(): Care menu, Feed, Games picker, Go live picker, Shop, Kitchen + cooking result, alerts,
// Stream over (summary card), Upgrade, Welcome, simple message.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "sound.h"
#include <math.h>

static lv_obj_t *ovRoot = nullptr;
static OvKind ovK = OV_NONE;
static uint32_t ovT0 = 0;

OvKind ov_kind() { return ovK; }

void ov_close() {
  if (!ovRoot) return;
  lv_obj_del_async(ovRoot);
  ovRoot = nullptr;
  ovK = OV_NONE;
  ui_refresh();
}

static bool soft_kind(OvKind k) {
  return k == OV_CARE || k == OV_FEED || k == OV_GAMES || k == OV_GOLIVE || k == OV_SHOP || k == OV_KITCHEN || k == OV_MSG;
}
static void backdrop_cb(lv_event_t *e) {
  if (lv_event_get_target(e) != ovRoot || !soft_kind(ovK)) return;
  sound_play(SND_TAP);
  ov_close();
}

lv_obj_t *ov_begin(OvKind k, lv_opa_t backdrop) {
  if (ovRoot) lv_obj_del_async(ovRoot);
  ovRoot = mk_box(lv_layer_top());
  lv_obj_set_size(ovRoot, SCR_W, SCR_H);
  lv_obj_set_style_bg_color(ovRoot, COL(0), 0);
  lv_obj_set_style_bg_opa(ovRoot, backdrop, 0);
  lv_obj_add_flag(ovRoot, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(ovRoot, backdrop_cb, LV_EVENT_CLICKED, NULL);
  ovK = k;
  ovT0 = millis();
  hw_wake();
  return ovRoot;
}

lv_obj_t *ov_card(lv_obj_t *root, int w, int h, uint32_t border) {
  lv_obj_t *c = mk_rect(root, (SCR_W - w) / 2, (SCR_H - h) / 2, w, h, 16, C_PAPER, 3, border);
  lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);  // taps on the card don't reach the backdrop
  return c;
}

static void close_cb(lv_event_t *) { sound_play(SND_TAP); ov_close(); }
void ov_close_btn(lv_obj_t *card) {
  lv_obj_update_layout(card);
  int w = lv_obj_get_width(card);
  mk_icon_btn(card, w - 22, 16, 26, C_PAPER2, &spr_g_close, close_cb);
}

static lv_obj_t *card_title(lv_obj_t *card, const char *t, int w) { return mk_label(card, F_M20, C_INK, t, w / 2 - 3, 16, w - 70); }

// ================================================================== simple message
void ov_open_msg(const char *title, const char *body) {
  lv_obj_t *r = ov_begin(OV_MSG, 150);
  lv_obj_t *c = ov_card(r, 280, 150);
  card_title(c, title, 280);
  lv_obj_t *bl = lv_label_create(c);
  lv_obj_set_width(bl, 250);
  lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_font(bl, F_M14, 0);
  lv_obj_set_style_text_align(bl, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(bl, body);
  lv_obj_set_pos(bl, 12, 36);
  mk_btn(c, 90, 102, 94, 34, C_GREEN, "OK", C_INK, close_cb);
}

// ================================================================== CARE
static lv_obj_t *careHint, *careBtn[6];
static const char *careWhy[6];
static void care_cb(lv_event_t *e) {
  int i = ud_int(e);
  if (careWhy[i]) {
    shake_obj(careBtn[i]);
    set_text(careHint, careWhy[i]);
    sound_play(SND_MISS);
    return;
  }
  sound_play(SND_TAP);
  switch (i) {
    case 0: ov_open_feed(); break;
    case 1: ov_open_games(); break;
    case 2:
      ov_close();
      home_action(ACT_POLISH);   // first: the dust is still there to be wiped off
      pet_polish();
      break;
    case 3: {
      bool off = !P.lightsOff;
      ov_close();
      pet_set_lights(off);
      home_action(off ? ACT_LIGHTS_OFF : ACT_LIGHTS_ON);
      home_feedback(off ? "Good night! Charging..." : "Fully charged! Morning!", off ? &spr_ic_zzz : &spr_ic_sun, off ? C_SLEEPTXT : C_ORANGE);
      break;
    }
    case 4: {
      ov_close();
      int r = pet_med();
      home_action(ACT_MED);
      if (r == 1) home_feedback("One more dose later", &spr_ic_med, C_ORANGE, 3000);
      else home_feedback("Bug patched!", &spr_ic_med, C_GREEN);
      break;
    }
    case 5: ov_open_kitchen(); break;
  }
}

void ov_open_care() {
  ui_goto(TILE_HOME);
  lv_obj_t *r = ov_begin(OV_CARE, 160);
  lv_obj_t *c = ov_card(r, 304, 196);
  card_title(c, "Care", 304);
  ov_close_btn(c);
  static const char *const LBL[6] = {"Feed", "Games", "Polish", "Sleep", "Meds", "Cook"};
  static const lv_img_dsc_t *const IC[6] = {&spr_ic_feed, &spr_ic_pad, &spr_ic_sparkle, &spr_ic_sleep, &spr_ic_med, &spr_ic_kitchen};
  const char *why = nullptr;
  for (int i = 0; i < 6; i++) careWhy[i] = nullptr;
  if (pet_asleep()) careWhy[0] = careWhy[5] = "She's asleep";
  if (!pet_can_play(&why)) careWhy[1] = why;
  if (!P.sick) careWhy[4] = "She's not sick";
  for (int i = 0; i < 6; i++) {
    int x = 8 + (i % 3) * 96, y = 36 + (i / 3) * 66;
    lv_obj_t *b = mk_rect(c, x, y, 88, 60, 14, i == 3 && P.lightsOff ? C_NAVY2 : C_PAPER2, 2);
    careBtn[i] = b;
    mk_img(b, i == 3 && P.lightsOff ? &spr_ic_sun : IC[i], 42, 20);
    mk_label(b, F_M12, i == 3 && P.lightsOff ? C_PAPER : (careWhy[i] ? C_MUTE : C_INK), i == 3 && P.lightsOff ? "Wake" : LBL[i], 42, 44, 80);
    if (careWhy[i]) lv_obj_set_style_opa(b, 140, 0);
    make_pressable(b);
    lv_obj_add_event_cb(b, care_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
  }
  careHint = mk_label(c, F_M12, C_DIM, "", 149, 176, 280);
}

// ================================================================== FEED
// everything she can eat (raw beef is an ingredient: it only shows in the kitchen and the shop):
// cooked dishes first, then the bakery treats, then the fruit; the burnt beef last
static const Item FEED_ORDER[] = {IT_STEAK, IT_PIE, IT_SALAD, IT_JAM, IT_TIRAMISU, IT_BLUECAKE, IT_CHOCCAKE, IT_BERRYCUP, IT_CUPCAKE, IT_ROLL,
                                  IT_STRAWBERRY, IT_APPLE, IT_BEEF};
#define FEED_N ((int)(sizeof(FEED_ORDER) / sizeof(FEED_ORDER[0])))
static lv_obj_t *feedCell[FEED_N], *feedName, *feedEff, *feedEat;
static int feedSel = -1;   // index into FEED_ORDER
static void feed_ring(int sel) {
  for (int k = 0; k < FEED_N; k++) {
    lv_obj_set_style_border_color(feedCell[k], COL(k == sel ? C_RED : C_INK), 0);
    lv_obj_set_style_border_width(feedCell[k], k == sel ? 3 : 2, 0);
  }
}
static void feed_select(int k) {
  feedSel = k;
  feed_ring(k);
  if (k < 0) {
    set_text(feedName, "Pantry");
    set_text(feedEff, "buy or cook food");
  } else {
    set_text(feedName, ITEMS[FEED_ORDER[k]].name);
    set_text(feedEff, ITEMS[FEED_ORDER[k]].effect);
  }
  g_opa(feedEat, k >= 0 ? 255 : 120);
}
static void feed_cell_cb(lv_event_t *e) {
  int k = ud_int(e);
  Item it = FEED_ORDER[k];
  if (PANTRY[it] == 0) {   // none of it: say where it comes from
    shake_obj(lv_event_get_current_target(e));
    feedSel = -1;
    feed_ring(-1);
    set_text(feedName, "None left");
    set_text(feedEff, ITEMS[it].buy ? "buy it at the shop" : it == IT_BEEF ? "burn some beef first" : "cook it in the kitchen");
    g_opa(feedEat, 120);
    sound_play(SND_MISS);
    return;
  }
  sound_play(SND_TAP);
  feed_select(k);
}
static void feed_eat_cb(lv_event_t *) {
  if (feedSel < 0 || PANTRY[FEED_ORDER[feedSel]] == 0) { shake_obj(feedEat); sound_play(SND_MISS); return; }
  bool again = false;
  Item it = FEED_ORDER[feedSel];
  FeedRes r = pet_eat(it, false, &again);
  if (r == FEED_FULL) { set_text(feedEff, "She's too full!"); shake_obj(feedEat); sound_play(SND_MISS); return; }
  if (r != FEED_OK) return;
  ov_close();
  home_action(ACT_EAT, it | (again ? 0x100 : 0));
}

void ov_open_feed() {
  lv_obj_t *r = ov_begin(OV_FEED, 160);
  lv_obj_t *c = ov_card(r, 308, 214);
  card_title(c, "Pantry", 308);
  ov_close_btn(c);
  for (int k = 0; k < FEED_N; k++) {
    Item i = FEED_ORDER[k];
    int x = 5 + (k % 7) * 42, y = 34 + (k / 7) * 66;
    lv_obj_t *b = mk_rect(c, x, y, 40, 62, 10, PANTRY[i] ? C_PAPER2 : C_PAPER3, 2);
    feedCell[k] = b;
    lv_obj_t *im = mk_img(b, ITEMS[i].spr, 18, 20);
    if (!PANTRY[i]) lv_obj_set_style_img_opa(im, 110, 0);
    char cnt[8];
    snprintf(cnt, sizeof(cnt), "x%u", min<unsigned>(PANTRY[i], 99));
    mk_label(b, F_M12, PANTRY[i] ? C_INK : C_MUTE, cnt, 18, 47, 34);
    make_pressable(b);
    lv_obj_add_event_cb(b, feed_cell_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)k);
  }
  feedName = mk_label(c, F_M14, C_INK, "", 108, 177, 204);
  feedEff = mk_label(c, F_M12, C_DIM, "", 108, 195, 204);
  feedEat = mk_btn(c, 216, 170, 80, 32, C_RED, "Eat", C_PAPER, feed_eat_cb);
  int first = -1;
  for (int k = 0; k < FEED_N && first < 0; k++) if (PANTRY[FEED_ORDER[k]]) first = k;
  feed_select(first);
}

// ================================================================== GAMES picker
static void game_pick_cb(lv_event_t *e) {
  const char *why = nullptr;
  if (!pet_can_play(&why)) { shake_obj(lv_event_get_current_target(e)); sound_play(SND_MISS); return; }
  sound_play(SND_TAP);
  ov_open_game(ud_int(e));
}
void ov_open_games() {
  lv_obj_t *r = ov_begin(OV_GAMES, 160);
  lv_obj_t *c = ov_card(r, 300, 170);
  card_title(c, "Games", 300);
  ov_close_btn(c);
  static const char *const LBL[4] = {"Aim", "Karaoke", "Gacha", "Blob Pop"};
  static const char *const SUB[4] = {"targets", "notes", "capsules", "puzzle"};
  static const lv_img_dsc_t *const IC[4] = {&spr_ic_target, &spr_ic_note, &spr_ic_capsule, &spr_ic_blob};
  const char *why = nullptr;
  bool can = pet_can_play(&why);
  for (int i = 0; i < 4; i++) {
    lv_obj_t *b = mk_rect(c, 6 + i * 73, 38, 68, 96, 14, C_PAPER2, 2);
    mk_img(b, can ? IC[i] : &spr_ic_lock, 32, 30);
    mk_label(b, F_M12, C_INK, LBL[i], 32, 62, 64);
    mk_label(b, F_M12, C_DIM, SUB[i], 32, 80, 64);
    if (!can) lv_obj_set_style_opa(b, 140, 0);
    make_pressable(b);
    lv_obj_add_event_cb(b, game_pick_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
  }
  mk_label(c, F_M12, can ? C_DIM : C_RED, can ? "Each game costs 10 energy" : why, 147, 150, 280);
}

// ================================================================== GO LIVE: what kind of stream?
static const char *liveWhy = nullptr;
static lv_obj_t *liveHint;
static void live_pick_cb(lv_event_t *e) {
  int t = ud_int(e);
  if (liveWhy) {   // wake her first (the Timer page still runs a plain session)
    shake_obj(lv_event_get_current_target(e));
    set_text(liveHint, liveWhy);
    g_text_col(liveHint, C_RED);
    sound_play(SND_MISS);
    return;
  }
  sound_play(SND_TAP);
  ov_close();
  if (ui_tile() != TILE_STUDIO) ui_goto(TILE_STUDIO);
  studio_go_live(t);
}
void ov_open_golive() {
  lv_obj_t *r = ov_begin(OV_GOLIVE, 160);
  lv_obj_t *c = ov_card(r, 300, 150);
  card_title(c, "Go live", 300);
  ov_close_btn(c);
  static const char *const LBL[ST_N] = {"Study", "Karaoke", "Gaming", "Free talk"};
  static const lv_img_dsc_t *const IC[ST_N] = {&spr_ic_study, &spr_ic_mic, &spr_ic_pad, &spr_ic_chat};
  liveWhy = pet_asleep() ? "She's asleep" : nullptr;
  for (int i = 0; i < ST_N; i++) {
    lv_obj_t *b = mk_rect(c, 6 + i * 73, 38, 68, 76, 14, C_PAPER2, 2);
    mk_img(b, IC[i], 32, 28);
    mk_label(b, F_M12, liveWhy ? C_MUTE : C_INK, LBL[i], 32, 56, 64);
    if (liveWhy) lv_obj_set_style_opa(b, 140, 0);
    make_pressable(b);
    lv_obj_add_event_cb(b, live_pick_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
  }
  liveHint = mk_label(c, F_M12, C_DIM, "What kind of stream today?", 147, 130, 280);
}

// ================================================================== SHOP
// Buy only: she does not pawn what her fans send. Coins come from streams, superchats, fan goals and games.
static lv_obj_t *shopList, *shopCoins;
static void shop_fill();
static void buy_cb(lv_event_t *e) {
  if (!shop_buy((Item)ud_int(e))) { shake_obj(lv_event_get_current_target(e)); sound_play(SND_MISS); return; }
  sound_play(SND_COIN);
  lv_async_call([](void *) { if (ov_kind() == OV_SHOP) shop_fill(); }, nullptr);   // not while this row handles its click
  home_refresh();
}
static void shop_fill() {
  char b[16], s[40];
  snprintf(b, sizeof(b), "%u", P.coins);
  set_text(shopCoins, b);
  lv_coord_t keepY = lv_obj_get_scroll_y(shopList);   // a purchase keeps the list where it was
  lv_obj_clean(shopList);
  int y = 2;
  for (int i = 0; i < IT_N; i++) {   // kitchen ingredients and the bakery
    if (!ITEMS[i].buy) continue;
    lv_obj_t *row = mk_rect(shopList, 4, y, 284, 40, 12, C_PAPER2, 2);
    mk_img(row, ITEMS[i].spr, 20, 18);
    mk_label_left(row, F_M14, C_INK, ITEMS[i].name, 42, 11);
    snprintf(s, sizeof(s), "own %u " BULLET " %s", PANTRY[i], ITEMS[i].effect);
    mk_label_left(row, F_M12, C_DIM, s, 42, 27);
    lv_obj_t *pr = mk_row(row, 3);
    lv_obj_align(pr, LV_ALIGN_RIGHT_MID, -8, 0);
    row_img(pr, &spr_ic_coin);
    snprintf(b, sizeof(b), "%u", ITEMS[i].buy);
    row_lbl(pr, F_M14, P.coins >= ITEMS[i].buy ? C_COIN_TXT : C_RED, b);
    make_pressable(row);
    lv_obj_add_event_cb(row, buy_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    y += 44;
  }
  lv_obj_update_layout(shopList);
  lv_obj_scroll_to_y(shopList, keepY, LV_ANIM_OFF);
}
void ov_open_shop() {
  lv_obj_t *r = ov_begin(OV_SHOP, 170);
  lv_obj_t *c = ov_card(r, 312, 232);
  mk_label_left(c, F_M20, C_INK, "Shop", 10, 16);
  mk_label_left(c, F_M12, C_DIM, "Ingredients and treats", 68, 18);
  ov_close_btn(c);
  lv_obj_t *cb = mk_row(c, 3);
  lv_obj_align(cb, LV_ALIGN_TOP_RIGHT, -32, 4);
  row_img(cb, &spr_ic_coin);
  shopCoins = row_lbl(cb, F_M14, C_COIN_TXT, "0");
  shopList = lv_obj_create(c);
  lv_obj_remove_style_all(shopList);
  lv_obj_set_pos(shopList, 4, 34);
  lv_obj_set_size(shopList, 298, 188);
  lv_obj_set_scroll_dir(shopList, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(shopList, LV_SCROLLBAR_MODE_ACTIVE);
  shop_fill();
}

// ================================================================== KITCHEN
static lv_obj_t *kCard;
static int cookRec = -1;
static uint32_t cookT0 = 0;
static void cook_cb(lv_event_t *e) {
  int rI = ud_int(e);
  if (cookRec >= 0) return;
  if (!kitchen_can_cook(rI)) { shake_obj(lv_event_get_current_target(e)); sound_play(SND_MISS); return; }
  cookRec = rI;            // the pot simmers first; the dish (or the smoke) comes out in kitchen_tick
  cookT0 = millis();
  sound_play(SND_TAP);
  lv_obj_clean(kCard);
  mk_img(kCard, &spr_gm_pot_big, 150, 96);
  for (int i = 0; i < 3; i++) {
    lv_obj_t *steam = mk_circle(kCard, 10, 0xFFFFFF, 132 + i * 18, 62, 0);
    anim_hop(steam, 10, 600 + i * 120, LV_ANIM_REPEAT_INFINITE);
  }
  mk_label(kCard, F_M16, C_INK, "Cooking...", 150, 156, 260);
}
static void kitchen_fill() {
  lv_obj_clean(kCard);
  card_title(kCard, "Kitchen", 308);
  ov_close_btn(kCard);
  for (int i = 0; i < RECIPE_N; i++) {
    const Recipe &R = RECIPES[i];
    bool can = kitchen_can_cook(i);
    lv_obj_t *b = mk_rect(kCard, 6, 34 + i * 46, 292, 42, 12, C_PAPER2, 2);
    mk_img(b, ITEMS[R.dish].spr, 20, 19);
    mk_label_left(b, F_M14, C_INK, R.name, 42, 11);
    lv_obj_t *ing = mk_row(b, 3);
    lv_obj_set_pos(ing, 40, 20);
    for (int k = 0; k < 2; k++) {
      if (R.ing[k] == IT_N) continue;
      char t[24];
      snprintf(t, sizeof(t), "%s %u/%u  ", ITEMS[R.ing[k]].name, PANTRY[R.ing[k]], R.n[k]);
      row_lbl(ing, F_M12, PANTRY[R.ing[k]] >= R.n[k] ? C_DIM : C_RED, t);
    }
    mk_btn(b, 212, 5, 70, 28, can ? C_RED : C_PAPER3, "Cook", can ? C_PAPER : C_MUTE, cook_cb, (void *)(uintptr_t)i, F_M14);
  }
}
void ov_open_kitchen() {
  lv_obj_t *r = ov_begin(OV_KITCHEN, 170);
  kCard = ov_card(r, 308, 226);
  cookRec = -1;
  kitchen_fill();
}
static void kitchen_tick(uint32_t ms) {
  if (cookRec < 0 || ms - cookT0 < 1800) return;
  int rec = cookRec;
  cookRec = -1;
  bool burnt = false;
  if (!kitchen_cook(rec, false, &burnt)) { kitchen_fill(); return; }
  studio_ui_refresh();   // a burnt beef clip brings fans
  ov_open_cooking(rec, burnt);
}

// ================================================================== COOKING (result)
// `burnt`: the fried beef came out burnt (her cooking-stream classic): she is furious, the clip goes viral.
static bool cookBurnt = false;
static void cooking_back(lv_event_t *) { if (millis() - ovT0 > 500) ov_open_kitchen(); }
static lv_obj_t *cook_line(lv_obj_t *c, int y, const lv_img_dsc_t *ic, uint32_t col, const char *txt) {
  lv_obj_t *row = mk_row(c, 5);
  row_img(row, ic);
  row_lbl(row, F_M14, col, txt);
  lv_obj_align(row, LV_ALIGN_TOP_MID, 0, y);
  return row;
}
void ov_open_cooking(int rec, bool burnt) {
  rec = constrain(rec, 0, RECIPE_N - 1);
  cookBurnt = burnt;
  lv_obj_t *r = ov_begin(OV_COOKING, 170);
  lv_obj_t *c = ov_card(r, 308, 226, burnt ? C_RED : C_INK);
  lv_obj_add_event_cb(r, cooking_back, LV_EVENT_CLICKED, NULL);
  lv_obj_add_event_cb(c, cooking_back, LV_EVENT_CLICKED, NULL);
  const ItemInfo &dish = ITEMS[RECIPES[rec].dish];
  lv_obj_t *pe = mk_pet(c, burnt ? PS_ANGRY : PS_COOK, 2, 151, 132);
  char b[40];
  if (burnt) {
    cook_line(c, 142, &spr_it_beef, C_RED, "Yuck! I burnt it again!");
    cook_line(c, 176, &spr_ic_live, C_PINK, "Clip went viral +5 fans");
  } else {
    pet_hold_add(pe, dish.spr, 32, 5);   // held up over her head
    anim_hop(pe, 8, 500, 3);
    for (int i = 0; i < 4; i++) {
      lv_obj_t *sp = mk_img(c, &spr_ic_sparkle, 64 + (i % 2) * 174, 50 + (i / 2) * 56);
      anim_hop(sp, 6, 700 + i * 130, LV_ANIM_REPEAT_INFINITE);
    }
    snprintf(b, sizeof(b), "%s is ready!", dish.name);
    cook_line(c, 156, dish.spr, C_RED, b);
  }
  sound_play(burnt ? SND_MISS : SND_COOK);
}
static void cooking_tick(uint32_t ms) {
  if (ms - ovT0 > (cookBurnt ? 4500u : 3500u)) ov_open_kitchen();
}

// ================================================================== ALERT
static AlertKind alKind;
static void alert_primary(lv_event_t *) {
  sound_play(SND_TAP);
  switch (alKind) {
    case AL_NEGLECT: ov_close(); ov_open_care(); break;
    case AL_LEAVES: pet_new_unit(1); ov_close(); ui_goto(TILE_HOME); break;
    case AL_RESET: pet_reset_all(); ov_close(); ui_goto(TILE_HOME); break;
    case AL_SKIP: study_skip_confirmed(); ov_close(); study_ui_refresh(); break;
    case AL_STOP: study_reset(); ov_close(); study_ui_refresh(); break;
  }
}
void ov_open_alert(AlertKind k) {
  alKind = k;
  lv_obj_t *r = ov_begin(OV_ALERT, 150);
  uint32_t col = k == AL_LEAVES ? C_MUTE : C_RED;
  lv_obj_t *c = ov_card(r, 304, 212, col);
  char title[40], body[180], cap[48] = "";
  const char *n = nick();
  uint8_t ps = P.sick ? PS_SICK : PS_SAD;
  int pform = -1;
  switch (k) {
    case AL_NEGLECT:
      snprintf(title, sizeof(title), "%s needs you", n);
      snprintf(body, sizeof(body), "%s has been running on empty for a long time. Care for her soon or she will power down and go back to Hojo Academy.", n);
      snprintf(cap, sizeof(cap), "Leaves in %d h", max(1, (int)ceilf(48 - max(12.0f, P.neglectH))));
      pet_mark_warned(P.neglectH >= 36 ? 2 : 1);
      sound_play(SND_WARN);
      break;
    case AL_LEAVES:
      snprintf(title, sizeof(title), "See you soon, %s", n);
      snprintf(body, sizeof(body), "%s powered down and went back to Hojo Academy for repairs. A freshly booted Sim takes over the channel!", n);
      snprintf(cap, sizeof(cap), "Fans, pantry and coins are kept");
      ps = PS_HI;
      pform = 0;
      sound_play(SND_SICK);
      break;
    case AL_RESET:
      snprintf(title, sizeof(title), "Start over?");
      snprintf(body, sizeof(body), "Factory reset and start a fresh channel? This %s moves to Past versions.", n);
      break;
    case AL_STOP:
      snprintf(title, sizeof(title), "End the stream?");
      snprintf(body, sizeof(body), "The timer resets and this stream won't count. %s will be a little sad.", n);
      ps = stream_pose();
      break;
    case AL_SKIP:
      snprintf(title, sizeof(title), "Skip this stream?");
      snprintf(body, sizeof(body), "A skipped stream gives no rewards, no new fans and no fan mail.");
      ps = stream_pose();
      break;
  }
  mk_pet(c, ps, pet_px(1, pform), 52, 116);
  mk_label(c, F_M16, k == AL_LEAVES ? C_INK : C_RED, title, 196, 18, 196);
  lv_obj_t *bl = lv_label_create(c);
  lv_obj_set_width(bl, 190);
  lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_font(bl, F_M12, 0);
  lv_obj_set_style_text_color(bl, COL(C_INK), 0);
  lv_label_set_text(bl, body);
  lv_obj_set_pos(bl, 102, 34);
  if (cap[0]) mk_label(c, F_M12, C_DIM, cap, 149, 136, 280);
  if (k == AL_NEGLECT) mk_btn(c, 74, 156, 150, 40, C_RED, "Care now", C_PAPER, alert_primary);
  else if (k == AL_LEAVES) mk_btn(c, 74, 156, 150, 40, C_GREEN, "Say hello", C_INK, alert_primary);
  else {
    mk_btn(c, 20, 156, 120, 40, C_PAPER, k == AL_RESET ? "Cancel" : "Keep", C_INK, close_cb);
    mk_btn(c, 158, 156, 120, 40, C_RED, k == AL_RESET ? "Reset" : k == AL_STOP ? "Stop" : "Skip", C_PAPER, alert_primary);
  }
}

// ================================================================== STREAM OVER (a focus session finished)
// The summary card, on her stream room with the lights back up: peak viewers, fans, coins, superchats.
static lv_obj_t *dDrops[4], *dPills[3];
static int dPillN = 0;
static void done_finish(bool user) {
  ov_close();
  study_after_done(user);
  study_ui_refresh();
  if (ui_tile() == TILE_STUDIO) studio_enter();   // she thanks chat; raiders may be waiting
}
static void done_break_cb(lv_event_t *) { sound_play(SND_TAP); done_finish(true); }
static void done_later_cb(lv_event_t *) { sound_play(SND_TAP); done_finish(false); }
// the reward pills share one place and take turns
static lv_obj_t *reward_pill(lv_obj_t *parent) {
  lv_obj_t *p = mk_rect(parent, 0, 0, 10, 28, 14, C_PAPER, 2);
  lv_obj_set_size(p, LV_SIZE_CONTENT, 28);
  lv_obj_set_style_min_width(p, 220, 0);
  lv_obj_set_style_pad_hor(p, 12, 0);
  lv_obj_set_flex_flow(p, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(p, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(p, 5, 0);
  lv_obj_align(p, LV_ALIGN_TOP_MID, 0, 170);
  if (dPillN < 3) { dPills[dPillN] = p; show(p, dPillN == 0); dPillN++; }
  return p;
}
void ov_open_done() {
  if (T.state != T_DONE) return;
  lv_obj_t *r = ov_begin(OV_DONE, 255);
  int L = T.lastFocusMin, q = g_lastQuality;
  bool set = T.lastSetDone;
  lv_obj_t *bg = lv_img_create(r);
  lv_img_set_src(bg, &pix_room_studio);
  lv_obj_set_pos(bg, 0, 0);
  lv_obj_t *bar = mk_rect(r, 0, PAGE_H, SCR_W, NAV_H, 0, C_PAPER2);   // the two buttons sit where the tab bar is
  lv_obj_set_style_border_width(bar, 2, 0);
  lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_TOP, 0);
  lv_obj_set_style_border_color(bar, COL(C_INK), 0);
  for (int i = 0; i < 4; i++) {   // hearts from chat drift down
    static const int HX[4] = {40, 76, 244, 280};
    dDrops[i] = mk_img(r, &spr_ic_heart, HX[i], 84);
    lv_obj_set_style_translate_y(dDrops[i], i * 7, 0);
  }
  lv_obj_t *title = mk_rect(r, 60, 4, 200, 30, 15, C_PAPER, 2);
  lv_obj_t *tl = lv_label_create(title);
  lv_obj_set_style_text_font(tl, F_M20, 0);
  lv_obj_set_style_text_color(tl, COL(C_INK), 0);
  lv_label_set_text(tl, set ? "Set complete!" : "Stream over!");
  lv_obj_center(tl);
  char b[48];
  snprintf(b, sizeof(b), q == 2 ? "Great stream! Peak %d" : q == 0 ? "Laggy stream... Peak %d" : "Peak %d viewers", (int)P.peak);
  lv_obj_t *pk = mk_rect(r, 0, 0, 10, 22, 11, q == 2 ? C_GREEN : q == 0 ? C_PAPER3 : C_YELLOW, 2);
  lv_obj_set_size(pk, LV_SIZE_CONTENT, 22);
  lv_obj_set_style_pad_hor(pk, 10, 0);
  lv_obj_t *pl = lv_label_create(pk);
  lv_obj_set_style_text_font(pl, F_M12, 0);
  lv_obj_set_style_text_color(pl, COL(C_INK), 0);
  lv_label_set_text(pl, b);
  lv_obj_center(pl);
  lv_obj_align(pk, LV_ALIGN_TOP_MID, 0, 38);
  lv_obj_t *pe = mk_pet(r, PS_CHEER, 2, SCR_W / 2, 162);
  anim_hop(pe, 8, 440, LV_ANIM_REPEAT_INFINITE);

  dPillN = 0;
  lv_obj_t *p = reward_pill(r);
  snprintf(b, sizeof(b), "+%d XP ", L + (P.streamType == ST_STUDY ? L / 5 : 0));   // study with me: she learns too
  row_lbl(p, F_M14, C_BLUE, b);
  row_img(p, &spr_ic_coin);
  snprintf(b, sizeof(b), "+%d ", L / 5);
  row_lbl(p, F_M14, C_COIN_TXT, b);
  row_img(p, &spr_ic_heart);
  snprintf(b, sizeof(b), "+%d fans", g_lastFans);
  row_lbl(p, F_M14, C_PINK, b);
  if (P.lastScCoins > 0) {
    p = reward_pill(r);
    row_img(p, &spr_ic_coin);
    snprintf(b, sizeof(b), "Superchats: +%d coins", (int)P.lastScCoins);
    row_lbl(p, F_M14, C_COIN_TXT, b);
  }
  if (set) {
    p = reward_pill(r);
    row_img(p, &spr_ic_trophy);
    row_lbl(p, F_M14, C_INK, "Set bonus: +20 XP  +10 coins");
  }
  bool lng = T.done >= study_long_every();
  int bm = lng ? study_long_min() : study_break_min();
  snprintf(b, sizeof(b), "%s %d:00", lng ? "Long break" : "Break", bm);
  mk_btn(r, 30, PAGE_H + 5, 160, 28, lng ? C_BLUE : C_GREEN, b, lng ? C_PAPER : C_INK, done_break_cb, nullptr, F_M14);
  mk_btn(r, 200, PAGE_H + 5, 90, 28, C_PAPER, "Later", C_INK, done_later_cb, nullptr, F_M14);
}
static void done_tick(uint32_t ms) {
  uint32_t e = ms - ovT0;
  for (int i = 0; i < 4; i++) {
    int y = (int)((e / 20 + i * 9) % 30);
    if (lv_obj_get_style_translate_y(dDrops[i], 0) != y) lv_obj_set_style_translate_y(dDrops[i], y, 0);
  }
  int cur = (int)(e / 1800) % dPillN;      // the reward pills take turns
  for (int i = 0; i < dPillN; i++) show(dPills[i], i == cur);
  if (e > 4500 + 1800u * (dPillN - 1)) done_finish(false);   // nobody there: the break (if automatic) starts by itself
}

// ================================================================== UPGRADE (v1.0 -> v2.0)
// A plain dark stage (the inside of her monitor), no room: she flickers between her two sizes, then the new one.
static lv_obj_t *gPet, *gCard;
static bool gRevealed = false;
static void growup_ok(lv_event_t *) { sound_play(SND_TAP); ov_close(); }
void ov_open_growup() {
  lv_obj_t *r = ov_begin(OV_GROWUP, 255);
  mk_rect(r, 0, 0, SCR_W, SCR_H, 0, C_NAVY);
  mk_rect(r, 0, 150, SCR_W, SCR_H - 150, 0, C_NAVY2);
  char b[40];
  snprintf(b, sizeof(b), "%s is upgrading!", nick());
  mk_label(r, F_M20, C_PAPER, b, SCR_W / 2, 18, 300);
  gPet = mk_pet(r, PS_IDLE, 2, SCR_W / 2, 142);
  gCard = mk_rect(r, 40, 148, 240, 86, 16, C_PAPER, 3);
  show(gCard, false);
  gRevealed = false;
  pet_log("Upgraded to v2.0");
  pet_set_form(F_V2);
  store_save();
  sound_play(SND_GROW);
}
static void growup_tick(uint32_t ms) {
  uint32_t dt = ms - ovT0;
  if (!gRevealed) {
    if (dt < 3000) {  // accelerating v1.0 <-> v2.0 swaps
      uint32_t period = 400 - dt / 10;
      pet_img_place(gPet, ((dt / (period < 80 ? 80 : period)) % 2) ? 3 : 2, SCR_W / 2, 142);
    } else {
      gRevealed = true;
      pet_img_place(gPet, 3, SCR_W / 2, 142);
      pet_img_pose(gPet, PS_CHEER);
      anim_hop(gPet, 10, 500, 3);
      for (int i = 0; i < 4; i++) {
        lv_obj_t *s = mk_img(lv_obj_get_parent(gPet), &spr_ic_sparkle, 100 + (i % 2) * 120, 60 + (i / 2) * 60);
        anim_float_fade(s, 20, 900, i * 120, true);
      }
      show(gCard, true);
      char b[40];
      snprintf(b, sizeof(b), "%s v2.0!", nick());
      mk_label(gCard, F_M20, C_INK, b, 117, 16, 220);
      mk_label(gCard, F_M12, C_DIM, "Upgrade done. Next: rule humanity", 117, 38, 220);
      mk_btn(gCard, 76, 50, 82, 28, C_GREEN, "Yay!", C_INK, growup_ok, nullptr, F_M14);
    }
  }
}

// ================================================================== WELCOME
static void welcome_ok(lv_event_t *) {
  P.welcomed = 1;
  store_save();
  sound_play(SND_HAPPY);
  ov_close();
  if (!hw_clock_set()) ov_open_msg("Set the clock", "The CYD has no clock battery. Set the time in Settings (Hour / Minute), or add WiFi in config.h.");
}
void ov_open_welcome() {
  lv_obj_t *r = ov_begin(OV_WELCOME, 255);
  bool nt = sky_now() == 2;
  mk_rect(r, 0, 0, SCR_W, SCR_H, 0, C_INK);
  lv_obj_t *bg = lv_img_create(r);
  lv_img_set_src(bg, nt ? &pix_room_night : &pix_room_day);
  lv_obj_set_pos(bg, 0, 0);
  mk_pet(r, PS_HI, 2, 196, 140, nt ? 1 : 0);
  lv_obj_t *c = mk_rect(r, 30, 146, 260, 86, 16, C_PAPER, 3);
  char b[40];
  snprintf(b, sizeof(b), "Meet %s!", nick());
  mk_label(c, F_M20, C_INK, b, 127, 16, 240);
  mk_label(c, F_M12, C_DIM, "Robot student no. 4, Hojo Academy", 127, 38, 240);
  mk_btn(c, 74, 50, 106, 28, C_RED, "Say hi", C_PAPER, welcome_ok, nullptr, F_M14);
}

// ================================================================== tick
void ov_tick(uint32_t) {
  uint32_t ms = millis();   // not the caller's sample: an overlay opened this very tick must not look like the past
  switch (ovK) {
    case OV_AIM: case OV_KARAOKE: case OV_GACHA: case OV_PUZZLE: ov_games_tick(ms); break;
    case OV_KITCHEN: kitchen_tick(ms); break;
    case OV_COOKING: cooking_tick(ms); break;
    case OV_DONE: done_tick(ms); break;
    case OV_GROWUP: growup_tick(ms); break;
    default: break;
  }
}
