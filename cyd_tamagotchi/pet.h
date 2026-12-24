// Game model: Sim's stats, her studio (streams, fans, fan mail, superchats, raids), pantry / kitchen / shop,
// settings, logs, persistence (DESIGN.md sections 5 and 10).
#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include <stddef.h>

enum Form : uint8_t { F_V1 = 0, F_V2 = 1 };   // Robot v1.0 / v2.0 (same character, drawn one size smaller as v1.0)

// ---- items. The enum is the display order; SLOT in pet.cpp maps each item to its place in the save.
enum Item : uint8_t {
  IT_STRAWBERRY, IT_APPLE, IT_RAWBEEF,                 // ingredients (shop)
  IT_JAM, IT_SALAD, IT_PIE, IT_STEAK, IT_BEEF,         // cooked: jam toast, fruit salad, apple pie, juicy steak, burnt beef
  IT_CUPCAKE, IT_BERRYCUP, IT_ROLL, IT_CHOCCAKE, IT_BLUECAKE, IT_TIRAMISU,   // bakery treats (shop, fan mail, games)
  IT_N
};
#define PANTRY_BASE_N 9   // size of Pet::pantryBase (the v2 save layout); the other items live in Pet::pantryMore

struct ItemInfo {
  const char *key, *name, *effect;
  const lv_img_dsc_t *spr;
  int8_t hunger, happy, energy, weight;
  uint8_t buy;   // shop price (0 = not sold: cooked or won)
  bool dish;     // prepared food: never triggers the raw-food "Again?" penalty
  bool sweet;    // counts toward the 4-treats-in-2-h tummy ache
  bool edible;   // false = an ingredient she will not eat as it is (raw beef)
};
struct Recipe { Item dish; Item ing[2]; uint8_t n[2]; const char *name; };
#define RECIPE_N 4
#define RECIPE_BEEF 3      // the fried beef: half the time she burns it (and the clip goes viral)

extern const ItemInfo ITEMS[IT_N];
extern const Recipe RECIPES[RECIPE_N];

// ---- stream types (what a focus session is shown as)
enum StreamType : uint8_t { ST_STUDY, ST_KARAOKE, ST_GAMING, ST_TALK, ST_N };
const char *studio_type_name(int t);    // "Study w/ me", "Karaoke", "Gaming", "Free talk"

struct Pet {
  uint32_t magic;
  char name[10];
  uint8_t form;
  float hunger, happy, energy, hygiene, weight, care;
  uint32_t xp;          // total xp (level derived)
  uint16_t coins;
  uint8_t sick, sickDoses, lightsOff, dozing, mess, neglectWarn;   // mess = dust level 0-3
  uint32_t sickSince, born;
  float neglectH;
  uint32_t nextDust;
  uint32_t treats[4];
  uint32_t lastTick, rsvA;
  uint16_t minHunger0, minHappy0, minDusty, minNightLights;
  uint8_t mistakeFlags, rollFlags, minInHour, lastRaw;
  uint16_t timesSick, mistakes;
  uint32_t totalFocusMin, sessions, fans, dishesCooked;
  uint16_t todayMin, todaySessions, todayCoins, pad1;
  uint32_t todayDay;
  uint16_t streak, bestStreak;
  // ---- studio (144 bytes that an older save used for something else: wiped and stamped with STUDIO_MAGIC on load)
  uint32_t studioMagic;
  uint8_t streamType;     // ST_* of the running / last stream
  uint8_t scDone;         // superchats already paid in the running stream
  uint8_t raid;           // 1 = raiders are waiting to be welcomed
  uint8_t chatFans;       // fans won by reading chat in the running stream (max 10)
  uint32_t superchats;    // lifetime count
  uint32_t scCoins;       // lifetime coins from superchats
  uint16_t peak;          // peak viewers of the running / last stream
  uint16_t lastScCoins;   // superchat coins of the running / last stream
  uint32_t streamSeed;    // seed of the running stream: superchat times and sizes survive a reboot
  uint16_t lastFans;      // fans the last finished stream brought (for its summary card after a reboot)
  uint8_t lastQuality;    // studio_quality() when it ended
  uint8_t rsvE;
  uint32_t rsvStudio[29];
  uint16_t pantryBase[PANTRY_BASE_N];   // use PANTRY[item]
  uint16_t rsvB[4];
  uint8_t rsvC[4];
  uint8_t welcomed, mail, rsvD, pad2;   // mail = unopened fan mail (max 9)
  // ---- appended in v5 (older saves end above and are extended with zeros on load)
  uint16_t pantryMore[8];
};
// The save layout must never move: an existing pet is loaded as-is.
static_assert(offsetof(Pet, fans) == 116 && offsetof(Pet, studioMagic) == 140 && offsetof(Pet, pantryBase) == 284 &&
              offsetof(Pet, mail) == 315 && offsetof(Pet, pantryMore) == 318 && sizeof(Pet) == 336, "Pet save layout changed");

