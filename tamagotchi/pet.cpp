#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include "sprites.h"
#include <Preferences.h>
#include <stdarg.h>

#define PET_MAGIC 0x4C554D05u
#define SET_MAGIC 0x53455402u

Pet P;
Settings S;
LogEntry LOGS[8];
uint8_t logCount = 0;
static uint8_t logHead = 0;  // next write index
PastPet PAST[5];
uint8_t pastCount = 0;
static Preferences prefs;
static uint32_t events = 0;
static uint32_t lastPetTapMs = 0;
static bool pettedOnce = false;
static uint32_t lastEggTapMs = 0;

const FoodInfo FOODS[FOOD_N] = {
  {"berry", "Sunberry", "SUNBERRY", "+25 food  +2 joy", "Ate a Sunberry", 0, 25, 2, 0, 1, false,
   {&spr_food_berry_0, &spr_food_berry_1, &spr_food_berry_2}},
  {"bun", "Rice Bun", "RICE BUN", "+40 food  +5 energy", "Ate a Rice Bun", 0, 40, 0, 5, 2, false,
   {&spr_food_bun_0, &spr_food_bun_1, &spr_food_bun_2}},
  {"cookie", "Star Cookie", "STAR COOKIE", "+20 joy  +10 food", "Ate a Star Cookie", 5, 10, 20, 0, 2, true,
   {&spr_food_cookie_0, &spr_food_cookie_1, &spr_food_cookie_2}},
  {"cake", "Puff Cake", "PUFF CAKE", "+35 joy  +15 food", "Ate a Puff Cake", 12, 15, 35, 0, 4, true,
   {&spr_food_cake_0, &spr_food_cake_1, &spr_food_cake_2}},
};

static const char *NAMES[] = {"MOCHI", "PIP", "NOVA", "TOFU", "BEAN", "MOMO", "LUMI", "KIKI"};

float clamp100(float v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }
uint32_t pet_take_events() { uint32_t e = events; events = 0; return e; }

// ------------------------------------------------------------------ log / past pets
void pet_log(const char *fmt, ...) {
  LogEntry &e = LOGS[logHead];
  e.t = now_s();
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(e.txt, sizeof(e.txt), fmt, ap);
  va_end(ap);
  logHead = (logHead + 1) % 8;
  if (logCount < 8) logCount++;
}
const LogEntry *pet_log_get(int i) {
  if (i >= logCount) return nullptr;
  return &LOGS[(logHead + 8 - 1 - i) % 8];
}

// ------------------------------------------------------------------ persistence
static void defaults_settings() {
  memset(&S, 0, sizeof(S));
  S.magic = SET_MAGIC;
  S.bright = 3; S.sound = 1; S.focus = 25; S.brk = 5; S.longBrk = 15; S.longEvery = 4; S.autoBreaks = 1; S.preset = 0;
}

static void schedule_poop(uint32_t t) { P.nextPoop = t + 3 * 3600 + (esp_random() % (2 * 3600)); }

static void fresh_pet() {
  // keep the human's study history across pets
  uint32_t tf = P.magic == PET_MAGIC ? P.totalFocusMin : 0, ss = P.magic == PET_MAGIC ? P.sessions : 0;
  uint16_t tm = P.magic == PET_MAGIC ? P.todayMin : 0, ts = P.magic == PET_MAGIC ? P.todaySessions : 0;
  uint16_t tc = P.magic == PET_MAGIC ? P.todayCoins : 0, st = P.magic == PET_MAGIC ? P.streak : 0;
  uint16_t bs = P.magic == PET_MAGIC ? P.bestStreak : 0;
  uint32_t td = P.magic == PET_MAGIC ? P.todayDay : hw_day(now_s());
  memset(&P, 0, sizeof(P));
  P.magic = PET_MAGIC;
  strlcpy(P.name, NAMES[esp_random() % 8], sizeof(P.name));
  P.form = F_EGG;
  P.hunger = 70; P.happy = 70; P.energy = 80; P.hygiene = 100; P.care = 50; P.weight = 0;
  P.eggStart = now_s();
  P.lastTick = now_s();
  P.totalFocusMin = tf; P.sessions = ss; P.todayMin = tm; P.todaySessions = ts; P.todayCoins = tc;
  P.streak = st; P.bestStreak = bs; P.todayDay = td;
}

