// Overlays on lv_layer_top: CARE, FEED, HATCH, EVOLVE, ALERT, SESSION DONE (DESIGN.md 4.2-4.10)
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include <math.h>

static lv_obj_t *root = nullptr;
static OvKind kind = OV_NONE;
static uint32_t ovT0 = 0;

OvKind ov_kind() { return kind; }
const char *ov_name() {
  static const char *n[] = {"none", "care", "feed", "play", "result", "hatch", "evolve", "alert", "done"};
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

// ================================================================== CARE
struct CareItem { int cx, cy; const lv_img_dsc_t *icon; const char *label; uint32_t ring; };
static const CareItem CARE[6] = {
  {233, 85, &spr_ic_feed, "FEED", C_HUNGER},   {361, 159, &spr_ic_play, "PLAY", C_BREAK},
  {361, 307, &spr_ic_clean, "CLEAN", C_CLEANRING}, {233, 381, &spr_ic_light, "LIGHTS", C_FOCUS},
  {105, 307, &spr_ic_med, "MEDS", C_DANGER},   {105, 159, &spr_ic_study, "STUDY", C_FOCUS},
};
static lv_obj_t *hubTitle, *hubClose, *hubReason;
static uint32_t reasonUntil = 0;
static const char *careWhy[6];

void ov_hub_reason(const char *txt) {
  if (!hubReason) return;
  lv_label_set_text(hubReason, txt);
  show(hubReason, true);
  show(hubTitle, false);
  show(hubClose, false);
  reasonUntil = millis() + 1500;
}

static void care_item_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (careWhy[i]) {
    shake_obj(lv_event_get_current_target(e), 0);
    ov_hub_reason(careWhy[i]);
    return;
  }
  sound_play(SND_TAP);
  switch (i) {
    case 0: ov_open_feed(); break;
    case 1: ov_open_play(); break;
    case 2:
      ov_close();
      ui_goto(TILE_HOME, false);
      home_action(ACT_CLEAN);
      pet_clean();
      break;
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
      if (r == 0) home_action(ACT_REFUSE);
      else home_action(ACT_MED, r);
      break;
    }
    case 5:
      ov_close();
      ui_goto(TILE_STUDY, true);
      break;
  }
}

static void zoom_cb(void *o, int32_t v) { lv_obj_set_style_transform_zoom((lv_obj_t *)o, v, 0); }
static void bgopa_cb(void *o, int32_t v) { lv_obj_set_style_bg_opa((lv_obj_t *)o, v, 0); }

void ov_open_care() {
  lv_obj_t *r = ov_begin(OV_CARE, 150, true);
  lv_obj_add_event_cb(r, [](lv_event_t *e) { if (lv_event_get_target(e) == root) ov_close(); }, LV_EVENT_CLICKED, NULL);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, r);
  lv_anim_set_exec_cb(&a, bgopa_cb);
  lv_anim_set_values(&a, 0, 150);
  lv_anim_set_time(&a, 150);
  lv_anim_start(&a);

  const char *why = nullptr;
  for (int i = 0; i < 6; i++) {
    careWhy[i] = nullptr;
    if (i == 0 && pet_asleep()) careWhy[i] = "Asleep";
    if (i == 1 && !pet_can_play(&why)) careWhy[i] = why;
    if (i == 4 && !P.sick) careWhy[i] = "Not sick";
    bool en = careWhy[i] == nullptr;
    const CareItem &c = CARE[i];
    lv_obj_t *b = mk_circle(r, 88, C_SURF, c.cx, c.cy, 3, c.ring);
    if (!en) {
      lv_obj_set_style_bg_opa(b, 90, 0);
      lv_obj_set_style_border_opa(b, 90, 0);
    }
    make_pressable(b, C_SURF_HI);
    lv_obj_add_event_cb(b, care_item_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    lv_obj_t *ic = child_img(b, c.icon, 3, 0, -8);
    if (!en) lv_obj_set_style_img_opa(ic, 90, 0);
    child_lbl(b, F_M12, en ? C_TEXT : C_MUTE, c.label, 0, 28);
    lv_obj_set_style_transform_zoom(b, 154, 0);
    lv_anim_init(&a);
    lv_anim_set_var(&a, b);
    lv_anim_set_exec_cb(&a, zoom_cb);
    lv_anim_set_values(&a, 154, 256);
    lv_anim_set_time(&a, 220);
    lv_anim_set_delay(&a, 30 * i);
    lv_anim_set_early_apply(&a, true);
    lv_anim_set_path_cb(&a, lv_anim_path_overshoot);
    lv_anim_start(&a);
  }
  lv_obj_t *hub = mk_circle(r, 104, C_SURF_HI, 233, 233);
  make_pressable(hub, C_STROKE);
  lv_obj_add_event_cb(hub, [](lv_event_t *) { sound_play(SND_TAP); ov_close(); }, LV_EVENT_CLICKED, NULL);
  hubTitle = child_lbl(hub, F_U16, C_TEXT, "CARE", 0, -16);
  hubClose = child_img(hub, &spr_g_close, 2, 0, 18);
  tint(hubClose, C_DIM);
  hubReason = child_lbl(hub, F_M14, C_DANGER, "", 0, 0);
  lv_obj_set_width(hubReason, 96);
  lv_label_set_long_mode(hubReason, LV_LABEL_LONG_WRAP);
  show(hubReason, false);
  reasonUntil = 0;
}

