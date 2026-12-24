// HOME page (320x204): her room (living room by day, bedroom at night, the stream room while she is on air), clock,
// coins / timer pill, 4 stat bars, the character, dust, status chip, Care button.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "sound.h"

#define PET_X 196     // in front of the sofa / beside the bed
#define FEET_Y 170    // floor line
#define CHIP_X 210

static lv_obj_t *page, *room, *dusk, *shadow;
static lv_obj_t *clockLbl, *coinPill, *coinLbl, *timerPill, *timerLbl;
static lv_obj_t *bars[4];
static lv_obj_t *dustImg[3], *zzz;
static lv_obj_t *chip, *chipIcon, *chipLbl;
static lv_obj_t *careIcon, *careLbl;
static PetView pet;

struct StatDef { uint32_t col; const lv_img_dsc_t *icon; };
static const StatDef STATS[4] = {{C_ORANGE, &spr_ic_cake}, {C_PINK, &spr_ic_heart}, {C_YELLOW, &spr_ic_bolt}, {C_SHINE, &spr_ic_sparkle}};
static const int DUST_XY[3][2] = {{150, 168}, {246, 168}, {128, 156}};

static uint8_t actK = ACT_NONE;
static uint32_t actT0 = 0, actLen = 0;
static int actArg = 0;
static char fbTxt[40];
static const lv_img_dsc_t *fbIcon = nullptr;
static uint32_t fbCol = C_INK, fbUntil = 0;
static int lastSky = -1;
static uint32_t nextVariety = 0;
static uint8_t actStep = 0;
static uint8_t pokes = 0;        // taps during the pat cooldown: tickle -> angry -> rude
static uint32_t lastPoke = 0;
static bool greeted = false;     // she waves once after boot
static const int petX = PET_X;   // where she stands
static uint8_t polishFrom = 0;   // dust level when the polish began (it fades while she is rubbed down)

// page position of a point on the character's 64x64 canvas
static int pet_sx(int canvasX) { return petX + (canvasX - PIX_CANVAS / 2) * pet.px; }
static int pet_sy(int canvasY) { return FEET_Y - (PIX_FEET_Y - canvasY) * pet.px; }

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

// the polish is over (or cut short by another action): the next dust shows at full strength again
static void polish_end() {
  polishFrom = 0;
  for (int i = 0; i < 3; i++) lv_obj_set_style_img_opa(dustImg[i], LV_OPA_COVER, 0);
}

void home_action(uint8_t act, int arg) {
  if (actK == ACT_POLISH) polish_end();
  actK = act;
  actArg = arg;
  actT0 = millis();
  actLen = 2000;
  actStep = 0;
  char b[40];
  switch (act) {
    case ACT_EAT: {   // arg: item | 0x100 when it is the same snack again
      const ItemInfo &f = ITEMS[arg & 0xFF];
      pet.set_pose(PS_EAT, arg & 0xFF);
      pet.restart();
      actLen = 4300;   // the 2.8 s eating animation, then her verdict
      sound_play(SND_EAT);
      if (f.happy < 0) home_feedback("Fried beef... burnt?", &spr_ic_warn, C_DIM, 2700);
      else if (arg & 0x100) home_feedback("Again? Same snack...", &spr_ic_heart_empty, C_PINK, 3000);
      else home_feedback(f.dish ? "Delicious!" : "Yum!", &spr_ic_heart, C_PINK, 2600);
      break;
    }
    case ACT_POLISH:   // call before pet_polish(): the dust is still there and fades as she is rubbed down
      pet.set_pose(PS_HAPPY);
      polishFrom = P.mess;
      actLen = 1700;
      home_feedback("Polish, polish!", &spr_ic_sparkle, C_BLUE, 1600);
      for (int i = 0; i < 4; i++) pop_icon(&spr_ic_sparkle, petX - 36 + i * 24, pet_sy(20), i * 150);
      break;
    case ACT_MED: pet.set_pose(PS_HAPPY); pop_icon(&spr_ic_med, petX + 34, pet_sy(14)); sound_play(SND_HAPPY); break;
    case ACT_PET: pet.set_pose(PS_HAPPY); pet.restart(); pet.hop(1); actLen = 1500; sound_play(SND_HAPPY); break;
    case ACT_REFUSE: pet.set_pose(PS_ANGRY); pet.restart(); home_feedback("Request denied!", &spr_ic_heart_empty, C_DIM); break;
    case ACT_LIGHTS_OFF: pet.set_pose(PS_SLEEP); actLen = 300; home_feedback("Good night! Charging...", &spr_ic_sleep, C_BLUE); break;
    case ACT_LIGHTS_ON:
      if (arg || P.energy < 50) {   // woken early: she is not amused
        pet.set_pose(PS_RUDE);
        home_feedback("5 more min... charging", &spr_ic_sleep, C_BLUE);
        sound_play(SND_MISS);
        actLen = 2400;
      } else {
        pet.set_pose(PS_HI);
        home_feedback("Fully charged! Morning!", &spr_ic_sun, C_ORANGE);
        actLen = 1800;
      }
      pet.restart();
      break;
    case ACT_HAPPY: pet.set_pose(PS_CHEER); pet.restart(); pet.hop(2); actLen = 1400; sound_play(SND_HAPPY); break;
    case ACT_SAD: pet.set_pose(PS_SAD); pet.restart(); actLen = 2000; break;
    case ACT_HI:
      pet.set_pose(PS_HI);
      pet.restart();
      actLen = 1800;
      if (arg) { snprintf(b, sizeof(b), "%s", arg == 2 ? "Wheee!" : "Nice to meet you!"); home_feedback(b, &spr_ic_heart, C_PINK, 1800); }
      break;
    case ACT_ANGRY:
      pet.set_pose(PS_ANGRY);
      pet.restart();
      actLen = 1700;
      if (arg) { home_feedback("Stop poking me!", &spr_ic_warn, C_RED, 1800); sound_play(SND_MISS); }
      break;
    case ACT_RUDE:
      pet.set_pose(PS_RUDE);
      pet.restart();
      actLen = 2400;
      if (arg) { home_feedback("Hmph!", &spr_ic_heart_empty, C_DIM, 2400); sound_play(SND_MISS); }
      break;
    case ACT_PRIZE:   // she holds up what she just got (g_lastPrize: fan mail, a game prize, a dish)
      pet.set_pose(PS_PRIZE, g_lastPrize);
      pet.restart();
      pet.hop(2);
      actLen = 2400;
      if (arg) home_feedback("Look what I got!", &spr_ic_sparkle, C_GREEN);
      break;
    case ACT_COOK: pet.set_pose(PS_COOK); break;
    default: actK = ACT_NONE; break;
  }
}

