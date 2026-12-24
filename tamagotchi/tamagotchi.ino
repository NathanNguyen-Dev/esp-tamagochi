// SIM'S STUDIO: a study-buddy virtual pet (Sim Chan, the streaming robot student) for the Waveshare ESP32-S3-Touch-AMOLED-1.75
// (466x466 round AMOLED CO5300, CST9217 touch, QMI8658 IMU, PCF85063 RTC, AXP2101 PMU, ES8311 audio).
// Design spec: ../DESIGN.md.  Build/flash: tools/devctl.py.
//
// Files: hw.*        board drivers, LVGL glue, sim clock
//        sound.*     ES8311 beeps
//        pet.*       game rules + persistence (Preferences "tuffet": the name is part of the save)
//        study.*     pomodoro state machine
//        ui_*.cpp    tiles (stats/home/studio/timer/settings) and overlays (care/feed/games/go live/shop/kitchen/alerts)
//        devcmd.*    QA serial commands (DESIGN.md section 8), devhook.* screenshots/taps

#include <lvgl.h>
#include <Preferences.h>
#include "hw.h"
#include "sound.h"
#include "pet.h"
#include "study.h"
#include "ui.h"
#include "devhook.h"
#include "devcmd.h"
#include "diag.h"
#include "power.h"

void setup() {
  Serial.begin(115200);
  diag_init();
  hw_init();
  store_init();
  hw_set_bright_level(S.bright);
  power_init();
  sound_init();
  sound_enable(S.sound);
  pet_tick();  // offline catch-up (capped at 8 h)
  study_tick();
  {
    Preferences pr;
    pr.begin("tuffet", true);
    bool dma = pr.getUChar("flushdma", 1);  // esp_lcd DMA flush by default (FLUSH default gfx to revert)
    pr.end();
    if (dma) hw_flush_dma();
  }
  ui_init();
  devhook_set_app_handler(devcmd_handle);
  diag_wdt_start(5000);  // a hung loop/LVGL task reboots instead of freezing
  Serial.println("Sim ready");
}

void loop() {
  diag_wdt_feed();
  devhook_poll();
  hw_loop();
  hw_display_tick(study_focus_running());
  power_tick();
  lv_timer_handler();
  delay(2);
}