static void hub_reason_tick(uint32_t ms) {
  if (reasonUntil && (int32_t)(ms - reasonUntil) > 0) {
    reasonUntil = 0;
    show(hubReason, false);
    show(hubTitle, true);
    show(hubClose, true);
  }
}

// ================================================================== FEED
static const int FEED_POS[FOOD_N][2] = {{135, 135}, {331, 135}, {135, 331}, {331, 331}};  // berry bun cookie cake
static lv_obj_t *bubbles[FOOD_N];
static int feedSel = -1;
static lv_obj_t *feedIdle, *feedSelGrp, *feedName, *feedEff;

static void feed_update() {
  for (int i = 0; i < FOOD_N; i++)
    lv_obj_set_style_border_color(bubbles[i], COL(i == feedSel ? C_FOCUS : C_STROKE), 0);
  if (feedSel < 0) {
    show(feedIdle, true);
    show(feedSelGrp, false);
  } else {
    show(feedIdle, false);
    show(feedSelGrp, true);
    lv_label_set_text(feedName, FOODS[feedSel].upper);
    lv_label_set_text(feedEff, FOODS[feedSel].effect);
  }
}

static void bubble_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (P.coins < FOODS[i].cost) {
    shake_obj(lv_event_get_current_target(e), 0);
    char b[24];
    snprintf(b, sizeof(b), "Need %d coins", FOODS[i].cost);
    ov_hub_reason(b);
    return;
  }
  sound_play(SND_TAP);
  feedSel = i;
  feed_update();
}

static void eat_cb(lv_event_t *) {
  if (feedSel < 0) return;
  int f = feedSel;
  FeedRes r = pet_feed((FoodId)f, false);
  ov_close();
  ui_goto(TILE_HOME, false);
  if (r == FEED_OK) home_action(ACT_EAT, f);
  else home_action(ACT_REFUSE);
}

