// Farm overlays: SEED picker, MARKET (Sell/Buy), KITCHEN, COOKING (DESIGN.md 4.4-4.6)
#include "ui.h"
#include "pet.h"
#include "hw.h"
#include "sound.h"
#include <math.h>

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
static lv_obj_t *close_btn(lv_obj_t *r, int cx, int cy) {
  lv_obj_t *b = mk_round_btn(r, 40, cx, cy, &spr_g_close, 1, [](lv_event_t *) { sound_play(SND_TAP); ov_close(); });
  lv_obj_set_ext_click_area(b, 10);
  return b;
}

// ================================================================== SEED picker
static const Crop SEED_ORDER[4] = {CR_CARROT, CR_TURNIP, CR_PUMPKIN, CR_STRAWBERRY};
static const int SEED_ANG[4] = {-135, -45, 45, 135};
static lv_obj_t *seedB[4], *seedName, *seedTime, *seedPlant, *seedReason;
static int seedSel = 0, plantPlot = 0;
static uint32_t seedReasonUntil = 0;

static void seed_update() {
  for (int i = 0; i < 4; i++) {
    g_border_col(seedB[i], i == seedSel ? C_RED : C_INK);
    g_border_w(seedB[i], i == seedSel ? 4 : 3);
  }
  const CropInfo &c = CROPS[SEED_ORDER[seedSel]];
  char b[40];
  snprintf(b, sizeof(b), "%s seeds", c.name);
  set_text(seedName, b);
  snprintf(b, sizeof(b), "ready in %s", c.timeTxt);
  set_text(seedTime, b);
  bool can = farm_can_plant(SEED_ORDER[seedSel]);
  g_bg_col(seedPlant, can ? C_GREEN : C_PAPER3);
  g_text_col(lv_obj_get_child(seedPlant, 0), can ? C_INK : C_DIM);
}
static void seed_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (!farm_can_plant(SEED_ORDER[i])) {
    shake_obj(lv_event_get_current_target(e));
    char b[24];
    snprintf(b, sizeof(b), "Need %d coins", CROPS[SEED_ORDER[i]].seedCost);
    set_text(seedTime, b);
    g_text_col(seedTime, C_RED);
    seedReasonUntil = millis() + 1500;
    return;
  }
  sound_play(SND_TAP);
  seedSel = i;
  seed_update();
}
static void plant_cb(lv_event_t *e) {
  Crop c = SEED_ORDER[seedSel];
  if (!farm_plant(plantPlot, c, false)) { shake_obj(lv_event_get_current_target(e)); return; }
  ov_close();
  garden_refresh();
}

