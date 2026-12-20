// ===================================================================================================
//  User settings for the CYD port (ESP32-2432S028R "Cheap Yellow Display", 2.8" 320x240).
//  Change these if the screen looks wrong or you want the clock to sync over WiFi.
// ===================================================================================================
#pragma once

// ---- Display driver -------------------------------------------------------------------------------
// Works on the Sunton ESP32-2432S028R (CYD) and the Guition JC2432W328 (USB-C, battery switch SW1).
// The backlight is driven on both GPIO21 (Sunton) and GPIO27 (Guition); the touch chip is detected at boot
// (XPT2046 resistive or CST816 capacitive).
// Guition JC2432W328 / USB-C CYD = ST7789.  Original micro-USB CYD = ILI9341.
// Backlight on but picture white / garbled -> try the other driver.
// Colours inverted (black looks white)     -> flip CYD_INVERT.
#define CYD_PANEL_ILI9341 1
#define CYD_PANEL_ST7789 2
#define CYD_PANEL CYD_PANEL_ST7789
#define CYD_INVERT 1          // 0 = normal, 1 = invert colours (most ST7789 boards need 1)
#define CYD_ROTATION 1        // 1 or 3: landscape (3 = rotated 180 degrees)
#define CYD_SPI_HZ 40000000   // lower to 27000000 if the picture shows noise

// ---- Clock ------------------------------------------------------------------------------------------
// The CYD has no battery-backed clock. With WiFi set, the time is fetched from the internet at boot.
// Without WiFi, set the time in Settings (it is kept across resets, but stops while unpowered).
#define WIFI_SSID ""           // e.g. "MyHomeWiFi"  (2.4 GHz only)
#define WIFI_PASS ""
#define TZ_OFFSET_S (7 * 3600) // Vietnam = UTC+7
#define NTP_SERVER "pool.ntp.org"

// ---- Misc -------------------------------------------------------------------------------------------
#define CYD_USE_LED 1          // RGB LED on the back: blinks when the bunny needs you
#define CYD_SOUND_VOLUME 40    // 1..127 (speaker on connector P4)
