// HOME tile (DESIGN.md 4.1, section 5)
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include "snap.h"
#include <math.h>

static lv_obj_t *tile, *sceneImg;
static SceneKind curScene = SC_MEADOW_DAY;
static Digits clockD;
static lv_obj_t *infoPill, *coinLbl, *battBox, *battNub, *battFill, *battLbl;
static lv_obj_t *timerPill, *timerLbl;
static lv_obj_t *arcs[4], *badges[4], *statWrap[4], *statImg[4];
static lv_img_dsc_t *statSnap[4];
struct Box { int x, y, w, h; };
static Box statBox[4];
static void stat_bake(int i) {  // re-render one stat into its cached image
  if (statSnap[i] && snap_retake(statWrap[i], LV_IMG_CF_TRUE_COLOR_ALPHA, statSnap[i])) {
    lv_obj_invalidate(statImg[i]);  // same buffer, new pixels
    return;
  }
  lv_img_dsc_t *snap = snap_take(statWrap[i], LV_IMG_CF_TRUE_COLOR_ALPHA);
  if (!snap) return;
  lv_img_set_src(statImg[i], snap);
  if (statSnap[i]) snap_free(statSnap[i]);
  statSnap[i] = snap;
}
static lv_obj_t *shadow;
static PetView pet;
static lv_obj_t *mudImg[3];
static lv_obj_t *chip, *chipIcon, *chipLbl;
static lv_obj_t *careBtn, *careIcon;
static lv_obj_t *zzz[2];
static lv_obj_t *itemImg, *medImg, *eatOv;

struct StatDef { int a0, a1; uint32_t col; const lv_img_dsc_t *icon; int ix, iy; };
static const StatDef STATS[4] = {
  {200, 240, C_ORANGE, &spr_ic_food, 101, 123},
  {120, 160, C_PINK, &spr_ic_heart, 101, 343},
  {300, 340, C_YELLOW, &spr_ic_bolt, 365, 123},
  {20, 60, C_WATER, &spr_ic_drop, 365, 343},
};
static const int MUD_XY[3][2] = {{148, 322}, {322, 326}, {110, 296}};

static uint8_t actK = ACT_NONE;
static uint32_t actT0 = 0;
static int actArg = 0, actStep = 0;
static char fbTxt[40];
static const lv_img_dsc_t *fbIcon = nullptr;
static uint32_t fbCol = C_INK, fbUntil = 0;
static int lastSky = -1;
static int lastArcVal[4] = {-1, -1, -1, -1};
static uint32_t nextVariety = 0;
static uint8_t pokes = 0;        // taps during the pat cooldown: tickle -> angry -> rude
static uint32_t lastPoke = 0;
static bool greeted = false;     // she waves once after boot
#define PET_CY 234               // grown sprite centre: feet on the floor line (y 310)

// screen position of a point on the character's 64x64 canvas
static int pet_sx(int canvasX) { return 233 + (canvasX - PIX_CANVAS / 2) * pet.px; }
static int pet_sy(int canvasY) { return PET_CY + (PIX_FEET_Y - PIX_CANVAS / 2) * pet_px(3, 1) - (PIX_FEET_Y - canvasY) * pet.px; }

bool home_busy() { return actK != ACT_NONE; }

void home_feedback(const char *txt, const lv_img_dsc_t *icon, uint32_t col, uint32_t ms) {
  strlcpy(fbTxt, txt, sizeof(fbTxt));
  fbIcon = icon;
  fbCol = col;
  fbUntil = millis() + ms;
}

static void heart_pop(int x, int y) {
  lv_obj_t *h = mk_img(tile, &spr_ic_heart, 2, x, y);
  anim_float_fade(h, y, 40, 900, 0, true);
}

// ------------------------------------------------------------------ events
static void care_clicked(lv_event_t *) { sound_play(SND_TAP); ov_open_care(); }
static void pet_clicked(lv_event_t *) {
  if (actK != ACT_NONE && actK != ACT_PET) return;
  if (pet_asleep()) { ov_open_care(); return; }
  uint32_t ms = millis();
  if (pet_tap()) { pokes = 0; home_action(ACT_PET); return; }
  if (ms - lastPoke > 8000) pokes = 0;
  lastPoke = ms;
  pokes++;
  if (pokes <= 2) { pet.hop(1); home_feedback("Hehe, that tickles!", &spr_ic_heart, C_PINK, 1500); }
  else if (pokes <= 4) home_action(ACT_ANGRY, 1);
  else { pokes = 0; home_action(ACT_RUDE, 1); }
}
static void timer_clicked(lv_event_t *) { ui_goto(TILE_STUDY, true); }

