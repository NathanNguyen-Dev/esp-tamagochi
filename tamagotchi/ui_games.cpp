// Mini-games (DESIGN.md 4.7): Carrot Catch (drag), Turnip Pull (timing tap), Apple Shake (IMU) + result card.
#include "ui.h"
#include "pet.h"
#include "hw.h"
#include "sound.h"
#include <math.h>

extern bool g_shakeEvent;

static int game = 0;       // 0 catch, 1 pull, 2 shake
static int score = 0;
static bool running = false;
static uint32_t gT0 = 0;
static lv_obj_t *ring, *scoreLbl;

static lv_obj_t *timer_ring(lv_obj_t *r, uint32_t col) {
  lv_obj_t *a = lv_arc_create(r);
  lv_obj_remove_style_all(a);
  lv_obj_set_size(a, 438, 438);
  place(a, 233, 233);
  lv_arc_set_rotation(a, 270);
  lv_arc_set_bg_angles(a, 0, 360);
  lv_arc_set_range(a, 0, 1000);
  lv_arc_set_value(a, 1000);
  lv_obj_clear_flag(a, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(a, 9, LV_PART_MAIN);
  lv_obj_set_style_arc_width(a, 9, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(a, COL(C_TRACK), LV_PART_MAIN);
  lv_obj_set_style_arc_color(a, COL(col), LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(a, true, LV_PART_INDICATOR);
  return a;
}

static lv_obj_t *score_pill(lv_obj_t *r, int cx, int cy, int w, int h, const lv_img_dsc_t *icon) {
  lv_obj_t *p = mk_rect(r, cx - w / 2, cy - h / 2, w, h, h / 2, C_PAPER, 2);
  lv_obj_t *row = mk_row(p, 6);
  lv_obj_center(row);
  row_img(row, icon);
  return row_lbl(row, F_M16, C_INK, "x 0");
}

static void set_score(int s) {
  score = s < 0 ? 0 : s;
  char b[12];
  snprintf(b, sizeof(b), "x %d", score);
  set_text(scoreLbl, b);
}

// ================================================================== CATCH
static const uint32_t CATCH_MS = 30000;
struct Faller { lv_obj_t *o; bool alive, bug, lucky; int x; float y, v; };
static Faller fall[3];
static const int SPAWN_Y = 106;  // below the score pill (y 46..78)
static lv_obj_t *basket;
static int basketX = 233;
static uint32_t lastSpawn = 0, lastTickMs = 0;

void games_drag(int x) {
  basketX = constrain(x, 166, 300);  // basket corners (±56, y 388) stay inside the disc
  if (basket) place(basket, basketX, 356);
}

static void catch_press(lv_event_t *) {
  lv_point_t p;
  lv_indev_get_point(lv_indev_get_act(), &p);
  games_drag(p.x);
}

static void open_catch(lv_obj_t *r) {
  scene_img(r, SC_GAME_CATCH);
  ring = timer_ring(r, C_ORANGE);
  scoreLbl = score_pill(r, 233, 62, 120, 32, &spr_it_carrot);
  basketX = 233;
  basket = mk_img(r, &spr_gm_basket, 3, basketX, 356);
  for (auto &f : fall) {
    f.o = mk_img(r, &spr_it_carrot, 2, 233, SPAWN_Y);
    f.alive = false;
    show(f.o, false);
  }
  lv_obj_add_event_cb(r, catch_press, LV_EVENT_PRESSED, NULL);
  lv_obj_add_event_cb(r, catch_press, LV_EVENT_PRESSING, NULL);
  lastSpawn = 0;
}

static void catch_tick(uint32_t ms, uint32_t e) {
  float dt = (ms - lastTickMs) / 1000.0f;
  if (dt > 0.2f) dt = 0.2f;
  float prog = (float)e / CATCH_MS;
  if (ms - lastSpawn >= 700) {
    lastSpawn = ms;
    for (auto &f : fall) {
      if (f.alive) continue;
      f.alive = true;
      f.bug = (esp_random() % 5) == 0;
      f.lucky = !f.bug && (esp_random() % 7) == 0;   // her lucky four-leaf clover: worth 3
      f.x = 166 + esp_random() % 135;
      f.y = SPAWN_Y;
      f.v = 120 + 100 * prog + (esp_random() % 30);
      set_img(f.o, f.bug ? &spr_gm_bug : f.lucky ? &spr_it_clover : &spr_it_carrot, 2);
      place(f.o, f.x, SPAWN_Y);
      g_translate_y(f.o, 0);
      show(f.o, true);
      break;
    }
  }
  for (auto &f : fall) {
    if (!f.alive) continue;
    f.y += f.v * dt;
    g_translate_y(f.o, (int)(f.y - SPAWN_Y));
    if (f.y >= 322 && f.y <= 350 && abs(f.x - basketX) < 60) {
      f.alive = false;
      show(f.o, false);
      if (f.bug) { set_score(score - 2); sound_play(SND_MISS); shake_obj(basket); }
      else {
        set_score(score + (f.lucky ? 3 : 1));
        sound_play(f.lucky ? SND_HAPPY : SND_CATCH);
        for (int k = 0; k < (f.lucky ? 3 : 1); k++) {
          lv_obj_t *s = mk_img(ov_root(), &spr_ic_sparkle, 2, f.x - (f.lucky ? 24 : 0) + k * 24, 320);
          anim_float_fade(s, 0, 16, 400, k * 80, true);
        }
      }
    } else if (f.y > 420) {
      f.alive = false;
      show(f.o, false);
    }
  }
}

// ================================================================== KARAOKE (the timing game: hit the note)
// She is a karaoke streamer: the needle is her pitch, the green zone is the note. Fans tip cupcakes.
static const int PULL_ROUNDS = 5;
static lv_obj_t *needle, *zone, *turnip, *pullPet, *pullHold, *pips[PULL_ROUNDS];
static int round_ = 0, hits = 0, zoneA = 270, zoneW = 20;
static float needleA = 202, needleDir = 1, needleSpeed = 90;
static uint32_t pauseUntil = 0;

static void new_zone() {
  zoneW = max(8, 20 - 3 * round_);
  zoneA = 210 + zoneW / 2 + esp_random() % (120 - zoneW);
  lv_arc_set_angles(zone, zoneA - zoneW / 2, zoneA + zoneW / 2);
  needleSpeed = 90 * (1 + 0.22f * round_);
}

static void pull_tap(lv_event_t *) {
  if (!running || (int32_t)(pauseUntil - millis()) > 0 || round_ >= PULL_ROUNDS) return;
  bool hit = fabsf(needleA - zoneA) <= zoneW / 2.0f + 2;
  g_bg_col(pips[round_], hit ? C_GREEN : C_RED);
  if (hit) {
    hits++;
    anim_hop(turnip, 20, 200, 1);
    pet_img_pose(pullPet, PS_CHEER);
    for (int k = 0; k < 3; k++) {   // notes float up from her
      lv_obj_t *nt = mk_img(ov_root(), &spr_ic_note, 2, 232 + k * 30, 226 - (k % 2) * 16);   // beside her head, clear of the label
      anim_float_fade(nt, 0, 40, 700, k * 110, true);
    }
    sound_play(SND_HARVEST);
  } else {   // off-key
    shake_obj(turnip);
    pet_img_pose(pullPet, PS_SAD);
    sound_play(SND_MISS);
  }
  round_++;
  score = hits;
  pauseUntil = millis() + 900;
}

static void open_pull(lv_obj_t *r) {
  scene_img(r, SC_GAME_CATCH);   // plain sky and hill: the turnip mound of the old Pull scene is gone
  lv_obj_t *track = lv_arc_create(r);
  lv_obj_remove_style_all(track);
  lv_obj_set_size(track, 346, 346);
  place(track, 233, 233);
  lv_arc_set_bg_angles(track, 202, 338);
  lv_obj_set_style_arc_width(track, 18, LV_PART_MAIN);
  lv_obj_set_style_arc_color(track, COL(C_PAPER), LV_PART_MAIN);
  lv_obj_set_style_arc_opa(track, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(track, true, LV_PART_MAIN);
  lv_obj_clear_flag(track, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *meter = lv_arc_create(r);
  lv_obj_remove_style_all(meter);
  lv_obj_set_size(meter, 340, 340);
  place(meter, 233, 233);
  lv_arc_set_bg_angles(meter, 202, 338);
  lv_obj_set_style_arc_width(meter, 12, LV_PART_MAIN);
  lv_obj_set_style_arc_color(meter, COL(C_PAPER3), LV_PART_MAIN);
  lv_obj_set_style_arc_opa(meter, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(meter, true, LV_PART_MAIN);
  lv_obj_clear_flag(meter, LV_OBJ_FLAG_CLICKABLE);
  zone = lv_arc_create(r);
  lv_obj_remove_style_all(zone);
  lv_obj_set_size(zone, 340, 340);
  place(zone, 233, 233);
  lv_arc_set_bg_angles(zone, 0, 360);
  lv_obj_set_style_arc_width(zone, 12, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(zone, COL(C_GREEN), LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(zone, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(zone, true, LV_PART_INDICATOR);
  lv_obj_clear_flag(zone, LV_OBJ_FLAG_CLICKABLE);
  needle = mk_circle(r, 28, C_RED, 233, 66, 3);
  turnip = mk_img(r, &spr_ic_note, 4, 312, 262);   // the note to hit
  pullPet = mk_pet(r, PS_IDLE, 3, 180, 286);
  pullHold = nullptr;
  mk_label(r, F_M20, C_INK, "Hit the note!", 233, 120);
  for (int i = 0; i < PULL_ROUNDS; i++) pips[i] = mk_circle(r, 12, C_PAPER, 233 - 36 + 18 * i, 148, 2);
  scoreLbl = nullptr;
  round_ = hits = 0;
  needleA = 202;
  needleDir = 1;
  pauseUntil = 0;
  new_zone();
  lv_obj_add_event_cb(r, pull_tap, LV_EVENT_PRESSED, NULL);
}

static void pull_tick(uint32_t ms) {
  float dt = (ms - lastTickMs) / 1000.0f;
  if (dt > 0.2f) dt = 0.2f;
  if ((int32_t)(pauseUntil - ms) > 0) return;
  if (pauseUntil) {
    pauseUntil = 0;
    if (round_ >= PULL_ROUNDS) { ov_open_result(1, hits, true); return; }
    pet_img_pose(pullPet, PS_IDLE);
    new_zone();
  }
  needleA += needleDir * needleSpeed * dt;
  if (needleA >= 336) { needleA = 336; needleDir = -1; }
  if (needleA <= 204) { needleA = 204; needleDir = 1; }
  float a = needleA * 0.0174533f;
  place(needle, 233 + (int)lroundf(167 * cosf(a)), 233 + (int)lroundf(167 * sinf(a)));
}

// ================================================================== SHAKE
static const uint32_t SHAKE_MS = 15000;
static const int APPLE_XY[5][2] = {{180, 150}, {270, 120}, {300, 190}, {200, 210}, {236, 168}};
struct Apple { lv_obj_t *o; uint8_t st; float y; uint32_t t; };  // st 0 hanging, 1 falling, 2 gone
static Apple apples[5];
static lv_obj_t *tree;
static uint32_t treeShakeUntil = 0, lastRegrow = 0;
static int halfTaps = 0;

static void drop_apples() {
  int n = 1 + (esp_random() & 1), dropped = 0;
  for (int i = 0; i < 5 && dropped < n; i++) {
    int k = (i + esp_random() % 5) % 5;
    if (apples[k].st == 0) { apples[k].st = 1; apples[k].y = APPLE_XY[k][1]; dropped++; }
  }
  set_img(tree, &spr_gm_tree_shake, 3);
  treeShakeUntil = millis() + 120;
  sound_play(SND_SHAKE);
}

static void tree_tap(lv_event_t *) {
  if (!running) return;
  if (++halfTaps >= 2) { halfTaps = 0; drop_apples(); }
  else { set_img(tree, &spr_gm_tree_shake, 3); treeShakeUntil = millis() + 120; }
}

static void open_shake(lv_obj_t *r) {
  scene_img(r, SC_GAME_SHAKE);
  ring = timer_ring(r, C_RED);
  tree = mk_img(r, &spr_gm_tree, 3, 233, 196);
  lv_obj_add_flag(tree, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(tree, tree_tap, LV_EVENT_PRESSED, NULL);
  for (int i = 0; i < 5; i++) {
    apples[i].o = mk_img(r, &spr_it_apple, 2, APPLE_XY[i][0], APPLE_XY[i][1]);
    apples[i].st = 0;
  }
  mk_img(r, &spr_gm_basket, 2, 233, 356);
  lv_obj_t *ban = mk_rect(r, 233 - 90, 76 - 16, 180, 32, 16, C_YELLOW, 3);  // fits inside the disc at this height
  lv_obj_t *bl = lv_label_create(ban);
  lv_obj_set_style_text_font(bl, F_M14, 0);
  lv_obj_set_style_text_color(bl, COL(C_INK), 0);
  lv_label_set_text(bl, "Shake the board!");
  lv_obj_center(bl);
  scoreLbl = score_pill(r, 233, 410, 96, 28, &spr_it_apple);
  halfTaps = 0;
  lastRegrow = millis();
  g_shakeEvent = false;
}

static void shake_tick(uint32_t ms) {
  float dt = (ms - lastTickMs) / 1000.0f;
  if (dt > 0.2f) dt = 0.2f;
  if (g_shakeEvent) { g_shakeEvent = false; drop_apples(); }
  if (treeShakeUntil && (int32_t)(ms - treeShakeUntil) > 0) { treeShakeUntil = 0; set_img(tree, &spr_gm_tree, 3); }
  for (int i = 0; i < 5; i++) {
    Apple &a = apples[i];
    if (a.st != 1) continue;
    a.y += 300 * dt;
    int x = APPLE_XY[i][0] + (int)((233 - APPLE_XY[i][0]) * min(1.0f, (a.y - APPLE_XY[i][1]) / (340.0f - APPLE_XY[i][1])));
    place(a.o, x, (int)a.y);
    if (a.y >= 340) {
      a.st = 2;
      a.t = ms;
      show(a.o, false);
      set_score(score + 1);
      sound_play(SND_CATCH);
    }
  }
  if (ms - lastRegrow >= 1000) {
    lastRegrow = ms;
    for (int i = 0; i < 5; i++)
      if (apples[i].st == 2) {
        apples[i].st = 0;
        place(apples[i].o, APPLE_XY[i][0], APPLE_XY[i][1]);
        show(apples[i].o, true);
        break;
      }
  }
}

// ================================================================== common
static lv_timer_t *fastT = nullptr;
static void fast_cb(lv_timer_t *) {
  OvKind k = ov_kind();
  if (k != OV_CATCH && k != OV_PULL && k != OV_SHAKE) { lv_timer_del(fastT); fastT = nullptr; return; }
  ov_games_tick(millis());
}

void ov_open_game(int which) {
  game = constrain(which, 0, 2);
  OvKind k = game == 0 ? OV_CATCH : game == 1 ? OV_PULL : OV_SHAKE;
  lv_obj_t *r = ov_begin(k, 255, false);
  ui_goto(TILE_HOME, false);
  ring = nullptr;
  basket = nullptr;
  score = 0;
  if (game == 0) open_catch(r);
  else if (game == 1) open_pull(r);
  else open_shake(r);
  running = true;
  gT0 = lastTickMs = millis();
  if (!fastT) fastT = lv_timer_create(fast_cb, 20, NULL);
}

void ov_game_end_now(int s) {
  if (s < 0) s = score;
  ov_open_result(game, s, true);
}

static void result_again(lv_event_t *) {
  const char *why;
  if (!pet_can_play(&why)) { ov_close(); home_feedback(why, &spr_ic_sleep, C_BLUE); return; }
  sound_play(SND_TAP);
  ov_open_game(game);
}
static int resultN = 0;
static void result_done(lv_event_t *) {
  static const Item CROP[3] = {IT_CARROT, IT_CUPCAKE, IT_APPLE};
  sound_play(SND_TAP);
  ov_close();
  ui_goto(TILE_HOME, false);
  if (resultN <= 0) { home_action(ACT_SAD); return; }   // nothing won: no prize to show off
  g_lastHarvest = CROP[game];                            // she holds up what this game gave
  home_action(ACT_HARVEST);
}

void ov_open_result(int g, int n, bool apply) {
  running = false;
  game = constrain(g, 0, 2);
  lv_obj_t *r = ov_begin(OV_RESULT, 255, true);
  scene_img(r, SC_RESULT);
  static const Item CROP[3] = {IT_CARROT, IT_CUPCAKE, IT_APPLE};   // karaoke: fans tip cupcakes
  Item crop = CROP[game];
  int dh = min(30, 3 * n), dc = n / 3;
  if (apply) pet_game_done(n, crop, &dh, &dc);
  mk_circle(r, 340, C_PAPER, 233, 233, 3);
  resultN = n;
  lv_obj_t *pe = mk_pet(r, n > 0 ? PS_CHEER : PS_SAD, 2, 233, 146);
  if (n > 0) pet_hold_add(pe, 2, ITEMS[crop].spr);
  anim_hop(pe, 10, 180, 2);
  int great = game == 1 ? 4 : 10, nice = game == 1 ? 2 : 5;  // Pull has only 5 rounds
  static const char *TITLE[3][3] = {{"Great haul!", "Nice picking!", "Good try!"},
                                    {"Encore! Encore!", "Nice voice!", "A bit off-key..."},
                                    {"Great haul!", "Nice picking!", "Good try!"}};
  mk_label(r, F_M24, C_INK, TITLE[game][n >= great ? 0 : n >= nice ? 1 : 2], 233, 222);
  char b[40];
  if (game == 0) snprintf(b, sizeof(b), "%d point%s of carrots and clovers", n, n == 1 ? "" : "s");
  else if (game == 1) snprintf(b, sizeof(b), "%d of 5 notes hit", n);
  else snprintf(b, sizeof(b), "%d apple%s shaken down", n, n == 1 ? "" : "s");
  mk_label(r, F_M16, C_DIM, b, 233, 252);
  lv_obj_t *row = mk_row(r, 5);
  place(row, 233, 286);
  row_img(row, ITEMS[crop].spr);
  snprintf(b, sizeof(b), "+%d", n);
  lv_obj_set_style_pad_right(row_lbl(row, F_M16, C_ORANGE, b), 12, 0);
  row_img(row, &spr_ic_heart);
  snprintf(b, sizeof(b), "+%d", dh);
  lv_obj_set_style_pad_right(row_lbl(row, F_M16, C_PINK, b), 12, 0);
  row_img(row, &spr_ic_coin);
  snprintf(b, sizeof(b), "+%d", dc);
  row_lbl(row, F_M16, C_COIN_TXT, b);
  mk_pill_btn(r, 171, 340, 112, 48, C_PAPER, "Again", C_INK, result_again, nullptr, F_M16);
  mk_pill_btn(r, 295, 340, 112, 48, C_GREEN, "Done", C_INK, result_done, nullptr, F_M16);
  sound_play(SND_GAME_END);
}

void ov_games_tick(uint32_t ms) {
  OvKind k = ov_kind();
  if (!running || k == OV_RESULT) return;
  uint32_t e = ms - gT0;
  uint32_t dur = game == 0 ? CATCH_MS : SHAKE_MS;
  if (game != 1) {
    if (e >= dur) { ov_open_result(game, score, true); return; }
    if (ring) {
      int v = 1000 - (int)(e * 1000 / dur);
      if (lv_arc_get_value(ring) != v) lv_arc_set_value(ring, v);
    }
  }
  if (k == OV_CATCH) catch_tick(ms, e);
  else if (k == OV_PULL) pull_tick(ms);
  else if (k == OV_SHAKE) shake_tick(ms);
  lastTickMs = ms;
}