void ov_open_plant(int plot) {
  plantPlot = plot;
  lv_obj_t *r = ov_begin(OV_PLANT, 160, true);
  lv_obj_add_event_cb(r, [](lv_event_t *e) { if (lv_event_get_target(e) == ov_root()) ov_close(); }, LV_EVENT_CLICKED, NULL);
  seedSel = -1;
  for (int i = 0; i < 4; i++) {
    const CropInfo &c = CROPS[SEED_ORDER[i]];
    float a = SEED_ANG[i] * 0.0174533f;
    int x = 233 + (int)lroundf(140 * cosf(a)), y = 233 + (int)lroundf(140 * sinf(a));
    lv_obj_t *b = mk_circle(r, 112, C_PAPER, x, y, 3);
    make_pressable(b, C_PAPER2);
    lv_obj_add_event_cb(b, seed_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    child_img(b, c.seed, 2, 0, -16);
    lv_obj_t *row = mk_row(b, 4);
    lv_obj_align(row, LV_ALIGN_CENTER, 0, 26);
    row_img(row, &spr_ic_coin);
    char t[8];
    snprintf(t, sizeof(t), "%d", c.seedCost);
    row_lbl(row, F_M14, C_INK, t);
    child_lbl(b, F_M12, C_DIM, c.timeTxt, 0, 43);
    if (P.seeds[SEED_ORDER[i]]) {
      lv_obj_t *bd = mk_rect(r, x + 22, y - 54, 32, 22, 11, C_GREEN, 2);
      lv_obj_t *bl = lv_label_create(bd);
      lv_obj_set_style_text_font(bl, F_M12, 0);
      lv_obj_set_style_text_color(bl, COL(C_INK), 0);
      lv_label_set_text_fmt(bl, "x%d", P.seeds[SEED_ORDER[i]]);
      lv_obj_center(bl);
    }
    bool can = farm_can_plant(SEED_ORDER[i]);
    if (!can) {
      style_disabled(b, true);
    } else if (seedSel < 0) {
      seedSel = i;
    }
    seedB[i] = b;
    anim_pop(b, 30 * i);
  }
  if (seedSel < 0) seedSel = 0;
  lv_obj_t *hub = mk_circle(r, 128, C_PAPER, 233, 233, 3);
  lv_obj_add_flag(hub, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(hub, [](lv_event_t *e) {
    if (lv_event_get_target(e) == lv_event_get_current_target(e)) ov_close();
  }, LV_EVENT_CLICKED, NULL);
  seedName = child_lbl(hub, F_M16, C_INK, "", 0, -34);
  seedTime = child_lbl(hub, F_M12, C_DIM, "", 0, -14);
  seedPlant = mk_pill_btn(hub, 0, 0, 96, 40, C_GREEN, "Plant", C_INK, plant_cb);
  lv_obj_align(seedPlant, LV_ALIGN_CENTER, 0, 22);
  lv_obj_set_ext_click_area(seedPlant, 8);
  seedReason = child_lbl(hub, F_M12, C_RED, "", 0, 50);
  show(seedReason, false);
  seed_update();
}

// ================================================================== MARKET
static bool mBuy = false;
static lv_obj_t *mBalLbl = nullptr;
static lv_obj_t *mGrid, *mFooter, *mFooterLbl, *mTabs[2];
static void market_build_grid();
static void market_rebuild_later() {
  lv_async_call([](void *) { if (ov_kind() == OV_MARKET) market_build_grid(); }, nullptr);
}

static lv_obj_t *card(int i) {
  int x = 107 + (i % 2) * 130 - 107, y = (i / 2) * 66;
  lv_obj_t *c = mk_rect(mGrid, x, y, 122, 58, 14, C_PAPER, 2);
  make_pressable(c, C_PAPER2);
  return c;
}
static void sell_cb(lv_event_t *e) {
  int it = (int)(intptr_t)lv_event_get_user_data(e);
  bool all = lv_event_get_code(e) == LV_EVENT_LONG_PRESSED;
  int c = farm_sell((Item)it, all ? PANTRY[it] : 1);
  if (c) {
    sound_play(SND_COIN);
    if (all) lv_indev_wait_release(lv_indev_get_act());
    market_rebuild_later();
  }
}
static void buy_cb(lv_event_t *e) {
  int v = (int)(intptr_t)lv_event_get_user_data(e);
  bool ok = v < 100 ? farm_buy_seed((Crop)v) : v < 200 ? farm_buy_decor((Decor)(v - 100)) : farm_buy_food((Item)(v - 200));
  if (!ok) { shake_obj(lv_event_get_current_target(e)); sound_play(SND_MISS); return; }
  sound_play(SND_COIN);
  market_rebuild_later();
  home_refresh();
}

static void market_build_grid() {
  lv_coord_t keepY = lv_obj_get_scroll_y(mGrid);  // purchases keep the list where it was
  lv_obj_clean(mGrid);
  char b[24];
  int n = 0;
  if (!mBuy) {
    for (int it = 0; it < IT_N; it++) {
      if (!PANTRY[it]) continue;
      lv_obj_t *c = card(n++);
      lv_obj_add_event_cb(c, sell_cb, LV_EVENT_SHORT_CLICKED, (void *)(intptr_t)it);
      lv_obj_add_event_cb(c, sell_cb, LV_EVENT_LONG_PRESSED, (void *)(intptr_t)it);
      lv_obj_t *im = lv_img_create(c);
      lv_img_set_src(im, sx(ITEMS[it].spr, 2));
      lv_obj_align(im, LV_ALIGN_LEFT_MID, 28 - 20 - 2, 0);
      snprintf(b, sizeof(b), "x%d", PANTRY[it]);
      lv_obj_t *l = row_lbl(c, F_M14, C_DIM, b);
      lv_obj_set_pos(l, 54, 19 - 9 - 2);
      lv_obj_t *row = mk_row(c, 3);
      lv_obj_set_pos(row, 52, 40 - 10 - 2);
      row_img(row, &spr_ic_coin);
      snprintf(b, sizeof(b), "%d", ITEMS[it].sell);
      row_lbl(row, F_M16, C_INK, b);
    }
    if (!n) {
      lv_obj_t *l = row_lbl(mGrid, F_M14, C_DIM, "Nothing to sell yet.\nHarvest the garden first!");
      lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 50);
    }
    int v = farm_sell_value_all();
    snprintf(b, sizeof(b), "Sell all +%d", v);
    set_text(mFooterLbl, b);
    lv_obj_set_style_bg_color(mFooter, COL(v ? C_GREEN : C_PAPER3), 0);
    snprintf(b, sizeof(b), "%u", P.coins);
    set_text(mBalLbl, b);
  } else {
    for (int cr = 0; cr < CR_N; cr++) {
      lv_obj_t *c = card(n++);
      lv_obj_add_event_cb(c, buy_cb, LV_EVENT_CLICKED, (void *)(intptr_t)cr);
      lv_obj_t *im = lv_img_create(c);
      lv_img_set_src(im, sx(CROPS[cr].seed, 2));
      lv_obj_align(im, LV_ALIGN_LEFT_MID, 30 - 20 - 2, 0);
      lv_obj_t *row = mk_row(c, 3);
      lv_obj_align(row, LV_ALIGN_LEFT_MID, 58, -6);
      row_img(row, &spr_ic_coin);
      snprintf(b, sizeof(b), "%d", CROPS[cr].seedCost);
      row_lbl(row, F_M16, C_INK, b);
      snprintf(b, sizeof(b), "own %d", P.seeds[cr]);
      lv_obj_t *ol = row_lbl(c, F_M12, C_DIM, b);
      lv_obj_align(ol, LV_ALIGN_LEFT_MID, 60, 14);
    }
    // bakery treats + the burnt beef (pixel art, x2 = 48 px)
    for (int it = 0; it < IT_N; it++) {
      if (!ITEMS[it].buy) continue;
      lv_obj_t *c = card(n++);
      lv_obj_add_event_cb(c, buy_cb, LV_EVENT_CLICKED, (void *)(intptr_t)(200 + it));
      lv_obj_t *im = lv_img_create(c);
      lv_img_set_src(im, sx(ITEMS[it].spr, 2));
      lv_obj_align(im, LV_ALIGN_LEFT_MID, 2, 0);
      lv_obj_t *row = mk_row(c, 3);
      lv_obj_align(row, LV_ALIGN_LEFT_MID, 58, -6);
      row_img(row, &spr_ic_coin);
      snprintf(b, sizeof(b), "%d", ITEMS[it].buy);
      row_lbl(row, F_M16, C_INK, b);
      snprintf(b, sizeof(b), "own %d", PANTRY[it]);
      lv_obj_t *ol = row_lbl(c, F_M12, C_DIM, b);
      lv_obj_align(ol, LV_ALIGN_LEFT_MID, 60, 14);
    }
    static const Decor DORDER[DC_N] = {DC_SUNFLOWER, DC_BIRDHOUSE, DC_SCARECROW, DC_GNOME_POT, DC_LAMP, DC_FENCE};
    for (int k = 0; k < DC_N; k++) {
      Decor d = DORDER[k];
      lv_obj_t *c = card(n++);
      lv_obj_add_event_cb(c, buy_cb, LV_EVENT_CLICKED, (void *)(intptr_t)(100 + d));
      lv_obj_t *im = lv_img_create(c);
      lv_img_set_src(im, sx(DECORS[d].spr, 1));
      lv_obj_align(im, LV_ALIGN_LEFT_MID, 30 - 16 - 2, 0);
      bool own = P.decorOwned & (1 << d);
      bool locked = pet_level() < DECORS[d].level;
      if (own) {
        lv_obj_t *l = row_lbl(c, F_M14, C_GREEN, "Owned");
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 58, 0);
      } else if (locked) {
        lv_obj_t *li = lv_img_create(c);
        lv_img_set_src(li, sx(&spr_ic_lock, 1));
        lv_obj_align(li, LV_ALIGN_LEFT_MID, 74, -8);
        snprintf(b, sizeof(b), "Lv %d", DECORS[d].level);
        lv_obj_t *l = row_lbl(c, F_M12, C_DIM, b);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 72, 12);
      } else {
        lv_obj_t *row = mk_row(c, 3);
        lv_obj_align(row, LV_ALIGN_LEFT_MID, 58, 0);
        row_img(row, &spr_ic_coin);
        snprintf(b, sizeof(b), "%d", DECORS[d].cost);
        row_lbl(row, F_M16, C_INK, b);
      }
    }
    snprintf(b, sizeof(b), "%u", P.coins);
    set_text(mFooterLbl, b);
  }
  lv_obj_t *pad = mk_box(mGrid);
  lv_obj_set_size(pad, 10, 12);
  lv_obj_set_pos(pad, 0, ((n + 1) / 2) * 66);
  lv_obj_update_layout(mGrid);
  if (keepY > 0) lv_obj_scroll_to_y(mGrid, keepY, LV_ANIM_OFF);
}

