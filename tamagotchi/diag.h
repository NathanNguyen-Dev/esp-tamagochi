// Diagnostics: reset reason, crash counter, LVGL assert capture, task watchdog.
#pragma once
#include <Arduino.h>
void diag_init();                 // call first in setup(): reset reason, crash counter, LVGL log hook
void diag_wdt_start(uint32_t ms); // subscribe the loop task to the task watchdog
void diag_wdt_feed();
const char *diag_reset_reason();
uint32_t diag_crashes();
const char *diag_last_assert();   // last LVGL error text captured before a reboot ("" if none)