void store_save() {
  prefs.putBytes("pet", &P, sizeof(P));
  prefs.putBytes("tmr", &T, sizeof(T));
  prefs.putBytes("log", LOGS, sizeof(LOGS));
  prefs.putUChar("logh", logHead);
  prefs.putUChar("logc", logCount);
  prefs.putBytes("past", PAST, sizeof(PAST));
  prefs.putUChar("pastc", pastCount);
}
void store_save_settings() { prefs.putBytes("set", &S, sizeof(S)); }

void store_init() {
  prefs.begin("lumbit", false);
  if (prefs.getBytesLength("set") == sizeof(S)) prefs.getBytes("set", &S, sizeof(S));
  if (S.magic != SET_MAGIC) defaults_settings();
  memset(&P, 0, sizeof(P));
  if (prefs.getBytesLength("pet") == sizeof(P)) prefs.getBytes("pet", &P, sizeof(P));
  if (P.magic != PET_MAGIC) fresh_pet();
  if (prefs.getBytesLength("tmr") == sizeof(T)) prefs.getBytes("tmr", &T, sizeof(T));
  else study_defaults();
  if (prefs.getBytesLength("log") == sizeof(LOGS)) {
    prefs.getBytes("log", LOGS, sizeof(LOGS));
    logHead = prefs.getUChar("logh", 0) % 8;
    logCount = min<uint8_t>(prefs.getUChar("logc", 0), 8);
  }
  if (prefs.getBytesLength("past") == sizeof(PAST)) {
    prefs.getBytes("past", PAST, sizeof(PAST));
    pastCount = min<uint8_t>(prefs.getUChar("pastc", 0), 5);
  }
}

void store_wipe() {
  prefs.clear();
  defaults_settings();
  memset(&P, 0, sizeof(P));
  fresh_pet();
  study_defaults();
  logCount = logHead = 0;
  pastCount = 0;
  store_save();
  store_save_settings();
}

// ------------------------------------------------------------------ info
float pet_base_weight() {
  switch (P.form) {
    case F_BABY: return 5;
    case F_TEEN: return 12;
    case F_SAGE: case F_DOZE: return 22;
    default: return 0;
  }
}
const char *pet_species(uint8_t f) {
  static const char *n[] = {"Glow Egg", "Pipli", "Lumbit", "Sagelume", "Dozelume"};
  return n[f > 4 ? 0 : f];
}
const char *pet_stage_name(uint8_t f) {
  static const char *n[] = {"Egg", "Baby", "Teen", "Adult", "Adult"};
  return n[f > 4 ? 0 : f];
}
bool pet_asleep() { return P.form != F_EGG && (P.lightsOff || P.dozing); }
bool pet_is_night() { int h = hw_hour(now_s()); return h >= 22 || h < 7; }
float pet_age_h() { return P.form == F_EGG ? 0 : (now_s() - P.born) / 3600.0f; }
int pet_xp_target() { return P.form == F_BABY ? 60 : P.form == F_TEEN ? 300 : 0; }

int pet_evo_target() {
  float age = pet_age_h();
  if (P.form == F_BABY && age >= 24 && P.xp >= 60) return F_TEEN;
  if (P.form == F_TEEN && age >= 72 && P.xp >= 300) return (P.care >= 70 && P.teenFocusMin >= 150) ? F_SAGE : F_DOZE;
  return -1;
}

void pet_set_form(uint8_t f) {
  if (f > 4) return;
  uint8_t old = P.form;
  P.form = f;
  if (f == F_EGG) {
    P.eggStart = now_s();
    P.eggBonus = 0;
    return;
  }
  if (old == F_EGG) { P.born = now_s(); schedule_poop(now_s()); }
  P.weight = pet_base_weight();
}

float pet_egg_progress() {
  if (P.form != F_EGG) return 1;
  float p = ((float)(now_s() - P.eggStart) + P.eggBonus) / 180.0f;
  return p < 0 ? 0 : (p > 1 ? 1 : p);
}
bool pet_egg_tap() {
  if (millis() - lastEggTapMs < 1000) return false;
  lastEggTapMs = millis();
  P.eggBonus += 3;
  return true;
}
void pet_hatch() {
  pet_set_form(F_BABY);
  P.hunger = 70; P.happy = 70; P.energy = 80; P.hygiene = 100; P.care = 50;
  P.lastTick = now_s();
  P.minInHour = 0;
  pet_log("Hatched as a Pipli!");
  store_save();
}

