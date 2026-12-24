// Shop and kitchen overlays: SHOP (ingredients and bakery treats), KITCHEN, COOKING (DESIGN.md 4.8, 4.9)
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

// ================================================================== SHOP
// Buy only: she does not pawn what her fans send. Coins come from streams, superchats, fan goals and games.
static lv_obj_t *mGrid, *mFooterLbl;
static void shop_build_grid();
static void shop_rebuild_later() {
  lv_async_call([](void *) { if (ov_kind() == OV_SHOP) shop_build_grid(); }, nullptr);
}

void ov_shop_refresh() { if (ov_kind() == OV_SHOP) shop_rebuild_later(); }

static void buy_cb(lv_event_t *e) {
  int it = (int)(intptr_t)lv_event_get_user_data(e);
  if (!shop_buy((Item)it)) { shake_obj(lv_event_get_current_target(e)); sound_play(SND_MISS); return; }
  sound_play(SND_COIN);
  shop_rebuild_later();
  home_refresh();
}

static void shop_build_grid() {
  lv_coord_t keepY = lv_obj_get_scroll_y(mGrid);  // purchases keep the list where it was
  lv_obj_clean(mGrid);
  char b[24];
  int n = 0;
  for (int it = 0; it < IT_N; it++) {
    if (!ITEMS[it].buy) continue;
    lv_obj_t *c = mk_rect(mGrid, (n % 2) * 130, (n / 2) * 66, 122, 58, 14, C_PAPER, 2);
    n++;
    make_pressable(c, C_PAPER2);
    lv_obj_add_event_cb(c, buy_cb, LV_EVENT_CLICKED, (void *)(intptr_t)it);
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
  snprintf(b, sizeof(b), "%u", P.coins);
  set_text(mFooterLbl, b);
  lv_obj_t *pad = mk_box(mGrid);
  lv_obj_set_size(pad, 10, 12);
  lv_obj_set_pos(pad, 0, ((n + 1) / 2) * 66);
  lv_obj_update_layout(mGrid);
  if (keepY > 0) lv_obj_scroll_to_y(mGrid, keepY, LV_ANIM_OFF);
}

void ov_open_shop() {
  lv_obj_t *r = ov_begin(OV_SHOP, 255, true);
  scene_img(r, SC_SHOP);
  lv_obj_t *title = mk_pill_btn(r, 233, 70, 120, 44, C_PAPER, "Shop", C_INK, nullptr, nullptr, F_M24);
  lv_obj_clear_flag(title, LV_OBJ_FLAG_CLICKABLE);
  close_btn(r, 324, 70);
  mk_label(r, F_M14, C_DIM, "Ingredients and treats", 233, 142);
  mGrid = mk_box(r);
  lv_obj_set_pos(mGrid, 107, 164);
  lv_obj_set_size(mGrid, 252, 196);  // ends at y 360, above the coin pill
  lv_obj_add_flag(mGrid, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_scroll_dir(mGrid, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(mGrid, LV_SCROLLBAR_MODE_OFF);
  lv_obj_t *foot = mk_rect(r, 233 - 56, 380, 112, 30, 15, C_PAPER, 2);
  lv_obj_t *row = mk_row(foot, 4);
  lv_obj_center(row);
  row_img(row, &spr_ic_coin);
  mFooterLbl = row_lbl(row, F_M16, C_INK, "");
  shop_build_grid();
}

// ================================================================== KITCHEN
static const int REC_ANG[4] = {-135, -45, 45, 135};  // jam toast, fruit salad, apple pie, fried beef
static lv_obj_t *recB[4], *kPot, *kWisp[3], *kCook, *kTitle, *kNeedChip, *kNeedIcon, *kNeedLbl;
static int recSel = 0;
static const char *kNeed() {  // "Need 2 apples"
  static char b[32];
  const Recipe &R = RECIPES[recSel];
  for (int k = 0; k < 2; k++)
    if (R.ing[k] != IT_N && PANTRY[R.ing[k]] < R.n[k]) {
      int miss = R.n[k] - PANTRY[R.ing[k]];
      static const char *const ONE[3] = {"strawberry", "apple", "raw beef"}, *const MANY[3] = {"strawberries", "apples", "raw beef"};
      int g = R.ing[k] <= IT_RAWBEEF ? R.ing[k] : 0;
      snprintf(b, sizeof(b), "Need %d %s", miss, miss > 1 ? MANY[g] : ONE[g]);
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
  bool can = kitchen_can_cook(recSel);
  g_bg_col(kCook, can ? C_RED : C_PAPER3);
  g_text_col(lv_obj_get_child(kCook, 0), can ? C_PAPER : C_DIM);
  // the reason lives inside the disabled Cook pill (no chip over the pot)
  set_text(lv_obj_get_child(kCook, 0), can ? "Cook" : kNeed());
  lv_obj_set_style_text_font(lv_obj_get_child(kCook, 0), can ? F_M20 : F_M14, 0);
  lv_point_t sz;
  lv_txt_get_size(&sz, lv_label_get_text(lv_obj_get_child(kCook, 0)), F_M14, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  lv_obj_set_width(kCook, can ? 110 : max(136, sz.x + 30));   // "Need 3 strawberries" needs the room
}
static void recipe_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  sound_play(SND_TAP);
  recSel = i;
  recipe_update();
  if (!kitchen_can_cook(i)) shake_obj(lv_event_get_current_target(e));
}
static void cook_cb(lv_event_t *e) {
  if (steamT0) return;
  if (!kitchen_can_cook(recSel)) { shake_obj(lv_event_get_current_target(e)); sound_play(SND_MISS); return; }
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
    bool ok = kitchen_can_cook(i);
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
  kCook = mk_pill_btn(r, 233, 280, 110, 42, C_RED, "Cook", C_PAPER, cook_cb);  // clear of the lower recipe bubbles

  close_btn(r, 233, 82);
  recipe_update();
}

// ================================================================== COOKING (result)
static lv_obj_t *cSpark[4];
static bool cookBurnt = false;

// `burnt`: the fried beef came out burnt (her cooking-stream classic): she is furious, the clip goes viral.
void ov_open_cooking(int rec, bool burnt) {
  cookBurnt = burnt;
  lv_obj_t *r = ov_begin(OV_COOKING, 255, false);
  scene_img(r, SC_KITCHEN);
  lv_obj_t *pe = mk_pet(r, burnt ? PS_ANGRY : PS_COOK, 3, 233, 196);
  if (!burnt) anim_hop(pe, 8, 250, 3);
  static const int SP[4][2] = {{130, 120}, {340, 130}, {120, 250}, {350, 240}};
  for (int i = 0; i < 4; i++) {
    cSpark[i] = mk_img(r, &spr_ic_sparkle, 2, SP[i][0], SP[i][1]);
    show(cSpark[i], !burnt);
  }
  lv_obj_t *ci, *cl;
  lv_obj_t *chip = mk_chip(r, 346, &ci, &cl);
  char b[40];
  if (burnt) {
    chip_set(chip, ci, cl, &spr_it_beef, C_RED, "Yuck! I burnt it again!");
    lv_obj_t *vi, *vl;
    lv_obj_t *viral = mk_chip(r, 388, &vi, &vl);
    chip_set(viral, vi, vl, &spr_ic_live, C_PINK, "Clip went viral +5 fans");
  } else {
    snprintf(b, sizeof(b), "%s is ready!", ITEMS[RECIPES[rec].dish].name);
    chip_set(chip, ci, cl, ITEMS[RECIPES[rec].dish].spr, C_RED, b);
  }
  lv_obj_add_event_cb(r, [](lv_event_t *) { if (millis() - ov_t0() > 500) ov_open_kitchen(); }, LV_EVENT_CLICKED, NULL);
  sound_play(burnt ? SND_MISS : SND_COOK);
}

// ================================================================== tick
void ov_shop_tick(uint32_t ms) {
  OvKind k = ov_kind();
  if (k == OV_KITCHEN && steamT0) {
    uint32_t e = ms - steamT0;
    for (int i = 0; i < 3; i++) g_translate_y(kWisp[i], -(int)((e / 8 + i * 12) % 36));
    g_translate_x(kPot, ((e / 80) & 1) ? 2 : -2);
    if (e > 2000) {
      steamT0 = 0;
      int rec = recSel;
      bool burnt = false;
      kitchen_cook(rec, false, &burnt);
      studio_ui_refresh();
      ov_open_cooking(rec, burnt);
    }
  }
  if (k == OV_COOKING) {
    if (!cookBurnt) for (int i = 0; i < 4; i++) g_img_opa(cSpark[i], ((ms / 300 + i) % 3) ? LV_OPA_COVER : 70);
    if (ms - ov_t0() > (cookBurnt ? 4500u : 3500u)) ov_open_kitchen();
  }
}
