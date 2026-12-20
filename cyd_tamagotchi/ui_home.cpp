// HOME page (320x204): meadow, clock, coins / timer pill, 4 stat bars, bunny, decor, mud, status chip, Care button.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "sound.h"

#define PET_X 210
#define PET_Y 104

static lv_obj_t *page, *sky, *hillBack, *hillFront, *shadow;
static lv_obj_t *clouds[2];
static lv_obj_t *clockLbl, *coinPill, *coinLbl, *timerPill, *timerLbl;
static lv_obj_t *bars[4];
static lv_obj_t *decorImg[2], *mudImg[3], *zzz;
static lv_obj_t *chip, *chipIcon, *chipLbl;
static lv_obj_t *careIcon, *careLbl;
static PetView pet;

struct StatDef { uint32_t col; const lv_img_dsc_t *icon; };
static const StatDef STATS[4] = {{C_ORANGE, &spr_ic_food}, {C_PINK, &spr_ic_heart}, {C_YELLOW, &spr_ic_bolt}, {C_WATER, &spr_ic_drop}};
static const int MUD_XY[3][2] = {{170, 158}, {252, 160}, {148, 146}};

static uint8_t actK = ACT_NONE;
static uint32_t actT0 = 0, actLen = 0;
static int actArg = 0;
static char fbTxt[40];
static const lv_img_dsc_t *fbIcon = nullptr;
static uint32_t fbCol = C_INK, fbUntil = 0;
static int lastSky = -1;
static uint32_t nextVariety = 0;

bool home_busy() { return actK != ACT_NONE; }

void home_feedback(const char *txt, const lv_img_dsc_t *icon, uint32_t col, uint32_t ms) {
  strlcpy(fbTxt, txt, sizeof(fbTxt));
  fbIcon = icon;
  fbCol = col;
  fbUntil = millis() + ms;
}

static void pop_icon(const lv_img_dsc_t *ic, int x, int y, uint32_t delay = 0) {
  lv_obj_t *h = mk_img(page, ic, x, y);
  anim_float_fade(h, 26, 900, delay, true);
}

void home_action(uint8_t act, int arg) {
  actK = act;
  actArg = arg;
  actT0 = millis();
  actLen = 2000;
  switch (act) {
    case ACT_EAT: pet.set_pose(PS_EAT, arg); actLen = 2200; sound_play(SND_EAT); break;
    case ACT_BATH:
      pet.set_pose(PS_HAPPY);
      for (int i = 0; i < 4; i++) pop_icon(&spr_ic_drop, PET_X - 36 + i * 24, PET_Y - 10, i * 150);
      sound_play(SND_WATER);
      break;
    case ACT_MED: pet.set_pose(PS_HAPPY); pop_icon(&spr_ic_med, PET_X + 30, PET_Y - 30); sound_play(SND_HAPPY); break;
    case ACT_PET: pet.set_pose(PS_HAPPY); pop_icon(&spr_ic_heart, PET_X + 26, PET_Y - 40); pet.hop(1); actLen = 1000; sound_play(SND_HAPPY); break;
    case ACT_LIGHTS_OFF: pet.set_pose(PS_SLEEP); actLen = 300; break;
    case ACT_LIGHTS_ON: pet.set_pose(PS_IDLE); actLen = 300; break;
    case ACT_HAPPY: pet.set_pose(PS_HAPPY); pet.hop(2); pop_icon(&spr_ic_heart, PET_X - 30, PET_Y - 40); actLen = 1400; sound_play(SND_HAPPY); break;
    case ACT_SAD: pet.set_pose(PS_SAD); actLen = 1500; break;
    case ACT_WATER: pet.set_pose(PS_WATER); break;
    case ACT_HARVEST: pet.set_pose(PS_HARVEST, g_lastHarvest); break;
    case ACT_COOK: pet.set_pose(PS_COOK); break;
    default: actK = ACT_NONE; break;
  }
}

static void care_clicked(lv_event_t *) { sound_play(SND_TAP); ov_open_care(); }
static void pet_clicked(lv_event_t *) {
  if (actK != ACT_NONE && actK != ACT_PET) return;
  if (pet_asleep()) { ov_open_care(); return; }
  if (pet_tap()) {
    home_action(ACT_PET);
    home_feedback("Hehe!", &spr_ic_heart, C_PINK, 1500);
  } else {
    pet.hop(1);
    home_feedback("Hehe, that tickles!", &spr_ic_heart, C_PINK, 1500);
  }
}
static void timer_clicked(lv_event_t *) { sound_play(SND_TAP); ui_goto(TILE_STUDY); }

static void chip_set(const lv_img_dsc_t *ic, uint32_t col, const char *txt) {
  if (ic) { img_set(chipIcon, ic); show(chipIcon, true); }
  else show(chipIcon, false);
  g_text_col(chipLbl, col);
  set_text(chipLbl, txt);
}

