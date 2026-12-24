#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"
#include "sprites.h"
#include <Preferences.h>
#include <stdarg.h>

#define PET_MAGIC 0x54554602u     // save format id (bump on a schema change that needs a clean reset)
#define STUDIO_MAGIC 0x314D4953u  // "SIM1": the studio block of the save is valid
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
static void studio_tick();

const ItemInfo ITEMS[IT_N] = {
  // key, name, effect, sprite, food, joy, energy, weight, buy, dish, sweet, edible
  {"strawberry", "Strawberry", "+8 food  +8 joy", &spr_it_strawberry, 8, 8, 0, 2, 8, false, false, true},
  {"apple", "Apple", "+12 food  +4 joy", &spr_it_apple, 12, 4, 0, 2, 5, false, false, true},
  {"rawbeef", "Raw Beef", "for frying", &spr_it_rawbeef, 0, 0, 0, 0, 6, false, false, false},
  {"jam", "Jam Toast", "+20 food  +30 joy", &spr_it_jam, 20, 30, 0, 3, 0, true, true, true},
  {"salad", "Fruit Salad", "+30 food  +15 energy", &spr_it_salad, 30, 0, 15, 2, 0, true, false, true},
  {"pie", "Apple Pie", "+40 food  +35 joy", &spr_it_pie, 40, 35, 0, 3, 0, true, true, true},
  {"steak", "Juicy Steak", "+45 food  +10 joy", &spr_it_steak, 45, 10, 0, 4, 0, true, false, true},
  // her cooking-stream classic: filling, but burnt (angry reaction on Home)
  {"beef", "Burnt Beef", "+35 food  -8 joy", &spr_it_beef, 35, -8, 0, 4, 0, true, false, true},
  // bakery treats: bought with coins, sent by fans, won in games. Mostly joy.
  {"cupcake", "Cupcake", "+12 food  +12 joy", &spr_it_cupcake, 12, 12, 0, 2, 8, true, true, true},
  {"berrycup", "Berry Cupcake", "+14 food  +16 joy", &spr_it_berrycup, 14, 16, 0, 2, 10, true, true, true},
  {"roll", "Cream Roll", "+18 food  +10 joy", &spr_it_roll, 18, 10, 0, 2, 10, true, true, true},
  {"choccake", "Choc Cake", "+16 food  +18 joy", &spr_it_choccake, 16, 18, 0, 3, 12, true, true, true},
  {"bluecake", "Blueberry Cake", "+20 food  +20 joy", &spr_it_bluecake, 20, 20, 0, 3, 16, true, true, true},
  {"tiramisu", "Tiramisu", "+22 food  +25 joy", &spr_it_tiramisu, 22, 25, 5, 3, 20, true, true, true},
};
// Where each item is stored: 0-8 = Pet::pantryBase, 9-16 = Pet::pantryMore. The numbers are the save format: the
// slots of the retired garden produce are reused (0 raw beef, 5 steak) or left empty (1, 3).
static const uint8_t SLOT[IT_N] = {2, 4, 0, 8, 6, 7, 5, 15, 9, 10, 11, 12, 13, 14};
uint16_t &PantryRef::operator[](int it) const {
  static uint16_t none;
  if (it < 0 || it >= IT_N) { none = 0; return none; }
  int sl = SLOT[it];
  return sl < PANTRY_BASE_N ? P.pantryBase[sl] : P.pantryMore[sl - PANTRY_BASE_N];
}
const PantryRef PANTRY;
const Recipe RECIPES[RECIPE_N] = {
  {IT_JAM, {IT_STRAWBERRY, IT_N}, {3, 0}, "Jam Toast"},
  {IT_SALAD, {IT_STRAWBERRY, IT_APPLE}, {1, 1}, "Fruit Salad"},
  {IT_PIE, {IT_APPLE, IT_N}, {2, 0}, "Apple Pie"},
  {IT_STEAK, {IT_RAWBEEF, IT_N}, {1, 0}, "Fried Beef"},
};

