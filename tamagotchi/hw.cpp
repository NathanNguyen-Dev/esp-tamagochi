#include "pin_config.h"
#include "hw.h"
#include <Wire.h>
#include "Arduino_GFX_Library.h"
#include "TouchDrvCSTXXX.hpp"
#include <SensorQMI8658.hpp>
#include "SensorPCF85063.hpp"
#include "XPowersLib.h"
#include "devhook.h"

static Arduino_DataBus *bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
static Arduino_CO5300 *gfx = new Arduino_CO5300(bus, LCD_RESET, 0, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
static TouchDrvCST92xx touch;
static SensorQMI8658 imu;
static SensorPCF85063 rtc;
static XPowersPMU pmu;
static bool imuOk = false, rtcOk = false, pmuOk = false, touchOk = false;

// ------------------------------------------------------------------ calendar helpers
static int32_t days_from_civil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int32_t)doe - 719468;
}
static void civil_from_days(int32_t z, int &y, unsigned &m, unsigned &d) {
  z += 719468;
  const int era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = (int)yoe + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp + (mp < 10 ? 3 : -9);
  y += (m <= 2);
}

// ------------------------------------------------------------------ sim clock
static uint32_t baseEpoch = 0;
static uint32_t baseMs = 0;
static int64_t simExtraMs = 0;
static uint32_t lastLoopMs = 0;
static uint32_t fastMul = 1;

int64_t now_ms() { return (int64_t)baseEpoch * 1000 + (int64_t)(uint32_t)(millis() - baseMs) + simExtraMs; }
uint32_t now_s() { return (uint32_t)(now_ms() / 1000); }
void hw_set_fast(uint32_t f) { fastMul = f < 1 ? 1 : (f > 3600 ? 3600 : f); }
uint32_t hw_fast() { return fastMul; }
int hw_hour(uint32_t t) { return (t % 86400) / 3600; }
int hw_minute(uint32_t t) { return (t % 3600) / 60; }
uint32_t hw_day(uint32_t t) { return t / 86400; }

static void rtc_write(uint32_t t) {
  if (!rtcOk) return;
  int y; unsigned m, d;
  civil_from_days(t / 86400, y, m, d);
  uint32_t s = t % 86400;
  rtc.setDateTime(y, m, d, s / 3600, (s % 3600) / 60, s % 60);
}

int32_t hw_set_clock(int h, int m) {
  uint32_t cur = now_s();
  uint32_t t = (cur / 86400) * 86400 + h * 3600 + m * 60;
  int32_t delta = (int32_t)(t - cur);
  rtc_write(t);
  baseEpoch = t;
  baseMs = millis();
  simExtraMs = 0;
  return delta;
}

// ------------------------------------------------------------------ display power
static uint8_t brightLevel = 3;
static bool dispAsleep = false, dispDim = false;
static uint32_t lastActivity = 0;
static uint8_t curBright = 255;
static bool swallowTouch = false;
static bool touchLog = false;
void hw_touch_log(bool on) { touchLog = on; }

static uint8_t level_to_raw(uint8_t l) { return (uint8_t)(255 * (l * 20) / 100); }
static void apply_bright(uint8_t v) {
  if (v == curBright) return;
  curBright = v;
  gfx->setBrightness(v);
}
void hw_set_bright_level(uint8_t lvl) {
  brightLevel = constrain(lvl, 1, 5);
  if (!dispAsleep && !dispDim) apply_bright(level_to_raw(brightLevel));
}
void hw_wake() {
  lastActivity = millis();
  if (dispAsleep || dispDim) {
    dispAsleep = dispDim = false;
    apply_bright(level_to_raw(brightLevel));
    lv_obj_invalidate(lv_scr_act());
  }
}
bool hw_display_asleep() { return dispAsleep; }
void hw_display_tick(bool focusRunning) {
  uint32_t idle = millis() - lastActivity;
  if (focusRunning) {
    if (!dispDim && !dispAsleep && idle > 30000) { dispDim = true; apply_bright(level_to_raw(1)); }
  } else {
    if (!dispAsleep && idle > 60000) { dispAsleep = true; dispDim = false; apply_bright(0); }
    else if (dispDim) hw_wake();  // focus ended while dimmed
  }
}

// ------------------------------------------------------------------ LVGL glue
static lv_disp_draw_buf_t drawBuf;

