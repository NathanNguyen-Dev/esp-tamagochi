// GARDEN tile (DESIGN.md 4.4)
#include "ui.h"
#include "pet.h"
#include "hw.h"
#include "sound.h"
#include <math.h>

static lv_obj_t *tile, *weather, *coinLbl, *toolbar[3], *toolLbl[3], *rainChip, *rainCloud[2], *title;
static uint32_t msgUntil = 0;
static void garden_msg(const char *t) {
  lv_obj_set_style_text_font(title, F_M16, 0);
  set_text(title, t);
  g_text_col(title, C_RED);
  msgUntil = millis() + 1600;
}
static const int PLOT_XY[6][2] = {{130, 204}, {233, 204}, {336, 204}, {130, 296}, {233, 296}, {336, 296}};
struct PlotUI { lv_obj_t *soil, *crop, *plus, *badge, *badgeIcon, *lock, *lockLbl, *hit; };
static PlotUI pu[6];
static lv_obj_t *drops[20];
static lv_obj_t *decorImg[2];   // v5: bought decor stands on the garden's horizon (Home is indoors now)
static uint32_t rainT0 = 0;
static bool raining = false;

static void fly_to_coins(const lv_img_dsc_t *it, int x, int y) {
  lv_obj_t *o = mk_img(tile, it, 2, x, y);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_time(&a, 550);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
  lv_anim_set_exec_cb(&a, [](void *o, int32_t v) { lv_obj_set_style_translate_x((lv_obj_t *)o, v, 0); });
  lv_anim_set_values(&a, 0, 233 - x);
  lv_anim_start(&a);
  lv_anim_set_exec_cb(&a, [](void *o, int32_t v) { lv_obj_set_style_translate_y((lv_obj_t *)o, v, 0); });
  lv_anim_set_values(&a, 0, 95 - y);
  lv_anim_set_ready_cb(&a, [](lv_anim_t *a) { lv_obj_del((lv_obj_t *)a->var); });
  lv_anim_start(&a);
}

static void drip_burst(int x, int y) {
  for (int i = 0; i < 4; i++) {
    lv_obj_t *d = mk_img(tile, &spr_gm_raindrop, 2, x - 30 + i * 20, y - 70 - (i % 2) * 14);
    anim_float_fade(d, 0, -40, 500, i * 70, true);
  }
}

static void plot_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  int px = PLOT_XY[i][0], py = PLOT_XY[i][1];
  switch (farm_state(i)) {
    case PL_LOCKED: shake_obj(pu[i].soil, 4); garden_msg(i == 4 ? "Unlocks at Lv 3" : "Unlocks at Lv 6"); sound_play(SND_MISS); break;
    case PL_EMPTY: sound_play(SND_TAP); ov_open_plant(i); break;
    case PL_GROWING:
    case PL_THIRSTY:
      farm_water(i);
      drip_burst(px, py);
      break;
    case PL_WILTED:
      if (farm_progress(i) >= 1) goto harvest;  // rotten: harvest half
      farm_water(i);
      drip_burst(px, py);
      break;
    case PL_RIPE:
    harvest: {
      Item it;
      int n = farm_harvest(i, &it);
      if (n) {
        pet_log("Harvested %d %s", n, ITEMS[it].key);
        sound_play(SND_HARVEST);
        fly_to_coins(ITEMS[it].spr, px, py - 24);
        for (int k = 0; k < 2; k++) {
          lv_obj_t *s = mk_img(tile, &spr_ic_sparkle, 2, px - 20 + k * 40, py - 40);
          anim_float_fade(s, 0, 20, 600, k * 100, true);
        }
        store_save();
      }
      break;
    }
  }
  garden_refresh();
}

