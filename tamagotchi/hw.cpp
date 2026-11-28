#include "pin_config.h"
#include "hw.h"
#include <Wire.h>
#include "Arduino_GFX_Library.h"
#include "TouchDrvCSTXXX.hpp"
#include <SensorQMI8658.hpp>
#include "SensorPCF85063.hpp"
#include "XPowersLib.h"
#include "devhook.h"
#include "driver/rtc_io.h"
#include "driver/gpio.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_io_spi.h"

static Arduino_DataBus *bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3, true /* shared: lets esp_lcd DMA io use the bus */);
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
static SemaphoreHandle_t gfxMutex = nullptr;
static esp_lcd_panel_io_handle_t lcdIo;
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
  if (lcdIo) { esp_lcd_panel_io_tx_param(lcdIo, (0x02 << 24) | (0x51 << 8), &v, 1); return; }
  if (gfxMutex) xSemaphoreTake(gfxMutex, portMAX_DELAY);
  gfx->setBrightness(v);
  if (gfxMutex) xSemaphoreGive(gfxMutex);
}
void hw_set_bright_level(uint8_t lvl) {
  brightLevel = constrain(lvl, 1, 5);
  if (!dispAsleep && !dispDim) apply_bright(level_to_raw(brightLevel));
}
// ---- panel power (CO5300): display-off + sleep-in while the screen is off; LVGL rendering paused
static uint32_t screenOffMs = 60000;
void hw_set_screen_timeout(uint32_t ms) { screenOffMs = ms < 10000 ? 10000 : ms; }
uint32_t hw_idle_ms() { return millis() - lastActivity; }
static void panel_cmd(uint8_t c) {
  if (lcdIo) { esp_lcd_panel_io_tx_param(lcdIo, (0x02 << 24) | (c << 8), NULL, 0); return; }
  xSemaphoreTake(gfxMutex, portMAX_DELAY);
  bus->beginWrite();
  bus->writeCommand(c);
  bus->endWrite();
  xSemaphoreGive(gfxMutex);
}
static void panel_sleep(bool sleep) {
  lv_disp_t *disp = lv_disp_get_default();
  if (sleep) {
    if (disp && disp->refr_timer) lv_timer_pause(disp->refr_timer);  // no rendering while dark
    panel_cmd(0x28);  // display off
    delay(20);
    panel_cmd(0x10);  // sleep in
    delay(120);
  } else {
    panel_cmd(0x11);  // sleep out
    delay(120);
    panel_cmd(0x29);  // display on
    uint8_t v = curBright;
    curBright = 0xFF;
    apply_bright(v);
    if (disp && disp->refr_timer) lv_timer_resume(disp->refr_timer);
    lv_obj_invalidate(lv_scr_act());
  }
}
void hw_screen_off() {
  if (dispAsleep) return;
  dispAsleep = true;
  dispDim = false;
  panel_sleep(true);
}
void hw_wake() {
  lastActivity = millis();
  if (dispAsleep) {
    dispAsleep = false;
    curBright = level_to_raw(brightLevel);
    panel_sleep(false);
  } else if (dispDim) {
    dispDim = false;
    apply_bright(level_to_raw(brightLevel));
  }
}
bool hw_display_asleep() { return dispAsleep; }
void hw_display_tick(bool focusRunning) {
  uint32_t idle = millis() - lastActivity;
  if (dispAsleep) return;
  if (focusRunning) {  // keep the timer readable: dim first, panel off only after twice the timeout
    if (!dispDim && idle > 30000) { dispDim = true; apply_bright(level_to_raw(1)); }
    if (idle > 2 * screenOffMs) hw_screen_off();
  } else {
    if (idle > screenOffMs) hw_screen_off();
    else if (dispDim) hw_wake();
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

// Async flush: LVGL renders into one buffer (core 1) while a task on core 0 pushes the other over QSPI.
static volatile uint32_t flushUs = 0;
struct FlushJob { int16_t x, y, w, h; uint16_t *px; lv_disp_drv_t *d; };
static QueueHandle_t flushQ = nullptr;
static void flush_task(void *) {
  FlushJob j;
  for (;;) {
    if (xQueueReceive(flushQ, &j, portMAX_DELAY) != pdTRUE) continue;
    uint32_t t0 = micros();
    xSemaphoreTake(gfxMutex, portMAX_DELAY);
    gfx->draw16bitRGBBitmap(j.x, j.y, j.px, j.w, j.h);
    xSemaphoreGive(gfxMutex);
    flushUs += micros() - t0;
    lv_disp_flush_ready(j.d);
  }
}
// ---- optional DMA flush via esp_lcd QSPI panel IO (async, no CPU byte-swap loop in the driver)
static volatile uint32_t dmaT0 = 0;
static bool IRAM_ATTR dma_done(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *ctx) {
  flushUs += micros() - dmaT0;
  lv_disp_flush_ready((lv_disp_drv_t *)ctx);
  return false;
}
static void flush_dma(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *px) {
  int x1 = a->x1 + 6, x2 = a->x2 + 6, y1 = a->y1, y2 = a->y2;  // CO5300 column offset 6 (Arduino_CO5300)
  uint32_t n = (uint32_t)(a->x2 - a->x1 + 1) * (a->y2 - a->y1 + 1);
  uint32_t *w = (uint32_t *)px;  // panel wants big-endian RGB565
  for (uint32_t i = 0; i < n / 2; i++) { uint32_t v = w[i]; w[i] = ((v & 0xFF00FF00u) >> 8) | ((v & 0x00FF00FFu) << 8); }
  if (n & 1) { uint16_t *h = (uint16_t *)px; h[n - 1] = (h[n - 1] >> 8) | (h[n - 1] << 8); }
  uint8_t ca[4] = {(uint8_t)(x1 >> 8), (uint8_t)x1, (uint8_t)(x2 >> 8), (uint8_t)x2};
  uint8_t ra[4] = {(uint8_t)(y1 >> 8), (uint8_t)y1, (uint8_t)(y2 >> 8), (uint8_t)y2};
  esp_lcd_panel_io_tx_param(lcdIo, (0x02 << 24) | (0x2A << 8), ca, 4);
  esp_lcd_panel_io_tx_param(lcdIo, (0x02 << 24) | (0x2B << 8), ra, 4);
  dmaT0 = micros();
  esp_lcd_panel_io_tx_color(lcdIo, (0x32 << 24) | (0x2C << 8), px, n * 2);
}
static lv_disp_drv_t *dispDrv = nullptr;
bool hw_flush_dma() {
  if (lcdIo) return true;
  esp_lcd_panel_io_spi_config_t cfg = {};
  cfg.cs_gpio_num = LCD_CS;
  cfg.dc_gpio_num = -1;
  cfg.spi_mode = 0;
  cfg.pclk_hz = 40 * 1000 * 1000;
  cfg.trans_queue_depth = 4;
  cfg.on_color_trans_done = dma_done;
  cfg.user_ctx = dispDrv;
  cfg.lcd_cmd_bits = 32;
  cfg.lcd_param_bits = 8;
  cfg.flags.quad_mode = 1;
  xSemaphoreTake(gfxMutex, portMAX_DELAY);  // the old flush task must be idle
  esp_err_t e = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &cfg, &lcdIo);
  if (e != ESP_OK) { lcdIo = nullptr; xSemaphoreGive(gfxMutex); return false; }
  dispDrv->flush_cb = flush_dma;
  xSemaphoreGive(gfxMutex);
  return true;
}
bool hw_flush_is_dma() { return lcdIo != nullptr; }

static void flush_cb(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *px) {
  FlushJob j = {(int16_t)a->x1, (int16_t)a->y1, (int16_t)(a->x2 - a->x1 + 1), (int16_t)(a->y2 - a->y1 + 1), (uint16_t *)&px->full, d};
  xQueueSend(flushQ, &j, portMAX_DELAY);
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
  snprintf(out, n, "frames=%lu in %lums (%.1f fps) avg=%.1fms max=%lums flush=%.1fms px/frame=%lu heap=%u psram=%u", (unsigned long)perfFrames,
           (unsigned long)el, perfFrames * 1000.0f / (el ? el : 1), perfFrames ? (float)perfSumMs / perfFrames : 0.f,
           (unsigned long)perfMaxMs, perfFrames ? flushUs / 1000.0f / perfFrames : 0.f, (unsigned long)(perfFrames ? perfPx / perfFrames : 0),
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  perfFrames = perfSumMs = perfMaxMs = perfPx = 0;
  flushUs = 0;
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
  // after a deep sleep: return the wake pins to normal GPIO and drop pad holds
  rtc_gpio_deinit((gpio_num_t)TP_INT);
  gpio_deep_sleep_hold_dis();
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
    // PWR key: long-press IRQ at 1.5 s (our power menu), hardware power-off only after 10 s (no clash)
    pmu.setIrqLevelTime(XPOWERS_AXP2101_IRQ_TIME_1S5);
    pmu.setPowerKeyPressOffTime(XPOWERS_POWEROFF_10S);
    pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
    pmu.clearIrqStatus();
    pmu.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ | XPOWERS_AXP2101_PKEY_LONG_IRQ);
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
  gfxMutex = xSemaphoreCreateMutex();
  flushQ = xQueueCreate(1, sizeof(FlushJob));
  xTaskCreatePinnedToCore(flush_task, "flush", 4096, NULL, 5, NULL, 0);
  const uint32_t bufPx = LCD_WIDTH * 48;  // two half-height buffers: render one while the other flushes
  lv_color_t *b1 = (lv_color_t *)heap_caps_malloc(bufPx * sizeof(lv_color_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  lv_color_t *b2 = (lv_color_t *)heap_caps_malloc(bufPx * sizeof(lv_color_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  lv_disp_draw_buf_init(&drawBuf, b1, b2, bufPx);

  static lv_disp_drv_t dd;
  lv_disp_drv_init(&dd);
  dd.hor_res = LCD_WIDTH;
  dd.ver_res = LCD_HEIGHT;
  dd.flush_cb = flush_cb;
  dd.rounder_cb = rounder_cb;
  dd.draw_buf = &drawBuf;
  dd.monitor_cb = monitor_cb;
  dispDrv = &dd;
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

uint32_t hw_flush_us() { return flushUs; }

// ------------------------------------------------------------------ power key / power info / off / deep sleep
#include "esp_sleep.h"
#include "driver/rtc_io.h"
#include "driver/gpio.h"

int hw_pwr_key() {  // 0 none, 1 short press, 2 long press (AXP2101 IRQ flags, polled over I2C)
  static uint32_t last = 0;
  if (!pmuOk || millis() - last < 80) return 0;
  last = millis();
  pmu.getIrqStatus();
  int r = 0;
  if (pmu.isPekeyLongPressIrq()) r = 2;
  else if (pmu.isPekeyShortPressIrq()) r = 1;
  if (r) pmu.clearIrqStatus();
  return r;
}

void hw_power_info(char *out, size_t n) {
  int mv = pmuOk ? pmu.getBattVoltage() : 0;
  int vb = pmuOk ? pmu.getVbusVoltage() : 0;
  snprintf(out, n, "batt=%d%% batt_mv=%d charging=%d vbus=%d vbus_mv=%d sys_mv=%d", battPct, mv, pmuOk && pmu.isCharging(),
           pmuOk && pmu.isVbusIn(), vb, pmuOk ? pmu.getSystemVoltage() : 0);
}

void hw_power_off() {
  panel_sleep(true);
  Serial.println("[power] AXP2101 shutdown");
  Serial.flush();
  delay(50);
  if (pmuOk) pmu.shutdown();
  delay(2000);  // rails drop; if still alive (unlikely), fall back to deep sleep without wake timer
  esp_sleep_enable_ext1_wakeup((1ULL << TP_INT) | (1ULL << 0), ESP_EXT1_WAKEUP_ANY_LOW);
  esp_deep_sleep_start();
}

// Deep sleep: panel off+sleep, IMU powered down, audio already shut by the caller; wake on touch INT (GPIO11),
// BOOT (GPIO0) or a timer. The board restarts through setup() on wake.
void hw_deep_sleep(uint32_t wakeSecs) {
  if (!dispAsleep) panel_sleep(true);
  dispAsleep = true;
  if (imuOk) imu.powerDown();
  // wait for the finger to lift so touch INT isn't held low (else we'd wake at once)
  uint32_t t0 = millis();
  while (digitalRead(TP_INT) == LOW && millis() - t0 < 3000) delay(10);
  delay(150);
  rtc_gpio_pullup_en((gpio_num_t)TP_INT);
  rtc_gpio_pulldown_dis((gpio_num_t)TP_INT);
  esp_sleep_enable_ext1_wakeup((1ULL << TP_INT) | (1ULL << 0), ESP_EXT1_WAKEUP_ANY_LOW);
  if (wakeSecs) esp_sleep_enable_timer_wakeup((uint64_t)wakeSecs * 1000000ULL);
  gpio_deep_sleep_hold_en();
  Serial.printf("[power] deep sleep, timer=%lus\n", (unsigned long)wakeSecs);
  Serial.flush();
  delay(30);
  esp_deep_sleep_start();
}

const char *hw_wake_cause() {
  switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_EXT1: {
      uint64_t m = esp_sleep_get_ext1_wakeup_status();
      return (m & (1ULL << TP_INT)) ? "touch" : (m & 1ULL) ? "boot_btn" : "ext1";
    }
    case ESP_SLEEP_WAKEUP_TIMER: return "timer";
    case ESP_SLEEP_WAKEUP_UNDEFINED: return "none";
    default: return "other";
  }
}
