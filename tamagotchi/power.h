// Power states: screen off (panel sleep, LVGL paused), deep sleep (wake on touch/BOOT/timer), power off (AXP2101).
#pragma once
#include <Arduino.h>
struct PowerCfg { uint32_t magic; uint8_t screenIdx, deepIdx; };
extern PowerCfg PC;
extern const uint16_t SCREEN_OFF_S[4];   // 30 s, 1 min, 2 min, 5 min
extern const uint16_t DEEP_SLEEP_MIN[4]; // 5, 15, 30 min, never (0)
void power_init();
void power_save_cfg();
void power_apply_cfg();
void power_tick();                 // PWR key + auto deep sleep (call from loop)
void power_sleep_now();            // manual deep sleep (shows a short "Zzz" first)
void power_off_now();              // "Good night" animation, save, AXP2101 shutdown
uint32_t power_next_wake_s();      // seconds until the next event worth waking for (0 = none)
const char *power_screen_label();
const char *power_deep_label();