void pet_new_egg(uint8_t how) {
  if (P.form != F_EGG) {
    // archive (newest first)
    for (int i = 4; i > 0; i--) PAST[i] = PAST[i - 1];
    strlcpy(PAST[0].name, P.name, sizeof(PAST[0].name));
    PAST[0].form = P.form;
    PAST[0].how = how;
    PAST[0].days = (uint16_t)(pet_age_h() / 24);
    if (pastCount < 5) pastCount++;
  }
  fresh_pet();
  logCount = logHead = 0;
  pet_log("A new Glow Egg appeared");
  store_save();
}

void pet_set_name(const char *n) {
  char b[10];
  int j = 0;
  for (int i = 0; n[i] && j < 8; i++) {
    char c = toupper(n[i]);
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-') b[j++] = c;
  }
  b[j] = 0;
  if (j) strlcpy(P.name, b, sizeof(P.name));
}
void pet_next_name() {
  int cur = -1;
  for (int i = 0; i < 8; i++) if (!strcmp(P.name, NAMES[i])) cur = i;
  strlcpy(P.name, NAMES[(cur + 1) % 8], sizeof(P.name));
}

// ------------------------------------------------------------------ rules
void pet_add_poop() {
  if (P.form == F_EGG) return;
  P.hygiene = clamp100(P.hygiene - 15);
  if (P.poops < 3) P.poops++;
  else P.mess++;
  events |= PEV_POOP;
}

void pet_make_sick(const char *why) {
  if (P.sick || P.form == F_EGG) return;
  P.sick = 1;
  P.sickSince = now_s();
  P.sickDoses = 0;
  P.timesSick++;
  pet_log(why ? "Got sick (%s)" : "Got sick", why);
  events |= PEV_SICK;
}

static void mistake(const char *what) {
  P.care = P.care - 8 < 0 ? 0 : P.care - 8;
  P.mistakes++;
  pet_log("Missed: %s", what);
}

static void hourly(uint32_t t, bool focus) {
  float avg = (P.hunger + P.happy + P.energy + P.hygiene) / 4;
  P.care += (avg - P.care) * 0.1f;
  if (focus || P.sick) return;
  // sickness rolls: one roll per trigger occurrence
  if (P.poops >= 3 && P.min3Poop >= 120 && !(P.rollFlags & 1)) {
    P.rollFlags |= 1;
    if (esp_random() % 100 < 50) { pet_make_sick("messy"); return; }
  }
  if (P.hygiene < 20 && !(P.rollFlags & 2)) {
    P.rollFlags |= 2;
    if (esp_random() % 100 < 25) { pet_make_sick("dirty"); return; }
  }
  if (P.minHunger0 >= 240 && !(P.rollFlags & 4)) {
    P.rollFlags |= 4;
    if (esp_random() % 100 < 30) { pet_make_sick("starving"); return; }
  }
}

static void day_rollover(uint32_t day) {
  if (P.todayDay == day) return;
  if (P.todaySessions == 0 || day > P.todayDay + 1) P.streak = 0;
  P.todayDay = day;
  P.todayMin = 0;
  P.todaySessions = 0;
  P.todayCoins = 0;
}

