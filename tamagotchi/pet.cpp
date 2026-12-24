#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include "sprites.h"
#include <Preferences.h>
#include <stdarg.h>

#define PET_MAGIC 0x54554602u  // "TUF" v2 (bump on schema change -> clean reset)
#define SET_MAGIC 0x53455402u

Pet P;
Settings S;
static LogEntry LOGS[8];
uint8_t logCount = 0;
static uint8_t logHead = 0;
PastPet PAST[5];
uint8_t pastCount = 0;
static Preferences prefs;
static uint32_t events = 0;
static uint32_t lastPetTapMs = 0;
static bool pettedOnce = false;

const ItemInfo ITEMS[IT_N] = {
  {"carrot", "Carrot", "+15 food", &spr_it_carrot, 15, 0, 0, 2, 2, false, 4, false},
  {"turnip", "Turnip", "+18 food", &spr_it_turnip, 18, 0, 0, 2, 3, false, 6, false},
  {"strawberry", "Strawberry", "+8 food  +8 joy", &spr_it_strawberry, 8, 8, 0, 2, 4, false, 8, false},
  {"pumpkin", "Pumpkin", "+25 food", &spr_it_pumpkin, 25, 0, 0, 3, 8, false, 16, false},
  {"apple", "Apple", "+12 food  +4 joy", &spr_it_apple, 12, 4, 0, 2, 2, false, 5, false},
  {"soup", "Carrot Soup", "+45 food  +10 joy", &spr_it_soup, 45, 10, 0, 3, 12, true, 0, false},
  {"salad", "Fresh Salad", "+30 food  +15 energy", &spr_it_salad, 30, 0, 15, 2, 18, true, 0, false},
  {"pie", "Pumpkin Pie", "+40 food  +35 joy", &spr_it_pie, 40, 35, 0, 3, 30, true, 0, true},
  {"jam", "Jam Toast", "+20 food  +30 joy", &spr_it_jam, 20, 30, 0, 3, 32, true, 0, true},
  // bakery treats: bought with coins, mostly joy. Sell back at half price.
  {"cupcake", "Cupcake", "+12 food  +12 joy", &spr_it_cupcake, 12, 12, 0, 2, 4, true, 8, true},
  {"berrycup", "Berry Cupcake", "+14 food  +16 joy", &spr_it_berrycup, 14, 16, 0, 2, 5, true, 10, true},
  {"roll", "Cream Roll", "+18 food  +10 joy", &spr_it_roll, 18, 10, 0, 2, 5, true, 10, true},
  {"choccake", "Choc Cake", "+16 food  +18 joy", &spr_it_choccake, 16, 18, 0, 3, 6, true, 12, true},
  {"bluecake", "Blueberry Cake", "+20 food  +20 joy", &spr_it_bluecake, 20, 20, 0, 3, 8, true, 16, true},
  {"tiramisu", "Tiramisu", "+22 food  +25 joy", &spr_it_tiramisu, 22, 25, 5, 3, 10, true, 20, true},
  // her own cooking-stream fried beef: cheap and filling, but burnt (angry reaction on Home)
  {"beef", "Fried Beef", "+35 food  -8 joy", &spr_it_beef, 35, -8, 0, 4, 2, true, 6, false},
};
uint16_t &PantryRef::operator[](int it) const {
  static uint16_t none;
  if (it < 0 || it >= IT_N) { none = 0; return none; }
  return it < IT_BASE_N ? P.pantryBase[it] : P.pantryMore[it - IT_BASE_N];
}
const PantryRef PANTRY;
const CropInfo CROPS[CR_N] = {
  {"carrot", "Carrot", "30 min", IT_CARROT, 2, 30, 1, {&spr_crop_carrot_1, &spr_crop_carrot_2, &spr_crop_carrot_3}, &spr_it_seed_carrot},
  {"turnip", "Turnip", "1 h", IT_TURNIP, 3, 60, 1, {&spr_crop_turnip_1, &spr_crop_turnip_2, &spr_crop_turnip_3}, &spr_it_seed_turnip},
  {"strawberry", "Strawberry", "2 h", IT_STRAWBERRY, 6, 120, 2,
   {&spr_crop_strawberry_1, &spr_crop_strawberry_2, &spr_crop_strawberry_3}, &spr_it_seed_strawberry},
  {"pumpkin", "Pumpkin", "4 h", IT_PUMPKIN, 10, 240, 1, {&spr_crop_pumpkin_1, &spr_crop_pumpkin_2, &spr_crop_pumpkin_3}, &spr_it_seed_pumpkin},
};
const DecorInfo DECORS[DC_N] = {
  {"sunflower", "Sunflower", &spr_dc_sunflower, 40, 0}, {"fence", "Fence", &spr_dc_fence, 30, 0},
  {"scarecrow", "Scarecrow", &spr_dc_scarecrow, 90, 0}, {"birdhouse", "Birdhouse", &spr_dc_birdhouse, 60, 0},
  {"gnome_pot", "Flower pot", &spr_dc_gnome_pot, 50, 0}, {"lamp", "Lamp", &spr_dc_lamp, 120, 5},
};
const Recipe RECIPES[4] = {
  {IT_SOUP, {IT_CARROT, IT_N}, {2, 0}, "Carrot Soup"},
  {IT_SALAD, {IT_CARROT, IT_TURNIP}, {1, 1}, "Fresh Salad"},
  {IT_PIE, {IT_PUMPKIN, IT_APPLE}, {1, 1}, "Pumpkin Pie"},
  {IT_JAM, {IT_STRAWBERRY, IT_N}, {3, 0}, "Jam Toast"},
};