static void care_clicked(lv_event_t *) { sound_play(SND_TAP); ov_open_care(); }
static void pet_clicked(lv_event_t *) {
  if (actK != ACT_NONE && actK != ACT_PET) return;
  if (pet_asleep()) { ov_open_care(); return; }
  uint32_t ms = millis();
  if (pet_tap()) {
    pokes = 0;
    home_action(ACT_PET);
    home_feedback("Moe moe kyun~", &spr_ic_heart, C_PINK, 1500);
    return;
  }
  if (ms - lastPoke > 8000) pokes = 0;
  lastPoke = ms;
  pokes++;
  if (pokes <= 2) { pet.hop(1); home_feedback("Hehe, sensors tickle!", &spr_ic_heart, C_PINK, 1500); }
  else if (pokes <= 4) home_action(ACT_ANGRY, 1);
  else { pokes = 0; home_action(ACT_RUDE, 1); }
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
  if (P.lightsOff) { chip_set(&spr_ic_zzz, C_SLEEPTXT, "Recharging " BULLET " lights off"); return; }
  if (P.dozing) { snprintf(b, sizeof(b), "%s dozed off...", n); chip_set(&spr_ic_zzz, C_SLEEPTXT, b); return; }
  if (P.sick) { snprintf(b, sizeof(b), "%s is glitching...", n); chip_set(&spr_ic_sick, C_RED, b); return; }
  if (P.neglectH >= 12) { snprintf(b, sizeof(b), "%s feels lonely...", n); chip_set(&spr_ic_warn, C_RED, b); return; }
  if (P.hunger < 25) { chip_set(&spr_ic_cake, C_ORANGE, "Fuel low... feed me!"); return; }
  if (P.mess >= 2 || P.hygiene < 30) { chip_set(&spr_ic_sparkle, C_BLUE, "Need a polish!"); return; }
  if (study_focus_running()) {
    snprintf(b, sizeof(b), P.energy < 20 ? "Low battery... lagging" : "On air! %s", studio_type_name(P.streamType));
    chip_set(&spr_ic_live, C_RED, b);
    return;
  }
  if (studio_gifts()) { chip_set(&spr_ic_mail, C_PINK, "Fan mail arrived!"); return; }
  if (P.energy < 20 || pet_is_night()) { snprintf(b, sizeof(b), "%s: low battery...", n); chip_set(&spr_ic_sleep, C_BLUE, b); return; }
  if (P.happy < 25) { chip_set(&spr_ic_heart_empty, C_PINK, "Play with me, human?"); return; }
  snprintf(b, sizeof(b), "%s is happy", n);
  chip_set(&spr_ic_heart, C_INK, b);
}