void ov_open_feed() {
  lv_obj_t *r = ov_begin(OV_FEED, 255, true);
  feedSel = -1;
  lv_obj_add_event_cb(r, [](lv_event_t *e) { if (lv_event_get_target(e) == root) ov_close(); }, LV_EVENT_CLICKED, NULL);
  for (int i = 0; i < FOOD_N; i++) {
    const FoodInfo &f = FOODS[i];
    bool afford = P.coins >= f.cost;
    lv_obj_t *b = mk_circle(r, 116, C_SURF, FEED_POS[i][0], FEED_POS[i][1], 3, C_STROKE);
    bubbles[i] = b;
    make_pressable(b, C_SURF_HI);
    lv_obj_add_event_cb(b, bubble_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    lv_obj_t *fi = child_img(b, f.spr[0], 4, 0, -12);
    if (f.cost == 0) {
      child_lbl(b, F_M14, C_BREAK, "FREE", 0, 34);
    } else {
      lv_obj_t *row = mk_box(b);
      lv_obj_set_size(row, LV_SIZE_CONTENT, 20);
      lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
      lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
      lv_obj_set_style_pad_column(row, 5, 0);
      lv_obj_align(row, LV_ALIGN_CENTER, 0, 34);
      lv_obj_t *ci = lv_img_create(row);
      lv_img_set_src(ci, &spr_ic_coin);
      lv_obj_t *pl = lv_label_create(row);
      lv_obj_set_style_text_font(pl, F_M16, 0);
      lv_obj_set_style_text_color(pl, COL(afford ? C_FOCUS : C_MUTE), 0);
      lv_label_set_text_fmt(pl, "%d", f.cost);
    }
    if (!afford) {
      lv_obj_set_style_bg_opa(b, 90, 0);
      lv_obj_set_style_border_opa(b, 90, 0);
      lv_obj_set_style_img_opa(fi, 90, 0);
    }
  }
  lv_obj_t *hub = mk_circle(r, 120, C_SURF_HI, 233, 233);
  lv_obj_add_flag(hub, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(hub, [](lv_event_t *e) {
    if (lv_event_get_target(e) != lv_event_get_current_target(e)) return;
    if (feedSel >= 0) { feedSel = -1; feed_update(); }
    else ov_close();
  }, LV_EVENT_CLICKED, NULL);
  // idle content
  feedIdle = mk_box(hub);
  lv_obj_set_size(feedIdle, 120, 120);
  lv_obj_center(feedIdle);
  hubTitle = child_lbl(feedIdle, F_U16, C_TEXT, "FEED", 0, -22);
  lv_obj_t *row = mk_box(feedIdle);
  lv_obj_set_size(row, LV_SIZE_CONTENT, 20);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(row, 5, 0);
  lv_obj_align(row, LV_ALIGN_CENTER, 0, 4);
  lv_obj_t *ci = lv_img_create(row);
  lv_img_set_src(ci, &spr_ic_coin);
  lv_obj_t *cl = lv_label_create(row);
  lv_obj_set_style_text_font(cl, F_M16, 0);
  lv_obj_set_style_text_color(cl, COL(C_FOCUS), 0);
  lv_label_set_text_fmt(cl, "%u", P.coins);
  hubClose = child_img(feedIdle, &spr_g_close, 1, 0, 32);
  tint(hubClose, C_DIM);
  // selected content
  feedSelGrp = mk_box(hub);
  lv_obj_set_size(feedSelGrp, 120, 120);
  lv_obj_center(feedSelGrp);
  feedName = child_lbl(feedSelGrp, F_M14, C_TEXT, "", 0, -30);
  feedEff = child_lbl(feedSelGrp, F_M12, C_DIM, "", 0, -10);
  lv_obj_t *eat = mk_pill_btn(feedSelGrp, 0, 0, 80, 34, C_FOCUS, "EAT", C_INK, eat_cb);
  lv_obj_align(eat, LV_ALIGN_CENTER, 0, 27);
  lv_obj_set_ext_click_area(eat, 8);
  hubReason = child_lbl(hub, F_M14, C_DANGER, "", 0, 0);
  lv_obj_set_width(hubReason, 100);
  lv_label_set_long_mode(hubReason, LV_LABEL_LONG_WRAP);
  show(hubReason, false);
  reasonUntil = 0;
  feed_update();
}

static void feed_tick(uint32_t ms) {
  if (reasonUntil && (int32_t)(ms - reasonUntil) > 0) {
    reasonUntil = 0;
    show(hubReason, false);
    feed_update();
  } else if (reasonUntil) {
    show(feedIdle, false);
    show(feedSelGrp, false);
  }
}

// ================================================================== HATCH
static lv_obj_t *hTitle, *hEgg, *hCopy, *hSub, *hBar, *hFlash, *hSpark[4];
static uint8_t hPhase = 0;
static uint32_t hT = 0, hTapUntil = 0;
static bool hDemo = false;

static void hatch_tap(lv_event_t *) {
  if (hPhase == 0) {
    if (!hDemo && pet_egg_tap()) sound_play(SND_TAP);
    hTapUntil = millis() + 1000;
  } else if (hPhase == 3 && millis() - hT > 600) {
    ov_close();
    ui_goto(TILE_HOME, false);
  }
}

void ov_open_hatch(bool demo) {
  lv_obj_t *r = ov_begin(OV_HATCH, 255, false);
  hDemo = demo;
  hPhase = 0;
  lv_obj_add_event_cb(r, hatch_tap, LV_EVENT_CLICKED, NULL);
  hTitle = mk_label(r, F_U16, C_FOCUS, "GLOW EGG", 233, 92);
  lv_obj_t *g = mk_circle(r, 220, C_FOCUS, 233, 210);
  lv_obj_set_style_bg_opa(g, 16, 0);
  lv_obj_t *sh = mk_box(r);
  lv_obj_set_size(sh, 110, 14);
  lv_obj_set_style_radius(sh, 7, 0);
  lv_obj_set_style_bg_color(sh, COL(C_SURF), 0);
  lv_obj_set_style_bg_opa(sh, LV_OPA_COVER, 0);
  place(sh, 233, 290);
  hEgg = mk_img(r, &spr_egg_0, 5, 233, 210);
  hCopy = mk_label(r, F_M16, C_TEXT, "A warm glow is inside...", 233, 334);
  hSub = mk_label(r, F_M14, C_DIM, "Tap to keep it warm", 233, 358);
  hBar = lv_bar_create(r);
  lv_obj_remove_style_all(hBar);
  lv_obj_set_size(hBar, 160, 10);
  place(hBar, 233, 389);
  lv_bar_set_range(hBar, 0, 1000);
  lv_obj_set_style_radius(hBar, 5, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(hBar, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(hBar, COL(C_TRACK), LV_PART_MAIN);
  lv_obj_set_style_radius(hBar, 5, LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(hBar, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(hBar, COL(C_FOCUS), LV_PART_INDICATOR);
  static const int SP[4][2] = {{120, 150}, {350, 160}, {130, 270}, {340, 280}};
  for (int i = 0; i < 4; i++) {
    hSpark[i] = mk_img(r, &spr_ic_sparkle, i % 2 ? 2 : 3, SP[i][0], SP[i][1]);
    show(hSpark[i], false);
  }
  hFlash = mk_box(r);
  lv_obj_set_size(hFlash, 466, 466);
  lv_obj_set_style_bg_color(hFlash, COL(C_TEXT), 0);
  lv_obj_set_style_bg_opa(hFlash, LV_OPA_COVER, 0);
  show(hFlash, false);
}

void ov_hatch_now() {
  if (kind != OV_HATCH) ov_open_hatch(false);
  if (hPhase == 0) { hPhase = 1; hT = millis(); }
}

static void hatch_tick(uint32_t ms) {
  float p = hDemo ? 0.76f : pet_egg_progress();
  uint32_t e = ms - hT;
  if (hPhase == 0) {
    lv_bar_set_value(hBar, (int)(p * 1000), LV_ANIM_OFF);
    bool fast = (int32_t)(hTapUntil - ms) > 0;
    uint32_t per = fast ? 200 : 400;
    bool odd = (ms / per) & 1;
    if (p >= 0.7f) {
      set_img(hEgg, &spr_egg_crack, 5);
      lv_obj_set_style_translate_x(hEgg, odd ? 3 : -3, 0);
      if (strcmp(lv_label_get_text(hCopy), "Something's moving inside!")) lv_label_set_text(hCopy, "Something's moving inside!");
    } else {
      set_img(hEgg, odd ? &spr_egg_1 : &spr_egg_0, 5);
    }
    if (!hDemo && p >= 1.0f) { hPhase = 1; hT = ms; }
  } else if (hPhase == 1) {
    set_img(hEgg, &spr_egg_hatch, 5);
    lv_obj_set_style_translate_x(hEgg, ((e / 60) & 1) ? 4 : -4, 0);
    if (e >= 600) {
      hPhase = 2;
      hT = ms;
      if (P.form == F_EGG) pet_hatch();
      show(hFlash, true);
      lv_obj_set_style_translate_x(hEgg, 0, 0);
      set_img(hEgg, pet_sprite(F_BABY, POSE_HAPPY), 5);
      lv_label_set_text(hTitle, "IT'S A PIPLI!");
      char b[40];
      snprintf(b, sizeof(b), "Say hi to %s", nick());
      lv_label_set_text(hCopy, b);
      lv_label_set_text(hSub, "Tap to continue");
      show(hBar, false);
      for (auto s : hSpark) show(s, true);
      sound_play(SND_EVOLVE);
    }
  } else if (hPhase == 2) {
    int o = 255 - 255 * (int)e / 300;
    if (o <= 0) { show(hFlash, false); hPhase = 3; hT = ms; anim_hop(hEgg, 0, 12, 180, 2); }
    else lv_obj_set_style_bg_opa(hFlash, o, 0);
  } else if (hPhase == 3) {
    for (int i = 0; i < 4; i++) lv_obj_set_style_img_opa(hSpark[i], ((ms / 300 + i) % 3) ? LV_OPA_COVER : 80, 0);
    if (e > 1500 && e < 1600) anim_hop(hEgg, 0, 12, 180, 2);
    if (e > 8000) { ov_close(); ui_goto(TILE_HOME, false); }
  }
}

// ================================================================== EVOLVE
static lv_obj_t *eRays, *ePet, *eFlash, *eL1, *eL2, *eL3, *eGlow1, *eGlow2, *eSpark[5];
static int eFrom, eTo;
static uint8_t ePhase;
static int eAngle = 0;
static uint32_t eNextSwap = 0;
static bool eShowNew = false;

static void rays_draw(lv_event_t *e) {
  lv_obj_t *o = lv_event_get_target(e);
  lv_draw_ctx_t *dc = lv_event_get_draw_ctx(e);
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = COL(ePhase >= 2 ? C_FOCUS : 0xFFFFFF);
  d.bg_opa = ePhase >= 2 ? 26 : 22;
  int cx = o->coords.x1 + 233, cy = o->coords.y1 + 223;
  for (int i = 0; i < 16; i++) {
    float a = (eAngle / 10.0f + i * 22.5f) * 0.0174533f, w = 4 * 0.0174533f;
    lv_point_t pts[4];
    float r0 = 60, r1 = 250;
    pts[0] = {(lv_coord_t)(cx + r0 * cosf(a - w)), (lv_coord_t)(cy + r0 * sinf(a - w))};
    pts[1] = {(lv_coord_t)(cx + r1 * cosf(a - w)), (lv_coord_t)(cy + r1 * sinf(a - w))};
    pts[2] = {(lv_coord_t)(cx + r1 * cosf(a + w)), (lv_coord_t)(cy + r1 * sinf(a + w))};
    pts[3] = {(lv_coord_t)(cx + r0 * cosf(a + w)), (lv_coord_t)(cy + r0 * sinf(a + w))};
    lv_draw_polygon(dc, &d, pts, 4);
  }
}

static void evolve_tap(lv_event_t *) {
  if (ePhase >= 2 && millis() - ovT0 > 4500) { ov_close(); ui_goto(TILE_HOME, false); }
}

void ov_open_evolve(int from, int to, bool apply) {
  lv_obj_t *r = ov_begin(OV_EVOLVE, 255, false);
  eFrom = from;
  eTo = to;
  ePhase = 0;
  eShowNew = false;
  eNextSwap = millis() + 300;
  lv_obj_add_event_cb(r, evolve_tap, LV_EVENT_CLICKED, NULL);
  eRays = mk_box(r);
  lv_obj_set_size(eRays, 466, 466);
  lv_obj_add_event_cb(eRays, rays_draw, LV_EVENT_DRAW_MAIN, NULL);
  eGlow1 = mk_circle(r, 230, C_FOCUS, 233, 223);
  lv_obj_set_style_bg_opa(eGlow1, 20, 0);
  eGlow2 = mk_circle(r, 170, C_FOCUS, 233, 223);
  lv_obj_set_style_bg_opa(eGlow2, 24, 0);
  show(eGlow1, false);
  show(eGlow2, false);
  ePet = mk_img(r, pet_sprite(from, POSE_IDLE_0), 5, 233, 200);
  tint(ePet, C_TEXT);
  static const int SP[5][3] = {{110, 130, 3}, {360, 150, 2}, {340, 300, 3}, {120, 290, 2}, {233, 70, 2}};
  for (int i = 0; i < 5; i++) {
    eSpark[i] = mk_img(r, &spr_ic_sparkle, SP[i][2], SP[i][0], SP[i][1]);
    show(eSpark[i], false);
  }
  eL1 = mk_label(r, F_U16, C_TEXT, "WHAT?!", 233, 330);
  char b[40];
  snprintf(b, sizeof(b), "%s is evolving!", nick());
  eL2 = mk_label(r, F_M16, C_DIM, b, 233, 358);
  eL3 = mk_label(r, F_U16, C_XP, "", 233, 384);
  eFlash = mk_box(r);
  lv_obj_set_size(eFlash, 466, 466);
  lv_obj_set_style_bg_color(eFlash, COL(C_TEXT), 0);
  lv_obj_set_style_bg_opa(eFlash, LV_OPA_COVER, 0);
  show(eFlash, false);
  if (apply) {
    pet_set_form(to);
    pet_log("Evolved into %s", pet_species(to));
    store_save();
  }
  sound_play(SND_HAPPY);
}

static void evolve_tick(uint32_t ms) {
  uint32_t e = ms - ovT0;
  static uint32_t lastRay = 0;
  if (ms - lastRay >= 100) {
    lastRay = ms;
    eAngle = (eAngle + 20) % 3600;  // 2 deg per 100 ms = 20 deg/s
    lv_obj_invalidate(eRays);
  }
  if (ePhase == 0) {
    if ((int32_t)(ms - eNextSwap) >= 0) {
      eShowNew = !eShowNew;
      set_img(ePet, pet_sprite(eShowNew ? eTo : eFrom, POSE_IDLE_0), 5);
      eNextSwap = ms + (e < 1500 ? 300 : e < 2700 ? 150 : 80);
    }
    if (e >= 3500) {
      ePhase = 1;
      show(eFlash, true);
      lv_obj_set_style_bg_opa(eFlash, LV_OPA_COVER, 0);
    }
  } else if (ePhase == 1) {
    if (e >= 3700) {
      ePhase = 2;
      set_img(ePet, pet_sprite(eTo, POSE_HAPPY), 5);
      lv_obj_set_style_img_recolor_opa(ePet, LV_OPA_TRANSP, 0);
      show(eGlow1, true);
      show(eGlow2, true);
      for (auto s : eSpark) show(s, true);
      lv_label_set_text(eL1, "CONGRATS!");
      lv_obj_set_style_text_color(eL1, COL(C_FOCUS), 0);
      char b[40];
      snprintf(b, sizeof(b), "%s grew into", nick());
      lv_label_set_text(eL2, b);
      lv_obj_set_style_text_color(eL2, COL(C_TEXT), 0);
      char sp[16];
      strlcpy(sp, pet_species(eTo), sizeof(sp));
      for (char *c = sp; *c; c++) *c = toupper(*c);
      lv_label_set_text(eL3, sp);
      anim_hop(ePet, 0, 12, 180, 2);
      sound_play(SND_EVOLVE);
    }
  } else {
    int o = 255 - 255 * (int)(e - 3700) / 300;
    if (o <= 0) show(eFlash, false);
    else lv_obj_set_style_bg_opa(eFlash, o, 0);
    for (int i = 0; i < 5; i++) lv_obj_set_style_img_opa(eSpark[i], ((ms / 300 + i) % 3) ? LV_OPA_COVER : 70, 0);
    if (e > 12000) { ov_close(); ui_goto(TILE_HOME, false); }
  }
}

// ================================================================== ALERT
static AlertKind alKind;

static void alert_primary(lv_event_t *) {
  sound_play(SND_TAP);
  switch (alKind) {
    case AL_NEGLECT: ov_close(); ui_goto(TILE_HOME, false); ov_open_care(); break;
    case AL_RUNAWAY: pet_new_egg(1); ov_close(); ui_goto(TILE_HOME, false); break;
    case AL_RESET: pet_new_egg(2); ov_close(); ui_goto(TILE_HOME, false); break;
    case AL_SKIP: study_skip_confirmed(); ov_close(); study_ui_refresh(); break;
  }
}
static void alert_secondary(lv_event_t *) { sound_play(SND_TAP); ov_close(); }

void ov_open_alert(AlertKind k) {
  alKind = k;
  lv_obj_t *r = ov_begin(OV_ALERT, 140, k != AL_RUNAWAY);
  uint32_t col = k == AL_RUNAWAY ? C_MUTE : k == AL_SKIP ? C_FOCUS : C_DANGER;
  lv_obj_t *panel = mk_circle(r, 372, C_SURF, 233, 233, 3, col);
  (void)panel;
  char title[24], body[160], cap[40] = "";
  const char *n = nick();
  uint8_t pf = P.form == F_EGG ? F_TEEN : P.form;
  const lv_img_dsc_t *ps = pet_sprite(pf, P.sick ? POSE_SICK : POSE_SAD);
  switch (k) {
    case AL_NEGLECT:
      snprintf(title, sizeof(title), "%s NEEDS YOU", P.name);
      snprintf(body, sizeof(body), "%s has been hungry and lonely for a long time. Care for it soon or it may wander off to find a cozier home.", n);
      snprintf(cap, sizeof(cap), "Runs away in %d h", max(1, (int)ceilf(48 - max(12.0f, P.neglectH))));
      pet_mark_warned(P.neglectH >= 36 ? 2 : 1);
      sound_play(SND_WARN);
      break;
    case AL_RUNAWAY:
      snprintf(title, sizeof(title), "%s WANDERED OFF", P.name);
      snprintf(body, sizeof(body), "%s went looking for a cozier home. It left a Glow Egg behind for you.", n);
      snprintf(cap, sizeof(cap), "%s is kept in Past pets", n);
      ps = &spr_egg_0;
      sound_play(SND_SICK);
      break;
    case AL_RESET:
      snprintf(title, sizeof(title), "RESET PET?");
      snprintf(body, sizeof(body), "Start over with a new egg? %s will move to Past pets.", n);
      ps = pet_sprite(pf, POSE_SAD);
      break;
    case AL_SKIP:
      snprintf(title, sizeof(title), "SKIP SESSION?");
      snprintf(body, sizeof(body), "Skip this session?\nNo rewards for skipped focus.");
      ps = pet_sprite(pf, POSE_STUDY_0);
      break;
  }
  mk_img(r, ps, 3, 233, 118);
  if (k == AL_NEGLECT || k == AL_RESET) mk_img(r, &spr_ic_warn, 2, 307, 96);
  mk_label(r, F_U16, k == AL_RUNAWAY ? C_TEXT : col, title, 233, 182);
  lv_obj_t *bl = lv_label_create(r);
  lv_obj_set_width(bl, 290);
  lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_font(bl, F_M14, 0);
  lv_obj_set_style_text_color(bl, COL(C_TEXT), 0);
  lv_obj_set_style_text_align(bl, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_line_space(bl, 20 - lv_font_get_line_height(F_M14), 0);
  lv_label_set_text(bl, body);
  lv_obj_align(bl, LV_ALIGN_TOP_MID, 0, 214 - 10);
  if (k == AL_NEGLECT) mk_pill_btn(r, 233, 338, 180, 56, C_DANGER, "CARE NOW", C_TEXT, alert_primary);
  else if (k == AL_RUNAWAY) mk_pill_btn(r, 233, 338, 180, 56, C_FOCUS, "NEW EGG", C_INK, alert_primary);
  else if (k == AL_RESET) {
    mk_pill_btn(r, 163, 330, 120, 56, C_SURF_HI, "CANCEL", C_TEXT, alert_secondary);
    mk_pill_btn(r, 303, 330, 120, 56, C_DANGER, "RESET", C_TEXT, alert_primary);
  } else {
    mk_pill_btn(r, 163, 330, 120, 56, C_SURF_HI, "KEEP", C_TEXT, alert_secondary);
    mk_pill_btn(r, 303, 330, 120, 56, C_FOCUS, "SKIP", C_INK, alert_primary);
  }
  if (cap[0]) mk_label(r, F_M12, C_DIM, cap, 233, 386);
}

// ================================================================== SESSION DONE
static lv_obj_t *dSpark[6], *dPill, *dPillSet, *dPet;
static bool dDemo = false, dSet = false;

static void done_finish(bool user) {
  bool demo = dDemo;
  ov_close();
  if (!demo) study_after_done(user);
  study_ui_refresh();
}

static lv_obj_t *reward_row(lv_obj_t *parent) {
  lv_obj_t *p = mk_box(parent);
  lv_obj_set_size(p, LV_SIZE_CONTENT, 40);
  lv_obj_set_style_min_width(p, 240, 0);
  lv_obj_set_style_radius(p, 20, 0);
  lv_obj_set_style_bg_color(p, COL(C_SURF), 0);
  lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_hor(p, 20, 0);
  lv_obj_set_flex_flow(p, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(p, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(p, 6, 0);
  place(p, 233, 322);
  return p;
}
static void row_item(lv_obj_t *row, const lv_img_dsc_t *ic, const char *txt, uint32_t col, int gapAfter) {
  if (ic) { lv_obj_t *i = lv_img_create(row); lv_img_set_src(i, ic); }
  lv_obj_t *l = lv_label_create(row);
  lv_obj_set_style_text_font(l, F_M16, 0);
  lv_obj_set_style_text_color(l, COL(col), 0);
  lv_label_set_text(l, txt);
  if (gapAfter) lv_obj_set_style_pad_right(l, gapAfter, 0);
}

void ov_open_done(bool demo) {
  lv_obj_t *r = ov_begin(OV_DONE, 255, false);
  dDemo = demo;
  int L = demo ? 25 : T.lastFocusMin;
  dSet = demo ? false : T.lastSetDone;
  lv_obj_add_event_cb(r, [](lv_event_t *e) {
    if (lv_event_get_target(e) == root && millis() - ovT0 > 400) done_finish(false);
  }, LV_EVENT_CLICKED, NULL);
  lv_obj_t *ring = lv_arc_create(r);
  lv_obj_remove_style_all(ring);
  lv_obj_set_size(ring, 444, 444);
  place(ring, 233, 233);
  lv_arc_set_bg_angles(ring, 0, 360);
  lv_obj_set_style_arc_width(ring, 14, LV_PART_MAIN);
  lv_obj_set_style_arc_color(ring, COL(C_FOCUS), LV_PART_MAIN);
  lv_obj_set_style_arc_opa(ring, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE);
  int n = study_long_every(), done = demo ? 2 : T.done;
  for (int i = 0; i < n; i++) mk_circle(r, 10, i < done ? C_FOCUS : C_STROKE, 233 - (n - 1) * 9 + 18 * i, 46);
  static const int SP[6][3] = {{92, 190, 3}, {374, 176, 2}, {84, 276, 3}, {384, 270, 2}, {128, 120, 3}, {338, 118, 2}};
  for (int i = 0; i < 6; i++) dSpark[i] = mk_img(r, &spr_ic_sparkle, SP[i][2], SP[i][0], SP[i][1]);
  mk_label(r, F_U16, C_FOCUS, dSet ? "SET COMPLETE!" : "SESSION DONE!", 233, 80);
  dPet = mk_img(r, pet_sprite(P.form == F_EGG ? F_TEEN : P.form, POSE_HAPPY), 4, 233, 170);
  anim_hop(dPet, 0, 12, 180, LV_ANIM_REPEAT_INFINITE);
  Digits dg;
  dg.create(r, 3, 233, 266, C_FOCUS, 5);
  char b[24];
  snprintf(b, sizeof(b), "%02d:00", L);
  dg.set(b);

  dPill = reward_row(r);
  snprintf(b, sizeof(b), "+%d XP", L);
  row_item(dPill, nullptr, b, C_XP, 8);
  snprintf(b, sizeof(b), "+%d", L / 5);
  row_item(dPill, &spr_ic_coin, b, C_FOCUS, 8);
  row_item(dPill, &spr_ic_heart, "+10", C_HAPPY, 0);
  dPillSet = nullptr;
  if (dSet) {
    dPillSet = reward_row(r);
    lv_obj_t *i = lv_img_create(dPillSet);
    lv_img_set_src(i, &spr_ic_trophy);
    lv_obj_t *l = lv_label_create(dPillSet);
    lv_obj_set_style_text_font(l, F_M14, 0);
    lv_obj_set_style_text_color(l, COL(C_TEXT), 0);
    lv_label_set_text(l, "Set complete! +20 XP +10 coins");
    show(dPillSet, false);
  }
  bool lng = demo ? false : (T.done >= study_long_every());
  int bm = lng ? study_long_min() : study_break_min();
  snprintf(b, sizeof(b), "%s %d:00", lng ? "LONG" : "BREAK", bm);
  mk_pill_btn(r, 233, 382, 180, 52, lng ? C_LONG : C_BREAK, b, C_INK, [](lv_event_t *) { done_finish(true); });
}

static void done_tick(uint32_t ms) {
  uint32_t e = ms - ovT0;
  static uint32_t lastTw = 0;
  if (ms - lastTw >= 300) {
    lastTw = ms;
    for (int i = 0; i < 6; i++) lv_obj_set_style_img_opa(dSpark[i], (esp_random() % 3) ? LV_OPA_COVER : 60, 0);
  }
  if (dPillSet) {
    bool showSet = e > 2000;
    if (showSet) { show(dPill, false); show(dPillSet, true); }
  }
  uint32_t dur = dSet ? 6000 : 4000;
  if (!dDemo && e > dur) done_finish(false);
}

// ================================================================== dispatcher
void ov_tick(uint32_t) {
  uint32_t ms = millis();  // overlays may have been opened after the caller sampled millis()
  switch (kind) {
    case OV_CARE: hub_reason_tick(ms); break;
    case OV_FEED: feed_tick(ms); break;
    case OV_PLAY: case OV_RESULT: ov_play_tick(ms); break;
    case OV_HATCH: hatch_tick(ms); break;
    case OV_EVOLVE: evolve_tick(ms); break;
    case OV_DONE: done_tick(ms); break;
    default: break;
  }
}