// pantry count of any item, wherever the save stores it
struct PantryRef { uint16_t &operator[](int it) const; };
extern const PantryRef PANTRY;

struct Settings {
  uint32_t magic;
  uint8_t bright, sound, focus, brk, longBrk, longEvery, autoBreaks, preset;
};

struct LogEntry { uint32_t t; char txt[30]; };
struct PastPet { char name[10]; uint8_t form; uint8_t how; uint16_t days; };  // how: 1 powered down (neglect), 2 reset

extern Pet P;
extern Settings S;
extern uint8_t logCount;
extern PastPet PAST[5];
extern uint8_t pastCount;

enum PetEv : uint32_t {
  PEV_DUST = 1, PEV_SICK = 2, PEV_NEGLECT = 4, PEV_LEAVES = 8, PEV_WOKE = 16, PEV_DOZE = 32,
  PEV_LIVE = 64,        // a stream just started
  PEV_SUPERCHAT = 128,  // a superchat just arrived (g_lastSuperchat coins)
  PEV_GOAL = 256,       // a fan goal was just reached (g_goalHit)
};
uint32_t pet_take_events();

void store_init();
void store_save();
void store_save_settings();
void store_dev_save_v2();   // test hook: save in the pre-bakery (v2) layout
void store_dev_save_garden();   // test hook: make the save look like a garden-era one (veggies, no studio stamp)
void store_wipe();

void pet_tick();
void pet_new_unit(uint8_t how);    // archive the current Sim, boot a fresh one (studio and pantry kept)
void pet_reset_all();              // archive + fresh game (study history kept)
int pet_grow_ready();              // 1 if she may be upgraded to v2.0 now
void pet_set_form(uint8_t f);
float pet_age_h();
const char *pet_form_name();       // "Robot v1.0" / "Robot v2.0"
bool pet_asleep();
bool pet_is_night();
int pet_level();
int pet_level_xp(int *need);       // xp into current level
void pet_add_xp(int n);
void pet_add_coins(int n);

enum FeedRes { FEED_OK, FEED_FULL, FEED_NONE };
FeedRes pet_eat(Item it, bool free, bool *again);
bool pet_can_play(const char **why);
// a finished mini-game = a short clip: prize (IT_N = none), coins and a few new fans
void pet_game_done(const char *name, int score, Item prize, int count, int happy, int coins, int fans);
void pet_polish();
int pet_med();
bool pet_tap();
void pet_set_lights(bool off);
void pet_shake();
void pet_focus_done(int L, bool setBonus);
void pet_break_done();
void pet_reset_penalty();
void pet_make_sick(const char *why);
void pet_add_dust();
void pet_mark_warned(uint8_t level);
void pet_time_shift(int32_t d);
void pet_set_name(const char *n);
void pet_next_name();
const char *pet_name_title();      // "Sim"
void pet_log(const char *fmt, ...);
const LogEntry *pet_log_get(int i);

// ---- studio: the focus timer is her stream
uint32_t studio_fans();
int studio_gifts();                          // unopened fan mail
uint32_t studio_goal(uint32_t *from);        // next fan goal (0 = all reached) and the one before it
void studio_add_fans(int n);
bool studio_open_gift(Item *it, int *coins);
void studio_set_next_type(int t);            // the type the next stream starts as (Studio "Go live" wheel)
void studio_stream_begin();                  // called by the timer when a focus phase starts
int studio_quality();                        // 0 lagging (low battery or sick), 1 fine, 2 great (every stat above 60)
int studio_viewers();                        // live viewer count (0 when offline); also tracks the peak
bool studio_read_chat();                     // tap her while live: +1 fan, at most 10 per stream
bool studio_superchat_thanks();              // tapped within 8 s of a superchat: it doubles
bool studio_raid_welcome();                  // welcome the waiting raiders: +15 fans on top of the 10 they brought
void studio_raid_dismiss();
void studio_dev_superchat();                 // dev: one superchat now
void studio_dev_raid();                      // dev: raiders arrive now
extern int g_lastFans;                       // fans gained by the last finished stream (0 once the party was shown)
extern int g_lastQuality;                    // studio_quality() when the last stream ended
extern int g_lastSuperchat;                  // coins of the newest superchat
extern uint32_t g_goalHit;                   // the fan goal that was just reached
extern int8_t g_lastPrize;                   // Item she holds up on Home after a prize (fan mail, game, cooking)
extern int8_t g_forceBurn;                   // dev: the fried beef burns -1 at random, 0 never, 1 always

// ---- kitchen and shop
bool kitchen_can_cook(int r);
bool kitchen_cook(int r, bool free, bool *burnt);   // *burnt: the fried beef came out burnt (and the clip went viral)
bool shop_buy(Item it);

float clamp100(float v);