// Home keeps her own rooms: the living room by day and dusk, the bedroom at night. The stream room belongs to the
// Studio page only, also while she is on air (Home then just says so in its chip and shows her stream pose).
static void apply_sky() {
  int s = sky_now();
  if (s == lastSky) return;
  lastSky = s;
  lv_img_set_src(room, s == 2 ? &pix_room_night : &pix_room_day);
  show(dusk, s == 1);
  g_text_col(clockLbl, s == 2 ? C_PAPER : C_INK);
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
  for (int i = 0; i < 3; i++) show(dustImg[i], (i < P.mess || (actK == ACT_POLISH && i < polishFrom)) && !P.lightsOff);
  show(zzz, pet_asleep());
  lv_obj_set_pos(zzz, pet_sx(46), pet_sy(12) - 16);
  img_set(careIcon, P.lightsOff ? &spr_ic_sleep : &spr_ic_heart);
  update_chip();
}

void home_build(lv_obj_t *t) {
  page = t;
  room = lv_img_create(page);
  lv_img_set_src(room, &pix_room_day);
  lv_obj_set_pos(room, 0, 0);
  dusk = mk_rect(page, 0, 0, SCR_W, PAGE_H, 0, C_ORANGE);   // evening light: a warm wash over the living room
  lv_obj_set_style_bg_opa(dusk, 56, 0);
  show(dusk, false);
  shadow = mk_rect(page, PET_X - 34, FEET_Y - 6, 68, 10, 5, C_INK);
  lv_obj_set_style_bg_opa(shadow, 46, 0);
  for (int i = 0; i < 3; i++) dustImg[i] = mk_img(page, &spr_ic_dust, DUST_XY[i][0], DUST_XY[i][1]);

  pet.create(page, PET_X, FEET_Y, 2);
  lv_obj_add_flag(pet.img, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(pet.img, pet_clicked, LV_EVENT_CLICKED, NULL);
  zzz = mk_img(page, &spr_ic_zzz, PET_X + 44, FEET_Y - 100);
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
  row_img(tr, &spr_ic_live);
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

  // status chip (content sized, under her feet)
  chip = mk_rect(page, 0, 0, 10, 24, 12, C_PAPER, 2);
  lv_obj_set_size(chip, LV_SIZE_CONTENT, 24);
  lv_obj_set_style_pad_hor(chip, 8, 0);
  lv_obj_set_flex_flow(chip, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(chip, 4, 0);
  chipIcon = lv_img_create(chip);
  lv_img_set_src(chipIcon, &spr_ic_heart);
  chipLbl = row_lbl(chip, F_M12, C_INK, "");
  lv_obj_set_style_max_width(chipLbl, 176, 0);   // the widest chip still ends on the screen
  lv_label_set_long_mode(chipLbl, LV_LABEL_LONG_DOT);
  lv_obj_align(chip, LV_ALIGN_TOP_MID, CHIP_X - SCR_W / 2, 176);

  nextVariety = millis() + 25000;
  home_refresh();
}

void home_tick(uint32_t) {
  static uint32_t lastSec = 0, lastRefresh = 0;
  uint32_t ms = millis();   // not the caller's sample: an action started this very tick must not look like the past
  // she waves once after boot (only when she is up and nothing else is going on)
  if (!greeted && ui_tile() == TILE_HOME && ov_kind() == OV_NONE) {
    greeted = true;
    if (actK == ACT_NONE && !pet_asleep() && P.welcomed) home_action(ACT_HI, 1);
  }
  if (actK == ACT_EAT && actStep == 0 && ms - actT0 >= 2800) {   // her verdict on the food
    actStep = 1;
    const ItemInfo &f = ITEMS[actArg & 0xFF];
    if (f.happy < 0) { pet.set_pose(PS_ANGRY); home_feedback("Yuck! I burnt it again!", &spr_ic_warn, C_RED, 1500); sound_play(SND_MISS); }
    else if (actArg & 0x100) pet.set_pose(PS_SAD);
    else { pet.set_pose(PS_HAPPY); sound_play(SND_HAPPY); }
    pet.restart();
  }
  if (actK == ACT_POLISH) {   // the dust fades, then she shines
    uint32_t e = ms - actT0;
    lv_opa_t o = e < 1200 ? (lv_opa_t)(255 - 255 * e / 1200) : 0;
    for (int i = 0; i < 3; i++) if (lv_obj_get_style_img_opa(dustImg[i], 0) != o) lv_obj_set_style_img_opa(dustImg[i], o, 0);
    if (actStep == 0 && e >= 1500) { actStep = 1; home_feedback("Shiny chrome!", &spr_ic_sparkle, C_BLUE); sound_play(SND_HAPPY); }
  }
  if (actK != ACT_NONE && ms - actT0 >= actLen) {
    if (actK == ACT_POLISH) polish_end();
    actK = ACT_NONE;
    pet.set_pose(ui_pose_set());
    home_refresh();
  }
  if (actK == ACT_NONE) {
    uint8_t ps = ui_pose_set();
    if (pet.set != ps) pet.set_pose(ps);
    if (ms > nextVariety) {  // idle variety: a little wave when she is content
      nextVariety = ms + 20000 + esp_random() % 20000;
      if (ps == PS_IDLE && P.happy > 60) home_action(ACT_HI);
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
}
