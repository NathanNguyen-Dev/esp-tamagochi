// GARDEN page (320x204): 6 plots (3x2), weather + coins, toolbar Water all / Harvest / Market, study rain.
#include "ui.h"
#include "pet.h"
#include "sound.h"

static lv_obj_t *page, *coinLbl, *weather, *msgLbl, *msgTxt;
static lv_obj_t *plotBox[6], *cropImg[6], *plusBtn[6], *badge[6], *badgeIcon[6], *lockLbl[6], *bar[6];
static lv_obj_t *drops[14];
static uint32_t rainUntil = 0, msgUntil = 0;

static lv_obj_t *decorImg[2];
static int plot_cx(int i) { return 56 + (i % 3) * 104; }
static int plot_cy(int i) { return 70 + (i / 3) * 66; }   // centre of the soil strip

static void garden_msg(const char *t) {
  set_text(msgTxt, t);
  show(msgLbl, true);
  msgUntil = millis() + 2200;
}

static void plot_clicked(lv_event_t *e) {
  int i = ud_int(e);
  int px = plot_cx(i), py = plot_cy(i);
  switch (farm_state(i)) {
    case PL_LOCKED: {
      shake_obj(plotBox[i]);
      garden_msg(i < 5 ? "Unlocks at Lv 3" : "Unlocks at Lv 6");
      sound_play(SND_MISS);
      return;
    }
    case PL_EMPTY: sound_play(SND_TAP); ov_open_plant(i); return;
    case PL_THIRSTY:
    case PL_GROWING:
      farm_water(i);
      for (int k = 0; k < 3; k++) {
        lv_obj_t *d = mk_img(page, &spr_gm_raindrop, px - 14 + k * 14, py - 46);
        anim_float_fade(d, -18, 500, k * 80, true);
      }
      garden_msg("Watered!");
      break;
    case PL_WILTED:
      if (farm_progress(i) >= 1) goto harvest;  // rotten: harvest half
      farm_water(i);
      garden_msg("Revived with water");
      break;
    case PL_RIPE:
    harvest: {
      Item it;
      int n = farm_harvest(i, &it);
      if (n) {
        pet_log("Harvested %d %s", n, ITEMS[it].key);
        sound_play(SND_HARVEST);
        lv_obj_t *s = mk_img(page, ITEMS[it].spr, px, py - 30);
        anim_float_fade(s, 40, 800, 0, true);
        char b[32];
        snprintf(b, sizeof(b), "+%d %s", n, ITEMS[it].name);
        garden_msg(b);
        store_save();
      }
      break;
    }
  }
  garden_refresh();
}

static void water_all(lv_event_t *) {
  farm_water(-1);
  for (int i = 0; i < 6; i++) {
    lv_obj_t *d = mk_img(page, &spr_gm_raindrop, 30 + i * 52, 40);
    anim_float_fade(d, -60, 700, i * 60, true);
  }
  garden_msg("Watered the garden");
  garden_refresh();
}
static void harvest_all(lv_event_t *e) {
  int n = farm_harvest_all();
  if (!n) { shake_obj(lv_event_get_current_target(e)); garden_msg("Nothing is ripe yet"); sound_play(SND_MISS); return; }
  char b[32];
  snprintf(b, sizeof(b), "Harvested %d!", n);
  garden_msg(b);
  garden_refresh();
}
static void market_cb(lv_event_t *) { sound_play(SND_TAP); ov_open_market(false); }