static lv_obj_t *mk_stat_arc(lv_obj_t *p, const StatDef &d) {
  lv_obj_t *a = lv_arc_create(p);
  lv_obj_remove_style_all(a);
  lv_obj_set_size(a, 438, 438);
  place(a, 233, 233);
  lv_arc_set_bg_angles(a, d.a0, d.a1);
  lv_arc_set_range(a, 0, 100);
  lv_arc_set_value(a, 50);
  lv_obj_clear_flag(a, LV_OBJ_FLAG_CLICKABLE);
  for (lv_part_t part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
    lv_obj_set_style_arc_width(a, 9, part);
    lv_obj_set_style_arc_rounded(a, true, part);
    lv_obj_set_style_arc_opa(a, LV_OPA_COVER, part);
  }
  lv_obj_set_style_arc_color(a, COL(C_TRACK), LV_PART_MAIN);
  lv_obj_set_style_arc_color(a, COL(d.col), LV_PART_INDICATOR);
  return a;
}

void home_build(lv_obj_t *t) {
  tile = t;
  lv_obj_add_event_cb(tile, [](lv_event_t *e) {
    if (lv_event_get_target(e) == tile && P.lightsOff) { sound_play(SND_TAP); ov_open_care(); }
  }, LV_EVENT_CLICKED, NULL);
  curScene = (SceneKind)(SC_MEADOW_DAY + sky_now());
  lastSky = -1;  // first home_tick applies the sky look (clock colour, clouds)
  sceneImg = scene_img(tile, curScene);

  shadow = mk_rect(tile, 233 - 56, 310 - 7, 112, 14, 7, C_INK);   // soft floor shadow under her feet
  lv_obj_set_style_bg_opa(shadow, 46, 0);
  for (int i = 0; i < 3; i++) {
    mudImg[i] = mk_img(tile, &spr_ic_mud, 3, MUD_XY[i][0], MUD_XY[i][1]);
    show(mudImg[i], false);
  }
  pet.create(tile, 3, 233, PET_CY);
  lv_obj_add_flag(pet.img, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(pet.img, pet_clicked, LV_EVENT_CLICKED, NULL);
  itemImg = mk_img(tile, &spr_it_carrot, 2, 300, 250);  // legacy side item (unused while eat frames have paws)
  eatOv = lv_img_create(pet.img);
  lv_obj_clear_flag(eatOv, LV_OBJ_FLAG_CLICKABLE);
  show(eatOv, false);
  medImg = mk_img(tile, &spr_ic_med, 2, 233, 400);
  show(itemImg, false);
  show(medImg, false);
  zzz[0] = mk_img(tile, &spr_ic_zzz, 2, 300, 150);
  zzz[1] = mk_img(tile, &spr_ic_zzz, 1, 326, 128);
  for (auto z : zzz) show(z, false);

  for (int i = 0; i < 4; i++) {
    // Each stat (rim arc + badge) is drawn by LVGL into a hidden wrapper and cached as a small image:
    // anti-aliased arcs are expensive to redraw on every frame of a page swipe.
    const StatDef &d = STATS[i];
    int x0 = 999, y0 = 999, x1 = -999, y1 = -999;
    for (int a = d.a0; a <= d.a1; a += 2)
      for (int r : {208, 225}) {
        int px = 233 + (int)(r * cosf(a * 0.0174533f)), py = 233 + (int)(r * sinf(a * 0.0174533f));
        x0 = min(x0, px); x1 = max(x1, px); y0 = min(y0, py); y1 = max(y1, py);
      }
    x0 = min(x0 - 6, d.ix - 22); y0 = min(y0 - 6, d.iy - 22); x1 = max(x1 + 6, d.ix + 22); y1 = max(y1 + 6, d.iy + 22);
    statBox[i] = {x0, y0, x1 - x0, y1 - y0};
    statWrap[i] = mk_box(tile);
    lv_obj_set_size(statWrap[i], x1 - x0, y1 - y0);
    lv_obj_set_pos(statWrap[i], x0, y0);
    lv_obj_add_flag(statWrap[i], LV_OBJ_FLAG_HIDDEN);
    arcs[i] = mk_stat_arc(statWrap[i], d);
    lv_obj_align(arcs[i], LV_ALIGN_TOP_LEFT, 233 - 219 - x0, 233 - 219 - y0);
    badges[i] = mk_circle(statWrap[i], 40, C_PAPER, 0, 0, 3, C_INK);
    lv_obj_align(badges[i], LV_ALIGN_TOP_LEFT, d.ix - 20 - x0, d.iy - 20 - y0);
    lv_obj_t *ic = lv_img_create(badges[i]);
    lv_img_set_src(ic, sx(d.icon, 1));
    lv_obj_center(ic);
    statImg[i] = lv_img_create(tile);
    lv_obj_clear_flag(statImg[i], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(statImg[i], x0, y0);
  }

  clockD.create(tile, 2, 233, 62, C_INK, 5);
  clockD.set("00:00");

  infoPill = mk_rect(tile, 233 - 82, 101 - 14, 164, 28, 14, C_PAPER, 2);
  lv_obj_t *ci = lv_img_create(infoPill);
  lv_img_set_src(ci, sx(&spr_ic_coin, 1));
  lv_obj_align(ci, LV_ALIGN_LEFT_MID, 20 - 10 - 2, 0);
  coinLbl = lv_label_create(infoPill);
  lv_obj_set_style_text_font(coinLbl, F_M16, 0);
  lv_obj_set_style_text_color(coinLbl, COL(C_INK), 0);
  lv_obj_align(coinLbl, LV_ALIGN_LEFT_MID, 34 - 2, 0);
  battBox = mk_box(infoPill);
  lv_obj_set_size(battBox, 22, 12);
  lv_obj_align(battBox, LV_ALIGN_LEFT_MID, 94 - 2, 0);
  lv_obj_set_style_border_width(battBox, 2, 0);
  lv_obj_set_style_border_color(battBox, COL(C_INK), 0);
  lv_obj_set_style_border_opa(battBox, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(battBox, 3, 0);
  battNub = mk_rect(infoPill, 0, 0, 3, 6, 1, C_INK);
  lv_obj_align(battNub, LV_ALIGN_LEFT_MID, 116 - 2, 0);
  battFill = mk_rect(infoPill, 0, 0, 14, 6, 1, C_GREEN);
  lv_obj_align(battFill, LV_ALIGN_LEFT_MID, 97 - 2, 0);
  battLbl = lv_label_create(infoPill);
  lv_obj_set_style_text_font(battLbl, F_M16, 0);
  lv_obj_set_style_text_color(battLbl, COL(C_INK), 0);
  lv_obj_align(battLbl, LV_ALIGN_LEFT_MID, 124 - 2, 0);

  timerPill = mk_rect(tile, 233 - 64, 101 - 14, 128, 28, 14, C_PAPER, 3, C_RED);
  lv_obj_add_flag(timerPill, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(timerPill, 12);
  lv_obj_add_event_cb(timerPill, timer_clicked, LV_EVENT_CLICKED, NULL);
  lv_obj_t *ti = lv_img_create(timerPill);
  lv_img_set_src(ti, sx(&spr_ic_study, 1));
  lv_obj_align(ti, LV_ALIGN_CENTER, -40, 0);
  timerLbl = lv_label_create(timerPill);
  lv_obj_set_style_text_font(timerLbl, F_M16, 0);
  lv_obj_align(timerLbl, LV_ALIGN_CENTER, 10, 0);
  show(timerPill, false);

  chip = mk_chip(tile, 346, &chipIcon, &chipLbl);
  show(chip, false);

  careBtn = mk_round_btn(tile, 68, 233, 398, &spr_ic_heart, 2, care_clicked);
  careIcon = lv_obj_get_child(careBtn, 0);
  lv_obj_set_ext_click_area(careBtn, 6);
  nextVariety = millis() + 20000;
}

// ------------------------------------------------------------------ actions
void home_action(uint8_t act, int arg) {
  actK = act;
  actArg = arg;
  actT0 = millis();
  actStep = 0;
  show(itemImg, false);
  show(medImg, false);
  show(eatOv, false);           // overlays are strictly tied to the current action's pose
  pet.holdItem = -1;
  char b[40];
  switch (act) {
    case ACT_EAT: {
      const ItemInfo &f = ITEMS[arg & 0xFF];
      pet.set_pose(PS_EAT);
      pet.restart();
      sound_play(SND_EAT);
      if (f.happy < 0) home_feedback("Fried beef... burnt?", f.spr, C_DIM, 2700);
      else if (arg & 0x100) home_feedback("Again? Cook for me!", &spr_ic_kitchen, C_DIM, 3000);
      else {
        snprintf(b, sizeof(b), "Yum! %s", f.effect);
        char *dbl = strstr(b, "  ");
        if (dbl) *dbl = 0;  // first effect only: keeps the chip clear of the badges
        home_feedback(b, f.spr, C_ORANGE, 2600);
      }
      break;
    }
    case ACT_BATH:
      home_feedback("Splish splash!", &spr_ic_bath, C_BLUE, 1600);
      for (int i = 0; i < 6; i++) {
        static const int BX[6] = {170, 300, 150, 320, 200, 270};
        lv_obj_t *bb = mk_img(tile, &spr_ic_bath, 2, BX[i], 290 - (i % 3) * 30);
        anim_float_fade(bb, 0, 70, 1100, i * 120, true);
      }
      break;
    case ACT_MED:
      set_img(medImg, &spr_ic_med, 2);
      show(medImg, true);
      place(medImg, 233, 395);
      break;
    case ACT_PET:
      pet.set_pose(PS_LOVE);
      pet.restart();
      pet.hop(1);
      home_feedback("Moe moe kyun~", &spr_ic_heart, C_PINK, 1500);
      sound_play(SND_HAPPY);
      break;
    case ACT_REFUSE:
      pet.set_pose(PS_ANGRY);
      pet.restart();
      home_feedback("No thanks!", &spr_ic_heart_empty, C_DIM);
      break;
    case ACT_LIGHTS_OFF: home_feedback("Good night! Charging...", &spr_ic_sleep, C_BLUE); break;
    case ACT_LIGHTS_ON:
      actArg = (arg || P.energy < 50) ? 1 : 0;   // woken early: she is not amused
      if (actArg) { home_feedback("5 more min... charging", &spr_ic_sleep, C_BLUE); sound_play(SND_MISS); }
      else home_feedback("Fully charged! Morning!", &spr_ic_sun, C_ORANGE);
      break;
    case ACT_HAPPY: pet.set_pose(PS_CHEER); pet.restart(); pet.hop(2); sound_play(SND_HAPPY); break;
    case ACT_SAD: pet.set_pose(PS_SULK); pet.restart(); break;
    case ACT_HI:
      pet.set_pose(PS_HI);
      pet.restart();
      if (arg) { snprintf(b, sizeof(b), "%s", arg == 2 ? "Wheee!" : "Nice to meet you!"); home_feedback(b, &spr_ic_heart, C_PINK, 1800); }
      break;
    case ACT_ANGRY:
      pet.set_pose(PS_ANGRY);
      pet.restart();
      if (arg) { home_feedback("Stop poking me!", &spr_ic_warn, C_RED, 1800); sound_play(SND_MISS); }
      break;
    case ACT_RUDE:
      pet.set_pose(PS_RUDE);
      pet.restart();
      if (arg) { home_feedback("Hmph!", &spr_ic_heart_empty, C_DIM, 2400); sound_play(SND_MISS); }
      break;
    case ACT_WATER: if (arg) home_feedback("Watering the garden", &spr_ic_water, C_BLUE); break;
    case ACT_HARVEST: pet.holdItem = g_lastHarvest; pet.hop(2); if (arg) home_feedback("Harvested!", &spr_ic_sparkle, C_GREEN); break;
    case ACT_COOK: break;
  }
}

static void end_action() {
  actK = ACT_NONE;
  show(eatOv, false);
  pet.holdItem = -1;
  show(itemImg, false);
  show(medImg, false);
  lv_obj_set_style_translate_x(pet.img, 0, 0);
}

static uint8_t run_action(uint32_t ms) {
  uint32_t e = ms - actT0;
  switch (actK) {
    case ACT_EAT: {
      // The artist's 2.8 s eating animation: she eyes the food (held at her chest), throws her arms up as it goes in,
      // then chews with crumbs flying. The reaction follows: hearts, a sulk ("again?") or anger (burnt).
      const ItemInfo &f = ITEMS[actArg & 0xFF];
      if (e < 2800) {
        if (e < 1400) {
          const lv_img_dsc_t *d = sx(f.spr, 2);
          if (lv_img_get_src(eatOv) != d) lv_img_set_src(eatOv, d);
          pet_hold_place(pet.img, eatOv, 32, e >= 900 ? 35 : 42);   // chest, then up to her mouth
          show(eatOv, true);
        } else {
          show(eatOv, false);
        }
        return PS_EAT;
      }
      bool yuck = f.happy < 0, again = actArg & 0x100;
      if (actStep == 0) {
        actStep = 1;
        show(eatOv, false);
        pet.restart();
        if (yuck) { home_feedback("Yuck! I burnt it again!", f.spr, C_RED, 2000); sound_play(SND_MISS); }
        else if (!again) { pet.hop(1); sound_play(SND_HAPPY); }
      }
      if (e < 2800 + 1500) return yuck ? PS_ANGRY : again ? PS_SULK : PS_LOVE;
      break;
    }
    case ACT_BATH: {
      lv_opa_t o = e < 1200 ? (lv_opa_t)(255 - 255 * e / 1200) : 0;
      for (int i = 0; i < 3; i++) if (!lv_obj_has_flag(mudImg[i], LV_OBJ_FLAG_HIDDEN)) g_img_opa(mudImg[i], o);
      if (e < 1500) return PS_HAPPY;
      if (actStep == 0) { actStep = 1; home_feedback("So fresh!", &spr_ic_drop, C_BLUE); sound_play(SND_HAPPY); }
      for (int i = 0; i < 3; i++) g_img_opa(mudImg[i], LV_OPA_COVER);
      break;
    }
    case ACT_MED: {
      if (e < 400) {
        place(medImg, 233 + 40 * (400 - (int)e) / 400, 395 - (395 - 250) * (int)e / 400);
        return PS_SICK;
      }
      if (e < 900) { show(medImg, false); return PS_EAT; }
      if (actStep == 0) {
        actStep = 1;
        if (actArg == 2) { home_feedback("Bug patched!", &spr_ic_heart, C_GREEN); pet.hop(1); sound_play(SND_HAPPY); }
        else home_feedback("One more dose...", &spr_ic_med, C_RED);
      }
      if (e < 1900) return actArg == 2 ? PS_HAPPY : PS_SICK;
      break;
    }
    case ACT_PET: if (e < 1500) return PS_LOVE; break;
    case ACT_REFUSE:
      if (e < 600) { g_translate_x(pet.img, ((e / 100) & 1) ? 4 : -4); return PS_ANGRY; }
      g_translate_x(pet.img, 0);
      if (e < 1500) return PS_ANGRY;
      break;
    case ACT_LIGHTS_OFF: if (e < 300) return PS_SLEEP; break;
    case ACT_LIGHTS_ON: if (e < (actArg ? 2400u : 1900u)) return actArg ? PS_RUDE : PS_HI; break;
    case ACT_HAPPY: if (e < 1200) return PS_CHEER; break;
    case ACT_SAD: if (e < 3000) return PS_SULK; break;
    case ACT_HI: if (e < 1900) return PS_HI; break;
    case ACT_ANGRY: if (e < 1800) return PS_ANGRY; break;
    case ACT_RUDE: if (e < 2600) return PS_RUDE; break;
    case ACT_WATER: {
      if (e > 2400) break;
      if (actStep < 3 && e > (uint32_t)(300 + actStep * 450)) {
        lv_obj_t *d = mk_img(tile, &spr_gm_raindrop, 1, pet_sx(53), pet_sy(40));
        anim_float_fade(d, 0, -30, 600, 0, true);
        actStep++;
      }
      return PS_WATER;
      break;
    }
    case ACT_HARVEST: if (e < 2400) return PS_HARVEST; break;  // pose lasts as long as the chip
    case ACT_COOK: if (e < 2000) return PS_COOK; break;
  }
  end_action();
  return 255;
}

// ------------------------------------------------------------------ periodic
static void update_chip(uint32_t ms) {
  char b[48];
  bool sleepy = !pet_asleep() && (P.energy < 20 || pet_is_night());
  if (P.lightsOff) { chip_set(chip, chipIcon, chipLbl, nullptr, C_SLEEPTXT, "Recharging " BULLET " lights off"); return; }
  if ((int32_t)(fbUntil - ms) > 0) { chip_set(chip, chipIcon, chipLbl, fbIcon, fbCol, fbTxt); return; }
  if (P.dozing) { snprintf(b, sizeof(b), "%s dozed off...", nick()); chip_set(chip, chipIcon, chipLbl, &spr_ic_sleep, C_BLUE, b); return; }
  if (P.sick) { snprintf(b, sizeof(b), "%s is glitching...", nick()); chip_set(chip, chipIcon, chipLbl, &spr_ic_sick, C_RED, b); return; }
  if (P.neglectH >= 12) { snprintf(b, sizeof(b), "%s feels lonely...", nick()); chip_set(chip, chipIcon, chipLbl, &spr_ic_warn, C_RED, b); return; }
  if (P.hunger < 25) { chip_set(chip, chipIcon, chipLbl, &spr_ic_food, C_ORANGE, "I'm hungry..."); return; }
  if (P.mess >= 2 || P.hygiene < 30) { chip_set(chip, chipIcon, chipLbl, &spr_ic_drop, C_BLUE, "All muddy!"); return; }
  if (farm_any_ripe()) { chip_set(chip, chipIcon, chipLbl, &spr_ic_sparkle, C_GREEN, "Veggies are ready!"); return; }
  if (farm_any_thirsty(3600)) { chip_set(chip, chipIcon, chipLbl, &spr_ic_water, C_BLUE, "The garden is thirsty"); return; }
  if (sleepy) { snprintf(b, sizeof(b), "%s: low battery...", nick()); chip_set(chip, chipIcon, chipLbl, &spr_ic_sleep, C_BLUE, b); return; }
  if (P.happy < 25) { chip_set(chip, chipIcon, chipLbl, &spr_ic_heart_empty, C_PINK, "Play with me?"); return; }
  if (study_focus_running()) { chip_set(chip, chipIcon, chipLbl, &spr_ic_study, C_RED, "Studying with you"); return; }
  chip_set(chip, chipIcon, chipLbl, nullptr, C_INK, nullptr);
}

static void apply_sky(int sky) {
  lastSky = sky;
  bool night = sky == 2;
  SceneKind k = (SceneKind)(SC_MEADOW_DAY + sky);
  scene_swap(sceneImg, curScene, k);
  curScene = k;
  clockD.color(night ? C_PAPER : C_INK);
}

void home_refresh() {
  float vals[4] = {P.hunger, P.happy, P.energy, P.hygiene};
  for (int i = 0; i < 4; i++) {
    int v = (int)(vals[i] + 0.5f);
    if (v != lastArcVal[i]) {
      lv_arc_set_value(arcs[i], v);
      g_arc_opa(arcs[i], v > 0 ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_INDICATOR);
      g_arc_col(arcs[i], v < 25 ? C_RED : STATS[i].col, LV_PART_INDICATOR);
      g_border_col(badges[i], v < 25 ? C_RED : C_INK);
      lastArcVal[i] = v;
      stat_bake(i);
    }
  }
  char b[16];
  snprintf(b, sizeof(b), "%u", P.coins);
  set_text(coinLbl, b);
  int bp = hw_batt_pct();
  if (bp < 0) snprintf(b, sizeof(b), "USB");
  else snprintf(b, sizeof(b), "%d%%", bp);
  set_text(battLbl, b);
  int fillPct = bp < 0 ? 100 : bp;
  g_width(battFill, max(2, 16 * fillPct / 100));
  g_bg_col(battFill, fillPct < 20 ? C_RED : C_GREEN);
  for (int i = 0; i < 3; i++) show(mudImg[i], i < P.mess && actK != ACT_BATH ? true : (actK == ACT_BATH && !lv_obj_has_flag(mudImg[i], LV_OBJ_FLAG_HIDDEN)));
}

void home_tick(uint32_t ms) {
  static uint32_t lastRefresh = 0;
  uint32_t t = now_s();
  char b[16];
  snprintf(b, sizeof(b), "%02d:%02d", hw_hour(t), hw_minute(t));
  clockD.set(b);
  clockD.colon_visible((ms % 1000) < 500);

  int sky = sky_now();
  if (sky != lastSky) apply_sky(sky);
  bool asleep = pet_asleep();
  for (int i = 0; i < 2; i++) {
    if (asleep && !lv_obj_has_flag(zzz[i], LV_OBJ_FLAG_HIDDEN)) continue;
    if (asleep) {
      show(zzz[i], true);
      lv_anim_t a;
      lv_anim_init(&a);
      lv_anim_set_var(&a, zzz[i]);
      lv_anim_set_exec_cb(&a, [](void *o, int32_t v) {
        lv_obj_set_style_translate_y((lv_obj_t *)o, -v * 30 / 255, 0);
        lv_obj_set_style_img_opa((lv_obj_t *)o, v < 40 ? v * 6 : 255 - v, 0);
      });
      lv_anim_set_values(&a, 0, 255);
      lv_anim_set_time(&a, 2000);
      lv_anim_set_delay(&a, i * 1000);
      lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
      lv_anim_set_repeat_delay(&a, 1000);
      lv_anim_start(&a);
    } else if (!lv_obj_has_flag(zzz[i], LV_OBJ_FLAG_HIDDEN)) {
      lv_anim_del(zzz[i], NULL);
      show(zzz[i], false);
    }
  }
  set_img(careIcon, P.lightsOff ? &spr_ic_sleep : &spr_ic_heart, 2);

  if (study_phase_active()) {
    show(infoPill, false);
    show(timerPill, true);
    uint8_t m = study_mode();
    uint8_t base = m == T_PAUSED ? T.pausedFrom : m;
    uint32_t col = base == T_BREAK ? C_GREEN : base == T_LONG ? C_BLUE : C_RED;
    if (m == T_PAUSED) col = C_MUTE;
    uint32_t r = study_remain_s();
    snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)(r / 60), (unsigned long)(r % 60));
    set_text(timerLbl, b);
    g_text_col(timerLbl, col);
    g_border_col(timerPill, col);
  } else {
    show(infoPill, true);
    show(timerPill, false);
  }

  if (ms - lastRefresh >= 250) { lastRefresh = ms; home_refresh(); }

  // pending farm pose (watered/harvested elsewhere) and idle variety
  if (ui_tile() == TILE_HOME && ov_kind() == OV_NONE && actK == ACT_NONE && !asleep && !P.sick) {
    if (P.pendingPose == POSE_WATER || P.pendingPose == POSE_HARVEST) {
      home_action(P.pendingPose == POSE_WATER ? ACT_WATER : ACT_HARVEST, 1);
      P.pendingPose = 255;
    } else if ((int32_t)(ms - nextVariety) > 0) {
      nextVariety = ms + 20000 + esp_random() % 20000;
      if (farm_any_ripe()) {
        for (int i = 0; i < farm_unlocked(); i++)
          if (farm_state(i) == PL_RIPE) { g_lastHarvest = CROPS[P.plots[i].crop].item; break; }
        home_action(ACT_HARVEST);
      }
      else if (farm_any_thirsty(0)) home_action(ACT_WATER);
      else if (ui_pose_set() == PS_IDLE) home_action(ACT_HI);   // content and bored: a little wave
    }
  }
  // she waves once after boot (only when she is up and nothing else is going on)
  if (!greeted && ui_tile() == TILE_HOME && ov_kind() == OV_NONE) {
    greeted = true;
    if (actK == ACT_NONE && !asleep && P.welcomed) home_action(ACT_HI, 1);
  }

  uint8_t ps = 255;
  if (actK != ACT_NONE) ps = run_action(ms);
  if (ps == 255) ps = ui_pose_set();
  pet.set_pose(ps);
  pet.update(ms);
  update_chip(ms);
}

void home_debug_hide(int m) {
  for (int i = 0; i < 4; i++) show(statImg[i], !(m & 3));
  show(pet.img, !(m & 4));
  show(clockD.cont, !(m & 16));
  show(infoPill, !(m & 16));
  show(careBtn, !(m & 32));
  show(chip, !(m & 32));
  show(sceneImg, !(m & 64));
  show(shadow, !(m & 128));
}
