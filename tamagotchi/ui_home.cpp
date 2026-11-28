// HOME tile (DESIGN.md 4.1, 4.11)
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include <math.h>

static lv_obj_t *tile;
static Digits clockD;
static lv_obj_t *infoRow, *coinImg, *coinLbl, *battBox, *battNub, *battFill, *battLbl;
static lv_obj_t *timerChip, *timerIcon, *timerLbl;
static lv_obj_t *arcs[4], *icons[4], *badges[4];
static lv_obj_t *shadow;
static PetView pet;
static lv_obj_t *poopImg[3];
static lv_obj_t *chip, *chipIcon, *chipLbl;
static lv_obj_t *careBtn, *careIcon;
static lv_obj_t *zzz[2];
static lv_obj_t *foodImg, *spongeImg, *medImg;

struct StatDef { int a0, a1; uint32_t col; const lv_img_dsc_t *icon; int ix, iy; };
static const StatDef STATS[4] = {
  {200, 240, C_HUNGER, &spr_ic_food, 95, 117},
  {120, 160, C_HAPPY, &spr_ic_heart, 95, 349},
  {300, 340, C_ENERGY, &spr_ic_bolt, 371, 117},
  {20, 60, C_CLEAN, &spr_ic_drop, 371, 349},
};
static const int POOP_XY[3][2] = {{104, 282}, {362, 282}, {66, 236}};

// action state
static uint8_t actK = ACT_NONE;
static uint32_t actT0 = 0;
static int actArg = 0;
static int actStep = 0;
static uint8_t poopsVisible = 0;
// feedback
static char fbTxt[40];
static const lv_img_dsc_t *fbIcon = nullptr;
static uint32_t fbCol = C_TEXT, fbUntil = 0;
static bool lightsLook = false;
static int lastArcVal[4] = {-1, -1, -1, -1};
static uint32_t lastArcCol[4];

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

static void sparkle_burst(int x, int y) {
  for (int i = 0; i < 2; i++) {
    lv_obj_t *s = mk_img(tile, &spr_ic_sparkle, 2, x + (i ? 18 : -14), y + (i ? -16 : 6));
    anim_float_fade(s, y, 18, 600, i * 80, true);
  }
}

// ------------------------------------------------------------------ events
static void care_clicked(lv_event_t *) { sound_play(SND_TAP); ov_open_care(); }
static void pet_clicked(lv_event_t *) {
  if (actK != ACT_NONE && actK != ACT_PET) return;
  if (pet_asleep() || P.form == F_EGG) { ov_open_care(); return; }
  if (pet_tap()) {
    home_action(ACT_PET);
  } else {
    pet.hop(1);
  }
}
static void tile_clicked(lv_event_t *e) {
  if (lv_event_get_target(e) != tile) return;
  if (P.lightsOff) { sound_play(SND_TAP); ov_open_care(); }
}
static void timer_clicked(lv_event_t *) { ui_goto(TILE_STUDY, true); }

// ------------------------------------------------------------------ build
static lv_obj_t *mk_stat_arc(lv_obj_t *p, const StatDef &d) {
  lv_obj_t *a = lv_arc_create(p);
  lv_obj_remove_style_all(a);
  lv_obj_set_size(a, 436, 436);
  place(a, 233, 233);
  lv_arc_set_bg_angles(a, d.a0, d.a1);
  lv_arc_set_range(a, 0, 100);
  lv_arc_set_value(a, 50);
  lv_obj_clear_flag(a, LV_OBJ_FLAG_CLICKABLE);
  for (lv_part_t part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
    lv_obj_set_style_arc_width(a, 10, part);
    lv_obj_set_style_arc_rounded(a, true, part);
    lv_obj_set_style_arc_opa(a, LV_OPA_COVER, part);
  }
  lv_obj_set_style_arc_color(a, COL(C_TRACK), LV_PART_MAIN);
  lv_obj_set_style_arc_color(a, COL(d.col), LV_PART_INDICATOR);
  return a;
}

