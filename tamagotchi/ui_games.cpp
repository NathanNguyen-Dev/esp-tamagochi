// Mini-games (DESIGN.md 4.10), one per kind of stream she does: Aim trainer (tap targets), Karaoke (timing tap),
// Gacha (shake the board to crank a capsule machine), Blob Pop (tap groups of 3+) + the result card.
#include "ui.h"
#include "pet.h"
#include "hw.h"
#include "sound.h"
#include <math.h>

extern bool g_shakeEvent;

static int game = 0;       // 0 aim, 1 karaoke, 2 gacha, 3 blob pop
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

// ================================================================== AIM TRAINER (her shooter streams)
static const uint32_t AIM_MS = 20000;
struct Target { lv_obj_t *o, *ring1, *ring2, *clover; bool alive, lucky; int x, y; uint32_t until; };
static Target tg[3];
static lv_obj_t *aimPet;
static uint32_t lastSpawn = 0, lastTickMs = 0, aimPoseUntil = 0;


static void target_hit(lv_event_t *e) {
  Target &t = tg[(int)(intptr_t)lv_event_get_user_data(e)];
  if (!running || !t.alive) return;
  t.alive = false;
  show(t.o, false);
  set_score(score + (t.lucky ? 3 : 1));
  sound_play(t.lucky ? SND_HAPPY : SND_CATCH);
  for (int k = 0; k < (t.lucky ? 3 : 1); k++) {
    lv_obj_t *sp = mk_img(ov_root(), &spr_ic_sparkle, 2, t.x - (t.lucky ? 24 : 0) + k * 24, t.y);
    anim_float_fade(sp, 0, 24, 400, k * 70, true);
  }
  pet_img_pose(aimPet, PS_CHEER);
  aimPoseUntil = millis() + 600;
}

static void open_aim(lv_obj_t *r) {
  scene_img(r, SC_SCREEN);
  ring = timer_ring(r, C_RED);
  scoreLbl = score_pill(r, 233, 62, 120, 32, &spr_ic_target);
  aimPet = mk_pet(r, PS_IDLE, 1, 233, 362, 0, 1);   // small, at the bottom, cheering each hit
  for (int i = 0; i < 3; i++) {
    Target &t = tg[i];
    t.o = mk_circle(r, 68, C_RED, 233, 200, 3);
    t.ring1 = mk_circle(t.o, 40, C_PAPER, 0, 0);
    lv_obj_center(t.ring1);
    t.ring2 = mk_circle(t.o, 16, C_RED, 0, 0);
    lv_obj_center(t.ring2);
    t.clover = lv_img_create(t.o);
    lv_img_set_src(t.clover, sx(&spr_it_clover, 2));
    lv_obj_center(t.clover);
    lv_obj_add_flag(t.o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(t.o, 8);
    lv_obj_add_event_cb(t.o, target_hit, LV_EVENT_PRESSED, (void *)(intptr_t)i);
    t.alive = false;
    show(t.o, false);
  }
  lastSpawn = 0;
  aimPoseUntil = 0;
}

static void aim_tick(uint32_t ms, uint32_t e) {
  float prog = (float)e / AIM_MS;
  if (aimPoseUntil && (int32_t)(ms - aimPoseUntil) > 0) { aimPoseUntil = 0; pet_img_pose(aimPet, PS_IDLE); }
  for (auto &t : tg)
    if (t.alive && (int32_t)(ms - t.until) > 0) { t.alive = false; show(t.o, false); }   // too slow: it is gone
  if (ms - lastSpawn < (uint32_t)(560 - 220 * prog)) return;
  lastSpawn = ms;
  for (auto &t : tg) {
    if (t.alive) continue;
    int x = 233, y = 200;
    for (int tries = 0; tries < 10; tries++) {   // inside the disc, clear of the score pill, of her and of the others
      x = 104 + esp_random() % 259;
      y = 128 + esp_random() % 150;
      bool clash = false;
      for (auto &o : tg) if (o.alive && abs(o.x - x) < 84 && abs(o.y - y) < 84) clash = true;
      if (!clash) break;
    }
    t.x = x; t.y = y;
    t.lucky = (esp_random() % 8) == 0;   // her lucky clover: worth 3
    t.alive = true;
    t.until = ms + (uint32_t)(1500 - 650 * prog);
    g_bg_col(t.o, t.lucky ? C_GREEN : C_RED);
    show(t.ring1, !t.lucky);
    show(t.ring2, !t.lucky);
    show(t.clover, t.lucky);
    place(t.o, x, y);
    show(t.o, true);
    anim_pop(t.o, 0);
    break;
  }
}

// ================================================================== KARAOKE (the timing game: hit the note)
// She is a karaoke streamer: the needle is her pitch, the green zone is the note. Fans tip cupcakes.
static const int PULL_ROUNDS = 5;
static lv_obj_t *needle, *zone, *noteImg, *pullPet, *pullHold, *pips[PULL_ROUNDS];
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
    anim_hop(noteImg, 20, 200, 1);
    pet_img_pose(pullPet, PS_CHEER);
    for (int k = 0; k < 3; k++) {   // notes float up from her
      lv_obj_t *nt = mk_img(ov_root(), &spr_ic_note, 2, 232 + k * 30, 226 - (k % 2) * 16);   // beside her head, clear of the label
      anim_float_fade(nt, 0, 40, 700, k * 110, true);
    }
    sound_play(SND_PRIZE);
  } else {   // off-key
    shake_obj(noteImg);
    pet_img_pose(pullPet, PS_SAD);
    sound_play(SND_MISS);
  }
  round_++;
  score = hits;
  pauseUntil = millis() + 900;
}

