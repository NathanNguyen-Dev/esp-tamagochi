// Overlays on lv_layer_top(): Care menu, Feed, Games picker, Seed picker, Market, Kitchen, alerts,
// Session done, Grow up, Welcome, simple message.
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
  return k == OV_CARE || k == OV_FEED || k == OV_GAMES || k == OV_PLANT || k == OV_MARKET || k == OV_KITCHEN || k == OV_MSG;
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
      pet_bath();
      home_action(ACT_BATH);
      home_feedback("So fresh!", &spr_ic_bath, C_BLUE);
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
  static const char *const LBL[6] = {"Feed", "Games", "Bath", "Sleep", "Meds", "Cook"};
  static const lv_img_dsc_t *const IC[6] = {&spr_ic_feed, &spr_ic_play, &spr_ic_bath, &spr_ic_sleep, &spr_ic_med, &spr_ic_kitchen};
  const char *why = nullptr;
  for (int i = 0; i < 6; i++) careWhy[i] = nullptr;
  if (pet_asleep()) careWhy[0] = careWhy[5] = "She's asleep";
  if (!pet_can_play(&why)) careWhy[1] = why;
  if (!P.sick) careWhy[4] = "She's not sick";
  for (int i = 0; i < 6; i++) {
    int x = 8 + (i % 3) * 96, y = 36 + (i / 3) * 66;
    lv_obj_t *b = mk_rect(c, x, y, 88, 60, 14, i == 3 && P.lightsOff ? C_SKY_NIGHT : C_PAPER2, 2);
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
static lv_obj_t *feedCell[IT_N], *feedInfo, *feedEat;
static int feedSel = -1;
static void feed_select(int it) {
  feedSel = it;
  for (int i = 0; i < IT_N; i++) {
    lv_obj_set_style_border_color(feedCell[i], COL(i == it ? C_RED : C_INK), 0);
    lv_obj_set_style_border_width(feedCell[i], i == it ? 3 : 2, 0);
  }
  char b[64];
  if (it < 0) snprintf(b, sizeof(b), "Tap a food");
  else if (PANTRY[it] == 0) snprintf(b, sizeof(b), "%s: none left", ITEMS[it].name);
  else snprintf(b, sizeof(b), "%s  %s", ITEMS[it].name, ITEMS[it].effect);
  set_text(feedInfo, b);
  g_opa(feedEat, (it >= 0 && PANTRY[it] > 0) ? 255 : 120);
}
static void feed_cell_cb(lv_event_t *e) { sound_play(SND_TAP); feed_select(ud_int(e)); }
static void feed_eat_cb(lv_event_t *e) {
  if (feedSel < 0 || PANTRY[feedSel] == 0) { shake_obj(feedEat); sound_play(SND_MISS); return; }
  bool again = false;
  Item it = (Item)feedSel;
  FeedRes r = pet_eat(it, false, &again);
  if (r == FEED_FULL) { set_text(feedInfo, "She's too full!"); shake_obj(feedEat); sound_play(SND_MISS); return; }
  if (r != FEED_OK) return;
  ov_close();
  home_action(ACT_EAT, it | (again ? 0x100 : 0));
}

void ov_open_feed() {
  lv_obj_t *r = ov_begin(OV_FEED, 160);
  lv_obj_t *c = ov_card(r, 308, 214);
  card_title(c, "Pantry", 308);
  ov_close_btn(c);
  // cooked dishes first, then the bakery treats, then raw crops; the burnt beef last
  static const Item ORDER[IT_N] = {IT_SOUP, IT_PIE, IT_SALAD, IT_JAM, IT_TIRAMISU, IT_BLUECAKE, IT_CHOCCAKE, IT_ROLL,
                                   IT_BERRYCUP, IT_CUPCAKE, IT_CARROT, IT_STRAWBERRY, IT_APPLE, IT_TURNIP, IT_PUMPKIN, IT_BEEF};
  for (int k = 0; k < IT_N; k++) {
    Item i = ORDER[k];
    int x = 6 + (k % 8) * 37, y = 34 + (k / 8) * 66;
    lv_obj_t *b = mk_rect(c, x, y, 35, 62, 10, PANTRY[i] ? C_PAPER2 : C_PAPER3, 2);
    feedCell[i] = b;
    lv_obj_t *im = mk_img(b, ITEMS[i].spr, 15, 20);
    if (!PANTRY[i]) lv_obj_set_style_img_opa(im, 110, 0);
    char cnt[8];
    snprintf(cnt, sizeof(cnt), "x%u", PANTRY[i]);
    mk_label(b, F_M12, PANTRY[i] ? C_INK : C_MUTE, cnt, 15, 47, 32);
    make_pressable(b);
    lv_obj_add_event_cb(b, feed_cell_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
  }
  feedInfo = mk_label(c, F_M12, C_DIM, "", 110, 186, 200);
  feedEat = mk_btn(c, 216, 170, 80, 32, C_RED, "Eat", C_PAPER, feed_eat_cb);
  int first = -1;
  for (int k = 0; k < IT_N && first < 0; k++) if (PANTRY[ORDER[k]]) first = ORDER[k];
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
  static const char *const LBL[3] = {"Catch", "Karaoke", "Apple tree"};
  static const char *const SUB[3] = {"carrots", "turnips", "apples"};
  static const lv_img_dsc_t *const IC[3] = {&spr_gm_basket, &spr_it_turnip, &spr_it_apple};
  const char *why = nullptr;
  bool can = pet_can_play(&why);
  for (int i = 0; i < 3; i++) {
    lv_obj_t *b = mk_rect(c, 8 + i * 96, 38, 88, 96, 14, C_PAPER2, 2);
    mk_img(b, can ? IC[i] : &spr_ic_lock, 42, 30);
    mk_label(b, F_M14, C_INK, LBL[i], 42, 62, 84);
    mk_label(b, F_M12, C_DIM, SUB[i], 42, 80, 84);
    if (!can) lv_obj_set_style_opa(b, 140, 0);
    make_pressable(b);
    lv_obj_add_event_cb(b, game_pick_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
  }
  mk_label(c, F_M12, can ? C_DIM : C_RED, can ? "Each game costs 10 energy" : why, 147, 150, 280);
}

// ================================================================== SEED picker
static int plantPlot = 0;
static const Crop SEED_ORDER[4] = {CR_CARROT, CR_TURNIP, CR_STRAWBERRY, CR_PUMPKIN};
static lv_obj_t *plantHint;
static void plant_cb(lv_event_t *e) {
  Crop cr = SEED_ORDER[ud_int(e)];
  if (!farm_can_plant(cr)) {
    shake_obj(lv_event_get_current_target(e));
    set_text(plantHint, "Not enough coins");
    sound_play(SND_MISS);
    return;
  }
  if (!farm_plant(plantPlot, cr, false)) return;
  ov_close();
  garden_refresh();
}
void ov_open_plant(int plot) {
  plantPlot = plot;
  lv_obj_t *r = ov_begin(OV_PLANT, 160);
  lv_obj_t *c = ov_card(r, 304, 188);
  card_title(c, "Plant seeds", 304);
  ov_close_btn(c);
  for (int i = 0; i < 4; i++) {
    Crop cr = SEED_ORDER[i];
    int x = 8 + (i % 2) * 146, y = 36 + (i / 2) * 62;
    bool can = farm_can_plant(cr);
    lv_obj_t *b = mk_rect(c, x, y, 140, 56, 12, C_PAPER2, 2);
    mk_img(b, CROPS[cr].seed, 22, 26);
    mk_label_left(b, F_M14, C_INK, CROPS[cr].name, 42, 14);
    char t[32];
    if (P.seeds[cr]) snprintf(t, sizeof(t), "x%u " BULLET " %s", P.seeds[cr], CROPS[cr].timeTxt);
    else snprintf(t, sizeof(t), "%u coins " BULLET " %s", CROPS[cr].seedCost, CROPS[cr].timeTxt);
    mk_label_left(b, F_M12, can ? C_DIM : C_RED, t, 42, 36);
    if (!can) lv_obj_set_style_opa(b, 150, 0);
    make_pressable(b);
    lv_obj_add_event_cb(b, plant_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
  }
  char t[32];
  snprintf(t, sizeof(t), "You have %u coins", P.coins);
  plantHint = mk_label(c, F_M12, C_DIM, t, 152, 170, 280);
}

// ================================================================== MARKET
static bool mkBuy = false;
static lv_obj_t *mkCard, *mkList, *mkCoins, *mkTab[2], *mkFooter;
static void market_fill();
static void market_tab_cb(lv_event_t *e) { mkBuy = ud_int(e); sound_play(SND_TAP); market_fill(); }
static void sell_cb(lv_event_t *e) {
  Item it = (Item)ud_int(e);
  bool all = lv_event_get_code(e) == LV_EVENT_LONG_PRESSED;
  static uint32_t lastLong = 0;
  if (all) lastLong = millis();
  else if (millis() - lastLong < 600) return;  // the click after a long press
  int c = farm_sell(it, all ? PANTRY[it] : 1);
  if (c) sound_play(SND_COIN); else { shake_obj(lv_event_get_current_target(e)); sound_play(SND_MISS); }
  market_fill();
}
static void sell_all_cb(lv_event_t *e) {
  if (!farm_sell_value_all()) { shake_obj(lv_event_get_current_target(e)); sound_play(SND_MISS); return; }
  farm_sell_all();
  sound_play(SND_COIN);
  market_fill();
}
static void buy_cb(lv_event_t *e) {
  uint32_t v = ud_int(e);
  bool ok = v < 100 ? farm_buy_seed((Crop)v) : v < 200 ? farm_buy_decor((Decor)(v - 100)) : farm_buy_food((Item)(v - 200));
  if (ok) sound_play(SND_COIN);
  else { shake_obj(lv_event_get_current_target(e)); sound_play(SND_MISS); }
  market_fill();
}
static lv_obj_t *mk_list_row(int y, const lv_img_dsc_t *ic, const char *name, const char *sub, const char *price, uint32_t priceCol,
                             bool dim) {
  lv_obj_t *b = mk_rect(mkList, 4, y, 284, 40, 12, C_PAPER2, 2);
  mk_img(b, ic, 20, 18);
  mk_label_left(b, F_M14, C_INK, name, 42, 11);
  mk_label_left(b, F_M12, C_DIM, sub, 42, 27);
  lv_obj_t *pr = mk_row(b, 3);
  lv_obj_align(pr, LV_ALIGN_RIGHT_MID, -8, 0);
  row_img(pr, &spr_ic_coin);
  row_lbl(pr, F_M14, priceCol, price);
  if (dim) lv_obj_set_style_opa(b, 130, 0);
  make_pressable(b);
  return b;
}
static void market_fill() {
  char b[40], s[32];
  snprintf(b, sizeof(b), "%u", P.coins);
  set_text(mkCoins, b);
  for (int i = 0; i < 2; i++) {
    g_bg_col(mkTab[i], (i == 1) == mkBuy ? C_YELLOW : C_PAPER);
  }
  lv_obj_clean(mkList);
  lv_obj_scroll_to_y(mkList, 0, LV_ANIM_OFF);
  int y = 2;
  if (!mkBuy) {
    for (int i = 0; i < IT_N; i++) {
      if (!PANTRY[i]) continue;
      snprintf(s, sizeof(s), "x%u  (hold = sell all)", PANTRY[i]);
      snprintf(b, sizeof(b), "%u", ITEMS[i].sell);
      lv_obj_t *row = mk_list_row(y, ITEMS[i].spr, ITEMS[i].name, s, b, C_COIN_TXT, false);
      lv_obj_add_event_cb(row, sell_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
      lv_obj_add_event_cb(row, sell_cb, LV_EVENT_LONG_PRESSED, (void *)(uintptr_t)i);
      y += 44;
    }
    if (y == 2) mk_label(mkList, F_M14, C_DIM, "Nothing to sell yet", 146, 40, 260);
    show(mkFooter, true);
    int v = farm_sell_value_all();
    snprintf(b, sizeof(b), "Sell all  +%d", v);
    lv_label_set_text(lv_obj_get_child(mkFooter, 0), b);
    g_opa(mkFooter, v ? 255 : 120);
  } else {
    for (int i = 0; i < CR_N; i++) {
      snprintf(s, sizeof(s), "Seeds " BULLET " own %u " BULLET " %s", P.seeds[i], CROPS[i].timeTxt);
      snprintf(b, sizeof(b), "%u", CROPS[i].seedCost);
      lv_obj_t *row = mk_list_row(y, CROPS[i].seed, CROPS[i].name, s, b, P.coins >= CROPS[i].seedCost ? C_COIN_TXT : C_RED, false);
      lv_obj_add_event_cb(row, buy_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
      y += 44;
    }
    for (int i = 0; i < IT_N; i++) {   // the bakery (and one questionable steak)
      if (!ITEMS[i].buy) continue;
      snprintf(s, sizeof(s), "own %u " BULLET " %s", PANTRY[i], ITEMS[i].effect);
      snprintf(b, sizeof(b), "%u", ITEMS[i].buy);
      lv_obj_t *row = mk_list_row(y, ITEMS[i].spr, ITEMS[i].name, s, b, P.coins >= ITEMS[i].buy ? C_COIN_TXT : C_RED, false);
      lv_obj_add_event_cb(row, buy_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)(200 + i));
      y += 44;
    }
    for (int d = 0; d < DC_N; d++) {
      bool own = P.decorOwned & (1 << d);
      bool locked = pet_level() < DECORS[d].level;
      if (own) snprintf(s, sizeof(s), "Owned " BULLET " place it in Stats");
      else if (locked) snprintf(s, sizeof(s), "Decor " BULLET " unlocks at Lv %u", DECORS[d].level);
      else snprintf(s, sizeof(s), "Decor for your garden");
      snprintf(b, sizeof(b), "%u", DECORS[d].cost);
      lv_obj_t *row = mk_list_row(y, locked ? &spr_ic_lock : DECORS[d].spr, DECORS[d].name, s, own ? "-" : b,
                                  P.coins >= DECORS[d].cost ? C_COIN_TXT : C_RED, own || locked);
      if (!own) lv_obj_add_event_cb(row, buy_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)(100 + d));
      y += 44;
    }
    show(mkFooter, false);
  }
}
void ov_open_market(bool buy) {
  mkBuy = buy;
  lv_obj_t *r = ov_begin(OV_MARKET, 170);
  mkCard = ov_card(r, 312, 232);
  mk_label_left(mkCard, F_M20, C_INK, "Market", 10, 16);
  ov_close_btn(mkCard);
  for (int i = 0; i < 2; i++) {
    mkTab[i] = mk_btn(mkCard, 104 + i * 64, 4, 60, 26, C_PAPER, i ? "Buy" : "Sell", C_INK, market_tab_cb, (void *)(uintptr_t)i, F_M14);
  }
  mkList = lv_obj_create(mkCard);
  lv_obj_remove_style_all(mkList);
  lv_obj_set_pos(mkList, 4, 36);
  lv_obj_set_size(mkList, 298, 150);
  lv_obj_set_scroll_dir(mkList, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(mkList, LV_SCROLLBAR_MODE_ACTIVE);
  mkFooter = mk_btn(mkCard, 140, 190, 160, 32, C_GREEN, "Sell all", C_INK, sell_all_cb, nullptr, F_M14);
  lv_obj_t *cb = mk_row(mkCard, 3);
  lv_obj_set_pos(cb, 14, 198);
  row_img(cb, &spr_ic_coin);
  mkCoins = row_lbl(cb, F_M16, C_COIN_TXT, "0");
  market_fill();
}

// ================================================================== KITCHEN
static lv_obj_t *kCard;
static int cookRec = -1;
static uint32_t cookT0 = 0;
static lv_obj_t *cookPot, *cookLbl, *steam[3];
static void kitchen_fill();
static void cook_cb(lv_event_t *e) {
  int rI = ud_int(e);
  if (!farm_can_cook(rI)) { shake_obj(lv_event_get_current_target(e)); sound_play(SND_MISS); return; }
  farm_cook(rI, false);
  cookRec = rI;
  cookT0 = millis();
  sound_play(SND_COOK);
  lv_obj_clean(kCard);
  cookPot = mk_img(kCard, &spr_gm_pot_big, 150, 90);
  for (int i = 0; i < 3; i++) {
    steam[i] = mk_circle(kCard, 10, 0xFFFFFF, 132 + i * 18, 56, 0);
    anim_hop(steam[i], 10, 600 + i * 120, LV_ANIM_REPEAT_INFINITE);
  }
  cookLbl = mk_label(kCard, F_M16, C_INK, "Cooking...", 150, 150, 260);
}
static void kitchen_fill() {
  lv_obj_clean(kCard);
  card_title(kCard, "Kitchen", 308);
  ov_close_btn(kCard);
  for (int i = 0; i < 4; i++) {
    const Recipe &R = RECIPES[i];
    bool can = farm_can_cook(i);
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
    lv_obj_t *cb = mk_btn(b, 212, 5, 70, 28, can ? C_RED : C_PAPER3, "Cook", can ? C_PAPER : C_MUTE, cook_cb, (void *)(uintptr_t)i, F_M14);
    (void)cb;
  }
}
void ov_open_kitchen() {
  lv_obj_t *r = ov_begin(OV_KITCHEN, 170);
  kCard = ov_card(r, 308, 226);
  cookRec = -1;
  kitchen_fill();
}
static void kitchen_tick(uint32_t ms) {
  if (cookRec < 0) return;
  uint32_t dt = ms - cookT0;
  static int shownFor = -1;
  if (dt < 1800) shownFor = -1;
  if (dt >= 1800 && shownFor != cookRec) {
    shownFor = cookRec;
    char b[48];
    snprintf(b, sizeof(b), "%s is ready!", RECIPES[cookRec].name);
    set_text(cookLbl, b);
    img_set(cookPot, ITEMS[RECIPES[cookRec].dish].spr);
    for (auto s : steam) show(s, false);
    sound_play(SND_HAPPY);
  }
  if (dt > 3400) {
    cookRec = -1;
    kitchen_fill();
  }
}

// ================================================================== ALERT
static AlertKind alKind;
static void alert_primary(lv_event_t *) {
  sound_play(SND_TAP);
  switch (alKind) {
    case AL_NEGLECT: ov_close(); ov_open_care(); break;
    case AL_LEAVES: pet_new_kit(1); ov_close(); ui_goto(TILE_HOME); break;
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
      snprintf(body, sizeof(body), "%s has been hungry and lonely for a long time. Care for her soon or she will power down and go back to Hojo Academy.", n);
      snprintf(cap, sizeof(cap), "Leaves in %d h", max(1, (int)ceilf(48 - max(12.0f, P.neglectH))));
      pet_mark_warned(P.neglectH >= 36 ? 2 : 1);
      sound_play(SND_WARN);
      break;
    case AL_LEAVES:
      snprintf(title, sizeof(title), "See you soon, %s", n);
      snprintf(body, sizeof(body), "%s powered down and went back to Hojo Academy for repairs. A freshly booted Sim is here for your garden!", n);
      snprintf(cap, sizeof(cap), "Garden, pantry and coins are kept");
      ps = PS_HI;
      pform = 0;
      sound_play(SND_SICK);
      break;
    case AL_RESET:
      snprintf(title, sizeof(title), "Start over?");
      snprintf(body, sizeof(body), "Factory reset and start a fresh garden? This %s moves to Past versions.", n);
      break;
    case AL_STOP:
      snprintf(title, sizeof(title), "Stop this session?");
      snprintf(body, sizeof(body), "The timer resets and this session won't count. %s will be a little sad.", n);
      ps = PS_STUDY;
      break;
    case AL_SKIP:
      snprintf(title, sizeof(title), "Skip this session?");
      snprintf(body, sizeof(body), "Skipped focus gives no rewards and no study rain for the garden.");
      ps = PS_STUDY;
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
    mk_btn(c, 20, 156, 120, 40, C_PAPER, "Cancel", C_INK, close_cb);
    mk_btn(c, 158, 156, 120, 40, C_RED, k == AL_RESET ? "Reset" : k == AL_STOP ? "Stop" : "Skip", C_PAPER, alert_primary);
  }
}

// ================================================================== SESSION DONE
static lv_obj_t *dPet, *dDrops[4];
static void done_close(bool user) {
  ov_close();
  study_after_done(user);
  study_ui_refresh();
}
static void done_break_cb(lv_event_t *) { sound_play(SND_TAP); done_close(true); }
static void done_later_cb(lv_event_t *) { sound_play(SND_TAP); done_close(false); }
void ov_open_done() {
  if (T.state != T_DONE) return;
  lv_obj_t *r = ov_begin(OV_DONE, 255);
  mk_rect(r, 0, 0, SCR_W, SCR_H, 0, C_SKY);
  mk_rect(r, -40, 168, 400, 140, 120, C_HILL);
  mk_img(r, &spr_gm_sun_big, 268, 40);
  mk_img(r, &spr_gm_cloud_big, 60, 36);
  for (int i = 0; i < 4; i++) {
    dDrops[i] = mk_img(r, &spr_gm_raindrop, 48 + i * 9, 52);
    lv_obj_set_style_translate_y(dDrops[i], i * 7, 0);
  }
  mk_label(r, F_M24, C_INK, "Session done!", SCR_W / 2, 20, 220);
  dPet = mk_pet(r, PS_CHEER, 2, SCR_W / 2, 138);
  pet_hold_add(dPet, &spr_it_carrot, 32, 5);
  int L = T.lastFocusMin;
  int xp = L + (T.lastSetDone ? 20 : 0), coins = L / 5 + (T.lastSetDone ? 10 : 0);
  lv_obj_t *pill = mk_rect(r, 30, 146, 260, 30, 15, C_PAPER, 2);
  lv_obj_t *row = mk_row(pill, 5);
  lv_obj_center(row);
  char b[24];
  snprintf(b, sizeof(b), "+%d XP", xp);
  row_lbl(row, F_M14, C_BLUE, b);
  row_img(row, &spr_ic_coin);
  snprintf(b, sizeof(b), "+%d", coins);
  row_lbl(row, F_M14, C_COIN_TXT, b);
  row_img(row, &spr_ic_rain);
  row_lbl(row, F_M14, C_BLUE, "watered");
  bool lng = T.done >= study_long_every();
  int bm = lng ? study_long_min() : study_break_min();
  snprintf(b, sizeof(b), "%s %d:00", lng ? "Long break" : "Break", bm);
  mk_btn(r, 30, 190, 160, 40, C_GREEN, b, C_INK, done_break_cb);
  mk_btn(r, 200, 190, 90, 40, C_PAPER, "Later", C_INK, done_later_cb);
}
static void done_tick(uint32_t ms) {
  for (int i = 0; i < 4; i++) {
    int y = ((ms / 20) + i * 9) % 30;
    lv_obj_set_style_translate_y(dDrops[i], y, 0);
  }
}

// ================================================================== GROW UP
static lv_obj_t *gPet, *gCard;
static bool gRevealed = false;
static void growup_ok(lv_event_t *) { sound_play(SND_TAP); ov_close(); }
void ov_open_growup() {
  lv_obj_t *r = ov_begin(OV_GROWUP, 255);
  mk_rect(r, 0, 0, SCR_W, SCR_H, 0, C_SKY);
  mk_rect(r, -40, 160, 400, 140, 120, C_HILL);
  char b[40];
  snprintf(b, sizeof(b), "%s is upgrading!", nick());
  mk_label(r, F_M20, C_INK, b, SCR_W / 2, 18, 300);
  gPet = mk_pet(r, PS_IDLE, 2, SCR_W / 2, 142);
  gCard = mk_rect(r, 40, 148, 240, 86, 16, C_PAPER, 3);
  show(gCard, false);
  gRevealed = false;
  pet_log("Upgraded to v2.0");
  pet_set_form(F_BUN);
  store_save();
  sound_play(SND_GROW);
}
static void growup_tick(uint32_t ms) {
  uint32_t dt = ms - ovT0;
  if (!gRevealed) {
    if (dt < 3000) {  // accelerating little <-> grown swaps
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
void ov_tick(uint32_t ms) {
  switch (ovK) {
    case OV_CATCH: case OV_PULL: case OV_SHAKE: ov_games_tick(ms); break;
    case OV_KITCHEN: kitchen_tick(ms); break;
    case OV_DONE: done_tick(ms); break;
    case OV_GROWUP: growup_tick(ms); break;
    default: break;
  }
}
