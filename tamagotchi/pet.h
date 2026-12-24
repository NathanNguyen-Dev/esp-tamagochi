// Game model (DESIGN.md section 6): bunny stats, farm (plots/pantry/seeds/decor), settings, logs, persistence.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

enum Form : uint8_t { F_KIT = 0, F_BUN = 1 };   // little / grown (same character, drawn one size smaller when little)
// P.pendingPose values (persisted): what she did in the garden while Home was not showing
enum { POSE_WATER = 12, POSE_HARVEST = 13 };

// ---- items (pantry order) and crops
enum Item : uint8_t {
  IT_CARROT, IT_TURNIP, IT_STRAWBERRY, IT_PUMPKIN, IT_APPLE, IT_SOUP, IT_SALAD, IT_PIE, IT_JAM,
  // v5 bakery treats (bought at the market; pixel art) + the overcooked beef
  IT_CUPCAKE, IT_BERRYCUP, IT_ROLL, IT_CHOCCAKE, IT_BLUECAKE, IT_TIRAMISU, IT_BEEF, IT_N
};
#define IT_BASE_N 9   // items stored in Pet::pantryBase (the v2 save layout); the rest live in Pet::pantryMore
enum Crop : uint8_t { CR_CARROT, CR_TURNIP, CR_STRAWBERRY, CR_PUMPKIN, CR_N, CR_NONE = 255 };
enum Decor : uint8_t { DC_SUNFLOWER, DC_FENCE, DC_SCARECROW, DC_BIRDHOUSE, DC_GNOME_POT, DC_LAMP, DC_N, DC_NONE = 255 };

struct ItemInfo {
  const char *key, *name, *effect;
  const lv_img_dsc_t *spr;
  int8_t hunger, happy, energy, weight;
  uint8_t sell;
  bool dish;     // prepared food: never triggers the raw-food "Again?" penalty
  uint8_t buy;   // market price (0 = not sold: grown, cooked or won)
  bool sweet;    // counts toward the 4-treats-in-2-h tummy ache
};
struct CropInfo {
  const char *key, *name, *timeTxt;
  Item item;
  uint8_t seedCost;
  uint16_t growMin;
  uint8_t yield;
  const lv_img_dsc_t *stage[3];  // _1 _2 _3
  const lv_img_dsc_t *seed;
};
struct DecorInfo { const char *key, *name; const lv_img_dsc_t *spr; uint16_t cost; uint8_t level; };
struct Recipe { Item dish; Item ing[2]; uint8_t n[2]; const char *name; };

extern const ItemInfo ITEMS[IT_N];
extern const CropInfo CROPS[CR_N];
extern const DecorInfo DECORS[DC_N];
extern const Recipe RECIPES[4];

struct Plot {
  uint8_t crop;        // CR_* or CR_NONE
  uint8_t wilted;      // dry too long (growth paused)
  uint8_t rotten;      // ripe > 24 h: wilted look, half yield
  uint8_t pad;
  float growMin;       // growth progress in minutes
  uint32_t plantedAt, wateredUntil, dryFrom, ripeAt;
};

struct Pet {
  uint32_t magic;
  char name[10];
  uint8_t form;
  float hunger, happy, energy, hygiene, weight, care;
  uint32_t xp;          // total xp (level derived)
  uint16_t coins;
  uint8_t sick, sickDoses, lightsOff, dozing, mess, neglectWarn;
  uint32_t sickSince, born;
  float neglectH;
  uint32_t nextMud;
  uint32_t treats[4];
  uint32_t lastTick, lastFarm;
  uint16_t minHunger0, minHappy0, min3Mud, minNightLights;
  uint8_t mistakeFlags, rollFlags, minInHour, lastRaw;
  uint16_t timesSick, mistakes;
  uint32_t totalFocusMin, sessions, harvested, dishesCooked;
  uint16_t todayMin, todaySessions, todayCoins, pad1;
  uint32_t todayDay;
  uint16_t streak, bestStreak;
  // farm
  Plot plots[6];
  uint16_t pantryBase[IT_BASE_N];   // use PANTRY[item]
  uint16_t seeds[CR_N];
  uint8_t decorOwned, slotL, slotR, plotsUnlocked;  // plotsUnlocked 0 = auto by level
  uint8_t welcomed, pendingRain, pendingPose, pad2;
  // ---- appended in v5 (older saves end above and are extended with zeros on load)
  uint16_t pantryMore[8];           // IT_CUPCAKE.. (IT_N - IT_BASE_N = 7 used)
};
// pantry count of any item, whichever array stores it
struct PantryRef { uint16_t &operator[](int it) const; };
extern const PantryRef PANTRY;

