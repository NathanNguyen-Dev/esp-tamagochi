// Mini-games for the 320x240 touch screen: Carrot Catch (drag the basket), Karaoke (tap in the green zone),
// Apple Tree (tap the tree or press BOOT -- the CYD has no motion sensor). Result card applies the rewards.
#include "ui.h"
#include "pet.h"
#include "sound.h"

static int game = 0;
static lv_obj_t *root, *timeBar, *scoreLbl;
static int score = 0;
static uint32_t gT0 = 0, gLen = 0;
static bool ended = false;

static lv_obj_t *game_scene(OvKind k, uint32_t barCol) {
  root = ov_begin(k, 255);
  mk_rect(root, 0, 0, SCR_W, SCR_H, 0, C_SKY);
  mk_rect(root, -60, 176, 440, 160, 140, C_HILL);
  timeBar = mk_bar(root, 4, 4, SCR_W - 8, 8, barCol);
  lv_bar_set_value(timeBar, 100, LV_ANIM_OFF);
  score = 0;
  ended = false;
  gT0 = millis();
  return root;
}

static void score_pill(const lv_img_dsc_t *ic, int cx) {
  lv_obj_t *p = mk_rect(root, cx - 46, 16, 92, 28, 14, C_PAPER, 2);
  lv_obj_t *r = mk_row(p, 4);
  lv_obj_center(r);
  row_img(r, ic);
  scoreLbl = row_lbl(r, F_M16, C_INK, "x 0");
}
static void score_set() {
  char b[12];
  snprintf(b, sizeof(b), "x %d", score);
  set_text(scoreLbl, b);
}

static void finish() {
  if (ended) return;
  ended = true;
  sound_play(SND_GAME_END);
  ov_open_result(game, score < 0 ? 0 : score);
}

// ================================================================== A. Carrot Catch (30 s)
struct Faller { lv_obj_t *o; float y; float v; bool bug; bool live; bool lucky; };
static Faller fall[4];
static lv_obj_t *basket;
static int basketX = SCR_W / 2;
static uint32_t nextSpawn = 0;
#define BASKET_Y 204

static void catch_drag(lv_event_t *e) {
  lv_point_t p;
  lv_indev_get_point(lv_indev_get_act(), &p);
  basketX = constrain(p.x, 34, SCR_W - 34);
  lv_obj_set_x(basket, basketX - 30);
}