static void tab_cb(lv_event_t *e) {
  int t = (int)(intptr_t)lv_event_get_user_data(e);
  if ((t == 1) != mBuy) { sound_play(SND_TAP); ov_open_market(t == 1); }
}
static uint32_t sellArmedUntil = 0;
static void sell_all_cb(lv_event_t *e) {
  if (mBuy) return;
  if (!farm_sell_value_all()) { shake_obj(lv_event_get_current_target(e)); return; }
  if ((int32_t)(sellArmedUntil - millis()) <= 0) {  // first tap arms, second tap confirms (dishes sell too)
    sellArmedUntil = millis() + 3000;
    set_text(mFooterLbl, "Confirm?");
    lv_obj_set_style_bg_color(mFooter, COL(C_YELLOW), 0);
    sound_play(SND_TAP);
    return;
  }
  sellArmedUntil = 0;
  farm_sell_all();
  sound_play(SND_COIN);
  market_rebuild_later();
}

void ov_open_market(bool buy) {
  mBuy = buy;
  lv_obj_t *r = ov_begin(OV_MARKET, 255, true);
  scene_img(r, buy ? SC_MARKET_BUY : SC_MARKET_SELL);
  lv_obj_t *title = mk_pill_btn(r, 233, 70, 140, 44, C_PAPER, "Market", C_INK, nullptr, nullptr, F_M24);
  lv_obj_clear_flag(title, LV_OBJ_FLAG_CLICKABLE);
  close_btn(r, 334, 70);
  for (int t = 0; t < 2; t++) {
    bool act = (t == 1) == buy;
    mTabs[t] = mk_pill_btn(r, t ? 289 : 179, 150, 108, 36, act ? C_YELLOW : C_PAPER, t ? "Buy" : "Sell", act ? C_INK : C_DIM,
                           tab_cb, (void *)(intptr_t)t, F_M16);
  }
  mGrid = mk_box(r);
  lv_obj_set_pos(mGrid, 107, 180);
  lv_obj_set_size(mGrid, 252, 180);  // ends at y 360, above the footer pills
  lv_obj_add_flag(mGrid, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_scroll_dir(mGrid, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(mGrid, LV_SCROLLBAR_MODE_OFF);
  sellArmedUntil = 0;
  if (!buy) {
    lv_obj_t *bal = mk_rect(r, 178 - 42, 384 - 15, 84, 30, 15, C_PAPER, 2);
    lv_obj_t *brow = mk_row(bal, 4);
    lv_obj_center(brow);
    row_img(brow, &spr_ic_coin);
    mBalLbl = row_lbl(brow, F_M16, C_INK, "");
    mFooter = mk_pill_btn(r, 276, 384, 112, 36, C_GREEN, "Sell all", C_INK, sell_all_cb, nullptr, F_M14);
    mFooterLbl = lv_obj_get_child(mFooter, 0);
  } else {
    mFooter = mk_rect(r, 233 - 56, 380, 112, 30, 15, C_PAPER, 2);
    lv_obj_t *row = mk_row(mFooter, 4);
    lv_obj_center(row);
    row_img(row, &spr_ic_coin);
    mFooterLbl = row_lbl(row, F_M16, C_INK, "");
  }
  market_build_grid();
}

// ================================================================== KITCHEN
static const int REC_ANG[4] = {-135, -45, 45, 135};  // soup salad pie jam
static lv_obj_t *recB[4], *kPot, *kWisp[3], *kCook, *kTitle, *kNeedChip, *kNeedIcon, *kNeedLbl;
static int recSel = 0;
static const char *kNeed() {  // "Need 1 more turnip"
  static char b[32];
  const Recipe &R = RECIPES[recSel];
  for (int k = 0; k < 2; k++)
    if (R.ing[k] != IT_N && PANTRY[R.ing[k]] < R.n[k]) {
      int miss = R.n[k] - PANTRY[R.ing[k]];
      snprintf(b, sizeof(b), "Need %d %s%s", miss, ITEMS[R.ing[k]].key, miss > 1 ? "s" : "");
      return b;
    }
  return "Kitchen";
}
static uint32_t steamT0 = 0;

static void recipe_update() {
  for (int i = 0; i < 4; i++) {
    g_border_col(recB[i], i == recSel ? C_RED : C_INK);
    g_border_w(recB[i], i == recSel ? 4 : 3);
  }
  bool can = farm_can_cook(recSel);
  g_bg_col(kCook, can ? C_RED : C_PAPER3);
  g_text_col(lv_obj_get_child(kCook, 0), can ? C_PAPER : C_DIM);
  // the reason lives inside the disabled Cook pill (no chip over the pot)
  set_text(lv_obj_get_child(kCook, 0), can ? "Cook" : kNeed());
  lv_obj_set_width(kCook, can ? 110 : 136);
  lv_obj_set_style_text_font(lv_obj_get_child(kCook, 0), can ? F_M20 : F_M14, 0);
}
static void recipe_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  sound_play(SND_TAP);
  recSel = i;
  recipe_update();
  if (!farm_can_cook(i)) shake_obj(lv_event_get_current_target(e));
}
static void cook_cb(lv_event_t *e) {
  if (steamT0) return;
  if (!farm_can_cook(recSel)) { shake_obj(lv_event_get_current_target(e)); sound_play(SND_MISS); return; }
  steamT0 = millis();
  sound_play(SND_TAP);
}

void ov_open_kitchen() {
  lv_obj_t *r = ov_begin(OV_KITCHEN, 255, true);
  scene_img(r, SC_KITCHEN);
  steamT0 = 0;
  recSel = -1;
  for (int i = 0; i < 4; i++) {
    const Recipe &R = RECIPES[i];
    float a = REC_ANG[i] * 0.0174533f;
    int x = 233 + (int)lroundf(138 * cosf(a)), y = 233 + (int)lroundf(138 * sinf(a));
    bool ok = farm_can_cook(i);
    lv_obj_t *b = mk_circle(r, 96, C_PAPER, x, y, 3);
    make_pressable(b, C_PAPER2);
    lv_obj_add_event_cb(b, recipe_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    child_img(b, ITEMS[R.dish].spr, 2, 0, -14);
    lv_obj_t *row = mk_row(b, 2);
    lv_obj_align(row, LV_ALIGN_CENTER, 0, 24);
    for (int k = 0; k < 2; k++) {
      if (R.ing[k] == IT_N) continue;
      row_img(row, ITEMS[R.ing[k]].spr);
      char t[6];
      snprintf(t, sizeof(t), "%d", R.n[k]);
      lv_obj_t *l = row_lbl(row, F_M12, PANTRY[R.ing[k]] >= R.n[k] ? C_INK : C_RED, t);
      lv_obj_set_style_pad_right(l, 4, 0);
    }
    if (!ok) {
      lv_obj_set_style_bg_color(b, COL(C_PAPER3), 0);
      lv_obj_set_style_img_recolor(lv_obj_get_child(b, 0), COL(C_PAPER3), 0);
      lv_obj_set_style_img_recolor_opa(lv_obj_get_child(b, 0), 110, 0);
    }
    recB[i] = b;
    if (recSel < 0 && ok) recSel = i;
    anim_pop(b, 30 * i);
  }
  if (recSel < 0) recSel = 0;
  kTitle = mk_label(r, F_M20, C_INK, "Kitchen", 233, 146);
  kPot = mk_img(r, &spr_gm_pot_big, 3, 233, 210);
  for (int i = 0; i < 3; i++) {
    kWisp[i] = mk_circle(r, 12, 0xFFFFFF, 213 + i * 20, 172, 2, C_INK);
    show(kWisp[i], false);
  }
  kCook = mk_pill_btn(r, 233, 280, 110, 42, C_RED, "Cook", C_PAPER, cook_cb);  // clear of the jam/pie bubbles

  close_btn(r, 233, 82);
  recipe_update();
}

// ================================================================== COOKING (result)
static int cookRec = 0;
static lv_obj_t *cSpark[4];

void ov_open_cooking(int rec) {
  cookRec = rec;
  lv_obj_t *r = ov_begin(OV_COOKING, 255, false);
  scene_img(r, SC_KITCHEN);
  lv_obj_t *pe = mk_pet(r, PS_COOK, 3, 233, 196);
  anim_hop(pe, 8, 250, 3);
  static const int SP[4][2] = {{130, 120}, {340, 130}, {120, 250}, {350, 240}};
  for (int i = 0; i < 4; i++) cSpark[i] = mk_img(r, &spr_ic_sparkle, 2, SP[i][0], SP[i][1]);
  lv_obj_t *ci, *cl;
  lv_obj_t *chip = mk_chip(r, 346, &ci, &cl);
  char b[40];
  snprintf(b, sizeof(b), "%s is ready!", RECIPES[rec].name);
  chip_set(chip, ci, cl, ITEMS[RECIPES[rec].dish].spr, C_RED, b);
  lv_obj_add_event_cb(r, [](lv_event_t *) { if (millis() - ov_t0() > 500) ov_open_kitchen(); }, LV_EVENT_CLICKED, NULL);
  sound_play(SND_COOK);
}

// ================================================================== tick
void ov_farm_tick(uint32_t ms) {
  OvKind k = ov_kind();
  if (k == OV_MARKET && !mBuy && sellArmedUntil && (int32_t)(ms - sellArmedUntil) > 0) {
    sellArmedUntil = 0;
    market_build_grid();
  }
  if (k == OV_PLANT && seedReasonUntil && (int32_t)(ms - seedReasonUntil) > 0) {
    seedReasonUntil = 0;
    g_text_col(seedTime, C_DIM);
    seed_update();
  }
  if (k == OV_KITCHEN && steamT0) {
    uint32_t e = ms - steamT0;
    for (int i = 0; i < 3; i++) g_translate_y(kWisp[i], -(int)((e / 8 + i * 12) % 36));
    g_translate_x(kPot, ((e / 80) & 1) ? 2 : -2);
    if (e > 2000) {
      steamT0 = 0;
      int rec = recSel;
      farm_cook(rec, false);
      ov_open_cooking(rec);
    }
  }
  if (k == OV_COOKING) {
    for (int i = 0; i < 4; i++) g_img_opa(cSpark[i], ((ms / 300 + i) % 3) ? LV_OPA_COVER : 70);
    if (ms - ov_t0() > 3500) ov_open_kitchen();
  }
}