struct Settings {
  uint32_t magic;
  uint8_t bright, sound, focus, brk, longBrk, longEvery, autoBreaks, preset;
};

struct LogEntry { uint32_t t; char txt[30]; };
struct PastPet { char name[10]; uint8_t form; uint8_t how; uint16_t days; };  // how: 1 grandma's farm, 2 reset

extern Pet P;
extern Settings S;
extern uint8_t logCount;
extern PastPet PAST[5];
extern uint8_t pastCount;

enum PetEv : uint32_t {
  PEV_MUD = 1, PEV_SICK = 2, PEV_NEGLECT = 4, PEV_LEAVES = 8, PEV_WOKE = 16, PEV_DOZE = 32, PEV_FARM = 64,
};
uint32_t pet_take_events();

void store_init();
void store_save();
void store_save_settings();
void store_dev_save_v2();   // test hook: save in the pre-bakery (v2) layout
void store_wipe();

void pet_tick();
void pet_new_kit(uint8_t how);     // archive current bunny, new kit (farm kept)
void pet_reset_all();              // archive + fresh game (farm reset, study history kept)
int pet_grow_ready();              // 1 if kit may grow up now
void pet_set_form(uint8_t f);
float pet_age_h();
const char *pet_form_name();       // "Bunny kit" / "Grown bunny"
bool pet_asleep();
bool pet_is_night();
int pet_level();
int pet_level_xp(int *need);       // xp into current level
void pet_add_xp(int n);
void pet_add_coins(int n);

enum FeedRes { FEED_OK, FEED_FULL, FEED_NONE };
FeedRes pet_eat(Item it, bool free, bool *again);
bool pet_can_play(const char **why);
void pet_game_done(const char *name, int score, Item prize, int count, int happy, int coins);   // prize IT_N = none
void pet_bath();
int pet_med();
bool pet_tap();
void pet_set_lights(bool off);
void pet_shake();
void pet_focus_done(int L, bool setBonus);
void pet_break_done();
void pet_reset_penalty();
void pet_make_sick(const char *why);
void pet_add_mud();
void pet_mark_warned(uint8_t level);
void pet_time_shift(int32_t d);
void pet_set_name(const char *n);
void pet_next_name();
const char *pet_name_title();      // "Tuffet"
void pet_log(const char *fmt, ...);
const LogEntry *pet_log_get(int i);

// ---- studio: the focus timer is her stream. Fans (P.harvested) and fan mail (P.pendingRain) replace the garden.
uint32_t studio_fans();
int studio_gifts();                          // unopened fan mail
uint32_t studio_goal(uint32_t *from);        // next fan goal (0 = all reached) and the one before it
void studio_add_fans(int n);
bool studio_open_gift(Item *it, int *coins);
extern int g_lastFans;                       // fans gained by the last finished stream

// ---- pantry, kitchen, market (plot functions are kept only for old saves and dev commands)
enum PlotState { PL_EMPTY, PL_GROWING, PL_THIRSTY, PL_RIPE, PL_WILTED, PL_LOCKED };
int farm_unlocked();
PlotState farm_state(int i);
float farm_progress(int i);        // 0..1
int farm_stage(int i);             // 0 seeded, 1, 2, 3 ripe
const lv_img_dsc_t *farm_sprite(int i);
bool farm_any_ripe();
bool farm_any_thirsty(uint32_t minDrySec);
bool farm_can_plant(Crop c);
bool farm_plant(int i, Crop c, bool free);
void farm_water(int i);            // i < 0 = all
int farm_harvest(int i, Item *item);  // returns count added (0 if nothing)
int farm_harvest_all();
extern int8_t g_lastHarvest;      // it_* of the most recent harvest (for the held-crop pose)
void farm_grow_min(int i, float min);
void farm_set_stage(int i, int stage);  // 0-3, 4 = wilt
void farm_clear(int i);
void farm_dry(int i);
void farm_tick();
bool farm_can_cook(int r);
bool farm_cook(int r, bool free);
int farm_sell(Item it, int n);     // coins earned
int farm_sell_value_all();
int farm_sell_all();
bool farm_buy_seed(Crop c);
bool farm_buy_food(Item it);
bool farm_buy_decor(Decor d);
void farm_place_decor(Decor d, int slot);  // slot 0 L, 1 R

float clamp100(float v);
