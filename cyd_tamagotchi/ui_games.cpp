// Mini-games for the 320x240 touch screen, one per kind of stream she does: Aim trainer (tap targets), Karaoke (tap in
// the green zone), Gacha (tap the machine or press BOOT: the CYD has no motion sensor), Blob Pop (tap groups of 3+).
// They play "inside her monitor": a dark navy backdrop with light text. The result card applies the rewards:
// a good game is a clip that brings a few fans.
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
  mk_rect(root, 0, 0, SCR_W, SCR_H, 0, C_NAVY);
  mk_rect(root, 0, 182, SCR_W, SCR_H - 182, 0, C_NAVY2);   // the floor of the screen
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

static void finish_n(int n) {
  if (ended) return;
  ended = true;
  sound_play(SND_GAME_END);
  ov_open_result(game, n);
}
static void finish() { finish_n(score < 0 ? 0 : score); }

// ================================================================== A. Aim trainer (20 s): her shooter streams
struct Target { lv_obj_t *o, *ring1, *ring2, *clover; bool alive, lucky; int x, y; uint32_t until; };
static Target tg[3];
static uint32_t nextSpawn = 0;
#define TG_D 48

static void target_hit(lv_event_t *e) {
  Target &t = tg[ud_int(e)];
  if (ended || !t.alive) return;
  t.alive = false;
  show(t.o, false);
  score += t.lucky ? 3 : 1;
  score_set();
  sound_play(t.lucky ? SND_HAPPY : SND_CATCH);
  lv_obj_t *sp = mk_img(root, &spr_ic_sparkle, t.x, t.y);
  lv_obj_clear_flag(sp, LV_OBJ_FLAG_CLICKABLE);
  anim_float_fade(sp, 18, 400, 0, true);
}