static const char *NAMES[] = {"SIM", "SIMCHAN", "CLOVER", "PIXEL", "ROBO", "NO.4", "HOJO", "KYUN"};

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

static void schedule_dust(uint32_t t) { P.nextDust = t + 3 * 3600 + (esp_random() % (2 * 3600)); }

static void fresh_stats() {
  P.form = F_V1;
  P.hunger = 70; P.happy = 70; P.energy = 80; P.hygiene = 100; P.care = 50; P.weight = 300;
  P.sick = P.sickDoses = P.lightsOff = P.dozing = P.mess = P.neglectWarn = 0;
  P.neglectH = 0;
  P.born = now_s();
  P.lastTick = now_s();
  P.minHunger0 = P.minHappy0 = P.minDusty = P.minNightLights = 0;
  P.mistakeFlags = P.rollFlags = P.minInHour = 0;
  memset(P.treats, 0, sizeof(P.treats));
  schedule_dust(now_s());
}

static void fresh_all() {
  memset(&P, 0, sizeof(P));
  P.magic = PET_MAGIC;
  P.studioMagic = STUDIO_MAGIC;
  strlcpy(P.name, "SIM", sizeof(P.name));
  fresh_stats();
  P.coins = 20;
  PANTRY[IT_STRAWBERRY] = 3;
  PANTRY[IT_APPLE] = 2;
  PANTRY[IT_CUPCAKE] = 2;
  PANTRY[IT_RAWBEEF] = 1;
  P.todayDay = hw_day(now_s());
}

