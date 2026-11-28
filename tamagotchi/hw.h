// Board drivers: display + LVGL glue, touch, IMU, RTC, PMU, and the simulated game clock.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

void hw_init();   // buses, chips, display, LVGL (call once from setup)
void hw_loop();   // call every loop(): advances the sim clock, polls IMU/PMU

// ---- game clock (RTC epoch, local time, advanced FAST x by the dev multiplier)
uint32_t now_s();
int64_t now_ms();
void hw_set_fast(uint32_t f);
uint32_t hw_fast();
int32_t hw_set_clock(int h, int m);   // sets wall clock (RTC); returns the jump in seconds
int hw_hour(uint32_t t);
int hw_minute(uint32_t t);
uint32_t hw_day(uint32_t t);           // days since epoch

// ---- power
int hw_batt_pct();         // 0..100, or -1 if no battery
bool hw_charging();

// ---- display power: brightness level 1..5, idle sleep (60 s) / focus dim (30 s)
void hw_set_bright_level(uint8_t lvl);
void hw_display_tick(bool focusRunning);
void hw_wake();            // any activity (touch, shake, serial command)
bool hw_display_asleep();

bool hw_shake_event();     // true once per detected shake

void hw_perf(char *out, size_t n);   // render stats since last call
void hw_touch_log(bool on);          // print raw touch transitions (TOUCHLOG dev command)
void hw_block_input(uint32_t ms);    // ignore presses that start within the next ms (overlay open guard)
uint32_t hw_flush_us();               // accumulated flush time (BENCH)
bool hw_flush_dma();                  // switch to esp_lcd DMA flush (one-way until reboot)
bool hw_flush_is_dma();
void hw_set_screen_timeout(uint32_t ms);
uint32_t hw_idle_ms();
void hw_screen_off();               // CO5300 display-off + sleep-in, LVGL rendering paused
int hw_pwr_key();                    // 0 none, 1 short, 2 long press of PWR (AXP2101)
void hw_power_info(char *out, size_t n);
void hw_power_off();                 // AXP2101 shutdown (all rails off; PWR turns it back on)
void hw_deep_sleep(uint32_t wakeSecs);  // never returns
const char *hw_wake_cause();