static void open_pull(lv_obj_t *r) {
  scene_img(r, SC_SCREEN);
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
  noteImg = mk_img(r, &spr_ic_note, 4, 312, 262);   // the note to hit
  pullPet = mk_pet(r, PS_IDLE, 3, 180, 286);
  pullHold = nullptr;
  mk_label(r, F_M20, C_PAPER, "Hit the note!", 233, 120);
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

// ================================================================== GACHA (shake the board to crank the machine)
static const uint32_t GACHA_MS = 20000;
static const int CRANKS = 6;
static lv_obj_t *gDome, *gKnobBar, *gPips[CRANKS], *gCap, *gBanner;
static int cranks = 0, gachaTier = -1;
static Item gachaItem = IT_N;
static uint32_t gachaDoneAt = 0;

static Item gacha_pick(int tier) {
  static const Item COMMON[3] = {IT_CUPCAKE, IT_ROLL, IT_BERRYCUP}, RARE[2] = {IT_CHOCCAKE, IT_BLUECAKE};
  return tier >= 2 ? IT_TIRAMISU : tier == 1 ? RARE[esp_random() % 2] : COMMON[esp_random() % 3];
}

static void crank() {
  if (!running || cranks >= CRANKS) return;
  cranks++;
  g_bg_col(gPips[cranks - 1], C_GREEN);
  bool up = cranks & 1;
  lv_obj_set_size(gKnobBar, up ? 12 : 44, up ? 44 : 12);
  lv_obj_center(gKnobBar);
  shake_obj(gDome, 5);
  sound_play(SND_SHAKE);
  if (cranks < CRANKS) return;
  uint32_t roll = esp_random() % 100;
  gachaTier = roll < 10 ? 2 : roll < 40 ? 1 : 0;   // 10% super rare, 30% rare, 60% common
  gachaItem = gacha_pick(gachaTier);
  static const uint32_t TIER_COL[3] = {C_BLUE, C_PINK, C_YELLOW};
  static const char *TIER_TXT[3] = {"A capsule!", "Rare capsule!", "SUPER RARE!!"};
  g_bg_col(gCap, TIER_COL[gachaTier]);
  show(gCap, true);
  anim_hop(gCap, 16, 200, 3);
  set_text(gBanner, TIER_TXT[gachaTier]);
  for (int k = 0; k <= gachaTier; k++) {
    lv_obj_t *sp = mk_img(ov_root(), &spr_ic_sparkle, 2, 196 + k * 37, 330);
    anim_float_fade(sp, 0, 30, 700, k * 120, true);
  }
  sound_play(SND_HAPPY);
  gachaDoneAt = millis() + 1600;
}

static void open_gacha(lv_obj_t *r) {
  scene_img(r, SC_SCREEN);
  ring = timer_ring(r, C_PINK);
  lv_obj_t *ban = mk_rect(r, 233 - 96, 70 - 16, 192, 32, 16, C_YELLOW, 3);
  gBanner = lv_label_create(ban);
  lv_obj_set_style_text_font(gBanner, F_M14, 0);
  lv_obj_set_style_text_color(gBanner, COL(C_INK), 0);
  lv_label_set_text(gBanner, "Shake to crank!");
  lv_obj_center(gBanner);
  // the machine: red body, glass dome full of capsules, knob and chute
  lv_obj_t *body = mk_rect(r, 233 - 84, 236, 168, 136, 22, C_RED, 4);
  gDome = mk_circle(r, 176, C_PAPER, 233, 184, 4);
  static const int CAPS[9][2] = {{-44, 28}, {-14, 40}, {18, 36}, {46, 22}, {-30, -2}, {4, 6}, {34, -10}, {-10, -30}, {20, -40}};
  static const uint32_t CCOL[4] = {C_BLUE, C_PINK, C_YELLOW, C_GREEN};
  for (int i = 0; i < 9; i++) {
    lv_obj_t *c = mk_circle(gDome, 34, CCOL[i % 4], 0, 0, 2);
    lv_obj_align(c, LV_ALIGN_CENTER, CAPS[i][0], CAPS[i][1] + 14);
  }
  lv_obj_t *knob = mk_circle(body, 60, C_PAPER, 0, 0, 3);
  lv_obj_align(knob, LV_ALIGN_CENTER, 0, 16);
  gKnobBar = mk_rect(knob, 0, 0, 44, 12, 6, C_INK);
  lv_obj_center(gKnobBar);
  lv_obj_add_flag(body, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(gDome, LV_OBJ_FLAG_CLICKABLE);
  auto tap = [](lv_event_t *) { crank(); };   // a tap also cranks (boards without a motion sensor)
  lv_obj_add_event_cb(body, tap, LV_EVENT_PRESSED, NULL);
  lv_obj_add_event_cb(gDome, tap, LV_EVENT_PRESSED, NULL);
  mk_rect(r, 233 - 34, 372, 68, 24, 8, C_TRACK, 3);   // chute
  gCap = mk_circle(r, 44, C_BLUE, 233, 384, 3);
  show(gCap, false);
  for (int i = 0; i < CRANKS; i++) gPips[i] = mk_circle(r, 14, C_PAPER, 233 - 55 + 22 * i, 420, 2);
  scoreLbl = nullptr;
  cranks = 0;
  gachaTier = -1;
  gachaItem = IT_N;
  gachaDoneAt = 0;
  g_shakeEvent = false;
}

static void gacha_tick(uint32_t ms) {
  if (g_shakeEvent) { g_shakeEvent = false; crank(); }
  if (gachaDoneAt && (int32_t)(ms - gachaDoneAt) > 0) { gachaDoneAt = 0; ov_open_result(2, gachaTier, true); }
}

// ================================================================== BLOB POP (her puzzle streams)
// Tap a group of 3 or more touching blobs of one colour to pop it; the rest fall and new ones drop in.
static const int PZ = 6, PZ_CELL = 46, PZ_X0 = 233 - PZ * PZ_CELL / 2 + PZ_CELL / 2, PZ_Y0 = 141, PZ_MOVES = 12;
static const uint32_t PZ_COL[4] = {C_PINK, C_BLUE, C_YELLOW, C_GREEN};
static uint8_t pz[PZ][PZ];          // [column][row], row 0 at the top
static lv_obj_t *pzObj[PZ][PZ], *pzMovesLbl;
static int pzMoves = 0;
static uint32_t pzEndAt = 0;

static int pz_group(int c0, int r0, uint64_t *mask) {
  uint64_t m = 0;
  int8_t stack[PZ * PZ * 2];
  int sp = 0, n = 0;
  uint8_t col = pz[c0][r0];
  stack[sp++] = c0; stack[sp++] = r0;
  m |= 1ULL << (c0 * PZ + r0);
  while (sp) {
    int r = stack[--sp], c = stack[--sp];
    n++;
    static const int8_t D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (auto &d : D) {
      int c2 = c + d[0], r2 = r + d[1];
      if (c2 < 0 || c2 >= PZ || r2 < 0 || r2 >= PZ || pz[c2][r2] != col) continue;
      uint64_t bit = 1ULL << (c2 * PZ + r2);
      if (m & bit) continue;
      m |= bit;
      stack[sp++] = c2; stack[sp++] = r2;
    }
  }
  if (mask) *mask = m;
  return n;
}
static bool pz_any() {
  for (int c = 0; c < PZ; c++) for (int r = 0; r < PZ; r++) if (pz_group(c, r, nullptr) >= 3) return true;
  return false;
}
static void pz_draw() {
  for (int c = 0; c < PZ; c++) for (int r = 0; r < PZ; r++) g_bg_col(pzObj[c][r], PZ_COL[pz[c][r]]);
  char b[20];
  snprintf(b, sizeof(b), "%d tap%s left", pzMoves, pzMoves == 1 ? "" : "s");
  set_text(pzMovesLbl, b);
}
static void pz_shuffle() {
  do { for (int c = 0; c < PZ; c++) for (int r = 0; r < PZ; r++) pz[c][r] = esp_random() % 4; } while (!pz_any());
}

static void pz_tap(lv_event_t *e) {
  int idx = (int)(intptr_t)lv_event_get_user_data(e), c0 = idx / PZ, r0 = idx % PZ;
  if (!running || pzMoves <= 0) return;
  uint64_t m;
  int n = pz_group(c0, r0, &m);
  if (n < 3) { shake_obj(pzObj[c0][r0], 3); sound_play(SND_MISS); return; }
  for (int c = 0; c < PZ; c++) {   // survivors fall to the bottom, new blobs drop in on top
    int w = PZ - 1;
    for (int r = PZ - 1; r >= 0; r--)
      if (!(m & (1ULL << (c * PZ + r)))) pz[c][w--] = pz[c][r];
    for (; w >= 0; w--) {
      pz[c][w] = esp_random() % 4;
      anim_pop(pzObj[c][w], 0);
    }
  }
  set_score(score + n + (n - 3));   // bigger groups score extra
  pzMoves--;
  if (pzMoves > 0 && !pz_any()) pz_shuffle();
  pz_draw();
  for (int k = 0; k < (n >= 6 ? 3 : 1); k++) {
    lv_obj_t *sp = mk_img(ov_root(), &spr_ic_sparkle, 2, PZ_X0 + c0 * PZ_CELL - (n >= 6 ? 24 : 0) + k * 24, PZ_Y0 + r0 * PZ_CELL);
    anim_float_fade(sp, 0, 24, 450, k * 70, true);
  }
  sound_play(n >= 6 ? SND_HAPPY : SND_CATCH);
  if (pzMoves <= 0) pzEndAt = millis() + 800;
}

static void open_puzzle(lv_obj_t *r) {
  scene_img(r, SC_SCREEN_FLAT);   // no floor line here: it would run through the bottom row of blobs
  scoreLbl = score_pill(r, 233, 68, 120, 32, &spr_ic_blob);
  pzMovesLbl = mk_label(r, F_M12, C_PAPER, "", 233, 100);
  pzMoves = PZ_MOVES;
  pzEndAt = 0;
  pz_shuffle();
  for (int c = 0; c < PZ; c++)
    for (int rr = 0; rr < PZ; rr++) {
      lv_obj_t *o = mk_circle(r, 40, C_PINK, PZ_X0 + c * PZ_CELL, PZ_Y0 + rr * PZ_CELL, 3);
      for (int k = 0; k < 2; k++) {   // two dot eyes
        lv_obj_t *eye = mk_circle(o, 6, C_INK, 0, 0);
        lv_obj_align(eye, LV_ALIGN_CENTER, k ? 7 : -7, -3);
      }
      lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_event_cb(o, pz_tap, LV_EVENT_PRESSED, (void *)(intptr_t)(c * PZ + rr));
      pzObj[c][rr] = o;
    }
  pz_draw();
}

static void puzzle_tick(uint32_t ms) {
  if (pzEndAt && (int32_t)(ms - pzEndAt) > 0) { pzEndAt = 0; ov_open_result(3, score, true); }
}

// ================================================================== common
static bool is_game(OvKind k) { return k == OV_AIM || k == OV_KARAOKE || k == OV_GACHA || k == OV_PUZZLE; }
static lv_timer_t *fastT = nullptr;
static void fast_cb(lv_timer_t *) {
  if (!is_game(ov_kind())) { lv_timer_del(fastT); fastT = nullptr; return; }
  ov_games_tick(millis());
}

void ov_open_game(int which) {
  game = constrain(which, 0, 3);
  static const OvKind KIND[4] = {OV_AIM, OV_KARAOKE, OV_GACHA, OV_PUZZLE};
  lv_obj_t *r = ov_begin(KIND[game], 255, false);
  ui_goto(TILE_HOME, false);
  ring = nullptr;
  score = 0;
  if (game == 0) open_aim(r);
  else if (game == 1) open_pull(r);
  else if (game == 2) open_gacha(r);
  else open_puzzle(r);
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
static bool resultWon = false;
static Item resultPrize = IT_N;
static void result_done(lv_event_t *) {
  sound_play(SND_TAP);
  ov_close();
  ui_goto(TILE_HOME, false);
  if (!resultWon) { home_action(ACT_SAD); return; }   // nothing won: no prize to show off
  if (resultPrize < IT_N) { g_lastPrize = resultPrize; home_action(ACT_PRIZE); }   // she holds up the prize
  else home_action(ACT_HAPPY);
}

// n: aim = targets hit, karaoke = notes hit (0-5), gacha = capsule tier (0-2, -1 = ran out of time), blob pop = points
void ov_open_result(int g, int n, bool apply) {
  bool rolled = running && g == 2 && gachaItem < IT_N;   // came straight from a real pull
  running = false;
  game = constrain(g, 0, 3);
  lv_obj_t *r = ov_begin(OV_RESULT, 255, true);
  scene_img(r, SC_RESULT);
  Item prize = IT_N;
  int cnt = 0, dh = 0, dc = 0, rank = 2;   // rank 0 great, 1 nice, 2 try again
  char sub[40];
  switch (game) {
    case 0:
      dh = min(30, 2 * n); dc = n / 2; rank = n >= 18 ? 0 : n >= 9 ? 1 : 2;
      snprintf(sub, sizeof(sub), "%d target%s hit", n, n == 1 ? "" : "s");
      break;
    case 1:
      prize = IT_CUPCAKE; cnt = n; dh = min(30, 3 * n); dc = n / 3; rank = n >= 4 ? 0 : n >= 2 ? 1 : 2;   // fans tip cupcakes
      snprintf(sub, sizeof(sub), "%d of 5 notes hit", n);
      break;
    case 2:
      if (n >= 0) {
        n = min(n, 2);
        prize = rolled ? gachaItem : gacha_pick(n);
        cnt = 1; dh = 8 + 6 * n; dc = n == 2 ? 10 : 0; rank = 2 - n;
        snprintf(sub, sizeof(sub), "You pulled a %s", ITEMS[prize].name);
      } else snprintf(sub, sizeof(sub), "The capsule got stuck");
      break;
    default:
      prize = IT_BERRYCUP; cnt = n / 15; dh = min(30, n / 2); dc = n / 8; rank = n >= 50 ? 0 : n >= 30 ? 1 : 2;
      snprintf(sub, sizeof(sub), "%d point%s from popped blobs", n, n == 1 ? "" : "s");
      break;
  }
  if (cnt <= 0) prize = IT_N;
  static const char *GAME_NAME[4] = {"Aim", "Karaoke", "Gacha", "Blob Pop"};
  resultWon = game == 2 ? n >= 0 : n > 0;
  int fans = !resultWon ? 0 : rank == 0 ? 5 : rank == 1 ? 3 : 1;   // a good game is a clip that brings viewers
  if (apply) pet_game_done(GAME_NAME[game], max(n, 0), prize, cnt, dh, dc, fans);
  gachaItem = IT_N;
  mk_circle(r, 340, C_PAPER, 233, 233, 3);
  resultPrize = prize;
  // a weak round is no reason to cheer (a gacha capsule always is)
  lv_obj_t *pe = mk_pet(r, !resultWon ? PS_SAD : (rank == 2 && game != 2) ? PS_IDLE : PS_CHEER, 2, 233, 146);
  if (prize < IT_N) pet_hold_add(pe, 2, ITEMS[prize].spr);
  anim_hop(pe, 10, 180, 2);
  static const char *TITLE[4][3] = {{"Headshot queen!", "Nice aim!", "Whiffed..."},
                                    {"Encore! Encore!", "Nice voice!", "A bit off-key..."},
                                    {"SUPER RARE!!", "Rare pull!", "Got a capsule!"},
                                    {"Big combo!", "Nice popping!", "Good try!"}};
  mk_label(r, F_M24, C_INK, game == 2 && n < 0 ? "Out of time..." : TITLE[game][rank], 233, 222);
  mk_label(r, F_M16, C_DIM, sub, 233, 252);
  char b[24];
  lv_obj_t *row = mk_row(r, 5);
  place(row, 233, 286);
  if (prize < IT_N) {
    row_img(row, ITEMS[prize].spr);
    snprintf(b, sizeof(b), "+%d", cnt);
    lv_obj_set_style_pad_right(row_lbl(row, F_M16, C_ORANGE, b), 12, 0);
  }
  row_img(row, &spr_ic_heart);
  snprintf(b, sizeof(b), "+%d fan%s", fans, fans == 1 ? "" : "s");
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
  if (!running || !is_game(k)) return;
  uint32_t e = ms - gT0;
  if (game == 0 || game == 2) {   // the timed games
    uint32_t dur = game == 0 ? AIM_MS : GACHA_MS;
    if (e >= dur && !(game == 2 && cranks >= CRANKS)) { ov_open_result(game, game == 0 ? score : -1, true); return; }
    if (ring) {
      int v = 1000 - (int)(min(e, dur) * 1000 / dur);
      if (lv_arc_get_value(ring) != v) lv_arc_set_value(ring, v);
    }
  }
  if (k == OV_AIM) aim_tick(ms, e);
  else if (k == OV_KARAOKE) pull_tick(ms);
  else if (k == OV_GACHA) gacha_tick(ms);
  else puzzle_tick(ms);
  lastTickMs = ms;
}