// A save from the garden era: its plot bytes become the studio block, and the produce she can no longer use
// (carrot, turnip, pumpkin, carrot soup: slots 0, 1, 3, 5) is paid out in coins at the old sell prices.
// Returns the coins paid.
static int migrate_garden_save() {
  static const uint8_t OLD_SLOT[4] = {0, 1, 3, 5}, OLD_PRICE[4] = {2, 3, 8, 12};
  int coins = 0;
  for (int i = 0; i < 4; i++) { coins += P.pantryBase[OLD_SLOT[i]] * OLD_PRICE[i]; P.pantryBase[OLD_SLOT[i]] = 0; }
  memset(&P.studioMagic, 0, offsetof(Pet, pantryBase) - offsetof(Pet, studioMagic));
  memset(P.rsvB, 0, sizeof(P.rsvB));
  memset(P.rsvC, 0, sizeof(P.rsvC));
  P.rsvA = 0;
  P.rsvD = 0;
  P.studioMagic = STUDIO_MAGIC;
  if (P.mail > 9) P.mail = 9;
  P.coins = constrain((int)P.coins + coins, 0, 9999);
  return coins;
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
// test hook: a garden-era save (5 carrots, 2 turnips, 1 pumpkin, 1 soup = 36 coins of produce; no studio stamp)
void store_dev_save_garden() {
  Pet q = P;
  q.studioMagic = 0x00000100;   // what a planted plot used to look like
  q.pantryBase[0] = 5; q.pantryBase[1] = 2; q.pantryBase[3] = 1; q.pantryBase[5] = 1;
  prefs.putBytes("pet", &q, sizeof(q));
}

void store_init() {
  prefs.begin("tuffet", false);   // the namespace name is part of the save: renaming it would wipe every pet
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
  bool bakery = false;
  int veggies = 0;   // upgrade notes go into the log once the log itself is loaded (below)
  if (ok) prefs.getBytes("pet", &P, have);
  if (ok && have != sizeof(P) && P.magic == PET_MAGIC) {
    memset(P.pantryMore, 0, sizeof(P.pantryMore));   // v2 tail padding may overlap its first entry
    PANTRY[IT_CUPCAKE] = 2;                          // a welcome gift from the new bakery
    bakery = true;
    prefs.putBytes("pet", &P, sizeof(P));
  }
  if (ok && P.magic == PET_MAGIC) {
    bool dirty = false;
    if (P.studioMagic != STUDIO_MAGIC) { veggies = migrate_garden_save(); dirty = true; }
    if (!strcmp(P.name, "TUFFET")) { strlcpy(P.name, "SIM", sizeof(P.name)); dirty = true; }   // the old default name
    if (P.streamType >= ST_N) P.streamType = ST_STUDY;
    if (dirty) prefs.putBytes("pet", &P, sizeof(P));
  }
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
  // woke up with a finished stream waiting for its summary card: the card needs the stream's numbers
  if (T.state == T_DONE) { g_lastFans = P.lastFans; g_lastQuality = P.lastQuality <= 2 ? P.lastQuality : 1; }
  if (bakery) pet_log("Bakery opened! +2 cupcakes");
  if (veggies) pet_log("Veggies sold +%d coins", veggies);
  if (bakery || veggies) store_save();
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
const char *pet_form_name() { return P.form == F_V1 ? "Robot v1.0" : "Robot v2.0"; }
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

int pet_grow_ready() { return P.form == F_V1 && pet_age_h() >= 48 && pet_level() >= 3; }

void pet_set_form(uint8_t f) {
  if (f > 1) return;
  P.form = f;
  P.weight = f == F_V1 ? 300 : 900;
}

void pet_new_unit(uint8_t how) {
  for (int i = 4; i > 0; i--) PAST[i] = PAST[i - 1];
  strlcpy(PAST[0].name, P.name, sizeof(PAST[0].name));
  PAST[0].form = P.form;
  PAST[0].how = how;
  PAST[0].days = (uint16_t)(pet_age_h() / 24);
  if (pastCount < 5) pastCount++;
  fresh_stats();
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
void pet_add_dust() {
  P.hygiene = clamp100(P.hygiene - (P.mess >= 3 ? 15 : 8));
  if (P.mess < 3) P.mess++;
  events |= PEV_DUST;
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
  if (P.mess >= 3 && P.minDusty >= 120 && !(P.rollFlags & 1)) {
    P.rollFlags |= 1;
    if (esp_random() % 100 < 50) { pet_make_sick("dusty"); return; }
  }
  if (P.hygiene < 20 && !(P.rollFlags & 2)) {
    P.rollFlags |= 2;
    if (esp_random() % 100 < 25) { pet_make_sick("rusty"); return; }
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

  if (P.nextDust == 0) schedule_dust(t);
  if (asleep || focus) {
    if (t >= P.nextDust) P.nextDust = t + 30 * 60;
  } else if (t >= P.nextDust) {
    pet_add_dust();
    schedule_dust(t);
  }

  P.minHunger0 = P.hunger <= 0 ? P.minHunger0 + 1 : 0;
  P.minHappy0 = P.happy <= 0 ? P.minHappy0 + 1 : 0;
  P.minDusty = P.mess >= 3 ? P.minDusty + 1 : 0;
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
  if (P.minDusty >= 360 && !(P.mistakeFlags & 8)) { P.mistakeFlags |= 8; mistake("dusty"); }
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
  studio_tick();
}

void pet_time_shift(int32_t d) {
  P.lastTick += d;
  if (P.nextDust) P.nextDust += d;
  if (P.sickSince) P.sickSince += d;
  P.born += d;
}

void pet_mark_warned(uint8_t level) { if (P.neglectWarn < level) P.neglectWarn = level; }

// ------------------------------------------------------------------ actions
FeedRes pet_eat(Item it, bool free, bool *again) {
  const ItemInfo &f = ITEMS[it];
  if (again) *again = false;
  if (!f.edible || (!free && PANTRY[it] == 0)) return FEED_NONE;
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

void pet_game_done(const char *name, int score, Item prize, int count, int h, int c, int fans) {
  P.happy = clamp100(P.happy + h);
  pet_add_coins(c);
  P.energy = clamp100(P.energy - 10);
  P.hunger = clamp100(P.hunger - 5);
  P.weight = max(150.0f, P.weight - 5);
  if (prize < IT_N && count > 0) PANTRY[prize] = min(999, PANTRY[prize] + count);
  studio_add_fans(fans);
  pet_add_xp(3);
  pet_log("%s: %d", name, score);
  store_save();
}

void pet_polish() {
  P.mess = 0;
  P.hygiene = 100;
  pet_add_xp(1);
  pet_log("Polished to a shine");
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



// ================================================================== STUDIO
// A focus session on the timer is her stream. It brings fans, fan mail, superchats and sometimes a raid.
// Nothing here ever needs the player: whatever is not seen live is banked when the stream ends.
int g_lastFans = 0, g_lastQuality = 1, g_lastSuperchat = 0;
uint32_t g_goalHit = 0;
int8_t g_lastPrize = IT_CUPCAKE;
int8_t g_forceBurn = -1;
static int8_t nextType = -1;
static uint32_t scAtMs = 0;        // millis() of the newest superchat (0 = nothing to thank for)
static bool scThanked = false;
static uint32_t liveSinceMs = 0;   // millis() when this stream was first seen running (viewers trickle in)

static const char *const TYPE_NAMES[ST_N] = {"Study w/ me", "Karaoke", "Gaming", "Free talk"};
const char *studio_type_name(int t) { return TYPE_NAMES[(t >= 0 && t < ST_N) ? t : 0]; }

static const uint32_t FAN_GOALS[] = {50, 100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000, 100000, 250000, 500000, 1000000};
static const int FAN_GOAL_N = sizeof(FAN_GOALS) / sizeof(FAN_GOALS[0]);
uint32_t studio_fans() { return P.fans; }
int studio_gifts() { return P.mail; }
uint32_t studio_goal(uint32_t *from) {
  uint32_t prev = 0;
  for (int i = 0; i < FAN_GOAL_N; i++) {
    if (P.fans < FAN_GOALS[i]) { if (from) *from = prev; return FAN_GOALS[i]; }
    prev = FAN_GOALS[i];
  }
  if (from) *from = prev;
  return 0;   // every goal reached
}
void studio_add_fans(int n) {
  if (n <= 0) return;
  uint32_t before = P.fans;
  P.fans += n;
  for (int i = 0; i < FAN_GOAL_N; i++)
    if (before < FAN_GOALS[i] && P.fans >= FAN_GOALS[i]) {   // a step closer to ruling humanity: the stream pays out
      pet_add_coins(10 + 5 * i);
      pet_log("%lu fans! +%d coins", (unsigned long)FAN_GOALS[i], 10 + 5 * i);
      g_goalHit = FAN_GOALS[i];
      events |= PEV_GOAL;
    }
}

// How she is doing decides how the stream goes: 0 lagging (low battery or glitching), 1 fine, 2 great (every stat
// above 60).
int studio_quality() {
  if (P.energy < 20 || P.sick) return 0;
  if (P.hunger > 60 && P.happy > 60 && P.energy > 60 && P.hygiene > 60) return 2;
  return 1;
}

static int viewers_base() {
  int base = 12 + (int)min<uint32_t>(P.fans / 8, 9000);
  int q = studio_quality();
  return q == 2 ? base * 3 / 2 : q == 0 ? base / 2 : base;
}
int studio_viewers() {
  if (!study_focus_running()) return 0;
  uint32_t ms = millis();
  if (!liveSinceMs) liveSinceMs = ms | 1;
  int base = viewers_base() + (int)((ms / 4000) % 5);            // people come and go
  uint32_t up = ms - liveSinceMs;
  int v = up < 10000 ? (int)((int64_t)base * up / 10000) : base;   // they trickle in over the first 10 s
  if (v > P.peak) P.peak = min(v, 65000);
  return v;
}

// The superchats of a stream come from its seed, so their number, timing and size survive a reboot mid-stream.
static uint32_t srnd(uint32_t k) {
  uint32_t x = P.streamSeed ^ (k * 0x9E3779B9u);
  x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
  return x;
}
// one superchat in a stream under 10 minutes, up to two under 25, up to three from 25 on (no farming short streams)
static int sc_count() {
  int most = T.phaseLen < 10 * 60 ? 1 : T.phaseLen < 25 * 60 ? 2 : 3;
  return 1 + (int)(srnd(0) % most);
}
static float sc_when(int k) { return (k + 1.0f) / (sc_count() + 1.0f) + ((int)(srnd(10 + k) % 100) - 50) / 1000.0f; }
static int sc_amount(int k) {
  uint32_t r = srnd(20 + k) % 100;
  if (r < 5 && P.fans >= 250) return 20;   // the big one needs a real audience
  return r < 40 ? 8 : 3;
}
static void pay_superchat(int amt, bool live) {
  P.superchats++;
  P.scCoins += amt;
  P.lastScCoins = min(60000, P.lastScCoins + amt);
  pet_add_coins(amt);
  if (!live) return;
  g_lastSuperchat = amt;
  scAtMs = millis() | 1;
  scThanked = false;
  P.happy = clamp100(P.happy + 2);
  pet_log("Superchat +%d coins", amt);
  events |= PEV_SUPERCHAT;
  store_save();
}
static void studio_tick() {
  if (!study_focus_running()) { if (study_mode() != T_PAUSED) liveSinceMs = 0; return; }
  studio_viewers();   // keeps the peak honest while another page is showing
  if (P.scDone < sc_count() && study_frac() >= sc_when(P.scDone)) { int a = sc_amount(P.scDone); P.scDone++; pay_superchat(a, true); }
}
bool studio_superchat_thanks() {
  bool onAir = T.state == T_FOCUS || (T.state == T_PAUSED && T.pausedFrom == T_FOCUS);
  if (!onAir || !scAtMs || scThanked || millis() - scAtMs > 8000) return false;
  scThanked = true;
  P.scCoins += g_lastSuperchat;
  P.lastScCoins = min(60000, P.lastScCoins + g_lastSuperchat);
  pet_add_coins(g_lastSuperchat);
  store_save();
  return true;
}
void studio_dev_superchat() { pay_superchat(sc_amount(P.superchats % 7), true); }

bool studio_read_chat() {
  if (!study_focus_running() || P.chatFans >= 10) return false;
  P.chatFans++;
  studio_add_fans(1);
  return true;
}

void studio_set_next_type(int t) { nextType = constrain(t, 0, ST_N - 1); }
void studio_stream_begin() {
  // started from the timer page: the set carries on as it began, a new set is a "study with me" stream
  P.streamType = nextType >= 0 ? nextType : (T.done > 0 && P.streamType < ST_N) ? P.streamType : ST_STUDY;
  nextType = -1;
  P.scDone = P.chatFans = P.raid = 0;
  P.peak = P.lastScCoins = 0;
  P.streamSeed = esp_random() | 1;
  liveSinceMs = millis() | 1;
  scAtMs = 0;
  g_lastFans = 0;
  pet_log("Live: %s", studio_type_name(P.streamType));
  events |= PEV_LIVE;
}

bool studio_raid_welcome() {
  if (!P.raid) return false;
  P.raid = 0;
  studio_add_fans(15);
  P.happy = clamp100(P.happy + 5);
  pet_log("Welcomed a raid +15 fans");
  store_save();
  return true;
}
void studio_raid_dismiss() { if (P.raid) { P.raid = 0; store_save(); } }
void studio_dev_raid() { if (!P.raid) { P.raid = 1; studio_add_fans(10); } }

// Open one piece of fan mail: a treat (returned in *it) or coins (*coins > 0). False if there is none.
// What the fans send follows what she streamed last: karaoke fans bake, gaming fans tip.
bool studio_open_gift(Item *it, int *coins) {
  if (!P.mail) return false;
  P.mail--;
  *coins = 0;
  *it = IT_N;
  int common = 50, rare = 20, tira = 10;   // the rest is a letter with coins
  if (P.streamType == ST_KARAOKE) { common = 58; rare = 22; tira = 12; }
  else if (P.streamType == ST_GAMING) { common = 32; rare = 14; tira = 6; }
  int r = esp_random() % 100;
  static const Item COMMON[3] = {IT_CUPCAKE, IT_ROLL, IT_BERRYCUP}, RARE[2] = {IT_CHOCCAKE, IT_BLUECAKE};
  if (r < common) *it = COMMON[esp_random() % 3];
  else if (r < common + rare) *it = RARE[esp_random() % 2];
  else if (r < common + rare + tira) *it = IT_TIRAMISU;
  else *coins = 5 + esp_random() % 8;
  if (*it < IT_N) PANTRY[*it] = min(999, PANTRY[*it] + 1);
  else pet_add_coins(*coins);
  P.happy = clamp100(P.happy + 4);
  if (*it < IT_N) pet_log("Fan mail: %s", ITEMS[*it].name);
  else pet_log("Fan letter +%d coins", *coins);
  store_save();
  return true;
}

void pet_focus_done(int L, bool setBonus) {
  pet_add_xp(L);
  int c = L / 5;
  // how she felt when the stream ended decides how it went (before the session's own cost below)
  int q = studio_quality();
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
  // superchats nobody saw arrive are banked
  while (P.scDone < sc_count()) { int a = sc_amount(P.scDone); P.scDone++; pay_superchat(a, false); }
  int fans = 2 * L + (setBonus ? 50 : 0);
  if (q == 2) fans = fans * 3 / 2;
  else if (q == 0) fans /= 2;
  if (P.streamType == ST_TALK) fans += fans / 10;          // free talk: chat grows the channel
  if (P.streamType == ST_STUDY) pet_add_xp(L / 5);          // study with me: she learns something too
  if (fans < 1) fans = 1;
  g_lastFans = fans;
  g_lastQuality = q;
  P.lastFans = min(fans, 65000);
  P.lastQuality = q;
  if (P.peak < viewers_base()) P.peak = min(viewers_base(), 65000);   // the screen was off: nobody watched the counter
  studio_add_fans(fans);
  P.mail = min(9, P.mail + (setBonus ? 2 : 1));
  // a raid: always after a finished set, otherwise one stream in ten. +10 fans now, +15 more if she welcomes them.
  P.raid = 0;
  if (setBonus || esp_random() % 100 < 10) { P.raid = 1; studio_add_fans(10); }
  static const char *const SHORT[ST_N] = {"Study", "Karaoke", "Gaming", "Talk"};
  pet_log("%s %dm +%d fans", SHORT[P.streamType < ST_N ? P.streamType : 0], L, fans);
  store_save();
}

void pet_break_done() { P.energy = clamp100(P.energy + 5); }
void pet_reset_penalty() { P.happy = clamp100(P.happy - 3); }

// ================================================================== KITCHEN + SHOP
bool kitchen_can_cook(int r) {
  const Recipe &R = RECIPES[r];
  for (int k = 0; k < 2; k++)
    if (R.ing[k] != IT_N && PANTRY[R.ing[k]] < R.n[k]) return false;
  return true;
}

bool kitchen_cook(int r, bool free, bool *burnt) {
  if (burnt) *burnt = false;
  if (r < 0 || r >= RECIPE_N) return false;
  const Recipe &R = RECIPES[r];
  if (!free) {
    if (!kitchen_can_cook(r)) return false;
    for (int k = 0; k < 2; k++) if (R.ing[k] != IT_N) PANTRY[R.ing[k]] -= R.n[k];
  }
  Item out = R.dish;
  bool burn = r == RECIPE_BEEF && (g_forceBurn >= 0 ? g_forceBurn : (int)(esp_random() % 2));
  if (burn) {   // her cooking-stream classic. The clip goes viral.
    out = IT_BEEF;
    if (burnt) *burnt = true;
    studio_add_fans(5);
    pet_log("Burnt the beef! +5 fans");
  } else pet_log("Cooked %s", ITEMS[out].name);
  PANTRY[out] = min(999, PANTRY[out] + 1);
  g_lastPrize = out;
  P.dishesCooked++;
  pet_add_xp(3);
  store_save();
  return true;
}

bool shop_buy(Item it) {
  if (it >= IT_N || !ITEMS[it].buy || P.coins < ITEMS[it].buy || PANTRY[it] >= 99) return false;
  P.coins -= ITEMS[it].buy;
  PANTRY[it]++;
  store_save();
  return true;
}