static void update_chip() {
  char b[48];
  const char *n = nick();
  if (millis() < fbUntil) { chip_set(fbIcon, fbCol, fbTxt); return; }
  if (P.lightsOff) { chip_set(&spr_ic_zzz, C_SLEEPTXT, "Sleeping " BULLET " lights off"); return; }
  if (P.dozing) { snprintf(b, sizeof(b), "%s dozed off...", n); chip_set(&spr_ic_zzz, C_SLEEPTXT, b); return; }
  if (P.sick) { snprintf(b, sizeof(b), "%s feels sick", n); chip_set(&spr_ic_sick, C_RED, b); return; }
  if (P.neglectH >= 12) { snprintf(b, sizeof(b), "%s feels lonely...", n); chip_set(&spr_ic_warn, C_RED, b); return; }
  if (P.hunger < 25) { chip_set(&spr_ic_food, C_ORANGE, "I'm hungry..."); return; }
  if (P.mess >= 2 || P.hygiene < 30) { chip_set(&spr_ic_drop, C_BLUE, "All muddy!"); return; }
  if (farm_any_ripe()) { chip_set(&spr_ic_sparkle, C_GREEN, "Veggies are ready!"); return; }
  if (farm_any_thirsty(3600)) { chip_set(&spr_ic_water, C_BLUE, "The garden is thirsty"); return; }
  if (P.energy < 20 || pet_is_night()) { snprintf(b, sizeof(b), "%s is sleepy", n); chip_set(&spr_ic_sleep, C_BLUE, b); return; }
  if (P.happy < 25) { chip_set(&spr_ic_heart_empty, C_PINK, "Play with me?"); return; }
  if (study_focus_running()) { chip_set(&spr_ic_study, C_RED, "Studying with you"); return; }
  snprintf(b, sizeof(b), "%s is happy", n);
  chip_set(&spr_ic_heart, C_INK, b);
}

static void apply_sky() {
  int s = sky_now();
  if (s == lastSky) return;
  lastSky = s;
  g_bg_col(sky, sky_col(s));
  g_bg_col(hillBack, s == 2 ? C_NHILL_BACK : C_HILL_BACK);
  g_bg_col(hillFront, s == 2 ? C_NHILL : C_HILL);
  g_text_col(clockLbl, s == 2 ? C_PAPER : C_INK);
  for (auto c : clouds) g_opa(c, s == 2 ? 70 : 255);
}

void home_refresh() {
  if (!page) return;
  apply_sky();
  for (int i = 0; i < 4; i++) {
    float v = i == 0 ? P.hunger : i == 1 ? P.happy : i == 2 ? P.energy : P.hygiene;
    bar_set(bars[i], (int)(v + 0.5f), v < 25 ? C_RED : STATS[i].col);
  }
  char b[24];
  snprintf(b, sizeof(b), "%u", P.coins);
  set_text(coinLbl, b);
  uint8_t slots[2] = {P.slotL, P.slotR};
  for (int i = 0; i < 2; i++) {
    bool has = slots[i] < DC_N;
    show(decorImg[i], has);
    if (has) img_set(decorImg[i], DECORS[slots[i]].spr);
  }
  for (int i = 0; i < 3; i++) show(mudImg[i], i < P.mess && !P.lightsOff);
  show(zzz, pet_asleep());
  img_set(careIcon, P.lightsOff ? &spr_ic_sleep : &spr_ic_heart);
  update_chip();
}