static void minute(uint32_t t, bool live) {
  uint32_t day = hw_day(t);
  if (day != P.todayDay) day_rollover(day);
  if (P.form == F_EGG) return;
  bool focus = study_focus_running();
  float k = (1.0f / 60.0f) * (focus ? 0.5f : 1.0f);
  bool asleep = pet_asleep();
  float base = pet_base_weight();
  bool chubby = P.weight >= 1.5f * base, thin = P.weight <= 0.7f * base;

  P.hunger = clamp100(P.hunger - (asleep ? 1.5f : 4.f) * k);
  float hr = asleep ? 1.f : (3.f + P.poops);
  if (P.sick) hr *= 2;
  if (thin) hr *= 1.25f;
  P.happy = clamp100(P.happy - hr * k);
  if (asleep) P.energy = clamp100(P.energy + 15 * k);
  else P.energy = clamp100(P.energy - 5 * k * (chubby ? 1.25f : 1.f));
  P.hygiene = clamp100(P.hygiene - (1 + 2 * P.poops) * k);

  int hour = hw_hour(t), mn = hw_minute(t);
  bool night = hour >= 22 || hour < 7;
  if (!asleep && P.energy <= 0) {
    P.dozing = 1;
    P.happy = clamp100(P.happy - 5);
    pet_log("Dozed off, exhausted");
    events |= PEV_DOZE;
  }
  if (P.dozing && P.energy >= 80) { P.dozing = 0; events |= PEV_WOKE; }
  if (P.lightsOff && hour == 7 && mn == 0) {
    P.lightsOff = 0;
    pet_log("Woke up");
    events |= PEV_WOKE;
  }

  // poops (none while asleep, paused during focus)
  if (P.nextPoop == 0) schedule_poop(t);
  if (asleep || focus) {
    if (t >= P.nextPoop) P.nextPoop = t + 30 * 60;
  } else {
    if (t >= P.nextPoop) { pet_add_poop(); schedule_poop(t); }
    if (P.bunPoop && t >= P.bunPoop) { pet_add_poop(); P.bunPoop = 0; }
  }

  // trackers & care mistakes (each counted once per occurrence)
  P.minHunger0 = P.hunger <= 0 ? P.minHunger0 + 1 : 0;
  P.minHappy0 = P.happy <= 0 ? P.minHappy0 + 1 : 0;
  P.min3Poop = P.poops >= 3 ? P.min3Poop + 1 : 0;
  P.minNightLights = (night && !P.lightsOff) ? P.minNightLights + 1 : 0;
  if (P.hunger > 0) P.mistakeFlags &= ~1, P.rollFlags &= ~4;
  if (P.happy > 0) P.mistakeFlags &= ~2;
  if (!P.sick) P.mistakeFlags &= ~4;
  if (P.poops < 3) P.mistakeFlags &= ~8, P.rollFlags &= ~1;
  if (!night || P.lightsOff) P.mistakeFlags &= ~16;
  if (P.hygiene >= 20) P.rollFlags &= ~2;
  if (P.minHunger0 >= 60 && !(P.mistakeFlags & 1)) { P.mistakeFlags |= 1; mistake("starving"); }
  if (P.minHappy0 >= 60 && !(P.mistakeFlags & 2)) { P.mistakeFlags |= 2; mistake("very sad"); }
  if (P.sick && t - P.sickSince >= 6 * 3600 && !(P.mistakeFlags & 4)) { P.mistakeFlags |= 4; mistake("sick untreated"); }
  if (P.min3Poop >= 360 && !(P.mistakeFlags & 8)) { P.mistakeFlags |= 8; mistake("messy home"); }
  if (P.minNightLights >= 60 && !(P.mistakeFlags & 16)) { P.mistakeFlags |= 16; mistake("lights on late"); }

  // neglect
  bool neg = (P.hunger <= 0 && P.happy < 10) || (P.sick && t - P.sickSince > 24 * 3600);
  if (neg) P.neglectH += 1.0f / 60.0f;
  if (P.hunger > 30 && P.happy > 30 && !P.sick) { P.neglectH = 0; P.neglectWarn = 0; }
  if (live) {
    if (P.neglectH >= 48 && P.neglectWarn >= 2) events |= PEV_RUNAWAY;
    else if (P.neglectH >= 36 && P.neglectWarn < 2) events |= PEV_NEGLECT;
    else if (P.neglectH >= 12 && P.neglectWarn < 1) events |= PEV_NEGLECT;
  }

  if (++P.minInHour >= 60) { P.minInHour = 0; hourly(t, focus); }
}

void pet_tick() {
  static bool first = true;
  uint32_t now = now_s();
  if (P.lastTick == 0 || now < P.lastTick) P.lastTick = now;
  if (now - P.lastTick > 8 * 3600) P.lastTick = now - 8 * 3600;  // gentle offline catch-up
  bool live = !first;
  first = false;
  int n = 0;
  while (now - P.lastTick >= 60 && n < 600) {
    P.lastTick += 60;
    minute(P.lastTick, live);
    n++;
  }
  if (P.form == F_EGG) { uint32_t d = hw_day(now); if (d != P.todayDay) day_rollover(d); }
}

void pet_time_shift(int32_t d) {
  P.lastTick += d;
  if (P.nextPoop) P.nextPoop += d;
  if (P.bunPoop) P.bunPoop += d;
  if (P.sickSince) P.sickSince += d;
  if (P.born) P.born += d;
  if (P.eggStart) P.eggStart += d;
}

void pet_mark_warned(uint8_t level) { if (P.neglectWarn < level) P.neglectWarn = level; }