void home_build(lv_obj_t *t) {
  tile = t;
  lv_obj_add_event_cb(tile, tile_clicked, LV_EVENT_CLICKED, NULL);

  for (int i = 0; i < 4; i++) {
    arcs[i] = mk_stat_arc(tile, STATS[i]);
    icons[i] = mk_img(tile, STATS[i].icon, 2, STATS[i].ix, STATS[i].iy);
    badges[i] = mk_circle(tile, 10, C_DANGER, STATS[i].ix + 13, STATS[i].iy - 13);
    show(badges[i], false);
  }

  clockD.create(tile, 3, 233, 58, C_TEXT, 5);
  clockD.set("00:00");

  // info row: coins | battery (screen coordinates)
  infoRow = mk_box(tile);
  lv_obj_set_size(infoRow, 466, 24);
  lv_obj_set_pos(infoRow, 0, 80);
  coinImg = mk_img(infoRow, &spr_ic_coin, 1, 172, 233);
  lv_obj_align(coinImg, LV_ALIGN_LEFT_MID, 164, 0);
  coinLbl = lv_label_create(infoRow);
  lv_obj_set_style_text_font(coinLbl, F_M16, 0);
  lv_obj_set_style_text_color(coinLbl, COL(C_TEXT), 0);
  lv_obj_align(coinLbl, LV_ALIGN_LEFT_MID, 184, 0);
  battBox = mk_box(infoRow);
  lv_obj_set_size(battBox, 22, 12);
  lv_obj_align(battBox, LV_ALIGN_LEFT_MID, 252, 0);
  lv_obj_set_style_border_width(battBox, 2, 0);
  lv_obj_set_style_border_color(battBox, COL(C_TEXT), 0);
  lv_obj_set_style_border_opa(battBox, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(battBox, 3, 0);
  battNub = mk_box(infoRow);
  lv_obj_set_size(battNub, 3, 6);
  lv_obj_align(battNub, LV_ALIGN_LEFT_MID, 274, 0);
  lv_obj_set_style_bg_color(battNub, COL(C_TEXT), 0);
  lv_obj_set_style_bg_opa(battNub, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(battNub, 1, 0);
  battFill = mk_box(infoRow);
  lv_obj_set_size(battFill, 14, 6);
  lv_obj_align(battFill, LV_ALIGN_LEFT_MID, 255, 0);
  lv_obj_set_style_bg_color(battFill, COL(C_BATT), 0);
  lv_obj_set_style_bg_opa(battFill, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(battFill, 1, 0);
  battLbl = lv_label_create(infoRow);
  lv_obj_set_style_text_font(battLbl, F_M16, 0);
  lv_obj_set_style_text_color(battLbl, COL(C_TEXT), 0);
  lv_obj_align(battLbl, LV_ALIGN_LEFT_MID, 282, 0);

  // timer chip
  timerChip = mk_box(tile);
  lv_obj_set_size(timerChip, 124, 28);
  place(timerChip, 233, 92);
  lv_obj_set_style_radius(timerChip, 14, 0);
  lv_obj_set_style_bg_color(timerChip, COL(C_SURF), 0);
  lv_obj_set_style_bg_opa(timerChip, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(timerChip, 2, 0);
  lv_obj_set_style_border_opa(timerChip, LV_OPA_COVER, 0);
  lv_obj_add_flag(timerChip, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(timerChip, 12);
  lv_obj_add_event_cb(timerChip, timer_clicked, LV_EVENT_CLICKED, NULL);
  timerIcon = lv_img_create(timerChip);
  lv_img_set_src(timerIcon, &spr_ic_study);
  lv_obj_align(timerIcon, LV_ALIGN_CENTER, -38, 0);
  timerLbl = lv_label_create(timerChip);
  lv_obj_set_style_text_font(timerLbl, F_M16, 0);
  lv_obj_align(timerLbl, LV_ALIGN_CENTER, 10, 0);
  show(timerChip, false);

  // pet + poops
  shadow = mk_box(tile);
  lv_obj_set_size(shadow, 110, 14);
  lv_obj_set_style_radius(shadow, 7, 0);
  lv_obj_set_style_bg_color(shadow, COL(C_SURF), 0);
  lv_obj_set_style_bg_opa(shadow, LV_OPA_COVER, 0);
  place(shadow, 233, 300);
  for (int i = 0; i < 3; i++) {
    poopImg[i] = mk_img(tile, &spr_ic_poop_0, 3, POOP_XY[i][0], POOP_XY[i][1]);
    show(poopImg[i], false);
  }
  pet.create(tile, 5, 233, 222);
  lv_obj_add_flag(pet.img, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(pet.img, 10);
  lv_obj_add_event_cb(pet.img, pet_clicked, LV_EVENT_CLICKED, NULL);

  zzz[0] = mk_img(tile, &spr_ic_zzz, 3, 318, 140);
  zzz[1] = mk_img(tile, &spr_ic_zzz, 2, 352, 102);
  for (auto z : zzz) show(z, false);

  foodImg = mk_img(tile, &spr_food_bun_0, 3, 325, 262);
  spongeImg = mk_img(tile, &spr_ic_sponge, 4, 60, 276);
  medImg = mk_img(tile, &spr_ic_med, 3, 233, 400);
  show(foodImg, false);
  show(spongeImg, false);
  show(medImg, false);

  // status chip
  chip = mk_box(tile);
  lv_obj_set_size(chip, LV_SIZE_CONTENT, 30);
  lv_obj_set_style_radius(chip, 15, 0);
  lv_obj_set_style_bg_color(chip, COL(C_SURF), 0);
  lv_obj_set_style_bg_opa(chip, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_hor(chip, 14, 0);
  lv_obj_set_flex_flow(chip, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(chip, 6, 0);
  place(chip, 233, 334);
  chipIcon = lv_img_create(chip);
  chipLbl = lv_label_create(chip);
  lv_obj_set_style_text_font(chipLbl, F_M16, 0);
  show(chip, false);

  // CARE button
  careBtn = mk_circle(tile, 68, C_SURF, 233, 392, 3, C_STROKE);
  make_pressable(careBtn, C_SURF_HI);
  lv_obj_set_ext_click_area(careBtn, 6);
  lv_obj_add_event_cb(careBtn, care_clicked, LV_EVENT_CLICKED, NULL);
  careIcon = lv_img_create(careBtn);
  lv_img_set_src(careIcon, sx(&spr_ic_heart, 2));
  lv_obj_center(careIcon);
}

// ------------------------------------------------------------------ actions
void home_action(uint8_t act, int arg) {
  actK = act;
  actArg = arg;
  actT0 = millis();
  actStep = 0;
  show(foodImg, false);
  show(spongeImg, false);
  show(medImg, false);
  char b[40];
  switch (act) {
    case ACT_EAT: {
      const FoodInfo &f = FOODS[arg];
      set_img(foodImg, f.spr[0], 3);
      show(foodImg, true);
      pet.set_pose(PS_EAT);
      sound_play(SND_EAT);
      if (f.treat) snprintf(b, sizeof(b), "Yum! +%d joy", f.happy);
      else snprintf(b, sizeof(b), "Yum! +%d food", f.hunger);
      home_feedback(b, &spr_ic_food, C_HUNGER, 2600);
      break;
    }
    case ACT_CLEAN:
      show(spongeImg, true);
      place(spongeImg, 60, 276);
      home_feedback("Scrub scrub!", &spr_ic_drop, C_CLEAN, 1300);
      break;
    case ACT_MED:
      set_img(medImg, &spr_ic_med, 3);
      show(medImg, true);
      place(medImg, 233, 395);
      break;
    case ACT_PET:
      pet.set_pose(PS_HAPPY);
      pet.hop(1);
      heart_pop(141, 158);
      sound_play(SND_HAPPY);
      break;
    case ACT_REFUSE:
      pet.set_pose(PS_SAD);
      home_feedback("No thanks!", &spr_ic_heart_empty, C_DIM);
      break;
    case ACT_LIGHTS_OFF:
      home_feedback("Good night!", &spr_ic_sleep, C_ENERGY);
      break;
    case ACT_LIGHTS_ON:
      home_feedback("Good morning!", &spr_ic_light, C_FOCUS);
      break;
    case ACT_HAPPY:
      pet.set_pose(PS_HAPPY);
      pet.hop(2);
      sound_play(SND_HAPPY);
      break;
    case ACT_SAD:
      pet.set_pose(PS_SAD);
      break;
  }
}

static void end_action() {
  actK = ACT_NONE;
  show(foodImg, false);
  show(spongeImg, false);
  show(medImg, false);
  lv_obj_set_style_translate_x(pet.img, 0, 0);
}

// returns the pose set to use while an action runs
static uint8_t run_action(uint32_t ms) {
  uint32_t e = ms - actT0;
  switch (actK) {
    case ACT_EAT: {
      if (e < 1500) {
        int c = e / 250;
        const FoodInfo &f = FOODS[actArg];
        set_img(foodImg, f.spr[c < 2 ? 0 : c < 4 ? 1 : 2], 3);
        if (c >= 5 && (e % 250) > 125) show(foodImg, false);
        return PS_EAT;
      }
      if (actStep == 0) {
        actStep = 1;
        show(foodImg, false);
        heart_pop(141, 158);
        pet.hop(1);
        sound_play(SND_HAPPY);
      }
      if (e < 2300) return PS_HAPPY;
      break;
    }
    case ACT_CLEAN: {
      if (e < 1200) {
        int x = 60 + (406 - 60) * e / 1200;
        int y = 276 + (int)(6 * sinf(e * 0.0157f));
        place(spongeImg, x, y);
        for (int i = 0; i < 3; i++) {
          if (i < poopsVisible && !lv_obj_has_flag(poopImg[i], LV_OBJ_FLAG_HIDDEN) && abs(x - POOP_XY[i][0]) < 24) {
            show(poopImg[i], false);
            sparkle_burst(POOP_XY[i][0], POOP_XY[i][1]);
          }
        }
        return ui_pose_set() == PS_SLEEP ? PS_SLEEP : PS_IDLE;
      }
      if (actStep == 0) {
        actStep = 1;
        poopsVisible = 0;
        show(spongeImg, false);
        home_feedback("So fresh!", &spr_ic_drop, C_CLEAN);
        if (!pet_asleep()) { pet.hop(1); sound_play(SND_HAPPY); }
      }
      if (e < 2000) return pet_asleep() ? PS_SLEEP : PS_HAPPY;
      break;
    }
    case ACT_MED: {
      if (e < 400) {
        int y = 395 - (395 - 250) * e / 400;
        place(medImg, 233 + 40 * (400 - e) / 400, y);
        return PS_SICK;
      }
      if (e < 900) {
        show(medImg, false);
        return (e < 650) ? PS_EAT : PS_STATIC;
      }
      if (actStep == 0) {
        actStep = 1;
        if (actArg == 2) {
          home_feedback("Feeling better!", &spr_ic_heart, C_BREAK);
          pet.hop(1);
          sound_play(SND_HAPPY);
        } else {
          home_feedback("One more dose...", &spr_ic_med, C_DANGER);
        }
      }
      if (e < 1900) return actArg == 2 ? PS_HAPPY : PS_SICK;
      break;
    }
    case ACT_PET:
      if (e < 700) return PS_HAPPY;
      break;
    case ACT_REFUSE: {
      if (e < 600) {
        int dx = ((e / 100) & 1) ? 4 : -4;
        lv_obj_set_style_translate_x(pet.img, dx, 0);
        return PS_SAD;
      }
      lv_obj_set_style_translate_x(pet.img, 0, 0);
      if (e < 1000) return PS_SAD;
      break;
    }
    case ACT_LIGHTS_OFF:
      if (e < 300) return PS_SLEEP;
      break;
    case ACT_LIGHTS_ON:
      if (e < 600) return (e < 120 || (e >= 300 && e < 420)) ? PS_BLINK : PS_IDLE;
      break;
    case ACT_HAPPY:
      if (e < 800) return PS_HAPPY;
      break;
    case ACT_SAD:
      if (e < 3000) return PS_SAD;
      break;
  }
  end_action();
  return 255;
}

// ------------------------------------------------------------------ periodic
static void set_chip(const lv_img_dsc_t *icon, uint32_t col, const char *txt) {
  if (!txt) { show(chip, false); return; }
  show(chip, true);
  if (icon) {
    show(chipIcon, true);
    if (lv_img_get_src(chipIcon) != icon) lv_img_set_src(chipIcon, icon);
  } else {
    show(chipIcon, false);
  }
  g_text_col(chipLbl, col);
  if (strcmp(lv_label_get_text(chipLbl), txt)) lv_label_set_text(chipLbl, txt);
}

static void update_chip(uint32_t ms) {
  char b[48];
  bool sleepy = !pet_asleep() && (P.energy < 20 || pet_is_night());
  if (P.lightsOff) { set_chip(nullptr, C_SLEEPTXT, "Sleeping " BULLET " lights off"); return; }
  if ((int32_t)(fbUntil - ms) > 0) { set_chip(fbIcon, fbCol, fbTxt); return; }
  if (P.dozing) { snprintf(b, sizeof(b), "%s dozed off...", nick()); set_chip(&spr_ic_sleep, C_ENERGY, b); return; }
  if (P.sick) { snprintf(b, sizeof(b), "%s feels sick", nick()); set_chip(&spr_ic_sick, C_DANGER, b); return; }
  if (P.neglectH >= 12) { snprintf(b, sizeof(b), "%s feels lonely...", nick()); set_chip(&spr_ic_warn, C_DANGER, b); return; }
  if (P.hunger < 25) { set_chip(&spr_ic_food, C_HUNGER, "I'm hungry..."); return; }
  if (P.poops >= 2 || P.hygiene < 30) { set_chip(&spr_ic_drop, C_CLEAN, "It's getting messy!"); return; }
  if (sleepy) { snprintf(b, sizeof(b), "%s is sleepy", nick()); set_chip(&spr_ic_sleep, C_ENERGY, b); return; }
  if (P.happy < 25) { set_chip(&spr_ic_heart_empty, C_HAPPY, "Play with me?"); return; }
  if (study_focus_running()) { set_chip(&spr_ic_study, C_FOCUS, "Focusing with you"); return; }
  set_chip(nullptr, C_TEXT, nullptr);
}

static void apply_lights_look(bool off) {
  lightsLook = off;
  for (int i = 0; i < 4; i++) {
    lv_obj_set_style_opa(arcs[i], off ? 70 : LV_OPA_COVER, 0);
    lv_obj_set_style_img_opa(icons[i], off ? 70 : LV_OPA_COVER, 0);
  }
  uint32_t tc = off ? C_MUTE : C_TEXT;
  clockD.color(tc);
  lv_obj_set_style_text_color(coinLbl, COL(tc), 0);
  lv_obj_set_style_text_color(battLbl, COL(tc), 0);
  lv_obj_set_style_border_color(battBox, COL(tc), 0);
  lv_obj_set_style_bg_color(battNub, COL(tc), 0);
  lv_obj_set_style_img_opa(coinImg, off ? 120 : LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(shadow, COL(off ? 0x0E0A14 : C_SURF), 0);
  if (off) tint(pet.img, 0x0B0B2A, 150);
  else lv_obj_set_style_img_recolor_opa(pet.img, LV_OPA_TRANSP, 0);
  lv_img_set_src(careIcon, sx(off ? &spr_ic_light : &spr_ic_heart, 2));
  lv_obj_set_style_border_color(careBtn, COL(off ? C_TRACK : C_STROKE), 0);
  lv_obj_set_style_opa(careBtn, off ? 200 : LV_OPA_COVER, 0);
  for (int i = 0; i < 2; i++) {
    if (off) {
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
    } else {
      lv_anim_del(zzz[i], NULL);
      show(zzz[i], false);
    }
  }
}

void home_refresh() {
  float vals[4] = {P.hunger, P.happy, P.energy, P.hygiene};
  for (int i = 0; i < 4; i++) {
    int v = (int)(vals[i] + 0.5f);
    uint32_t col = v < 25 ? C_DANGER : STATS[i].col;
    if (v != lastArcVal[i]) {
      lv_arc_set_value(arcs[i], v);
      lv_obj_set_style_arc_opa(arcs[i], v > 0 ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_INDICATOR);
      lastArcVal[i] = v;
    }
    if (col != lastArcCol[i]) {
      lv_obj_set_style_arc_color(arcs[i], COL(col), LV_PART_INDICATOR);
      lastArcCol[i] = col;
    }
    if (v < 25) show(badges[i], true);
    else show(badges[i], false);
  }
  char b[16];
  snprintf(b, sizeof(b), "%u", P.coins);
  if (strcmp(lv_label_get_text(coinLbl), b)) lv_label_set_text(coinLbl, b);
  int bp = hw_batt_pct();
  if (bp < 0) snprintf(b, sizeof(b), "USB");
  else snprintf(b, sizeof(b), "%d%%", bp);
  if (strcmp(lv_label_get_text(battLbl), b)) lv_label_set_text(battLbl, b);
  int fillPct = bp < 0 ? 100 : bp;
  g_width(battFill, max(2, 16 * fillPct / 100));
  g_bg_col(battFill, lightsLook ? C_MUTE : (fillPct <= 20 ? C_DANGER : C_BATT));
  if (actK != ACT_CLEAN) poopsVisible = P.poops;
  for (int i = 0; i < 3; i++) {
    if (i < poopsVisible && P.form != F_EGG) {
      if (actK != ACT_CLEAN) show(poopImg[i], true);
    } else {
      show(poopImg[i], false);
    }
  }
}

void home_tick(uint32_t ms) {
  static uint32_t lastSec = 0;
  // clock
  uint32_t t = now_s();
  char b[16];
  snprintf(b, sizeof(b), "%02d:%02d", hw_hour(t), hw_minute(t));
  clockD.set(b);
  clockD.colon_visible((ms % 1000) < 500);

  bool off = P.lightsOff && P.form != F_EGG;
  if (off != lightsLook) apply_lights_look(off);

  // timer chip
  if (study_phase_active()) {
    show(infoRow, false);
    show(timerChip, true);
    uint8_t m = study_mode();
    uint8_t base = m == T_PAUSED ? T.pausedFrom : m;
    uint32_t col = m == T_PAUSED ? C_DIM : base == T_BREAK ? C_BREAK : base == T_LONG ? C_LONG : C_FOCUS;
    uint32_t r = study_remain_s();
    snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)(r / 60), (unsigned long)(r % 60));
    if (strcmp(lv_label_get_text(timerLbl), b)) lv_label_set_text(timerLbl, b);
    g_text_col(timerLbl, col);
    g_border_col(timerChip, col);
  } else {
    show(infoRow, true);
    show(timerChip, false);
  }

  if (ms - lastSec >= 250) {
    lastSec = ms;
    home_refresh();
  }

  // pet pose
  uint8_t ps = 255;
  if (actK != ACT_NONE) ps = run_action(ms);
  if (ps == PS_STATIC) pet.staticPose = POSE_EAT_0;
  if (ps == 255) ps = ui_pose_set();
  pet.set_pose(ps);
  pet.update(ms);

  // poop frames 1 Hz
  for (int i = 0; i < 3; i++) set_img(poopImg[i], ((ms / 1000 + i) & 1) ? &spr_ic_poop_1 : &spr_ic_poop_0, 3);

  // low-stat icon pulse
  float vals[4] = {P.hunger, P.happy, P.energy, P.hygiene};
  float ph = 0.5f + 0.5f * cosf(ms * 0.0062832f);
  for (int i = 0; i < 4; i++) {
    lv_opa_t o = vals[i] < 25 ? (lv_opa_t)(120 + 135 * ph) : LV_OPA_COVER;
    if (lightsLook) o = 70;
    if (lv_obj_get_style_img_opa(icons[i], 0) != o) lv_obj_set_style_img_opa(icons[i], o, 0);
  }

  // CARE button pulse when sleepy
  bool sleepy = !pet_asleep() && P.form != F_EGG && (P.energy < 20 || pet_is_night());
  if (sleepy) {
    g_border_col(careBtn, C_ENERGY);
    g_border_opa(careBtn, (lv_opa_t)(80 + 175 * ph));
  } else if (!lightsLook) {
    g_border_col(careBtn, C_STROKE);
    g_border_opa(careBtn, LV_OPA_COVER);
  }

  update_chip(ms);
}
