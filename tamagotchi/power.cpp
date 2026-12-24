#include "power.h"
#include "hw.h"
#include "pet.h"
#include "study.h"
#include "sound.h"
#include "ui.h"
#include <Preferences.h>

PowerCfg PC;
const uint16_t SCREEN_OFF_S[4] = {30, 60, 120, 300};
const uint16_t DEEP_SLEEP_MIN[4] = {5, 15, 30, 0};
static uint32_t pendingAt = 0;
static uint8_t pendingKind = 0;  // 1 deep sleep, 2 power off

const char *power_screen_label() {
  static const char *n[4] = {"30 s", "1 min", "2 min", "5 min"};
  return n[PC.screenIdx & 3];
}
const char *power_deep_label() {
  static const char *n[4] = {"5 min", "15 min", "30 min", "Never"};
  return n[PC.deepIdx & 3];
}

void power_save_cfg() {
  Preferences p;
  p.begin("tuffet", false);
  p.putBytes("pwr", &PC, sizeof(PC));
  p.end();
}
void power_apply_cfg() { hw_set_screen_timeout(SCREEN_OFF_S[PC.screenIdx & 3] * 1000UL); }

void power_init() {
  Preferences p;
  p.begin("tuffet", true);
  if (p.getBytesLength("pwr") == sizeof(PC)) p.getBytes("pwr", &PC, sizeof(PC));
  p.end();
  if (PC.magic != 0x50575231) { PC.magic = 0x50575231; PC.screenIdx = 1; PC.deepIdx = 0; }
  PC.screenIdx &= 3;
  PC.deepIdx &= 3;
  power_apply_cfg();
  Serial.printf("[power] wake cause: %s\n", hw_wake_cause());
}

uint32_t power_next_wake_s() {
  uint32_t best = 0;
  uint32_t fast = hw_fast();
  // running study phase: wake exactly at its end (chime + session done)
  if (T.state == T_FOCUS || T.state == T_BREAK || T.state == T_LONG) {
    int64_t r = T.phaseEndMs - now_ms();
    uint32_t s = r <= 0 ? 1 : (uint32_t)((r + 999) / 1000 / fast) + 1;
    best = s;
  }
  // first crop that will ripen while still watered
  uint32_t now = now_s();
  for (int i = 0; i < farm_unlocked(); i++) {
    const Plot &p = P.plots[i];
    if (p.crop == CR_NONE || p.wilted || farm_progress(i) >= 1) continue;
    float leftMin = CROPS[p.crop].growMin - p.growMin;
    uint32_t need = (uint32_t)(leftMin * 60) + 5;
    if (p.wateredUntil > now && p.wateredUntil - now >= need) {
      uint32_t s = need / fast + 1;
      if (!best || s < best) best = s;
    }
  }
  return best;
}

static void do_deep_sleep() {
  uint32_t w = power_next_wake_s();
  store_save();
  store_save_settings();
  sound_shutdown();
  hw_deep_sleep(w);
}

static void do_power_off() {
  store_save();
  store_save_settings();
  sound_shutdown();
  hw_power_off();
}

void power_sleep_now() {
  hw_wake();
  ov_open_goodnight(false);
  pendingKind = 1;
  pendingAt = millis() + 1400;
}

void power_off_now() {
  hw_wake();
  ov_open_goodnight(true);
  pendingKind = 2;
  pendingAt = millis() + 1800;
}

static bool busy_for_auto_sleep() {
  OvKind k = ov_kind();
  return k == OV_CATCH || k == OV_PULL || k == OV_SHAKE || k == OV_PUZZLE || k == OV_DONE || k == OV_GROWUP || k == OV_COOKING;
}

void power_tick() {
  if (pendingKind && (int32_t)(millis() - pendingAt) >= 0) {
    uint8_t k = pendingKind;
    pendingKind = 0;
    if (k == 1) do_deep_sleep();
    else do_power_off();
  }
  int key = hw_pwr_key();
  if (key == 1) {
    if (hw_display_asleep()) hw_wake();
    else hw_screen_off();
  } else if (key == 2) {
    hw_wake();
    if (ov_kind() != OV_CATCH && ov_kind() != OV_PULL && ov_kind() != OV_SHAKE && ov_kind() != OV_PUZZLE) ov_open_alert(AL_POWER);
  }
  // automatic deep sleep after the screen has been off for the chosen time
  uint16_t dm = DEEP_SLEEP_MIN[PC.deepIdx & 3];
  if (dm && hw_display_asleep() && !busy_for_auto_sleep() && !pendingKind) {
    uint32_t idle = hw_idle_ms();
    uint32_t after = SCREEN_OFF_S[PC.screenIdx & 3] * 1000UL + dm * 60000UL;
    if (study_focus_running()) after += SCREEN_OFF_S[PC.screenIdx & 3] * 1000UL;  // screen goes off later in focus
    if (idle > after) do_deep_sleep();
  }
}
