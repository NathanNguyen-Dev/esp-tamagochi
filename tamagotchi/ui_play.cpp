// PLAY overlay: "Glowbug Catch" + result card (DESIGN.md 4.4)
#include "ui.h"
#include "pet.h"
#include "hw.h"
#include "sound.h"
#include <math.h>

static const uint32_t GAME_MS = 20000;
struct Bug { lv_obj_t *o, *img; uint32_t born, life; int x, y; bool alive; };
static Bug bugs[3];
static lv_obj_t *ring, *countLbl, *secLbl;
static PetView pet;
static int caught = 0;
static uint32_t gT0 = 0, lastSpawn = 0, happyUntil = 0;
static bool running = false;
// result
static lv_obj_t *resPet;

static void bug_hit(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  Bug &b = bugs[i];
  if (!b.alive || !running) return;
  b.alive = false;
  show(b.o, false);
  caught++;
  lv_label_set_text_fmt(countLbl, "x %d", caught);
  lv_obj_t *s = mk_img(lv_obj_get_parent(b.o), &spr_ic_sparkle, 3, b.x, b.y);
  anim_float_fade(s, b.y, 10, 300, 0, true);
  happyUntil = millis() + 400;
  sound_play(SND_CATCH);
}

static bool spot_ok(int x, int y, int self) {
  if (hypotf(x - 233, y - 78) < 80) return false;   // HUD
  if (hypotf(x - 233, y - 370) < 90) return false;  // pet
  for (int j = 0; j < 3; j++)
    if (j != self && bugs[j].alive && hypotf(x - bugs[j].x, y - bugs[j].y) < 80) return false;
  return true;
}

static void spawn(uint32_t ms) {
  int slot = -1;
  for (int i = 0; i < 3; i++) if (!bugs[i].alive) { slot = i; break; }
  if (slot < 0) return;
  for (int tries = 0; tries < 30; tries++) {
    float a = (esp_random() % 3600) * 0.001745f;
    float r = sqrtf((esp_random() % 1000) / 1000.0f) * 150;
    int x = 233 + (int)(r * cosf(a)), y = 215 + (int)(r * sinf(a));
    if (!spot_ok(x, y, slot)) continue;
    Bug &b = bugs[slot];
    b.x = x;
    b.y = y;
    b.born = ms;
    float prog = (float)(ms - gT0) / GAME_MS;
    b.life = (uint32_t)(1600 - 700 * min(1.0f, prog));
    b.alive = true;
    place(b.o, x, y);
    lv_obj_set_style_opa(b.o, LV_OPA_COVER, 0);
    show(b.o, true);
    return;
  }
}