void home_build(lv_obj_t *t) {
  page = t;
  sky = mk_rect(page, 0, 0, SCR_W, PAGE_H, 0, C_SKY);
  clouds[0] = mk_img(page, &spr_gm_cloud_big, 140, 22);
  clouds[1] = mk_img(page, &spr_gm_cloud_big, 280, 44);
  hillBack = mk_rect(page, -80, 132, 300, 160, 110, C_HILL_BACK);
  hillFront = mk_rect(page, 90, 140, 320, 160, 120, C_HILL);
  shadow = mk_rect(page, PET_X - 36, PET_Y + 44, 72, 10, 5, C_HILL_SHADOW);
  decorImg[0] = mk_img(page, &spr_dc_fence, 128, 146);
  decorImg[1] = mk_img(page, &spr_dc_sunflower, 296, 146);
  for (int i = 0; i < 3; i++) mudImg[i] = mk_img(page, &spr_ic_mud, MUD_XY[i][0], MUD_XY[i][1]);

  pet.create(page, PET_X, PET_Y);
  lv_obj_add_flag(pet.img, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(pet.img, pet_clicked, LV_EVENT_CLICKED, NULL);
  zzz = mk_img(page, &spr_ic_zzz, PET_X + 44, PET_Y - 44);
  anim_hop(zzz, 6, 1600, LV_ANIM_REPEAT_INFINITE);

  // top strip
  clockLbl = mk_label_left(page, F_M20, C_INK, "00:00", 8, 15);
  coinPill = mk_rect(page, 238, 4, 78, 24, 12, C_PAPER, 2);
  lv_obj_t *cr = mk_row(coinPill, 4);
  lv_obj_center(cr);
  row_img(cr, &spr_ic_coin);
  coinLbl = row_lbl(cr, F_M14, C_COIN_TXT, "0");
  timerPill = mk_rect(page, 110, 4, 86, 24, 12, C_PAPER, 2, C_RED);
  lv_obj_t *tr = mk_row(timerPill, 4);
  lv_obj_center(tr);
  row_img(tr, &spr_ic_study);
  timerLbl = row_lbl(tr, F_M14, C_RED, "25:00");
  make_pressable(timerPill);
  lv_obj_add_event_cb(timerPill, timer_clicked, LV_EVENT_CLICKED, NULL);

  // stat card
  lv_obj_t *card = mk_rect(page, 4, 34, 96, 104, 12, C_PAPER, 2);
  for (int i = 0; i < 4; i++) {
    int cy = 12 + i * 24;
    mk_img(card, STATS[i].icon, 14, cy);
    bars[i] = mk_bar(card, 28, cy - 5, 58, 10, STATS[i].col);
  }

  // care button
  lv_obj_t *care = mk_rect(page, 4, 148, 96, 38, 19, C_YELLOW, 2);
  lv_obj_t *rr = mk_row(care, 6);
  lv_obj_center(rr);
  careIcon = row_img(rr, &spr_ic_heart);
  careLbl = row_lbl(rr, F_M16, C_INK, "Care");
  make_pressable(care);
  lv_obj_add_event_cb(care, care_clicked, LV_EVENT_CLICKED, NULL);

  // status chip (content sized, centred under the bunny)
  chip = mk_rect(page, 0, 0, 10, 24, 12, C_PAPER, 2);
  lv_obj_set_size(chip, LV_SIZE_CONTENT, 24);
  lv_obj_set_style_pad_hor(chip, 8, 0);
  lv_obj_set_flex_flow(chip, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(chip, 4, 0);
  chipIcon = lv_img_create(chip);
  lv_img_set_src(chipIcon, &spr_ic_heart);
  chipLbl = row_lbl(chip, F_M12, C_INK, "");
  lv_obj_set_style_max_width(chipLbl, 190, 0);
  lv_label_set_long_mode(chipLbl, LV_LABEL_LONG_DOT);
  lv_obj_align(chip, LV_ALIGN_TOP_MID, PET_X - SCR_W / 2, 176);

  nextVariety = millis() + 25000;
  home_refresh();
}

void home_tick(uint32_t ms) {
  static uint32_t lastSec = 0, lastRefresh = 0, lastCloud = 0;
  // pending water/harvest pose from the garden
  if (actK == ACT_NONE && (P.pendingPose == POSE_WATER || P.pendingPose == POSE_HARVEST)) {
    home_action(P.pendingPose == POSE_WATER ? ACT_WATER : ACT_HARVEST, 1);
    P.pendingPose = 255;
  }
  if (actK != ACT_NONE && ms - actT0 >= actLen) {
    actK = ACT_NONE;
    pet.set_pose(ui_pose_set());
    home_refresh();
  }
  if (actK == ACT_NONE) {
    uint8_t ps = ui_pose_set();
    if (pet.set != ps) pet.set_pose(ps);
    if (ms > nextVariety) {  // idle variety: show the garden needs
      nextVariety = ms + 20000 + esp_random() % 20000;
      if (ps == PS_IDLE) {
        if (farm_any_ripe()) {
          for (int i = 0; i < farm_unlocked(); i++)
            if (farm_state(i) == PL_RIPE) { g_lastHarvest = CROPS[P.plots[i].crop].item; break; }
          home_action(ACT_HARVEST);
        } else if (farm_any_thirsty(0)) home_action(ACT_WATER);
      }
    }
  }
  pet.update(ms);

  if (ms - lastSec >= 500) {
    lastSec = ms;
    uint32_t t = now_s();
    char b[12];
    bool colon = (t % 2) == 0;
    snprintf(b, sizeof(b), colon ? "%02d:%02d" : "%02d %02d", hw_hour(t), hw_minute(t));
    set_text(clockLbl, b);
    bool act = study_phase_active();
    show(timerPill, act);
    if (act) {
      uint32_t r = study_remain_s();
      snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)(r / 60), (unsigned long)(r % 60));
      set_text(timerLbl, b);
    }
  }
  if (ms - lastRefresh >= 1000) { lastRefresh = ms; home_refresh(); }
  else update_chip();
  if (ms - lastCloud >= 250) {  // slow drift
    lastCloud = ms;
    for (int i = 0; i < 2; i++) {
      int x = lv_obj_get_x(clouds[i]) + 1;
      if (x > SCR_W) x = 100;
      lv_obj_set_x(clouds[i], x);
    }
  }
}