static const char *NAMES[] = {"SIM", "CLOVER", "BISCUIT", "PEBBLE", "MAPLE", "JUNIPER", "SORREL", "BRAMBLE"};

float clamp100(float v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }
uint32_t pet_take_events() { uint32_t e = events; events = 0; return e; }

// ------------------------------------------------------------------ log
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

static void schedule_mud(uint32_t t) { P.nextMud = t + 3 * 3600 + (esp_random() % (2 * 3600)); }

static void fresh_bunny_stats() {
  P.form = F_KIT;
  P.hunger = 70; P.happy = 70; P.energy = 80; P.hygiene = 100; P.care = 50; P.weight = 300;
  P.sick = P.sickDoses = P.lightsOff = P.dozing = P.mess = P.neglectWarn = 0;
  P.neglectH = 0;
  P.born = now_s();
  P.lastTick = now_s();
  P.minHunger0 = P.minHappy0 = P.min3Mud = P.minNightLights = 0;
  P.mistakeFlags = P.rollFlags = P.minInHour = 0;
  memset(P.treats, 0, sizeof(P.treats));
  schedule_mud(now_s());
}

static void fresh_all() {
  memset(&P, 0, sizeof(P));
  P.magic = PET_MAGIC;
  strlcpy(P.name, "SIM", sizeof(P.name));
  fresh_bunny_stats();
  P.coins = 20;
  for (auto &pl : P.plots) pl.crop = CR_NONE;
  PANTRY[IT_CARROT] = 3;
  PANTRY[IT_STRAWBERRY] = 2;
  PANTRY[IT_CUPCAKE] = 2;
  P.seeds[CR_CARROT] = 3;
  P.seeds[CR_TURNIP] = 1;
  P.decorOwned = (1 << DC_FENCE) | (1 << DC_SUNFLOWER);
  P.slotL = DC_FENCE;
  P.slotR = DC_SUNFLOWER;
  P.lastFarm = now_s();
  P.todayDay = hw_day(now_s());
  P.pendingPose = 255;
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
// test hook: write the pet the way the v2 firmware did (no pantryMore), to exercise the upgrade path in store_init()
void store_dev_save_v2() { prefs.putBytes("pet", &P, (offsetof(Pet, pantryMore) + 3) & ~(size_t)3); }

void store_init() {
  prefs.begin("tuffet", false);
  {  // v1 (Lumbit) data lives in another namespace: drop it
    Preferences old;
    if (old.begin("lumbit", false)) { old.clear(); old.end(); }
  }
  if (prefs.getBytesLength("set") == sizeof(S)) prefs.getBytes("set", &S, sizeof(S));
  if (S.magic != SET_MAGIC) defaults_settings();
  memset(&P, 0, sizeof(P));
  // v5 appended Pet::pantryMore. A v2 save (the struct up to pantryMore, rounded up to the struct's 4-byte
  // alignment) is loaded as-is and extended with zeros: nothing is reset.
  const size_t v2Size = (offsetof(Pet, pantryMore) + 3) & ~(size_t)3;
  size_t have = prefs.getBytesLength("pet");
  bool ok = have == sizeof(P) || have == v2Size;
  if (ok) prefs.getBytes("pet", &P, have);
  if (ok && have != sizeof(P) && P.magic == PET_MAGIC) {
    memset(P.pantryMore, 0, sizeof(P.pantryMore));   // v2 tail padding may overlap its first entry
    PANTRY[IT_CUPCAKE] = 2;                          // a welcome gift from the new bakery
    pet_log("Bakery opened! +2 cupcakes");
    prefs.putBytes("pet", &P, sizeof(P));
  }
  // The old default name belonged to the bunny. She is Sim.
  if (ok && P.magic == PET_MAGIC) {   // garden removed: clear any planted plots and garden poses from older saves
    farm_clear(-1);
    if (P.pendingPose == POSE_WATER || P.pendingPose == POSE_HARVEST) P.pendingPose = 255;
    if (P.pendingRain > 9) P.pendingRain = 9;
  }
  if (ok && P.magic == PET_MAGIC && !strcmp(P.name, "TUFFET")) { strlcpy(P.name, "SIM", sizeof(P.name)); prefs.putBytes("pet", &P, sizeof(P)); }
  if (!ok || P.magic != PET_MAGIC) {
    fresh_all();
    study_defaults();
    logCount = logHead = 0;
    pastCount = 0;
    store_save();
    return;
  }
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
  fresh_all();
  study_defaults();
  logCount = logHead = 0;
  pastCount = 0;
  store_save();
  store_save_settings();
}

// ------------------------------------------------------------------ info
const char *pet_form_name() { return P.form == F_KIT ? "Robot v1.0" : "Robot v2.0"; }
bool pet_asleep() { return P.lightsOff || P.dozing; }
bool pet_is_night() { int h = hw_hour(now_s()); return h >= 22 || h < 7; }
float pet_age_h() { return (now_s() - P.born) / 3600.0f; }

int pet_level_xp(int *need) {
  uint32_t x = P.xp;
  int lv = 1;
  uint32_t nd = 100;
  while (x >= nd) { x -= nd; lv++; nd = 100 * lv; }
  if (need) *need = nd;
  return x;
}
int pet_level() {
  uint32_t x = P.xp;
  int lv = 1;
  uint32_t nd = 100;
  while (x >= nd) { x -= nd; lv++; nd = 100 * lv; }
  return lv;
}
void pet_add_xp(int n) { if (n > 0) P.xp += n; }
void pet_add_coins(int n) {
  int c = (int)P.coins + n;
  P.coins = constrain(c, 0, 9999);
  if (n > 0) P.todayCoins += n;
}

int pet_grow_ready() { return P.form == F_KIT && pet_age_h() >= 48 && pet_level() >= 3; }

void pet_set_form(uint8_t f) {
  if (f > 1) return;
  P.form = f;
  P.weight = f == F_KIT ? 300 : 900;
}

void pet_new_kit(uint8_t how) {
  for (int i = 4; i > 0; i--) PAST[i] = PAST[i - 1];
  strlcpy(PAST[0].name, P.name, sizeof(PAST[0].name));
  PAST[0].form = P.form;
  PAST[0].how = how;
  PAST[0].days = (uint16_t)(pet_age_h() / 24);
  if (pastCount < 5) pastCount++;
  fresh_bunny_stats();
  pet_log("Booted up. Hello!");
  store_save();
}

void pet_reset_all() {
  for (int i = 4; i > 0; i--) PAST[i] = PAST[i - 1];
  strlcpy(PAST[0].name, P.name, sizeof(PAST[0].name));
  PAST[0].form = P.form;
  PAST[0].how = 2;
  PAST[0].days = (uint16_t)(pet_age_h() / 24);
  if (pastCount < 5) pastCount++;
  uint32_t tf = P.totalFocusMin, ss = P.sessions;
  uint16_t st = P.streak, bs = P.bestStreak, tm = P.todayMin, ts = P.todaySessions;
  fresh_all();
  study_defaults();  // a reset also clears the study set progress
  P.totalFocusMin = tf; P.sessions = ss; P.streak = st; P.bestStreak = bs; P.todayMin = tm; P.todaySessions = ts;
  logCount = logHead = 0;
  pet_log("Booted up. Hello!");
  store_save();
}

void pet_set_name(const char *n) {
  char b[10];
  int j = 0;
  for (int i = 0; n[i] && j < 8; i++) {
    char c = toupper(n[i]);
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-') b[j++] = c;
  }
  b[j] = 0;
  if (j) strlcpy(P.name, b, sizeof(P.name));
}
void pet_next_name() {
  int cur = -1;
  for (int i = 0; i < 8; i++) if (!strcmp(P.name, NAMES[i])) cur = i;
  strlcpy(P.name, NAMES[(cur + 1) % 8], sizeof(P.name));
}
const char *pet_name_title() {
  static char b[12];
  strlcpy(b, P.name, sizeof(b));
  for (int i = 1; b[i]; i++) b[i] = tolower(b[i]);
  return b;
}

// ------------------------------------------------------------------ rules
void pet_add_mud() {
  P.hygiene = clamp100(P.hygiene - (P.mess >= 3 ? 15 : 8));
  if (P.mess < 3) P.mess++;
  events |= PEV_MUD;
}

void pet_make_sick(const char *why) {
  if (P.sick) return;
  P.sick = 1;
  P.sickSince = now_s();
  P.sickDoses = 0;
  P.timesSick++;
  pet_log(why ? "Glitched (%s)" : "Glitched", why);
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
  if (P.mess >= 3 && P.min3Mud >= 120 && !(P.rollFlags & 1)) {
    P.rollFlags |= 1;
    if (esp_random() % 100 < 50) { pet_make_sick("muddy"); return; }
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
  P.todayMin = P.todaySessions = P.todayCoins = 0;
}

static void minute(uint32_t t, bool live) {
  uint32_t day = hw_day(t);
  if (day != P.todayDay) day_rollover(day);
  bool focus = study_focus_running();
  float k = (1.0f / 60.0f) * (focus ? 0.5f : 1.0f);
  bool asleep = pet_asleep();

  P.hunger = clamp100(P.hunger - (asleep ? 1.5f : 4.f) * k);
  float hr = asleep ? 1.f : (3.f + P.mess);
  if (P.sick) hr *= 2;
  P.happy = clamp100(P.happy - hr * k);
  if (asleep) P.energy = clamp100(P.energy + 15 * k);
  else P.energy = clamp100(P.energy - 5 * k);
  P.hygiene = clamp100(P.hygiene - (1 + 2 * P.mess) * k);

  int hour = hw_hour(t), mn = hw_minute(t);
  bool night = hour >= 22 || hour < 7;
  if (!asleep && P.energy <= 0) {
    P.dozing = 1;
    P.happy = clamp100(P.happy - 5);
    pet_log("Dozed off, exhausted");
    events |= PEV_DOZE;
  }
  if (P.dozing && P.energy >= 80) { P.dozing = 0; events |= PEV_WOKE; }
  if (P.lightsOff && hour == 7 && mn == 0) { P.lightsOff = 0; pet_log("Woke up"); events |= PEV_WOKE; }

  if (P.nextMud == 0) schedule_mud(t);
  if (asleep || focus) {
    if (t >= P.nextMud) P.nextMud = t + 30 * 60;
  } else if (t >= P.nextMud) {
    pet_add_mud();
    schedule_mud(t);
  }

  P.minHunger0 = P.hunger <= 0 ? P.minHunger0 + 1 : 0;
  P.minHappy0 = P.happy <= 0 ? P.minHappy0 + 1 : 0;
  P.min3Mud = P.mess >= 3 ? P.min3Mud + 1 : 0;
  P.minNightLights = (night && !P.lightsOff) ? P.minNightLights + 1 : 0;
  if (P.hunger > 0) { P.mistakeFlags &= ~1; P.rollFlags &= ~4; }
  if (P.happy > 0) P.mistakeFlags &= ~2;
  if (!P.sick) P.mistakeFlags &= ~4;
  if (P.mess < 3) { P.mistakeFlags &= ~8; P.rollFlags &= ~1; }
  if (!night || P.lightsOff) P.mistakeFlags &= ~16;
  if (P.hygiene >= 20) P.rollFlags &= ~2;
  if (P.minHunger0 >= 60 && !(P.mistakeFlags & 1)) { P.mistakeFlags |= 1; mistake("starving"); }
  if (P.minHappy0 >= 60 && !(P.mistakeFlags & 2)) { P.mistakeFlags |= 2; mistake("very sad"); }
  if (P.sick && t - P.sickSince >= 6 * 3600 && !(P.mistakeFlags & 4)) { P.mistakeFlags |= 4; mistake("sick untreated"); }
  if (P.min3Mud >= 360 && !(P.mistakeFlags & 8)) { P.mistakeFlags |= 8; mistake("muddy"); }
  if (P.minNightLights >= 60 && !(P.mistakeFlags & 16)) { P.mistakeFlags |= 16; mistake("up too late"); }

  bool neg = (P.hunger <= 0 && P.happy < 10) || (P.sick && t - P.sickSince > 24 * 3600);
  if (neg) P.neglectH += 1.0f / 60.0f;
  if (P.hunger > 30 && P.happy > 30 && !P.sick) { P.neglectH = 0; P.neglectWarn = 0; }
  if (live) {
    if (P.neglectH >= 48 && P.neglectWarn >= 2) events |= PEV_LEAVES;
    else if (P.neglectH >= 36 && P.neglectWarn < 2) events |= PEV_NEGLECT;
    else if (P.neglectH >= 12 && P.neglectWarn < 1) events |= PEV_NEGLECT;
  }
  if (++P.minInHour >= 60) { P.minInHour = 0; hourly(t, focus); }
}

void pet_tick() {
  static bool first = true;
  uint32_t now = now_s();
  if (P.lastTick == 0 || now < P.lastTick) P.lastTick = now;
  if (now - P.lastTick > 8 * 3600) P.lastTick = now - 8 * 3600;
  bool live = !first;
  first = false;
  int n = 0;
  while (now - P.lastTick >= 60 && n < 600) {
    P.lastTick += 60;
    minute(P.lastTick, live);
    n++;
  }
  farm_tick();
}

void pet_time_shift(int32_t d) {
  P.lastTick += d;
  P.lastFarm += d;
  if (P.nextMud) P.nextMud += d;
  if (P.sickSince) P.sickSince += d;
  P.born += d;
  for (auto &pl : P.plots) {
    if (pl.crop == CR_NONE) continue;
    pl.plantedAt += d;
    if (pl.wateredUntil) pl.wateredUntil += d;
    if (pl.dryFrom) pl.dryFrom += d;
    if (pl.ripeAt) pl.ripeAt += d;
  }
}

void pet_mark_warned(uint8_t level) { if (P.neglectWarn < level) P.neglectWarn = level; }

// ------------------------------------------------------------------ actions
FeedRes pet_eat(Item it, bool free, bool *again) {
  const ItemInfo &f = ITEMS[it];
  if (again) *again = false;
  if (!free && PANTRY[it] == 0) return FEED_NONE;
  if (P.hunger >= 95) return FEED_FULL;
  if (!free) PANTRY[it]--;
  P.hunger = clamp100(P.hunger + f.hunger);
  P.happy = clamp100(P.happy + f.happy);
  P.energy = clamp100(P.energy + f.energy);
  P.weight += f.weight;
  if (!f.dish) {
    if (P.lastRaw) { P.happy = clamp100(P.happy - 2); if (again) *again = true; }
    P.lastRaw = 1;
  } else {
    P.lastRaw = 0;
  }
  pet_add_xp(1);
  pet_log("Ate %s", f.name);
  if (f.sweet) {
    uint32_t t = now_s();
    memmove(P.treats, P.treats + 1, sizeof(uint32_t) * 3);
    P.treats[3] = t;
    if (P.treats[0] && t - P.treats[0] <= 2 * 3600) {
      memset(P.treats, 0, sizeof(P.treats));
      pet_make_sick("tummy ache");
    }
  }
  store_save();
  return FEED_OK;
}

bool pet_can_play(const char **why) {
  if (pet_asleep()) { if (why) *why = "Asleep"; return false; }
  if (P.sick) { if (why) *why = "Too sick"; return false; }
  if (P.energy < 10) { if (why) *why = "Low battery"; return false; }
  return true;
}

void pet_game_done(const char *name, int score, Item prize, int count, int h, int c) {
  P.happy = clamp100(P.happy + h);
  pet_add_coins(c);
  P.energy = clamp100(P.energy - 10);
  P.hunger = clamp100(P.hunger - 5);
  P.weight = max(150.0f, P.weight - 5);
  if (prize < IT_N && count > 0) PANTRY[prize] = min(999, PANTRY[prize] + count);
  pet_add_xp(3);
  pet_log("%s: %d", name, score);
  store_save();
}

void pet_bath() {
  P.mess = 0;
  P.hygiene = 100;
  pet_add_xp(1);
  pet_log("Had a bath");
  store_save();
}

int pet_med() {
  if (!P.sick) return 0;
  P.happy = clamp100(P.happy - 3);
  if (now_s() - P.sickSince > 12 * 3600 && P.sickDoses == 0) {
    P.sickDoses = 1;
    pet_log("Patch (1/2)");
    store_save();
    return 1;
  }
  P.sick = 0;
  P.sickDoses = 0;
  pet_add_xp(1);
  pet_log("Bug patched");
  store_save();
  return 2;
}

bool pet_tap() {
  if (pet_asleep()) return false;
  if (pettedOnce && millis() - lastPetTapMs < 30000) return false;
  pettedOnce = true;
  lastPetTapMs = millis();
  P.happy = clamp100(P.happy + 2);
  return true;
}

void pet_set_lights(bool off) {
  if (off == (bool)P.lightsOff) return;
  P.lightsOff = off;
  if (off) P.dozing = 0;
  else if (P.energy < 50) { P.happy = clamp100(P.happy - 5); pet_log("Woken early (grumpy)"); }
  pet_add_xp(1);
  store_save();
}

void pet_shake() { P.happy = clamp100(P.happy + 2); }


// ================================================================== STUDIO (fans + fan mail; replaces the garden)
// Save layout is unchanged: P.harvested holds the fan count, P.pendingRain the unopened fan-mail count.
int g_lastFans = 0;
static const uint32_t FAN_GOALS[] = {50, 100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000, 100000, 250000, 500000, 1000000};
static const int FAN_GOAL_N = sizeof(FAN_GOALS) / sizeof(FAN_GOALS[0]);
uint32_t studio_fans() { return P.harvested; }
int studio_gifts() { return P.pendingRain; }
uint32_t studio_goal(uint32_t *from) {
  uint32_t prev = 0;
  for (int i = 0; i < FAN_GOAL_N; i++) {
    if (P.harvested < FAN_GOALS[i]) { if (from) *from = prev; return FAN_GOALS[i]; }
    prev = FAN_GOALS[i];
  }
  if (from) *from = prev;
  return 0;   // every goal reached
}
void studio_add_fans(int n) {
  if (n <= 0) return;
  uint32_t before = P.harvested;
  P.harvested += n;
  for (int i = 0; i < FAN_GOAL_N; i++)
    if (before < FAN_GOALS[i] && P.harvested >= FAN_GOALS[i]) {   // milestone party: coins from the stream
      pet_add_coins(10 + 5 * i);
      pet_log("%lu fans! +%d coins", (unsigned long)FAN_GOALS[i], 10 + 5 * i);
    }
}
// Open one piece of fan mail: a treat (returned in *it) or coins (*coins > 0). False if there is none.
bool studio_open_gift(Item *it, int *coins) {
  if (!P.pendingRain) return false;
  P.pendingRain--;
  *coins = 0;
  *it = IT_N;
  uint32_t r = esp_random() % 100;
  static const Item COMMON[3] = {IT_CUPCAKE, IT_ROLL, IT_BERRYCUP}, RARE[2] = {IT_CHOCCAKE, IT_BLUECAKE};
  if (r < 50) *it = COMMON[esp_random() % 3];
  else if (r < 70) *it = RARE[esp_random() % 2];
  else if (r < 80) *it = IT_TIRAMISU;
  else *coins = 5 + esp_random() % 8;
  if (*it < IT_N) PANTRY[*it] = min(999, PANTRY[*it] + 1);
  else pet_add_coins(*coins);
  P.happy = clamp100(P.happy + 4);
  pet_log(*it < IT_N ? "Fan mail: %s" : "Fan mail: coins", *it < IT_N ? ITEMS[*it].name : "");
  store_save();
  return true;
}

void pet_focus_done(int L, bool setBonus) {
  pet_add_xp(L);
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
  if (setBonus) { pet_add_xp(20); c += 10; }
  pet_add_coins(c);
  // the focus session was her stream: fans join, and one of them sends fan mail
  g_lastFans = 2 * L + (setBonus ? 50 : 0);
  studio_add_fans(g_lastFans);
  P.pendingRain = min(9, P.pendingRain + (setBonus ? 2 : 1));
  pet_log("Stream %d min +%d fans", L, g_lastFans);
  store_save();
}

void pet_break_done() { P.energy = clamp100(P.energy + 5); }
void pet_reset_penalty() { P.happy = clamp100(P.happy - 3); }

// ================================================================== FARM
int farm_unlocked() {
  if (P.plotsUnlocked >= 4 && P.plotsUnlocked <= 6) return P.plotsUnlocked;
  int lv = pet_level();
  return lv >= 6 ? 6 : lv >= 3 ? 5 : 4;
}

static bool ripe(const Plot &p) { return p.crop != CR_NONE && p.growMin >= CROPS[p.crop].growMin; }

PlotState farm_state(int i) {
  if (i >= farm_unlocked()) return PL_LOCKED;
  const Plot &p = P.plots[i];
  if (p.crop == CR_NONE) return PL_EMPTY;
  if (ripe(p)) return p.rotten ? PL_WILTED : PL_RIPE;
  if (p.wilted) return PL_WILTED;
  if (now_s() >= p.wateredUntil) return PL_THIRSTY;
  return PL_GROWING;
}

float farm_progress(int i) {
  const Plot &p = P.plots[i];
  if (p.crop == CR_NONE) return 0;
  float f = p.growMin / CROPS[p.crop].growMin;
  return f > 1 ? 1 : f;
}

int farm_stage(int i) {
  float f = farm_progress(i);
  return f >= 1 ? 3 : f >= 0.5f ? 2 : f >= 0.15f ? 1 : 0;
}

const lv_img_dsc_t *farm_sprite(int i) {
  const Plot &p = P.plots[i];
  if (p.crop == CR_NONE) return nullptr;
  if (p.rotten || (p.wilted && !ripe(p))) return &spr_crop_wilt;
  int s = farm_stage(i);
  return s == 0 ? &spr_crop_seeded : CROPS[p.crop].stage[s - 1];
}

bool farm_any_ripe() {
  for (int i = 0; i < farm_unlocked(); i++) if (farm_state(i) == PL_RIPE) return true;
  return false;
}
bool farm_any_thirsty(uint32_t minDry) {
  uint32_t t = now_s();
  for (int i = 0; i < farm_unlocked(); i++) {
    PlotState s = farm_state(i);
    if ((s == PL_THIRSTY || s == PL_WILTED) && !ripe(P.plots[i]) && t - max(P.plots[i].dryFrom, P.plots[i].wateredUntil) >= minDry)
      return true;
  }
  return false;
}

bool farm_can_plant(Crop c) { return P.seeds[c] > 0 || P.coins >= CROPS[c].seedCost; }

bool farm_plant(int i, Crop c, bool free) {
  if (i < 0 || i >= 6 || c >= CR_N) return false;
  if (!free) {
    if (P.seeds[c] > 0) P.seeds[c]--;
    else if (P.coins >= CROPS[c].seedCost) P.coins -= CROPS[c].seedCost;
    else return false;
  }
  Plot &p = P.plots[i];
  memset(&p, 0, sizeof(p));
  p.crop = c;
  p.plantedAt = p.dryFrom = now_s();
  pet_add_xp(1);
  pet_log("Planted %s", CROPS[c].name);
  sound_play(SND_PLANT);
  store_save();
  return true;
}

static void water_one(Plot &p, uint32_t t) {
  if (p.crop == CR_NONE || ripe(p)) return;
  p.wilted = 0;
  p.wateredUntil = t + CROPS[p.crop].growMin * 30;  // half the grow time
  p.dryFrom = p.wateredUntil;
}

void farm_water(int i) {
  uint32_t t = now_s();
  if (i < 0) {
    for (int k = 0; k < farm_unlocked(); k++) water_one(P.plots[k], t);
    P.hygiene = clamp100(P.hygiene - 3);
    pet_log("Watered the garden");
  } else {
    water_one(P.plots[i], t);
  }
  P.pendingPose = POSE_WATER;
  sound_play(SND_WATER);
  store_save();
}

int8_t g_lastHarvest = IT_CARROT;

int farm_harvest(int i, Item *item) {
  Plot &p = P.plots[i];
  if (!ripe(p)) return 0;
  const CropInfo &c = CROPS[p.crop];
  int n = c.yield;
  if (p.rotten) n = max(1, n / 2);
  PANTRY[c.item] += n;
  g_lastHarvest = c.item;
  if (item) *item = c.item;
  P.harvested += n;
  pet_add_xp(2);
  P.happy = clamp100(P.happy + 3);
  memset(&p, 0, sizeof(p));
  p.crop = CR_NONE;
  P.pendingPose = POSE_HARVEST;
  return n;
}

int farm_harvest_all() {
  int total = 0;
  for (int i = 0; i < farm_unlocked(); i++) total += farm_harvest(i, nullptr);
  if (total) {
    P.hygiene = clamp100(P.hygiene - 3);
    if (esp_random() % 100 < 30) pet_add_mud();
    pet_log("Harvested %d crops", total);
    sound_play(SND_HARVEST);
    store_save();
  }
  return total;
}

void farm_grow_min(int i, float m) {
  for (int k = (i < 0 ? 0 : i); k < (i < 0 ? 6 : i + 1); k++) {
    Plot &p = P.plots[k];
    if (p.crop == CR_NONE || p.rotten) continue;
    float g = CROPS[p.crop].growMin;
    bool was = ripe(p);
    p.growMin = min(g, p.growMin + m);
    if (!was && ripe(p)) p.ripeAt = now_s();
  }
}

void farm_set_stage(int i, int st) {
  for (int k = (i < 0 ? 0 : i); k < (i < 0 ? 6 : i + 1); k++) {
    Plot &p = P.plots[k];
    if (p.crop == CR_NONE) continue;
    float g = CROPS[p.crop].growMin;
    p.rotten = 0;
    if (st == 4) { p.wilted = 1; p.growMin = min(p.growMin, g * 0.6f); continue; }
    p.wilted = 0;
    static const float F[4] = {0.05f, 0.3f, 0.7f, 1.0f};
    p.growMin = g * F[constrain(st, 0, 3)];
    if (st == 3) p.ripeAt = now_s();
  }
}

void farm_clear(int i) {
  for (int k = (i < 0 ? 0 : i); k < (i < 0 ? 6 : i + 1); k++) { memset(&P.plots[k], 0, sizeof(Plot)); P.plots[k].crop = CR_NONE; }
}

void farm_dry(int i) {
  uint32_t t = now_s();
  for (int k = (i < 0 ? 0 : i); k < (i < 0 ? 6 : i + 1); k++) {
    Plot &p = P.plots[k];
    if (p.crop == CR_NONE) continue;
    p.wateredUntil = 0;
    p.dryFrom = t - 3600;
  }
}

void farm_tick() {
  uint32_t now = now_s();
  if (P.lastFarm == 0 || now < P.lastFarm) P.lastFarm = now;
  uint32_t from = P.lastFarm;
  if (now == from) return;
  P.lastFarm = now;
  for (int k = 0; k < 6; k++) {
    Plot &p = P.plots[k];
    if (p.crop == CR_NONE) continue;
    float g = CROPS[p.crop].growMin;
    if (ripe(p)) {
      if (!p.rotten && p.ripeAt && now - p.ripeAt > 24 * 3600) { p.rotten = 1; events |= PEV_FARM; }
      continue;
    }
    if (p.wilted) continue;
    uint32_t wEnd = min(now, p.wateredUntil);
    if (wEnd > from) {
      p.growMin += (wEnd - from) / 60.0f;
      if (p.growMin >= g) { p.growMin = g; p.ripeAt = wEnd; events |= PEV_FARM; }
    }
    if (!ripe(p) && now >= p.wateredUntil) {
      uint32_t df = max(p.dryFrom, p.wateredUntil);
      if (now > df && now - df > (uint32_t)(2 * g * 60)) { p.wilted = 1; events |= PEV_FARM; }
    }
  }
}

bool farm_can_cook(int r) {
  const Recipe &R = RECIPES[r];
  for (int k = 0; k < 2; k++)
    if (R.ing[k] != IT_N && PANTRY[R.ing[k]] < R.n[k]) return false;
  return true;
}

bool farm_cook(int r, bool free) {
  const Recipe &R = RECIPES[r];
  if (!free) {
    if (!farm_can_cook(r)) return false;
    for (int k = 0; k < 2; k++) if (R.ing[k] != IT_N) PANTRY[R.ing[k]] -= R.n[k];
  }
  PANTRY[R.dish]++;
  P.dishesCooked++;
  pet_add_xp(3);
  pet_log("Cooked %s", R.name);
  store_save();
  return true;
}

int farm_sell(Item it, int n) {
  n = min<int>(n, PANTRY[it]);
  if (n <= 0) return 0;
  PANTRY[it] -= n;
  int c = n * ITEMS[it].sell;
  pet_add_coins(c);
  store_save();
  return c;
}
int farm_sell_value_all() {
  int v = 0;
  for (int i = 0; i < IT_N; i++) if (!ITEMS[i].buy) v += PANTRY[i] * ITEMS[i].sell;   // produce + dishes, not bought treats
  return v;
}
int farm_sell_all() {
  int v = 0;
  for (int i = 0; i < IT_N; i++) if (!ITEMS[i].buy) v += farm_sell((Item)i, PANTRY[i]);
  if (v) pet_log("Sold dishes +%d", v);
  return v;
}

bool farm_buy_seed(Crop c) {
  if (P.coins < CROPS[c].seedCost) return false;
  P.coins -= CROPS[c].seedCost;
  P.seeds[c]++;
  store_save();
  return true;
}

bool farm_buy_food(Item it) {
  if (it >= IT_N || !ITEMS[it].buy || P.coins < ITEMS[it].buy || PANTRY[it] >= 99) return false;
  P.coins -= ITEMS[it].buy;
  PANTRY[it]++;
  store_save();
  return true;
}

bool farm_buy_decor(Decor d) {
  if (P.decorOwned & (1 << d)) return false;
  if (pet_level() < DECORS[d].level || P.coins < DECORS[d].cost) return false;
  P.coins -= DECORS[d].cost;
  P.decorOwned |= 1 << d;
  if (P.slotL == DC_NONE) P.slotL = d;
  else if (P.slotR == DC_NONE) P.slotR = d;
  pet_log("Bought %s", DECORS[d].name);
  store_save();
  return true;
}

void farm_place_decor(Decor d, int slot) {
  if (d != DC_NONE && !(P.decorOwned & (1 << d))) return;
  if (slot == 0) { if (P.slotR == d && d != DC_NONE) P.slotR = P.slotL; P.slotL = d; }
  else { if (P.slotL == d && d != DC_NONE) P.slotL = P.slotR; P.slotR = d; }
  store_save();
}
