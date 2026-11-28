/* LVGL assert handler hook (used by lv_conf.h). Implemented in tamagotchi/diag.cpp:
 * logs the last LVGL error message, keeps it across the reboot (RTC memory), then restarts. */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
void lv_assert_hook(void);
#ifdef __cplusplus
}
#endif