void ov_open_play() {
  lv_obj_t *r = ov_begin(OV_PLAY, 255, false);
  ui_goto(TILE_HOME, false);
  caught = 0;
  running = true;
  gT0 = millis();
  lastSpawn = gT0 - 500;
  ring = lv_arc_create(r);
  lv_obj_remove_style_all(ring);
  lv_obj_set_size(ring, 444, 444);
  place(ring, 233, 233);
  lv_arc_set_rotation(ring, 270);
  lv_arc_set_bg_angles(ring, 0, 360);
  lv_arc_set_range(ring, 0, 1000);
  lv_arc_set_value(ring, 1000);
  lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(ring, 8, LV_PART_MAIN);
  lv_obj_set_style_arc_width(ring, 8, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(ring, COL(C_TRACK), LV_PART_MAIN);
  lv_obj_set_style_arc_color(ring, COL(C_BREAK), LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(ring, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(ring, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(ring, true, LV_PART_INDICATOR);

  mk_img(r, &spr_ic_glowbug_0, 2, 203, 64);
  countLbl = mk_label(r, F_U16, C_TEXT, "x 0", 247, 64);
  lv_obj_align(countLbl, LV_ALIGN_LEFT_MID, 225, 64 - 233);
  secLbl = mk_label(r, F_M14, C_DIM, "20 s", 233, 92);
  pet.create(r, 3, 233, 370);
  for (int i = 0; i < 3; i++) {
    Bug &b = bugs[i];
    b.alive = false;
    b.o = mk_box(r);
    lv_obj_set_size(b.o, 88, 88);
    lv_obj_add_flag(b.o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(b.o, bug_hit, LV_EVENT_PRESSED, (void *)(intptr_t)i);
    lv_obj_t *halo = mk_box(b.o);
    lv_obj_set_size(halo, 70, 70);
    lv_obj_set_style_radius(halo, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(halo, COL(C_FOCUS), 0);
    lv_obj_set_style_bg_opa(halo, 28, 0);
    lv_obj_center(halo);
    b.img = lv_img_create(b.o);
    lv_img_set_src(b.img, sx(&spr_ic_glowbug_0, 4));
    lv_obj_center(b.img);
    show(b.o, false);
  }
}

static void result_again(lv_event_t *) {
  const char *why;
  if (!pet_can_play(&why)) { ov_close(); home_feedback(why, &spr_ic_sleep, C_ENERGY); return; }
  sound_play(SND_TAP);
  ov_open_play();
}
static void result_done(lv_event_t *) {
  sound_play(SND_TAP);
  ov_close();
  ui_goto(TILE_HOME, false);
  home_action(ACT_HAPPY);
}

void ov_open_result(int n, bool apply) {
  running = false;
  lv_obj_t *r = ov_begin(OV_RESULT, 255, true);
  int dh = min(30, 3 * n), dc = n / 3;
  if (apply) pet_play_done(n, &dh, &dc);
  mk_circle(r, 380, C_SURF, 233, 233, 3, C_STROKE);
  resPet = mk_img(r, pet_sprite(P.form == F_EGG ? F_TEEN : P.form, POSE_HAPPY), 4, 233, 128);
  anim_hop(resPet, 0, 10, 180, 2);
  mk_label(r, F_U16, C_FOCUS, n >= 10 ? "GREAT CATCH!" : n >= 5 ? "NICE!" : "GOOD TRY!", 233, 210);
  char b[32];
  snprintf(b, sizeof(b), "%d glowbug%s", n, n == 1 ? "" : "s");
  mk_label(r, F_M20, C_TEXT, b, 233, 244);
  lv_obj_t *row = mk_box(r);
  lv_obj_set_size(row, LV_SIZE_CONTENT, 22);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(row, 5, 0);
  place(row, 233, 280);
  lv_obj_t *i = lv_img_create(row);
  lv_img_set_src(i, &spr_ic_heart);
  lv_obj_t *l = lv_label_create(row);
  lv_obj_set_style_text_font(l, F_M16, 0);
  lv_obj_set_style_text_color(l, COL(C_HAPPY), 0);
  lv_label_set_text_fmt(l, "+%d", dh);
  lv_obj_set_style_pad_right(l, 16, 0);
  i = lv_img_create(row);
  lv_img_set_src(i, &spr_ic_coin);
  l = lv_label_create(row);
  lv_obj_set_style_text_font(l, F_M16, 0);
  lv_obj_set_style_text_color(l, COL(C_FOCUS), 0);
  lv_label_set_text_fmt(l, "+%d", dc);
  mk_pill_btn(r, 163, 346, 120, 56, C_SURF_HI, "AGAIN", C_TEXT, result_again);
  mk_pill_btn(r, 303, 346, 120, 56, C_BREAK, "DONE", C_INK, result_done);
  sound_play(n >= 5 ? SND_HAPPY : SND_TAP);
}

void ov_play_end_now(int score) {
  if (ov_kind() == OV_PLAY && score < 0) score = caught;
  if (score < 0) score = 0;
  ov_open_result(score, true);
}

void ov_play_tick(uint32_t ms) {
  if (ov_kind() != OV_PLAY || !running) return;
  uint32_t e = ms - gT0;
  if (e >= GAME_MS) { ov_open_result(caught, true); return; }
  lv_arc_set_value(ring, 1000 - (int)(e * 1000 / GAME_MS));
  char b[12];
  snprintf(b, sizeof(b), "%lu s", (unsigned long)((GAME_MS - e + 999) / 1000));
  if (strcmp(lv_label_get_text(secLbl), b)) lv_label_set_text(secLbl, b);
  if (ms - lastSpawn >= 700) { lastSpawn = ms; spawn(ms); }
  for (int i = 0; i < 3; i++) {
    Bug &bg = bugs[i];
    if (!bg.alive) continue;
    uint32_t age = ms - bg.born;
    if (age >= bg.life) { bg.alive = false; show(bg.o, false); continue; }
    uint32_t left = bg.life - age;
    lv_obj_set_style_opa(bg.o, left < 300 ? (lv_opa_t)(255 * left / 300) : LV_OPA_COVER, 0);
    set_img(bg.img, ((ms / 150) & 1) ? &spr_ic_glowbug_1 : &spr_ic_glowbug_0, 4);
  }
  pet.set_pose((int32_t)(happyUntil - ms) > 0 ? PS_HAPPY : PS_IDLE);
  pet.update(ms);
}