static void rounder_cb(lv_disp_drv_t *, lv_area_t *a) {  // CO5300 wants even-aligned areas
  if (a->x1 & 1) a->x1--;
  if (a->y1 & 1) a->y1--;
  if (!(a->x2 & 1)) a->x2++;
  if (!(a->y2 & 1)) a->y2++;
}

static void flush_cb(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *px) {
  gfx->draw16bitRGBBitmap(a->x1, a->y1, (uint16_t *)&px->full, a->x2 - a->x1 + 1, a->y2 - a->y1 + 1);
  lv_disp_flush_ready(d);
}

// input guard: presses that START inside the window (e.g. right after an overlay opens) are ignored until lifted
static uint32_t blockUntil = 0;
static bool injSwallow = false, injWasPressed = false;
void hw_block_input(uint32_t ms) { blockUntil = millis() + ms; }
static bool blocked() { return (int32_t)(blockUntil - millis()) > 0; }

static void touch_read_cb(lv_indev_drv_t *, lv_indev_data_t *data) {
  if (devhook_touch_override(data)) {
    hw_wake();
    bool pr = data->state == LV_INDEV_STATE_PR;
    if (pr && !injWasPressed && blocked()) injSwallow = true;
    if (!pr) injSwallow = false;
    injWasPressed = pr;
    if (injSwallow) data->state = LV_INDEV_STATE_REL;
    return;
  }
  static lv_point_t last = {0, 0};
  static uint32_t lastPoll = 0;
  static bool lastPressed = false;
  int16_t tx[2], ty[2];
  bool pressed = lastPressed;
  if (touchOk && millis() - lastPoll >= 10) {
    lastPoll = millis();
    static uint8_t streak = 0;
    bool raw = touch.getPoint(tx, ty, 1) > 0;
    streak = raw ? (streak < 255 ? streak + 1 : 255) : 0;
    pressed = streak >= 2;  // debounce: ignore single-sample glitches
    static bool lastRaw = false;
    if (touchLog && raw != lastRaw) Serial.printf("[touch] raw=%d x=%d y=%d t=%lu\n", raw, tx[0], ty[0], (unsigned long)millis());
    lastRaw = raw;
    if (raw) { last.x = tx[0]; last.y = ty[0]; }
    lastPressed = pressed;
  }
  static bool wasPressed = false;
  if (pressed && !wasPressed && blocked()) swallowTouch = true;
  wasPressed = pressed;
  if (pressed) {
    if (dispAsleep || dispDim) swallowTouch = true;  // first touch only wakes the screen
    hw_wake();
  } else {
    swallowTouch = false;
  }
  data->point = last;
  data->state = (pressed && !swallowTouch) ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}

static void tick_cb(void *) { lv_tick_inc(2); }

