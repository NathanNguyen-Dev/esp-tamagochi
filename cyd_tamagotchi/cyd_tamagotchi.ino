// SIM'S STUDIO -- a study-buddy virtual pet (Sim Chan and her stream studio), ported to the ESP32-2432S028R "Cheap Yellow Display" (CYD):
// 2.8" 320x240 SPI LCD (ILI9341 / ST7789), XPT2046 resistive touch, ESP32-WROOM-32 (4 MB flash, no PSRAM).
//
// Board settings (Arduino IDE / arduino-cli): "ESP32 Dev Module", Partition Scheme "Huge APP (3MB No OTA/1MB SPIFFS)".
// Screen / clock options: config.h.  How to flash: README_CYD.md.
//
// Files: hw.*        CYD drivers (LCD, touch, backlight, LED, BOOT button), LVGL glue, clock (NTP / manual)
//        sound.*     square-wave beeps on the speaker connector (GPIO26)
//        pet.*       game rules + persistence  (unchanged from the AMOLED version)
//        study.*     pomodoro state machine     (unchanged from the AMOLED version)
//        ui_*.cpp    320x240 pages (home/studio/study/stats/settings), overlays and mini-games

#include <lvgl.h>
#include "config.h"
#include "hw.h"
#include "sound.h"
#include "pet.h"
#include "study.h"
#include "ui.h"

void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println("\nSim's Studio (CYD) booting");
  hw_init();      // display, touch (+ calibration on first boot), LVGL, clock
  store_init();   // pet + settings from NVS
  hw_set_bright_level(S.bright);
  sound_init();
  sound_enable(S.sound);
  pet_tick();     // offline catch-up (capped at 8 h)
  study_tick();
  ui_init();
  Serial.printf("ready, free heap %u\n", (unsigned)ESP.getFreeHeap());
}

void loop() {
  hw_loop();
  hw_display_tick(study_focus_running());
  lv_timer_handler();
  delay(2);
}