static void catch_open() {
  game_scene(OV_CATCH, C_ORANGE);
  score_pill(&spr_it_carrot, SCR_W / 2);
  mk_label(root, F_M12, C_INK, "Drag to move the basket", SCR_W / 2, 56, 260);
  basket = mk_img(root, &spr_gm_basket, SCR_W / 2, BASKET_Y);
  basketX = SCR_W / 2;
  for (auto &f : fall) {
    f.o = lv_img_create(root);
    lv_img_set_src(f.o, &spr_it_carrot);
    lv_obj_add_flag(f.o, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(f.o, LV_OBJ_FLAG_CLICKABLE);
    f.live = false;
  }
  lv_obj_add_event_cb(root, catch_drag, LV_EVENT_PRESSING, NULL);
  lv_obj_add_event_cb(root, catch_drag, LV_EVENT_PRESSED, NULL);
  gLen = 30000;
  nextSpawn = millis() + 500;
}

static void catch_tick(uint32_t ms, float dt) {
  float el = (ms - gT0) / 1000.0f;
  if (ms >= nextSpawn) {
    nextSpawn = ms + 700 - (uint32_t)min(300.0f, el * 10);
    for (auto &f : fall) {
      if (f.live) continue;
      f.live = true;
      f.bug = esp_random() % 5 == 0;
      f.lucky = !f.bug && esp_random() % 7 == 0;   // her lucky four-leaf clover: worth 3
      f.y = 50;
      f.v = 90 + el * 3 + esp_random() % 40;
      lv_img_set_src(f.o, f.bug ? &spr_gm_bug : f.lucky ? &spr_it_clover : &spr_it_carrot);
      lv_obj_set_pos(f.o, 24 + esp_random() % (SCR_W - 64), (int)f.y);
      show(f.o, true);
      break;
    }
  }
  for (auto &f : fall) {
    if (!f.live) continue;
    f.y += f.v * dt;
    lv_obj_set_y(f.o, (int)f.y);
    int fx = lv_obj_get_x(f.o) + 15;
    if (f.y + 24 >= BASKET_Y - 14 && f.y < BASKET_Y && abs(fx - basketX) < 34) {
      f.live = false;
      show(f.o, false);
      if (f.bug) { score = max(0, score - 2); shake_obj(basket); sound_play(SND_MISS); }
      else { score += f.lucky ? 3 : 1; sound_play(f.lucky ? SND_HAPPY : SND_CATCH); lv_obj_t *s = mk_img(root, &spr_ic_sparkle, basketX, BASKET_Y - 24); anim_float_fade(s, 16, 400, 0, true); }
      score_set();
    } else if (f.y > SCR_H) {
      f.live = false;
      show(f.o, false);
    }
  }
}

// ================================================================== B. Karaoke (5 rounds): hit the note
// She is a karaoke streamer: the needle is her pitch, the green zone is the note. Fans tip cupcakes.
#define MET_X 30
#define MET_W 260
#define MET_Y 170
static lv_obj_t *zone, *needle, *turnip, *pullPet, *pips[5];
static float needleX = 0, needleV = 150;
static int round_ = 0, zoneX = 0, zoneW = 44;
static uint32_t pauseUntil = 0;
static bool waiting = false;

static void pull_new_round() {
  zoneW = 44 - round_ * 6;
  zoneX = 10 + esp_random() % (MET_W - zoneW - 20);
  lv_obj_set_x(zone, zoneX);
  lv_obj_set_width(zone, zoneW);
  needleV = (needleV > 0 ? 1 : -1) * (150 + round_ * 35);
  waiting = false;
}
static void pull_tap(lv_event_t *) {
  if (waiting || ended) return;
  waiting = true;
  bool hit = needleX >= zoneX - 3 && needleX <= zoneX + zoneW + 3;
  g_bg_col(pips[round_], hit ? C_GREEN : C_RED);
  if (hit) {
    score++;
    anim_hop(turnip, 16, 400, 1);
    pet_img_pose(pullPet, PS_CHEER);
    for (int k = 0; k < 3; k++) {   // notes float up from her
      lv_obj_t *nt = mk_img(root, &spr_ic_note, 118 + k * 22, 96 - (k % 2) * 10);   // beside her head
      anim_float_fade(nt, 26, 700, k * 110, true);
    }
    sound_play(SND_HARVEST);
  } else {   // off-key
    shake_obj(turnip, 6);
    pet_img_pose(pullPet, PS_SAD);
    sound_play(SND_MISS);
  }
  score_set();
  round_++;
  pauseUntil = millis() + 900;
}
static void pull_open() {
  game_scene(OV_PULL, C_GREEN);
  score_pill(&spr_ic_note, SCR_W / 2);
  mk_label(root, F_M14, C_INK, "Hit the note: tap on green!", SCR_W / 2, 56, 300);
  pullPet = mk_pet(root, PS_IDLE, 2, 80, 152);
  turnip = mk_img(root, &spr_ic_note, 220, 112);   // the note to hit
  lv_obj_t *met = mk_rect(root, MET_X, MET_Y, MET_W, 22, 11, C_PAPER3, 2);
  zone = mk_rect(met, 0, 0, zoneW, 18, 8, C_GREEN);
  needle = mk_rect(met, 0, -6, 8, 30, 4, C_RED, 2);
  for (int i = 0; i < 5; i++) pips[i] = mk_circle(root, 12, C_PAPER3, SCR_W / 2 - 32 + i * 16, 204, 2);
  lv_obj_add_event_cb(root, pull_tap, LV_EVENT_PRESSED, NULL);
  round_ = 0;
  needleX = 0;
  needleV = 150;
  gLen = 0;
  pull_new_round();
}
static void pull_tick(uint32_t ms, float dt) {
  if (waiting) {
    if (ms >= pauseUntil) {
      if (round_ >= 5) { finish(); return; }
      pet_img_pose(pullPet, PS_IDLE);
      pull_new_round();
    }
    return;
  }
  needleX += needleV * dt;
  if (needleX < 0) { needleX = 0; needleV = -needleV; }
  if (needleX > MET_W - 12) { needleX = MET_W - 12; needleV = -needleV; }
  lv_obj_set_x(needle, (int)needleX);
  lv_bar_set_value(timeBar, 100 - round_ * 20, LV_ANIM_OFF);
}

// ================================================================== C. Apple Tree (15 s)
struct Apple { lv_obj_t *o; float y, v; bool hanging, falling; int hx, hy; };
static Apple apples[5];
static lv_obj_t *tree, *treeBasket;
static uint32_t treeShakeUntil = 0, nextRegrow = 0;
static const int APPLE_XY[5][2] = {{136, 70}, {168, 58}, {190, 82}, {150, 96}, {178, 104}};

static void drop_apples(int n) {
  for (auto &a : apples) {
    if (n <= 0) break;
    if (!a.hanging) continue;
    a.hanging = false;
    a.falling = true;
    a.y = a.hy;
    a.v = 300;
    n--;
  }
  lv_img_set_src(tree, &spr_gm_tree_shake);
  treeShakeUntil = millis() + 120;
  sound_play(SND_SHAKE);
}
static void tree_tap(lv_event_t *) { if (!ended) drop_apples(1); }
static void shake_open() {
  game_scene(OV_SHAKE, C_RED);
  score_pill(&spr_it_apple, 260);
  lv_obj_t *ban = mk_rect(root, 8, 16, 160, 28, 14, C_YELLOW, 2);
  lv_obj_t *bl = lv_label_create(ban);
  lv_obj_set_style_text_font(bl, F_M12, 0);
  lv_label_set_text(bl, "Tap the tree / BOOT!");
  lv_obj_center(bl);
  tree = mk_img(root, &spr_gm_tree, 160, 100);
  lv_obj_add_flag(tree, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(tree, 20);
  lv_obj_add_event_cb(tree, tree_tap, LV_EVENT_PRESSED, NULL);
  treeBasket = mk_img(root, &spr_gm_basket, 160, 208);
  for (int i = 0; i < 5; i++) {
    Apple &a = apples[i];
    a.hx = APPLE_XY[i][0];
    a.hy = APPLE_XY[i][1];
    a.o = mk_img(root, &spr_it_apple, a.hx, a.hy);
    lv_obj_clear_flag(a.o, LV_OBJ_FLAG_CLICKABLE);
    a.hanging = true;
    a.falling = false;
  }
  g_shakeEvent = false;
  gLen = 15000;
  nextRegrow = millis() + 1000;
}
static void shake_tick(uint32_t ms, float dt) {
  if (g_shakeEvent) { g_shakeEvent = false; drop_apples(1 + esp_random() % 2); }
  if (treeShakeUntil && ms > treeShakeUntil) { treeShakeUntil = 0; lv_img_set_src(tree, &spr_gm_tree); }
  for (auto &a : apples) {
    if (!a.falling) continue;
    a.y += a.v * dt;
    lv_obj_set_y(a.o, (int)a.y - 15);
    if (a.y >= 200) {
      a.falling = false;
      show(a.o, false);
      score++;
      score_set();
      sound_play(SND_CATCH);
    }
  }
  if (ms >= nextRegrow) {
    nextRegrow = ms + 1000;
    for (auto &a : apples)
      if (!a.hanging && !a.falling) {
        a.hanging = true;
        lv_obj_set_pos(a.o, a.hx - 15, a.hy - 15);
        show(a.o, true);
        break;
      }
  }
}

// ================================================================== shared
void ov_open_game(int which) {
  game = which;
  if (which == 0) catch_open();
  else if (which == 1) pull_open();
  else shake_open();
}

void ov_games_tick(uint32_t ms) {
  static uint32_t last = 0;
  float dt = last ? (ms - last) / 1000.0f : 0.05f;
  if (dt > 0.1f) dt = 0.1f;
  last = ms;
  if (ended) return;
  if (gLen) {
    uint32_t el = ms - gT0;
    lv_bar_set_value(timeBar, el >= gLen ? 0 : 100 - (int)(el * 100 / gLen), LV_ANIM_OFF);
    if (el >= gLen) { finish(); return; }
  }
  switch (ov_kind()) {
    case OV_CATCH: catch_tick(ms, dt); break;
    case OV_PULL: pull_tick(ms, dt); break;
    case OV_SHAKE: shake_tick(ms, dt); break;
    default: break;
  }
}

// ================================================================== result card
static void again_cb(lv_event_t *) {
  sound_play(SND_TAP);
  const char *why = nullptr;
  if (!pet_can_play(&why)) { ov_close(); home_feedback(why, &spr_ic_sleep, C_BLUE); return; }
  ov_open_game(game);
}
static void done_cb(lv_event_t *) { sound_play(SND_TAP); ov_close(); home_action(ACT_HAPPY); }

void ov_open_result(int g, int n) {
  static const Item CROP[3] = {IT_CARROT, IT_CUPCAKE, IT_APPLE};   // karaoke: fans tip cupcakes
  Item crop = CROP[g % 3];
  int dh = 0, dc = 0;
  pet_game_done(n, crop, &dh, &dc);
  lv_obj_t *r = ov_begin(OV_RESULT, 255);
  mk_rect(r, 0, 0, SCR_W, SCR_H, 0, C_YELLOW);
  lv_obj_t *c = mk_rect(r, 20, 10, 280, 220, 20, C_PAPER, 3);
  lv_obj_t *pe = mk_pet(c, n > 0 ? PS_CHEER : PS_SAD, 2, 140, 98);
  if (n > 0) pet_hold_add(pe, ITEMS[crop].spr, 32, 5);
  if (g % 3 == 1) mk_label(c, F_M20, C_INK, n >= 4 ? "Encore! Encore!" : n >= 2 ? "Nice voice!" : "A bit off-key...", 137, 112, 260);
  else mk_label(c, F_M20, C_INK, n >= 10 ? "Great haul!" : n >= 5 ? "Nice picking!" : "Good try!", 137, 112, 260);
  char b[40];
  snprintf(b, sizeof(b), "You got %d %s%s", n, ITEMS[crop].key, n == 1 ? "" : "s");
  mk_label(c, F_M14, C_DIM, b, 137, 134, 260);
  lv_obj_t *row = mk_row(c, 4);
  lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 146);
  row_img(row, &spr_ic_heart);
  snprintf(b, sizeof(b), "+%d  ", dh);
  row_lbl(row, F_M14, C_PINK, b);
  row_img(row, &spr_ic_coin);
  snprintf(b, sizeof(b), "+%d  ", dc);
  row_lbl(row, F_M14, C_COIN_TXT, b);
  row_img(row, &spr_ic_bolt);
  row_lbl(row, F_M14, C_DIM, "-10");
  mk_btn(c, 22, 172, 110, 36, C_PAPER, "Again", C_INK, again_cb);
  mk_btn(c, 142, 172, 110, 36, C_GREEN, "Done", C_INK, done_cb);
  ended = true;
}