static void water_all(lv_event_t *) {
  farm_water(-1);
  for (int i = 0; i < farm_unlocked(); i++)
    if (P.plots[i].crop != CR_NONE) drip_burst(PLOT_XY[i][0], PLOT_XY[i][1]);
  garden_refresh();
}
static void harvest_all(lv_event_t *e) {
  int n = farm_harvest_all();
  if (!n) { shake_obj(lv_event_get_current_target(e)); garden_msg("Nothing is ripe yet"); return; }
  for (int i = 0; i < 2; i++) fly_to_coins(&spr_it_carrot, 200 + i * 60, 260);
  garden_refresh();
}
static void market_cb(lv_event_t *) { sound_play(SND_TAP); ov_open_market(false); }

void garden_build(lv_obj_t *t) {
  tile = t;
  scene_img(tile, SC_FIELD);
  decorImg[0] = mk_img(tile, &spr_dc_fence, 2, 104, 124);
  decorImg[1] = mk_img(tile, &spr_dc_sunflower, 2, 362, 124);
  title = mk_label(tile, F_M20, C_INK, "Garden", 233, 62);
  weather = mk_img(tile, &spr_ic_sun, 2, 151, 64);
  lv_obj_t *cp = mk_rect(tile, 233 - 50, 95 - 13, 100, 26, 13, C_PAPER, 2);
  lv_obj_t *ci = lv_img_create(cp);
  lv_img_set_src(ci, sx(&spr_ic_coin, 1));
  lv_obj_align(ci, LV_ALIGN_LEFT_MID, 8, 0);
  coinLbl = lv_label_create(cp);
  lv_obj_set_style_text_font(coinLbl, F_M16, 0);
  lv_obj_set_style_text_color(coinLbl, COL(C_INK), 0);
  lv_obj_align(coinLbl, LV_ALIGN_LEFT_MID, 32, 0);

  for (int i = 0; i < 6; i++) {
    int px = PLOT_XY[i][0], py = PLOT_XY[i][1];
    PlotUI &u = pu[i];
    u.soil = mk_rect(tile, px - 46, py - 18, 92, 40, 14, C_SOIL, 3);
    for (int dx = -24; dx <= 24; dx += 24) {
      lv_obj_t *f = mk_rect(u.soil, 0, 0, 16, 4, 2, C_SOIL_DARK);
      lv_obj_align(f, LV_ALIGN_CENTER, dx, 0);
    }
    u.crop = mk_img(tile, &spr_crop_seeded, 3, px, py - 24);
    u.plus = mk_circle(tile, 36, C_PAPER, px, py - 26, 2);
    lv_obj_t *pl = lv_img_create(u.plus);
    lv_img_set_src(pl, sx(&spr_g_plus, 1));
    tint(pl, C_INK);
    lv_obj_center(pl);
    u.lock = mk_img(tile, &spr_ic_lock, 1, px, py - 30);
    u.lockLbl = mk_label(tile, F_M12, C_INK, i == 4 ? "Lv 3" : "Lv 6", px, py - 12);
    u.badge = mk_circle(tile, 30, C_PAPER, px + 38, py - 50, 2);
    u.badgeIcon = lv_img_create(u.badge);
    lv_img_set_src(u.badgeIcon, sx(&spr_ic_drop, 1));
    lv_obj_center(u.badgeIcon);
    u.hit = mk_box(tile);
    lv_obj_set_size(u.hit, 100, 96);
    lv_obj_set_pos(u.hit, px - 50, py - 74);
    lv_obj_add_flag(u.hit, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(u.hit, plot_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  }
  toolbar[0] = mk_round_btn(tile, 60, 165, 364, &spr_ic_water, 2, water_all);
  toolbar[1] = mk_round_btn(tile, 60, 233, 370, &spr_ic_play, 2, harvest_all);
  toolbar[2] = mk_round_btn(tile, 60, 301, 364, &spr_ic_market, 2, market_cb);
  static const char *TL[3] = {"Water", "Harvest", "Market"};
  static const int TX[3] = {165, 233, 301}, TY[3] = {404, 410, 404};
  for (int i = 0; i < 3; i++) toolLbl[i] = mk_label(tile, F_M12, C_INK, TL[i], TX[i], TY[i]);

  rainCloud[0] = mk_img(tile, &spr_gm_cloud_big, 2, 150, 140);
  rainCloud[1] = mk_img(tile, &spr_gm_cloud_big, 2, 316, 128);
  for (int i = 0; i < 20; i++) {
    drops[i] = mk_img(tile, &spr_gm_raindrop, 2, 70 + (i * 53) % 330, 130 + (i * 37) % 190);
    show(drops[i], false);
  }
  lv_obj_t *ri, *rl;
  rainChip = mk_chip(tile, 360, &ri, &rl);
  chip_set(rainChip, ri, rl, &spr_ic_rain, C_BLUE, "Study rain! +1 growth");
  show(rainChip, false);
  show(rainCloud[0], false);
  show(rainCloud[1], false);
  garden_refresh();
}

void garden_rain() {
  P.pendingRain = 0;
  raining = true;
  rainT0 = millis();
  for (int i = 0; i < 2; i++) show(rainCloud[i], true);
  for (int i = 0; i < 20; i++) show(drops[i], true);
  show(rainChip, true);
  for (int i = 0; i < 3; i++) { show(toolbar[i], false); show(toolLbl[i], false); }
  sound_play(SND_RAIN);
}

void garden_refresh() {
  for (int k = 0; k < 2; k++) {
    uint8_t d = k == 0 ? P.slotL : P.slotR;
    show(decorImg[k], d < DC_N);
    if (d < DC_N) set_img(decorImg[k], DECORS[d].spr, 2);
  }
  char b[12];
  snprintf(b, sizeof(b), "%u", P.coins);
  set_text(coinLbl, b);
  int sky = sky_now();
  set_img(weather, raining ? &spr_ic_rain : (sky == 0 ? &spr_ic_sun : &spr_ic_cloud), 2);
  for (int i = 0; i < 6; i++) {
    PlotUI &u = pu[i];
    PlotState s = farm_state(i);
    bool locked = s == PL_LOCKED;
    g_opa(u.soil, locked ? 120 : LV_OPA_COVER);
    show(u.lock, locked);
    show(u.lockLbl, locked);
    show(u.plus, s == PL_EMPTY);
    const lv_img_dsc_t *cs = locked ? nullptr : farm_sprite(i);
    show(u.crop, cs != nullptr);
    if (cs) set_img(u.crop, cs, 3);
    const lv_img_dsc_t *bi = nullptr;
    uint32_t bc = C_INK;
    if (s == PL_THIRSTY) { bi = &spr_ic_drop; bc = C_BLUE; }
    else if (s == PL_RIPE) { bi = &spr_ic_sparkle; bc = C_YELLOW; }
    else if (s == PL_WILTED) { bi = &spr_ic_warn; bc = C_RED; }
    show(u.badge, bi != nullptr);
    if (bi) {
      set_img(u.badgeIcon, bi, 1);
      g_border_col(u.badge, bc);
    }
  }
}

void garden_tick(uint32_t ms) {
  static uint32_t last = 0;
  if (msgUntil && (int32_t)(ms - msgUntil) > 0) {
    msgUntil = 0;
    lv_obj_set_style_text_font(title, F_M20, 0);
    set_text(title, "Garden");
    g_text_col(title, C_INK);
  }
  if (ms - last > 1000) { last = ms; garden_refresh(); }
  if (!raining) return;
  uint32_t e = ms - rainT0;
  if (e > 3000) {
    raining = false;
    for (int i = 0; i < 2; i++) show(rainCloud[i], false);
    for (int i = 0; i < 20; i++) show(drops[i], false);
    show(rainChip, false);
    for (int i = 0; i < 3; i++) { show(toolbar[i], true); show(toolLbl[i], true); }
    garden_refresh();
    return;
  }
  int dy = (int)(e * 60 / 1000);
  for (int i = 0; i < 20; i++) {
    int y0 = 130 + (i * 37) % 190;
    int y = (y0 - 130 + dy) % 190;
    g_translate_y(drops[i], y - (y0 - 130));
  }
}
