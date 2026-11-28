#include "diag.h"
#include <lvgl.h>
#include <Preferences.h>
#include "esp_task_wdt.h"
#include "esp_system.h"
#include "esp_attr.h"

// survives esp_restart() (not power loss)
RTC_NOINIT_ATTR static char rtcAssert[120];
RTC_NOINIT_ATTR static uint32_t rtcMagic;
static char lastLvLog[120];
static char lastAssert[120];
static const char *resetName = "unknown";
static uint32_t crashes = 0;

static void lv_log_cb(const char *buf) {
  strlcpy(lastLvLog, buf, sizeof(lastLvLog));
  Serial.print("[lvgl] ");
  Serial.print(buf);
}

extern "C" void lv_assert_hook(void) {
  strlcpy(rtcAssert, lastLvLog[0] ? lastLvLog : "lv_assert", sizeof(rtcAssert));
  rtcMagic = 0xA55E7001;
  Serial.printf("\n[diag] LVGL assert -> reboot: %s\n", rtcAssert);
  Serial.flush();
  delay(50);
  esp_restart();
}

void diag_init() {
  esp_reset_reason_t r = esp_reset_reason();
  switch (r) {
    case ESP_RST_POWERON: resetName = "poweron"; break;
    case ESP_RST_SW: resetName = "software"; break;
    case ESP_RST_PANIC: resetName = "panic"; break;
    case ESP_RST_INT_WDT: resetName = "int_wdt"; break;
    case ESP_RST_TASK_WDT: resetName = "task_wdt"; break;
    case ESP_RST_WDT: resetName = "wdt"; break;
    case ESP_RST_BROWNOUT: resetName = "brownout"; break;
    case ESP_RST_USB: resetName = "usb"; break;
    case ESP_RST_EXT: resetName = "ext"; break;
    case ESP_RST_DEEPSLEEP: resetName = "deepsleep"; break;
    default: resetName = "other"; break;
  }
  lastAssert[0] = 0;
  if (r == ESP_RST_SW && rtcMagic == 0xA55E7001) {
    rtcAssert[sizeof(rtcAssert) - 1] = 0;
    strlcpy(lastAssert, rtcAssert, sizeof(lastAssert));
    resetName = "lv_assert";
  }
  rtcMagic = 0;
  Preferences p;
  p.begin("diag", false);
  crashes = p.getUInt("crashes", 0);
  bool crash = r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT || lastAssert[0];
  if (crash) {
    crashes++;
    p.putUInt("crashes", crashes);
    if (lastAssert[0]) p.putString("assert", lastAssert);
  }
  if (!lastAssert[0]) strlcpy(lastAssert, p.getString("assert", "").c_str(), sizeof(lastAssert));
  p.end();
  Serial.printf("[diag] reset=%s crashes=%lu last_assert=%s\n", resetName, (unsigned long)crashes, lastAssert);
#if LV_USE_LOG
  lv_log_register_print_cb(lv_log_cb);
#endif
}

void diag_wdt_start(uint32_t ms) {
  esp_task_wdt_config_t cfg = {.timeout_ms = ms, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&cfg) != ESP_OK) esp_task_wdt_init(&cfg);
  esp_task_wdt_add(NULL);
}
void diag_wdt_feed() { esp_task_wdt_reset(); }
const char *diag_reset_reason() { return resetName; }
uint32_t diag_crashes() { return crashes; }
const char *diag_last_assert() { return lastAssert; }