static void aim_open() {
  game_scene(OV_AIM, C_RED);
  score_pill(&spr_ic_target, SCR_W / 2);
  for (int i = 0; i < 3; i++) {
    Target &t = tg[i];
    t.o = mk_circle(root, TG_D, C_RED, 160, 120, 3);
    t.ring1 = mk_circle(t.o, 26, C_PAPER, 0, 0);
    lv_obj_center(t.ring1);
    t.ring2 = mk_circle(t.o, 10, C_RED, 0, 0);
    lv_obj_center(t.ring2);
    t.clover = lv_img_create(t.o);
    lv_img_set_src(t.clover, &spr_it_clover);
    lv_obj_center(t.clover);
    lv_obj_add_flag(t.o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(t.o, 8);
    lv_obj_add_event_cb(t.o, target_hit, LV_EVENT_PRESSED, (void *)(uintptr_t)i);
    t.alive = false;
    show(t.o, false);
  }
  gLen = 20000;
  nextSpawn = millis() + 400;
}

static void aim_tick(uint32_t ms, float) {
  float prog = (float)(ms - gT0) / gLen;
  for (auto &t : tg)
    if (t.alive && ms > t.until) { t.alive = false; show(t.o, false); }   // too slow: it is gone
  if (ms < nextSpawn) return;
  nextSpawn = ms + (uint32_t)(560 - 220 * prog);
  for (auto &t : tg) {
    if (t.alive) continue;
    int x = 160, y = 120;
    for (int tries = 0; tries < 10; tries++) {
      x = 34 + esp_random() % 252;
      y = 76 + esp_random() % 130;
      bool clash = false;
      for (auto &o : tg) if (o.alive && abs(o.x - x) < 60 && abs(o.y - y) < 60) clash = true;
      if (!clash) break;
    }
    t.x = x; t.y = y;
    t.lucky = esp_random() % 8 == 0;   // her lucky clover: worth 3
    t.alive = true;
    t.until = ms + (uint32_t)(1500 - 650 * prog);
    g_bg_col(t.o, t.lucky ? C_GREEN : C_RED);
    show(t.ring1, !t.lucky);
    show(t.ring2, !t.lucky);
    show(t.clover, t.lucky);
    lv_obj_set_pos(t.o, x - TG_D / 2, y - TG_D / 2);
    show(t.o, true);
    break;
  }
}

// ================================================================== B. Karaoke (5 rounds): hit the note
// She is a karaoke streamer: the needle is her pitch, the green zone is the note. Fans tip cupcakes.
#define MET_X 30
#define MET_W 260
#define MET_Y 170
static lv_obj_t *zone, *needle, *noteImg, *pullPet, *pips[5];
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
    anim_hop(noteImg, 16, 400, 1);
    pet_img_pose(pullPet, PS_CHEER);
    for (int k = 0; k < 3; k++) {   // notes float up from her
      lv_obj_t *nt = mk_img(root, &spr_ic_note, 118 + k * 22, 96 - (k % 2) * 10);   // beside her head
      anim_float_fade(nt, 26, 700, k * 110, true);
    }
    sound_play(SND_PRIZE);
  } else {   // off-key
    shake_obj(noteImg, 6);
    pet_img_pose(pullPet, PS_SAD);
    sound_play(SND_MISS);
  }
  score_set();
  round_++;
  pauseUntil = millis() + 900;
}
static void pull_open() {
  game_scene(OV_KARAOKE, C_GREEN);
  score_pill(&spr_ic_note, SCR_W / 2);
  mk_label(root, F_M14, C_PAPER, "Hit the note: tap on green!", SCR_W / 2, 56, 300);
  pullPet = mk_pet(root, PS_IDLE, 2, 80, 152);
  noteImg = mk_img(root, &spr_ic_note, 220, 112);   // the note to hit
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

// ================================================================== C. Gacha (20 s): crank the capsule machine
#define CRANKS 6
static lv_obj_t *gDome, *gKnobBar, *gPips[CRANKS], *gCap, *gBanner;
static int cranks = 0, gachaTier = -1;
static Item gachaItem = IT_N;
static uint32_t gachaDoneAt = 0;

static Item gacha_pick(int tier) {
  static const Item COMMON[3] = {IT_CUPCAKE, IT_ROLL, IT_BERRYCUP}, RARE[2] = {IT_CHOCCAKE, IT_BLUECAKE};
  return tier >= 2 ? IT_TIRAMISU : tier == 1 ? RARE[esp_random() % 2] : COMMON[esp_random() % 3];
}
static void crank() {
  if (ended || cranks >= CRANKS) return;
  cranks++;
  g_bg_col(gPips[cranks - 1], C_GREEN);
  bool up = cranks & 1;
  lv_obj_set_size(gKnobBar, up ? 8 : 26, up ? 26 : 8);
  lv_obj_center(gKnobBar);
  shake_obj(gDome, 4);
  sound_play(SND_SHAKE);
  if (cranks < CRANKS) return;
  uint32_t roll = esp_random() % 100;
  gachaTier = roll < 10 ? 2 : roll < 40 ? 1 : 0;   // 10% super rare, 30% rare, 60% common
  gachaItem = gacha_pick(gachaTier);
  static const uint32_t TIER_COL[3] = {C_BLUE, C_PINK, C_YELLOW};
  static const char *const TIER_TXT[3] = {"A capsule!", "Rare capsule!", "SUPER RARE!!"};
  g_bg_col(gCap, TIER_COL[gachaTier]);
  show(gCap, true);
  anim_hop(gCap, 10, 200, 3);
  set_text(gBanner, TIER_TXT[gachaTier]);
  sound_play(SND_HAPPY);
  gachaDoneAt = millis() + 1600;
}
static void crank_cb(lv_event_t *) { crank(); }
static void gacha_open() {
  game_scene(OV_GACHA, C_PINK);
  lv_obj_t *ban = mk_rect(root, 8, 18, 150, 26, 13, C_YELLOW, 2);
  gBanner = lv_label_create(ban);
  lv_obj_set_style_text_font(gBanner, F_M12, 0);
  lv_label_set_text(gBanner, "Tap it or press BOOT!");
  lv_obj_center(gBanner);
  lv_obj_t *body = mk_rect(root, 110, 128, 100, 82, 14, C_RED, 3);
  gDome = mk_circle(root, 112, C_PAPER, 160, 96, 3);
  static const int CAPS[9][2] = {{-28, 18}, {-9, 26}, {12, 23}, {30, 14}, {-19, -1}, {3, 4}, {22, -6}, {-6, -19}, {13, -26}};
  static const uint32_t CCOL[4] = {C_BLUE, C_PINK, C_YELLOW, C_GREEN};
  for (int i = 0; i < 9; i++) {
    lv_obj_t *c = mk_circle(gDome, 22, CCOL[i % 4], 0, 0, 2);
    lv_obj_align(c, LV_ALIGN_CENTER, CAPS[i][0], CAPS[i][1] + 9);
  }
  lv_obj_t *knob = mk_circle(body, 36, C_PAPER, 0, 0, 2);
  lv_obj_align(knob, LV_ALIGN_CENTER, 0, 12);
  gKnobBar = mk_rect(knob, 0, 0, 26, 8, 4, C_INK);
  lv_obj_center(gKnobBar);
  lv_obj_add_flag(body, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(gDome, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(body, crank_cb, LV_EVENT_PRESSED, NULL);
  lv_obj_add_event_cb(gDome, crank_cb, LV_EVENT_PRESSED, NULL);
  mk_rect(root, 138, 208, 44, 16, 6, C_MUTE, 2);   // chute
  gCap = mk_circle(root, 28, C_BLUE, 160, 218, 2);
  show(gCap, false);
  for (int i = 0; i < CRANKS; i++) gPips[i] = mk_circle(root, 12, C_PAPER, 240 + (i % 3) * 20, 150 + (i / 3) * 20, 2);
  mk_label(root, F_M12, C_PAPER, "cranks", 260, 190, 80);
  scoreLbl = nullptr;
  cranks = 0;
  gachaTier = -1;
  gachaItem = IT_N;
  gachaDoneAt = 0;
  g_shakeEvent = false;
  gLen = 20000;
}
static void gacha_tick(uint32_t ms, float) {
  if (g_shakeEvent) { g_shakeEvent = false; crank(); }
  if (gachaDoneAt && ms > gachaDoneAt) { gachaDoneAt = 0; finish_n(gachaTier); }
}

// ================================================================== D. Blob Pop (12 taps): her puzzle streams
// Tap a group of 3 or more touching blobs of one colour to pop it; the rest fall and new ones drop in.
#define PZC 7
#define PZR 5
#define PZ_CELL 36
#define PZ_X0 (SCR_W / 2 - PZC * PZ_CELL / 2 + PZ_CELL / 2)
#define PZ_Y0 70
#define PZ_MOVES 12
static const uint32_t PZ_COL[4] = {C_PINK, C_BLUE, C_YELLOW, C_GREEN};
static uint8_t pz[PZC][PZR];          // [column][row], row 0 at the top
static lv_obj_t *pzObj[PZC][PZR], *pzMovesLbl;
static int pzMoves = 0;
static uint32_t pzEndAt = 0;

static int pz_group(int c0, int r0, uint64_t *mask) {
  uint64_t m = 0;
  int8_t stack[PZC * PZR * 2];
  int sp = 0, n = 0;
  uint8_t col = pz[c0][r0];
  stack[sp++] = c0; stack[sp++] = r0;
  m |= 1ULL << (c0 * PZR + r0);
  while (sp) {
    int r = stack[--sp], c = stack[--sp];
    n++;
    static const int8_t D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (auto &d : D) {
      int c2 = c + d[0], r2 = r + d[1];
      if (c2 < 0 || c2 >= PZC || r2 < 0 || r2 >= PZR || pz[c2][r2] != col) continue;
      uint64_t bit = 1ULL << (c2 * PZR + r2);
      if (m & bit) continue;
      m |= bit;
      stack[sp++] = c2; stack[sp++] = r2;
    }
  }
  if (mask) *mask = m;
  return n;
}
static bool pz_any() {
  for (int c = 0; c < PZC; c++) for (int r = 0; r < PZR; r++) if (pz_group(c, r, nullptr) >= 3) return true;
  return false;
}
static void pz_draw() {
  for (int c = 0; c < PZC; c++) for (int r = 0; r < PZR; r++) g_bg_col(pzObj[c][r], PZ_COL[pz[c][r]]);
  char b[20];
  snprintf(b, sizeof(b), "%d tap%s left", pzMoves, pzMoves == 1 ? "" : "s");
  set_text(pzMovesLbl, b);
  lv_bar_set_value(timeBar, pzMoves * 100 / PZ_MOVES, LV_ANIM_OFF);
}
static void pz_shuffle() {
  do { for (int c = 0; c < PZC; c++) for (int r = 0; r < PZR; r++) pz[c][r] = esp_random() % 4; } while (!pz_any());
}
static void pz_tap(lv_event_t *e) {
  int idx = ud_int(e), c0 = idx / PZR, r0 = idx % PZR;
  if (ended || pzMoves <= 0) return;
  uint64_t m;
  int n = pz_group(c0, r0, &m);
  if (n < 3) { shake_obj(pzObj[c0][r0], 3); sound_play(SND_MISS); return; }
  for (int c = 0; c < PZC; c++) {   // survivors fall to the bottom, new blobs drop in on top
    int w = PZR - 1;
    for (int r = PZR - 1; r >= 0; r--)
      if (!(m & (1ULL << (c * PZR + r)))) pz[c][w--] = pz[c][r];
    for (; w >= 0; w--) pz[c][w] = esp_random() % 4;
  }
  score += n + (n - 3);   // bigger groups score extra
  score_set();
  pzMoves--;
  if (pzMoves > 0 && !pz_any()) pz_shuffle();
  pz_draw();
  sound_play(n >= 6 ? SND_HAPPY : SND_CATCH);
  if (pzMoves <= 0) pzEndAt = millis() + 800;
}
static void puzzle_open() {
  root = ov_begin(OV_PUZZLE, 255);
  mk_rect(root, 0, 0, SCR_W, SCR_H, 0, C_NAVY);
  timeBar = mk_bar(root, 4, 4, SCR_W - 8, 8, C_BLUE);
  score = 0;
  ended = false;
  gT0 = millis();
  gLen = 0;
  score_pill(&spr_ic_blob, 90);
  pzMovesLbl = mk_label(root, F_M14, C_PAPER, "", 230, 30, 150);
  pzMoves = PZ_MOVES;
  pzEndAt = 0;
  pz_shuffle();
  for (int c = 0; c < PZC; c++)
    for (int r = 0; r < PZR; r++) {
      lv_obj_t *o = mk_circle(root, 30, C_PINK, PZ_X0 + c * PZ_CELL, PZ_Y0 + r * PZ_CELL, 2);
      lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_set_ext_click_area(o, 3);
      lv_obj_add_event_cb(o, pz_tap, LV_EVENT_PRESSED, (void *)(uintptr_t)(c * PZR + r));
      pzObj[c][r] = o;
    }
  pz_draw();
}
static void puzzle_tick(uint32_t ms, float) {
  if (pzEndAt && ms > pzEndAt) { pzEndAt = 0; finish(); }
}

// ================================================================== shared
void ov_open_game(int which) {
  game = constrain(which, 0, 3);
  if (game == 0) aim_open();
  else if (game == 1) pull_open();
  else if (game == 2) gacha_open();
  else puzzle_open();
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
    if (el >= gLen && !(game == 2 && cranks >= CRANKS)) { finish_n(game == 2 ? -1 : max(0, score)); return; }
  }
  switch (ov_kind()) {
    case OV_AIM: aim_tick(ms, dt); break;
    case OV_KARAOKE: pull_tick(ms, dt); break;
    case OV_GACHA: gacha_tick(ms, dt); break;
    case OV_PUZZLE: puzzle_tick(ms, dt); break;
    default: break;
  }
}

// ================================================================== result card
static bool resultWon = false;
static Item resultPrize = IT_N;
static void again_cb(lv_event_t *) {
  sound_play(SND_TAP);
  const char *why = nullptr;
  if (!pet_can_play(&why)) { ov_close(); home_feedback(why, &spr_ic_sleep, C_BLUE); return; }
  ov_open_game(game);
}
static void done_cb(lv_event_t *) {
  sound_play(SND_TAP);
  ov_close();
  if (!resultWon) { home_action(ACT_SAD); return; }
  if (resultPrize < IT_N) { g_lastPrize = resultPrize; home_action(ACT_PRIZE); }   // she holds up the prize
  else home_action(ACT_HAPPY);
}

// n: aim = targets hit, karaoke = notes hit (0-5), gacha = capsule tier (0-2, -1 = ran out of time), blob pop = points
void ov_open_result(int g, int n) {
  game = constrain(g, 0, 3);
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
        prize = gachaItem < IT_N ? gachaItem : gacha_pick(n);
        cnt = 1; dh = 8 + 6 * n; dc = n == 2 ? 10 : 0; rank = 2 - n;
        snprintf(sub, sizeof(sub), "You pulled a %s", ITEMS[prize].name);
      } else snprintf(sub, sizeof(sub), "The capsule got stuck");
      break;
    default:
      prize = IT_BERRYCUP; cnt = n / 15; dh = min(30, n / 2); dc = n / 8; rank = n >= 50 ? 0 : n >= 30 ? 1 : 2;
      snprintf(sub, sizeof(sub), "%d point%s of blobs popped", n, n == 1 ? "" : "s");
      break;
  }
  if (cnt <= 0) prize = IT_N;
  static const char *const GAME_NAME[4] = {"Aim", "Karaoke", "Gacha", "Blob Pop"};
  resultWon = game == 2 ? n >= 0 : n > 0;
  int fans = !resultWon ? 0 : rank == 0 ? 5 : rank == 1 ? 3 : 1;   // a good game is a clip that brings viewers
  pet_game_done(GAME_NAME[game], max(n, 0), prize, cnt, dh, dc, fans);
  gachaItem = IT_N;
  resultPrize = prize;
  lv_obj_t *r = ov_begin(OV_RESULT, 255);
  mk_rect(r, 0, 0, SCR_W, SCR_H, 0, C_YELLOW);
  lv_obj_t *c = mk_rect(r, 20, 10, 280, 220, 20, C_PAPER, 3);
  // a weak round is no reason to cheer (a gacha capsule always is)
  lv_obj_t *pe = mk_pet(c, !resultWon ? PS_SAD : (rank == 2 && game != 2) ? PS_IDLE : PS_CHEER, 2, 140, 98);
  if (prize < IT_N) pet_hold_add(pe, ITEMS[prize].spr, 32, 5);
  static const char *const TITLE[4][3] = {{"Headshot queen!", "Nice aim!", "Whiffed..."},
                                          {"Encore! Encore!", "Nice voice!", "A bit off-key..."},
                                          {"SUPER RARE!!", "Rare pull!", "Got a capsule!"},
                                          {"Big combo!", "Nice popping!", "Good try!"}};
  mk_label(c, F_M20, C_INK, game == 2 && n < 0 ? "Out of time..." : TITLE[game][rank], 137, 112, 260);
  mk_label(c, F_M14, C_DIM, sub, 137, 134, 260);
  char b[24];
  lv_obj_t *row = mk_row(c, 4);
  lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 146);
  if (prize < IT_N) {
    row_img(row, ITEMS[prize].spr);
    snprintf(b, sizeof(b), "+%d ", cnt);
    row_lbl(row, F_M14, C_ORANGE, b);
  }
  row_img(row, &spr_ic_heart);
  snprintf(b, sizeof(b), "+%d fan%s ", fans, fans == 1 ? "" : "s");
  row_lbl(row, F_M14, C_PINK, b);
  row_img(row, &spr_ic_coin);
  snprintf(b, sizeof(b), "+%d ", dc);
  row_lbl(row, F_M14, C_COIN_TXT, b);
  row_img(row, &spr_ic_bolt);
  row_lbl(row, F_M14, C_DIM, "-10");
  mk_btn(c, 22, 172, 110, 36, C_PAPER, "Again", C_INK, again_cb);
  mk_btn(c, 142, 172, 110, 36, C_GREEN, "Done", C_INK, done_cb);
  ended = true;
}
