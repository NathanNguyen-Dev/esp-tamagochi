// Board layer for the ESP32-2432S028R (CYD): ILI9341/ST7789 SPI LCD, XPT2046 resistive touch, backlight,
// RGB LED, BOOT button, and the game clock (NTP or manual, kept in NVS).
#pragma once
#include <Arduino.h>
#include <lvgl.h>

#define SCR_W 320
#define SCR_H 240

// CYD pin map
#define PIN_TFT_DC 2
#define PIN_TFT_CS 15
#define PIN_TFT_SCK 14
#define PIN_TFT_MOSI 13
#define PIN_TFT_MISO 12
#define PIN_TFT_BL 21    // backlight on the Sunton CYD
#define PIN_TFT_BL2 27   // backlight on the Guition JC2432W328 (free connector pin on the Sunton board)
#define PIN_TP_CLK 25
#define PIN_TP_MOSI 32
#define PIN_TP_MISO 39
#define PIN_TP_CS 33
#define PIN_TP_IRQ 36
#define PIN_CTP_SDA 33   // CST816 capacitive touch (Guition JC2432W328C)
#define PIN_CTP_SCL 32
#define PIN_CTP_RST 25
#define CTP_ADDR 0x15
#define PIN_LED_R 4
#define PIN_LED_G 16
#define PIN_LED_B 17
#define PIN_SPEAKER 26
#define PIN_BOOT 0

void hw_init();   // display, touch, LVGL, clock (call once from setup, before store_init)
void hw_loop();   // call every loop(): LVGL tick, clock save, BOOT button, LED

// ---- game clock: local time in seconds (epoch + TZ), as in the original
uint32_t now_s();
int64_t now_ms();
int32_t hw_set_clock(int h, int m);    // sets the wall clock; returns the jump in seconds
int hw_hour(uint32_t t);
int hw_minute(uint32_t t);
uint32_t hw_day(uint32_t t);           // days since epoch
bool hw_clock_set();                   // false until NTP or the user set it once
bool hw_wifi_configured();
int32_t hw_ntp_sync(uint32_t timeoutMs);  // blocking; returns the jump in seconds, or INT32_MIN on failure

// ---- display power
void hw_set_bright_level(uint8_t lvl); // 1..5
void hw_display_tick(bool focusRunning);
void hw_wake();
bool hw_display_asleep();
void hw_set_screen_timeout_idx(uint8_t i);
uint8_t hw_screen_timeout_idx();
const char *hw_screen_timeout_label();

// ---- input
bool hw_shake_event();                 // BOOT button press (stands in for the IMU shake)
void hw_touch_calibrate();             // blocking 2-point calibration (draws directly on the panel)
void hw_led_update(bool alert, bool brk);