// ------------------------------------------------------------------ actions
FeedRes pet_feed(FoodId f, bool ignoreCoins) {
  const FoodInfo &fi = FOODS[f];
  if (fi.treat && P.sick) return FEED_SICK;
  if (P.hunger >= 95) return FEED_FULL;
  if (!ignoreCoins && P.coins < fi.cost) return FEED_COINS;
  if (!ignoreCoins) P.coins -= fi.cost;
  P.hunger = clamp100(P.hunger + fi.hunger);
  P.happy = clamp100(P.happy + fi.happy);
  P.energy = clamp100(P.energy + fi.energy);
  P.weight += fi.weight;
  if (!fi.treat) P.xp += 1;
  if (f == FOOD_BUN && !P.bunPoop && (esp_random() & 1)) P.bunPoop = now_s() + 45 * 60;
  pet_log("%s", fi.verb);
  if (fi.treat) {
    uint32_t t = now_s();
    P.treats[0] = P.treats[1];
    P.treats[1] = P.treats[2];
    P.treats[2] = t;
    if (P.treats[0] && t - P.treats[0] <= 2 * 3600) {
      memset(P.treats, 0, sizeof(P.treats));
      pet_make_sick("too many sweets");
    }
  }
  store_save();
  return FEED_OK;
}

bool pet_can_play(const char **why) {
  if (pet_asleep()) { if (why) *why = "Asleep"; return false; }
  if (P.sick) { if (why) *why = "Too sick"; return false; }
  if (P.energy < 10) { if (why) *why = "Too sleepy"; return false; }
  return true;
}

void pet_play_done(int caught, int *dHappy, int *dCoins) {
  int h = min(30, 3 * caught), c = caught / 3;
  P.happy = clamp100(P.happy + h);
  P.coins = min(999, P.coins + c);
  P.todayCoins += c;
  P.energy = clamp100(P.energy - 10);
  P.hunger = clamp100(P.hunger - 5);
  P.weight = max(1.0f, P.weight - 1);
  P.xp += 3;
  pet_log("Caught %d glowbugs", caught);
  if (dHappy) *dHappy = h;
  if (dCoins) *dCoins = c;
  store_save();
}

void pet_clean() {
  P.poops = 0;
  P.hygiene = 100;
  P.xp += 2;
  pet_log("Cleaned up");
  store_save();
}

int pet_med() {
  if (!P.sick) return 0;
  P.happy = clamp100(P.happy - 3);
  if (now_s() - P.sickSince > 12 * 3600 && P.sickDoses == 0) {
    P.sickDoses = 1;
    pet_log("Took medicine (1/2)");
    store_save();
    return 1;
  }
  P.sick = 0;
  P.sickDoses = 0;
  P.xp += 2;
  pet_log("Cured with medicine");
  store_save();
  return 2;
}

bool pet_tap() {
  if (pet_asleep() || P.form == F_EGG) return false;
  if (pettedOnce && millis() - lastPetTapMs < 30000) return false;
  pettedOnce = true;
  lastPetTapMs = millis();
  P.happy = clamp100(P.happy + 2);
  return true;
}

void pet_set_lights(bool off) {
  if (off == (bool)P.lightsOff) return;
  P.lightsOff = off;
  if (off) {
    P.dozing = 0;
    pet_log("Lights off");
  } else {
    if (P.energy < 50) { P.happy = clamp100(P.happy - 5); pet_log("Woken early (grumpy)"); }
    else pet_log("Lights on");
  }
  store_save();
}

void pet_shake() {
  P.happy = clamp100(P.happy + 2);
}

void pet_focus_done(int L, bool setBonus) {
  P.xp += L;
  int c = L / 5;
  P.happy = clamp100(P.happy + 10);
  P.hunger = clamp100(P.hunger - 5);
  P.energy = clamp100(P.energy - 5);
  if (P.todaySessions == 0) {
    P.streak++;
    if (P.streak > P.bestStreak) P.bestStreak = P.streak;
  }
  P.todayMin += L;
  P.todaySessions++;
  P.totalFocusMin += L;
  P.sessions++;
  if (P.form == F_TEEN) P.teenFocusMin += L;
  if (setBonus) { P.xp += 20; c += 10; }
  P.coins = min(999, P.coins + c);
  P.todayCoins += c;
  pet_log("Focus %d min", L);
  store_save();
}

void pet_break_done() {
  P.energy = clamp100(P.energy + 5);
}

void pet_reset_penalty() {
  P.happy = clamp100(P.happy - 3);
}
