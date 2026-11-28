// Game model: pet stats, rules (DESIGN.md section 6), settings, care log, past pets, persistence.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

enum Form : uint8_t { F_EGG = 0, F_BABY = 1, F_TEEN = 2, F_SAGE = 3, F_DOZE = 4 };
enum FoodId : uint8_t { FOOD_BERRY, FOOD_BUN, FOOD_COOKIE, FOOD_CAKE, FOOD_N };

struct FoodInfo {
  const char *key, *name, *upper, *effect, *verb;
  uint8_t cost;
  int8_t hunger, happy, energy, weight;
  bool treat;
  const lv_img_dsc_t *spr[3];
};
extern const FoodInfo FOODS[FOOD_N];

struct Pet {
  uint32_t magic;
  char name[10];
  uint8_t form;
  float hunger, happy, energy, hygiene, weight, care;
  uint32_t xp;
  uint16_t coins;
  uint8_t sick, sickDoses, lightsOff, dozing, poops, neglectWarn;
  uint32_t sickSince;
  uint32_t born;         // hatch epoch (age base)
  uint32_t eggStart;
  float eggBonus;        // seconds added by taps
  float neglectH;
  uint32_t nextPoop, bunPoop;
  uint32_t treats[3];
  uint32_t lastTick;
  uint16_t minHunger0, minHappy0, min3Poop, minNightLights;
  uint8_t mistakeFlags, rollFlags, minInHour, pad0;
  uint16_t timesSick, mess, mistakes;
  uint32_t totalFocusMin, teenFocusMin, sessions;
  uint16_t todayMin, todaySessions, todayCoins, pad1;
  uint32_t todayDay;
  uint16_t streak, bestStreak;
};

struct Settings {
  uint32_t magic;
  uint8_t bright;      // 1..5
  uint8_t sound;       // 0/1
  uint8_t focus;       // min 5..90
  uint8_t brk;         // 1..20
  uint8_t longBrk;     // 5..40
  uint8_t longEvery;   // 2..6
  uint8_t autoBreaks;  // 0/1
  uint8_t preset;      // 0..3
};

struct LogEntry { uint32_t t; char txt[28]; };
struct PastPet { char name[10]; uint8_t form; uint8_t how; uint16_t days; };  // how: 0 evolved? 1 wandered off 2 reset

extern Pet P;
extern Settings S;
extern LogEntry LOGS[8];
extern uint8_t logCount;          // entries valid (newest first via pet_log_get)
extern PastPet PAST[5];
extern uint8_t pastCount;

enum PetEv : uint32_t {
  PEV_POOP = 1, PEV_SICK = 2, PEV_NEGLECT = 4, PEV_RUNAWAY = 8, PEV_WOKE = 16, PEV_DOZE = 32,
};
uint32_t pet_take_events();

void store_init();                // open prefs, load everything (or defaults)
void store_save();                // persist pet + settings + timer + logs
void store_save_settings();
void store_wipe();                // factory reset

void pet_tick();                  // advance minute ticks to now (call ~1 Hz)
void pet_new_egg(uint8_t how);    // archive current pet (if any) as past pet, start a Glow Egg
float pet_egg_progress();         // 0..1
bool pet_egg_tap();               // +3 s (max 1/s); returns true if accepted
void pet_hatch();
int pet_evo_target();             // -1 if not ready, else target form
void pet_set_form(uint8_t f);     // instant, adjusts weight base
float pet_age_h();
float pet_base_weight();
const char *pet_species(uint8_t form);
const char *pet_stage_name(uint8_t form);
bool pet_asleep();
bool pet_is_night();
int pet_xp_target();              // xp needed for next stage, 0 if adult

enum FeedRes { FEED_OK, FEED_FULL, FEED_SICK, FEED_COINS };
FeedRes pet_feed(FoodId f, bool ignoreCoins);
void pet_play_done(int caught, int *dHappy, int *dCoins);
bool pet_can_play(const char **why);
void pet_clean();
int pet_med();                    // 0 refused (healthy), 1 one more dose, 2 cured
bool pet_tap();                   // pet the pet (30 s cooldown)
void pet_set_lights(bool off);    // returns grumpy via log
void pet_shake();                 // shake response (Home)
void pet_focus_done(int L, bool setBonus);
void pet_break_done();
void pet_reset_penalty();
void pet_make_sick(const char *why);
void pet_add_poop();
void pet_mark_warned(uint8_t level);
void pet_time_shift(int32_t d);
void pet_set_name(const char *n);
void pet_next_name();
void pet_log(const char *fmt, ...);
const LogEntry *pet_log_get(int i);  // 0 = newest

float clamp100(float v);