void garden_build(lv_obj_t *t) {
  page = t;
  mk_rect(page, 0, 0, SCR_W, 28, 0, C_SKY);
  mk_rect(page, 0, 28, SCR_W, PAGE_H - 28, 0, C_HILL);
  mk_label_left(page, F_M16, C_INK, "Garden", 34, 14);
  weather = mk_img(page, &spr_ic_sun, 16, 14);
  // bought decor stands on the horizon here (Home is indoors now)
  decorImg[0] = mk_img(page, &spr_dc_fence, 140, 13);
  decorImg[1] = mk_img(page, &spr_dc_sunflower, 200, 13);
  lv_obj_t *cp = mk_rect(page, 238, 3, 78, 22, 11, C_PAPER, 2);
  lv_obj_t *cr = mk_row(cp, 4);
  lv_obj_center(cr);
  row_img(cr, &spr_ic_coin);
  coinLbl = row_lbl(cr, F_M14, C_COIN_TXT, "0");

  for (int i = 0; i < 6; i++) {
    int px = plot_cx(i), py = plot_cy(i);
    plotBox[i] = mk_box(page);  // touch area for the whole plot
    lv_obj_set_pos(plotBox[i], px - 50, py - 44);
    lv_obj_set_size(plotBox[i], 100, 62);
    lv_obj_add_flag(plotBox[i], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(plotBox[i], plot_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    lv_obj_t *soil = mk_rect(plotBox[i], 6, 36, 88, 20, 9, C_SOIL, 2);
    for (int k = 0; k < 3; k++) mk_rect(soil, 12 + k * 24, 6, 14, 3, 1, C_SOIL_DARK);
    cropImg[i] = mk_img(plotBox[i], &spr_crop_seeded, 50, 26);
    plusBtn[i] = mk_circle(plotBox[i], 26, C_PAPER, 50, 22, 2);
    lv_obj_t *pl = lv_img_create(plusBtn[i]);
    lv_img_set_src(pl, &spr_g_plus);
    glyph_ink(pl);
    lv_obj_center(pl);
    badge[i] = mk_circle(plotBox[i], 26, C_PAPER, 84, 12, 2);
    badgeIcon[i] = lv_img_create(badge[i]);
    lv_img_set_src(badgeIcon[i], &spr_ic_drop);
    lv_obj_center(badgeIcon[i]);
    bar[i] = mk_bar(plotBox[i], 14, 58, 72, 4, C_YELLOW);
    lv_obj_set_style_border_width(bar[i], 0, 0);
    lockLbl[i] = mk_row(plotBox[i], 2);
    row_img(lockLbl[i], &spr_ic_lock);
    row_lbl(lockLbl[i], F_M12, C_INK, i < 5 ? "Lv 3" : "Lv 6");
    lv_obj_align(lockLbl[i], LV_ALIGN_TOP_MID, 0, 12);
  }

  const int ty = 172;
  mk_btn(page, 6, ty, 100, 28, C_WATER, "Water all", C_INK, water_all, nullptr, F_M14);
  mk_btn(page, 110, ty, 100, 28, C_YELLOW, "Harvest", C_INK, harvest_all, nullptr, F_M14);
  mk_btn(page, 214, ty, 100, 28, C_PAPER, "Market", C_INK, market_cb, nullptr, F_M14);

  for (int i = 0; i < 14; i++) {
    drops[i] = mk_img(page, &spr_gm_raindrop, 12 + i * 22, 30);
    lv_obj_add_flag(drops[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(drops[i], LV_OBJ_FLAG_CLICKABLE);
  }
  msgLbl = mk_rect(page, 102, 3, 132, 22, 11, C_PAPER, 2);
  msgTxt = lv_label_create(msgLbl);
  lv_obj_set_style_text_font(msgTxt, F_M12, 0);
  lv_obj_center(msgTxt);
  lv_label_set_text(msgTxt, "");
  show(msgLbl, false);
  garden_refresh();
}


void garden_refresh() {
  if (!page) return;
  for (int k = 0; k < 2; k++) {
    uint8_t d = k == 0 ? P.slotL : P.slotR;
    show(decorImg[k], d < DC_N);
    if (d < DC_N) img_set(decorImg[k], DECORS[d].spr);
  }
  char b[16];
  snprintf(b, sizeof(b), "%u", P.coins);
  lv_label_set_text(coinLbl, b);
  img_set(weather, rainUntil > millis() ? &spr_ic_rain : (sky_now() == 2 ? &spr_ic_cloud : &spr_ic_sun));
  for (int i = 0; i < 6; i++) {
    PlotState s = farm_state(i);
    bool locked = s == PL_LOCKED;
    g_opa(plotBox[i], locked ? 170 : 255);
    show(lockLbl[i], locked);
    const lv_img_dsc_t *cs = locked ? nullptr : farm_sprite(i);
    show(cropImg[i], cs != nullptr);
    if (cs) img_set(cropImg[i], cs);
    show(plusBtn[i], s == PL_EMPTY);
    show(bar[i], s == PL_GROWING || s == PL_THIRSTY);
    if (s == PL_GROWING || s == PL_THIRSTY) bar_set(bar[i], (int)(farm_progress(i) * 100), s == PL_THIRSTY ? C_MUTE : C_YELLOW);
    const lv_img_dsc_t *bi = nullptr;
    uint32_t bc = C_INK;
    if (s == PL_THIRSTY) { bi = &spr_ic_drop; bc = C_BLUE; }
    else if (s == PL_RIPE) { bi = &spr_ic_sparkle; bc = C_YELLOW; }
    else if (s == PL_WILTED) { bi = &spr_ic_warn; bc = C_RED; }
    show(badge[i], bi != nullptr);
    if (bi) { lv_img_set_src(badgeIcon[i], bi); g_border_col(badge[i], bc); }
  }
}

void garden_rain() {
  P.pendingRain = 0;
  rainUntil = millis() + 3000;
  sound_play(SND_RAIN);
  for (int i = 0; i < 14; i++) {
    lv_obj_set_y(drops[i], 30 + (i * 37) % 60);
    show(drops[i], true);
  }
  set_text(msgTxt, "Study rain! +growth");
  show(msgLbl, true);
  msgUntil = rainUntil;
  garden_refresh();
}

void garden_tick(uint32_t ms) {
  static uint32_t last = 0, lastRefresh = 0;
  if (rainUntil) {
    if (ms < rainUntil) {
      if (ms - last >= 50) {
        last = ms;
        for (int i = 0; i < 14; i++) {
          int y = lv_obj_get_y(drops[i]) + 6;
          if (y > 150) y = 30;
          lv_obj_set_y(drops[i], y);
        }
      }
    } else {
      rainUntil = 0;
      for (int i = 0; i < 14; i++) show(drops[i], false);
      garden_refresh();
    }
  }
  if (msgUntil && ms > msgUntil) { msgUntil = 0; show(msgLbl, false); }
  if (ms - lastRefresh > 2000) { lastRefresh = ms; garden_refresh(); }
}