// render statistics (PERF dev command)
static uint32_t perfFrames = 0, perfSumMs = 0, perfMaxMs = 0, perfPx = 0, perfT0 = 0;
static void monitor_cb(lv_disp_drv_t *, uint32_t t, uint32_t px) {
  perfFrames++;
  perfSumMs += t;
  if (t > perfMaxMs) perfMaxMs = t;
  perfPx += px;
}
void hw_perf(char *out, size_t n) {
  uint32_t el = millis() - perfT0;
  snprintf(out, n, "frames=%lu in %lums (%.1f fps) avg=%.1fms max=%lums px/frame=%lu heap=%u psram=%u", (unsigned long)perfFrames,
           (unsigned long)el, perfFrames * 1000.0f / (el ? el : 1), perfFrames ? (float)perfSumMs / perfFrames : 0.f,
           (unsigned long)perfMaxMs, (unsigned long)(perfFrames ? perfPx / perfFrames : 0),
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  perfFrames = perfSumMs = perfMaxMs = perfPx = 0;
  perfT0 = millis();
}

// ------------------------------------------------------------------ power / IMU
static int battPct = -1;
static bool charging = false;
int hw_batt_pct() { return battPct; }
bool hw_charging() { return charging; }

static bool shakeFlag = false;
bool hw_shake_event() {
  bool f = shakeFlag;
  shakeFlag = false;
  return f;
}

static void poll_pmu() {
  if (!pmuOk) return;
  if (pmu.isBatteryConnect()) {
    int p = pmu.getBatteryPercent();
    battPct = p < 0 ? -1 : constrain(p, 0, 100);
  } else {
    battPct = -1;
  }
  charging = pmu.isCharging();
}

void hw_init() {
  Wire.begin(IIC_SDA, IIC_SCL);
  Wire.setClock(400000);

  touch.setPins(TP_RESET, TP_INT);
  touchOk = touch.begin(Wire, 0x5A, IIC_SDA, IIC_SCL);
  if (!touchOk) Serial.println("Touch not found");
  touch.setMaxCoordinates(LCD_WIDTH, LCD_HEIGHT);
  touch.setMirrorXY(true, true);

  if (imu.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL)) {
    imu.configAccelerometer(SensorQMI8658::ACC_RANGE_8G, SensorQMI8658::ACC_ODR_125Hz, SensorQMI8658::LPF_MODE_0);
    imu.enableAccelerometer();
    imuOk = true;
  } else {
    Serial.println("IMU not found");
  }

  pmuOk = pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (pmuOk) {
    pmu.enableBattDetection();
    pmu.enableBattVoltageMeasure();
    pmu.enableVbusVoltageMeasure();
    pmu.enableSystemVoltageMeasure();
    poll_pmu();
  } else {
    Serial.println("PMU not found");
  }

  rtcOk = rtc.begin(Wire, IIC_SDA, IIC_SCL);
  if (rtcOk) {
    RTC_DateTime dt = rtc.getDateTime();
    if (dt.getYear() < 2025 || dt.getYear() > 2099 || dt.getMonth() < 1 || dt.getMonth() > 12) {
      RTC_DateTime c(__DATE__, __TIME__);
      rtc.setDateTime(c.getYear(), c.getMonth(), c.getDay(), c.getHour(), c.getMinute(), c.getSecond());
      dt = rtc.getDateTime();
    }
    baseEpoch = (uint32_t)days_from_civil(dt.getYear(), dt.getMonth(), dt.getDay()) * 86400u +
                dt.getHour() * 3600u + dt.getMinute() * 60u + dt.getSecond();
  } else {
    Serial.println("RTC not found");
    RTC_DateTime c(__DATE__, __TIME__);
    baseEpoch = (uint32_t)days_from_civil(c.getYear(), c.getMonth(), c.getDay()) * 86400u +
                c.getHour() * 3600u + c.getMinute() * 60u;
  }
  baseMs = millis();
  lastLoopMs = baseMs;

  gfx->begin();  // 40 MHz QSPI default (safe for CO5300)
  gfx->fillScreen(0);
  curBright = 0;
  apply_bright(level_to_raw(brightLevel));

  lv_init();
  const uint32_t bufPx = LCD_WIDTH * 96;
  lv_color_t *b1 = (lv_color_t *)heap_caps_malloc(bufPx * sizeof(lv_color_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  lv_disp_draw_buf_init(&drawBuf, b1, NULL, bufPx);

  static lv_disp_drv_t dd;
  lv_disp_drv_init(&dd);
  dd.hor_res = LCD_WIDTH;
  dd.ver_res = LCD_HEIGHT;
  dd.flush_cb = flush_cb;
  dd.rounder_cb = rounder_cb;
  dd.draw_buf = &drawBuf;
  dd.monitor_cb = monitor_cb;
  lv_disp_drv_register(&dd);

  static lv_indev_drv_t id;
  lv_indev_drv_init(&id);
  id.type = LV_INDEV_TYPE_POINTER;
  id.read_cb = touch_read_cb;
  id.gesture_min_velocity = 3;
  id.gesture_limit = 40;
  lv_indev_drv_register(&id);

  const esp_timer_create_args_t ta = {.callback = &tick_cb, .name = "lv_tick"};
  esp_timer_handle_t t;
  esp_timer_create(&ta, &t);
  esp_timer_start_periodic(t, 2000);
  lastActivity = millis();
}

void hw_loop() {
  uint32_t ms = millis();
  uint32_t dt = ms - lastLoopMs;
  lastLoopMs = ms;
  if (fastMul > 1) simExtraMs += (int64_t)dt * (fastMul - 1);

  static uint32_t lastImu = 0;
  static uint8_t over = 0;
  static uint32_t lastShake = 0;
  if (imuOk && ms - lastImu >= 16) {
    lastImu = ms;
    float ax, ay, az;
    if (imu.getAccelerometer(ax, ay, az)) {
      float g2 = ax * ax + ay * ay + az * az;
      if (g2 > 1.8f * 1.8f) {
        if (++over >= 3 && ms - lastShake > 350) {
          lastShake = ms;
          shakeFlag = true;
          over = 0;
        }
      } else {
        over = 0;
      }
    }
  }
  static uint32_t lastPmu = 0;
  if (ms - lastPmu > 10000) {
    lastPmu = ms;
    poll_pmu();
  }
}
