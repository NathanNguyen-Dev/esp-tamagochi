#include "config.h"
#include "hw.h"
#include <SPI.h>
#include <Wire.h>
#include <WiFi.h>
#include <Preferences.h>
#include "Arduino_GFX_Library.h"
extern "C" void lv_assert_hook(void);

// ------------------------------------------------------------------ display
static SPIClass dispSpi(HSPI);  // LCD bus; on some boards the XPT2046 touch chip sits on it too
static Arduino_DataBus *bus = new Arduino_HWSPI(PIN_TFT_DC, PIN_TFT_CS, PIN_TFT_SCK, PIN_TFT_MOSI, PIN_TFT_MISO, &dispSpi, true);
#if CYD_PANEL == CYD_PANEL_ST7789
static Arduino_GFX *gfx = new Arduino_ST7789(bus, GFX_NOT_DEFINED, CYD_ROTATION, true, 240, 320);
#else
static Arduino_GFX *gfx = new Arduino_ILI9341(bus, GFX_NOT_DEFINED, CYD_ROTATION, false);
#endif

static Preferences hp;  // namespace "cyd": calibration, clock, screen timeout

// ------------------------------------------------------------------ LVGL assert hook (lv_conf.h)
extern "C" void lv_assert_hook(void) {
  Serial.println("LVGL assert -> restart");
  Serial.flush();
  delay(200);
  ESP.restart();
}

// ------------------------------------------------------------------ game clock
static uint32_t baseEpoch = 1767254400u;  // 2026-01-01 08:00 until set
static uint32_t baseMs = 0;
static bool clockSet = false;

int64_t now_ms() { return (int64_t)baseEpoch * 1000 + (int64_t)(uint32_t)(millis() - baseMs); }
uint32_t now_s() { return (uint32_t)(now_ms() / 1000); }
int hw_hour(uint32_t t) { return (t % 86400) / 3600; }
int hw_minute(uint32_t t) { return (t % 3600) / 60; }
uint32_t hw_day(uint32_t t) { return t / 86400; }
bool hw_clock_set() { return clockSet; }
bool hw_wifi_configured() { return strlen(WIFI_SSID) > 0; }

static void clock_save() {
  hp.putUInt("epoch", now_s());
  hp.putUChar("clkset", clockSet);
}

static void clock_set_epoch(uint32_t t) {
  baseEpoch = t;
  baseMs = millis();
}

int32_t hw_set_clock(int h, int m) {
  uint32_t cur = now_s();
  uint32_t t = (cur / 86400) * 86400 + h * 3600 + m * 60;
  int32_t delta = (int32_t)(t - cur);
  clock_set_epoch(t);
  clockSet = true;
  clock_save();
  return delta;
}

int32_t hw_ntp_sync(uint32_t timeoutMs) {
  if (!hw_wifi_configured()) return INT32_MIN;
  uint32_t t0 = millis();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) delay(100);
  int32_t delta = INT32_MIN;
  if (WiFi.status() == WL_CONNECTED) {
    configTime(0, 0, NTP_SERVER, "time.google.com");
    while (millis() - t0 < timeoutMs) {
      time_t utc = time(nullptr);
      if (utc > 1700000000) {
        uint32_t cur = now_s();
        uint32_t t = (uint32_t)utc + TZ_OFFSET_S;
        delta = (int32_t)(t - cur);
        clock_set_epoch(t);
        clockSet = true;
        clock_save();
        Serial.printf("NTP ok: %02d:%02d\n", hw_hour(t), hw_minute(t));
        break;
      }
      delay(100);
    }
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  if (delta == INT32_MIN) Serial.println("NTP failed");
  return delta;
}

// ------------------------------------------------------------------ backlight / screen sleep
static uint8_t brightLevel = 3;
static bool asleep = false, dimmed = false;
static uint32_t lastActivity = 0;
static uint8_t timeoutIdx = 1;
static const uint16_t TIMEOUT_S[5] = {30, 60, 120, 300, 0};
static const char *const TIMEOUT_LBL[5] = {"30 s", "1 min", "2 min", "5 min", "Never"};

static void bl_write(uint8_t v) { ledcWrite(PIN_TFT_BL, v); ledcWrite(PIN_TFT_BL2, v); }
static uint8_t level_duty(uint8_t l) {
  static const uint8_t D[6] = {0, 25, 60, 110, 180, 255};
  return D[constrain(l, 1, 5)];
}
void hw_set_bright_level(uint8_t lvl) {
  brightLevel = constrain(lvl, 1, 5);
  if (!asleep && !dimmed) bl_write(level_duty(brightLevel));
}
void hw_wake() {
  lastActivity = millis();
  if (asleep || dimmed) {
    asleep = dimmed = false;
    bl_write(level_duty(brightLevel));
  }
}
bool hw_display_asleep() { return asleep; }
void hw_set_screen_timeout_idx(uint8_t i) {
  timeoutIdx = i % 5;
  hp.putUChar("scrto", timeoutIdx);
  hw_wake();
}
uint8_t hw_screen_timeout_idx() { return timeoutIdx; }
const char *hw_screen_timeout_label() { return TIMEOUT_LBL[timeoutIdx]; }

void hw_display_tick(bool focusRunning) {
  uint32_t idle = millis() - lastActivity;
  uint32_t lim = TIMEOUT_S[timeoutIdx] * 1000u;
  if (focusRunning) {  // keep the timer visible: dim instead of switching off
    if (!dimmed && !asleep && idle > 30000) { dimmed = true; bl_write(level_duty(1) / 2 + 4); }
    return;
  }
  if (dimmed && !asleep) { dimmed = false; bl_write(level_duty(brightLevel)); }
  if (lim && !asleep && idle > lim) { asleep = true; bl_write(0); }
}

// ------------------------------------------------------------------ touch
// Three wirings exist on these boards; the one in use is found by touching the screen during calibration:
//   TK_XPT_SEP    XPT2046 on its own SPI bus (Sunton ESP32-2432S028R: CLK 25, MOSI 32, MISO 39, CS 33)
//   TK_XPT_SHARED XPT2046 sharing the LCD bus (Guition JC2432W328R and others: CLK 14, MOSI 13, MISO 12, CS 33)
//   TK_CST816     CST816 capacitive on I2C (Guition JC2432W328C: SDA 33, SCL 32, RST 25)
enum TouchKind : uint8_t { TK_NONE = 0, TK_XPT_SEP = 1, TK_XPT_SHARED = 2, TK_CST816 = 3 };
static const char *const TK_NAME[4] = {"none", "XPT2046 resistive (own SPI)", "XPT2046 resistive (shared LCD SPI)", "CST816 capacitive (I2C)"};
static uint8_t touchKind = TK_NONE;
static SPIClass tpSpi(VSPI);
static const SPISettings TP_SPI(2000000, MSBFIRST, SPI_MODE0);
#define Z_THRESHOLD 350

struct Cal { uint32_t magic; uint8_t rot, swap, type, pad; int16_t ua, ub, va, vb; };
#define CAL_MAGIC 0x43414C33u
#define CAL_AX 30
#define CAL_AY 30
#define CAL_BX 290
#define CAL_BY 210
static Cal cal;

#define CTP_SCALE 12  // CST816 reports panel pixels; scaled so all touch types share the calibration maths
static void cal_defaults() {
  cal.magic = CAL_MAGIC;
  cal.rot = CYD_ROTATION;
  cal.type = touchKind;
  cal.swap = 1;  // screen x follows raw Y, screen y follows raw X (landscape)
  if (touchKind == TK_CST816) {  // portrait 240x320 panel coordinates: x = rawY, y = 239 - rawX
    cal.ua = CAL_AX * CTP_SCALE;
    cal.ub = CAL_BX * CTP_SCALE;
    cal.va = (239 - CAL_AY) * CTP_SCALE;
    cal.vb = (239 - CAL_BY) * CTP_SCALE;
  } else {  // raw values at the two calibration targets (common 200..3700 / 240..3800 ranges)
    cal.ua = 3895 - (CAL_AX - 1) * 3500 / 319;
    cal.ub = 3895 - (CAL_BX - 1) * 3500 / 319;
    cal.va = 240 + (CAL_AY - 1) * 3560 / 239;
    cal.vb = 240 + (CAL_BY - 1) * 3560 / 239;
  }
  if (CYD_ROTATION == 3) { int16_t t = cal.ua; cal.ua = cal.ub; cal.ub = t; t = cal.va; cal.va = cal.vb; cal.vb = t; }
}

static int16_t best_two_avg(int16_t x, int16_t y, int16_t z) {
  int16_t da = abs(x - y), db = abs(x - z), dc = abs(z - y);
  if (da <= db && da <= dc) return (x + y) >> 1;
  if (db <= da && db <= dc) return (x + z) >> 1;
  return (y + z) >> 1;
}

// ---- bus set-up / tear-down per kind (pins 32/33 are shared between the wirings)
static void touch_setup(uint8_t k) {
  if (k == TK_CST816) {
    Wire.begin(PIN_CTP_SDA, PIN_CTP_SCL, 400000);
    Wire.setTimeOut(20);
    Wire.beginTransmission(CTP_ADDR);  // keep it awake (DisAutoSleep) so every poll answers
    Wire.write(0xFE);
    Wire.write(0x01);
    Wire.endTransmission();
    return;
  }
  if (k == TK_XPT_SEP) tpSpi.begin(PIN_TP_CLK, PIN_TP_MISO, PIN_TP_MOSI, PIN_TP_CS);
  pinMode(PIN_TP_CS, OUTPUT);
  digitalWrite(PIN_TP_CS, HIGH);
}
static void touch_teardown(uint8_t k) {
  if (k == TK_CST816) Wire.end();
  else if (k == TK_XPT_SEP) tpSpi.end();
  pinMode(PIN_TP_CS, OUTPUT);
  digitalWrite(PIN_TP_CS, HIGH);
}

static bool ctp_raw(int16_t *rx, int16_t *ry) {
  uint8_t d[5];
  Wire.beginTransmission(CTP_ADDR);
  Wire.write(0x02);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)CTP_ADDR, (uint8_t)5) != 5) return false;
  for (int i = 0; i < 5; i++) d[i] = Wire.read();
  if ((d[0] & 0x0F) == 0 || (d[0] & 0x0F) > 2) return false;
  *rx = (((d[1] & 0x0F) << 8) | d[2]) * CTP_SCALE;
  *ry = (((d[3] & 0x0F) << 8) | d[4]) * CTP_SCALE;
  return true;
}

// pipelined XPT2046 read, as in the common XPT2046_Touchscreen library
static bool xpt_raw(SPIClass &spi, int16_t *rx, int16_t *ry) {
  int16_t d[6];
  spi.beginTransaction(TP_SPI);
  digitalWrite(PIN_TP_CS, LOW);
  spi.transfer(0xB1);
  int16_t z1 = spi.transfer16(0xC1) >> 3;
  int z = z1 + 4095;
  int16_t z2 = spi.transfer16(0x91) >> 3;
  z -= z2;
  if (z >= Z_THRESHOLD) {
    spi.transfer16(0x91);
    d[0] = spi.transfer16(0xD1) >> 3;
    d[1] = spi.transfer16(0x91) >> 3;
    d[2] = spi.transfer16(0xD1) >> 3;
    d[3] = spi.transfer16(0x91) >> 3;
  } else {
    d[0] = d[1] = d[2] = d[3] = 0;
  }
  d[4] = spi.transfer16(0xD0) >> 3;
  d[5] = spi.transfer16(0) >> 3;
  digitalWrite(PIN_TP_CS, HIGH);
  spi.endTransaction();
  if (z < Z_THRESHOLD || z > 4000) return false;  // >4000: nothing answering (MISO stuck)
  *rx = best_two_avg(d[0], d[2], d[4]);
  *ry = best_two_avg(d[1], d[3], d[5]);
  if (*rx <= 0 || *rx >= 4095 || *ry <= 0 || *ry >= 4095) return false;
  return true;
}

static bool tp_raw(int16_t *rx, int16_t *ry) {
  switch (touchKind) {
    case TK_CST816: return ctp_raw(rx, ry);
    case TK_XPT_SEP: return xpt_raw(tpSpi, rx, ry);
    case TK_XPT_SHARED: return xpt_raw(dispSpi, rx, ry);
    default: return false;
  }
}

static bool tp_point(int16_t *sx, int16_t *sy) {
  int16_t rx, ry;
  if (!tp_raw(&rx, &ry)) return false;
  int u = cal.swap ? ry : rx, v = cal.swap ? rx : ry;
  long x = CAL_AX + (long)(u - cal.ua) * (CAL_BX - CAL_AX) / (cal.ub - cal.ua ? cal.ub - cal.ua : 1);
  long y = CAL_AY + (long)(v - cal.va) * (CAL_BY - CAL_AY) / (cal.vb - cal.va ? cal.vb - cal.va : 1);
  *sx = constrain(x, 0, SCR_W - 1);
  *sy = constrain(y, 0, SCR_H - 1);
  return true;
}

// find the wiring: try each kind for ~60 ms until one reports a touch (the user is pressing the + now)
static bool touch_detect(int16_t *rx, int16_t *ry) {
  static const uint8_t ORDER[3] = {TK_XPT_SHARED, TK_XPT_SEP, TK_CST816};
  for (uint8_t k : ORDER) {
    touch_setup(k);
    touchKind = k;
    // 3 readings that agree (a floating, unconnected MISO pin gives random numbers, never a steady point)
    int hits = 0;
    int16_t fx = 0, fy = 0;
    for (int i = 0; i < 8; i++) {
      if (tp_raw(rx, ry)) {
        if (hits == 0) { fx = *rx; fy = *ry; hits = 1; }
        else if (abs(*rx - fx) < 250 && abs(*ry - fy) < 250) {
          if (++hits >= 3) { Serial.printf("touch: %s\n", TK_NAME[k]); return true; }
        } else hits = 0;
      }
      delay(10);
    }
    touch_teardown(k);
    touchKind = TK_NONE;
  }
  return false;
}

// ---- calibration screen (drawn straight onto the panel; LVGL redraws everything afterwards)
static void cal_cross(int x, int y, uint16_t c) {
  gfx->drawFastHLine(x - 12, y, 25, c);
  gfx->drawFastVLine(x, y - 12, 25, c);
  gfx->drawCircle(x, y, 6, c);
}
static bool cal_sample(int tx, int ty, int16_t *rx, int16_t *ry, const char *msg) {
  gfx->fillScreen(0xFFFF);
  gfx->setTextColor(0x0000);
  gfx->setTextSize(2);
  gfx->setCursor(40, 100);
  gfx->print(msg);
  gfx->setTextSize(1);
  gfx->setCursor(40, 130);
  gfx->print("Press and hold the centre of the +");
  gfx->setCursor(40, 145);
  gfx->print("(stylus for resistive, finger for glass screens)");
  cal_cross(tx, ty, 0xF800);
  int16_t x, y;
  while (tp_raw(&x, &y)) delay(10);  // wait for release first
  delay(150);
  long sx = 0, sy = 0;
  int n = 0;
  uint32_t t0 = millis();
  while (n < 10) {
    if (millis() - t0 > 60000) return false;
    if (touchKind == TK_NONE) {  // first touch ever: find out which chip / bus answers
      if (!touch_detect(&x, &y)) continue;
      cal_defaults();
    }
    if (tp_raw(&x, &y)) { sx += x; sy += y; n++; delay(8); }
    else { n = 0; sx = sy = 0; delay(10); }
  }
  *rx = sx / n;
  *ry = sy / n;
  cal_cross(tx, ty, 0x07E0);
  while (tp_raw(&x, &y)) delay(10);
  delay(200);
  return true;
}

static void touch_calibrate(bool redetect) {
  if (redetect && touchKind != TK_NONE) { touch_teardown(touchKind); touchKind = TK_NONE; }
  for (int attempt = 0; attempt < 3; attempt++) {
    int16_t ax, ay, bx, by;
    if (!cal_sample(CAL_AX, CAL_AY, &ax, &ay, "Touch calibration 1/2")) break;
    if (!cal_sample(CAL_BX, CAL_BY, &bx, &by, "Touch calibration 2/2")) break;
    bool swap = abs(by - ay) > abs(bx - ax);  // screen x follows raw Y
    Cal c = {CAL_MAGIC, CYD_ROTATION, (uint8_t)swap, touchKind, 0, 0, 0, 0, 0};
    c.ua = swap ? ay : ax; c.ub = swap ? by : bx;
    c.va = swap ? ax : ay; c.vb = swap ? bx : by;
    if (abs(c.ub - c.ua) < 800 || abs(c.vb - c.va) < 600) continue;  // implausible: same spot twice
    cal = c;
    hp.putBytes("cal", &cal, sizeof(cal));
    break;
  }
  if (touchKind == TK_NONE) {  // nobody touched: keep the common Sunton wiring so the game still runs
    Serial.println("touch: no touch seen during calibration");
    touchKind = TK_XPT_SEP;
    touch_setup(touchKind);
    cal_defaults();
  }
  gfx->fillScreen(0x0000);
  if (lv_disp_get_default()) lv_obj_invalidate(lv_scr_act());  // also called at boot, before LVGL has a display
  hw_wake();
}
void hw_touch_calibrate() { touch_calibrate(false); }

// ------------------------------------------------------------------ LVGL glue
static lv_disp_draw_buf_t drawBuf;
static lv_disp_drv_t dispDrv;
static lv_indev_drv_t indevDrv;
static bool swallow = false;

static void flush_cb(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *px) {
  gfx->draw16bitRGBBitmap(a->x1, a->y1, (uint16_t *)px, a->x2 - a->x1 + 1, a->y2 - a->y1 + 1);
  lv_disp_flush_ready(d);
}

static void touch_cb(lv_indev_drv_t *, lv_indev_data_t *data) {
  static int16_t lx = 0, ly = 0;
  int16_t x, y;
  bool down = tp_point(&x, &y);
  if (down) {
    if (asleep || dimmed) swallow = true;  // the wake-up touch doesn't press anything
    hw_wake();
  } else {
    swallow = false;
  }
  if (down && !swallow) {
    lx = x; ly = y;
    data->state = LV_INDEV_STATE_PR;
  } else {
    data->state = LV_INDEV_STATE_REL;
  }
  data->point.x = lx;
  data->point.y = ly;
}

// ------------------------------------------------------------------ BOOT button + LED
static volatile bool shakeFlag = false;
bool hw_shake_event() { bool s = shakeFlag; shakeFlag = false; return s; }

void hw_led_update(bool alert, bool brk) {
#if CYD_USE_LED
  uint32_t ph = millis() % 2000;
  bool r = alert && ph < 120;
  bool g = !alert && brk && ph < 120;
  digitalWrite(PIN_LED_R, r ? LOW : HIGH);  // active low
  digitalWrite(PIN_LED_G, g ? LOW : HIGH);
  digitalWrite(PIN_LED_B, HIGH);
#endif
}

// ------------------------------------------------------------------ init / loop
void hw_init() {
  pinMode(PIN_LED_R, OUTPUT); pinMode(PIN_LED_G, OUTPUT); pinMode(PIN_LED_B, OUTPUT);
  digitalWrite(PIN_LED_R, HIGH); digitalWrite(PIN_LED_G, HIGH); digitalWrite(PIN_LED_B, HIGH);
  pinMode(PIN_BOOT, INPUT_PULLUP);

  hp.begin("cyd", false);
  clockSet = hp.getUChar("clkset", 0);
  uint32_t saved = hp.getUInt("epoch", 0);
  if (saved > 1700000000u) clock_set_epoch(saved);
  timeoutIdx = hp.getUChar("scrto", 1) % 5;

  ledcAttach(PIN_TFT_BL, 5000, 8);
  ledcAttach(PIN_TFT_BL2, 5000, 8);
  bl_write(0);
  if (!gfx->begin(CYD_SPI_HZ)) Serial.println("gfx begin failed");
  gfx->invertDisplay(CYD_INVERT);
  gfx->fillScreen(0x0000);
  bl_write(level_duty(brightLevel));

  // CST816 reset pulse (harmless on boards without it: GPIO25 is then the XPT2046 clock or unused)
  pinMode(PIN_CTP_RST, OUTPUT);
  digitalWrite(PIN_CTP_RST, LOW);
  delay(10);
  digitalWrite(PIN_CTP_RST, HIGH);
  delay(60);
  pinMode(PIN_TP_CS, OUTPUT);
  digitalWrite(PIN_TP_CS, HIGH);

  lv_init();
  bool haveCal = hp.getBytesLength("cal") == sizeof(cal);
  if (haveCal) hp.getBytes("cal", &cal, sizeof(cal));
  if (!haveCal || cal.magic != CAL_MAGIC || cal.rot != CYD_ROTATION || cal.type < TK_XPT_SEP || cal.type > TK_CST816) haveCal = false;
  if (haveCal) {
    touchKind = cal.type;
    touch_setup(touchKind);
    Serial.printf("touch: %s (saved)\n", TK_NAME[touchKind]);
  }
  // first boot, or BOOT held at power-up -> find the touch chip and calibrate
  if (!haveCal || digitalRead(PIN_BOOT) == LOW) touch_calibrate(true);

  // clock: internet time when WiFi is configured, otherwise the last saved time
  if (hw_wifi_configured()) {
    gfx->fillScreen(0x0000);
    gfx->setTextColor(0xFFFF);
    gfx->setTextSize(2);
    gfx->setCursor(60, 110);
    gfx->print("Syncing clock...");
    hw_ntp_sync(10000);
    gfx->fillScreen(0x0000);
  }

  const size_t bufPx = SCR_W * 24;
  lv_color_t *b1 = (lv_color_t *)heap_caps_malloc(bufPx * sizeof(lv_color_t), MALLOC_CAP_DMA | MALLOC_CAP_8BIT);
  lv_color_t *b2 = (lv_color_t *)heap_caps_malloc(bufPx * sizeof(lv_color_t), MALLOC_CAP_DMA | MALLOC_CAP_8BIT);
  lv_disp_draw_buf_init(&drawBuf, b1, b2, bufPx);
  lv_disp_drv_init(&dispDrv);
  dispDrv.hor_res = SCR_W;
  dispDrv.ver_res = SCR_H;
  dispDrv.flush_cb = flush_cb;
  dispDrv.draw_buf = &drawBuf;
  lv_disp_drv_register(&dispDrv);

  lv_indev_drv_init(&indevDrv);
  indevDrv.type = LV_INDEV_TYPE_POINTER;
  indevDrv.read_cb = touch_cb;
  lv_indev_drv_register(&indevDrv);

  lastActivity = millis();
}

void hw_loop() {
  static uint32_t lastTick = millis();
  uint32_t ms = millis();
  lv_tick_inc(ms - lastTick);
  lastTick = ms;

  static uint32_t lastSave = 0;
  if (ms - lastSave > 120000) { lastSave = ms; clock_save(); }

  static bool prevDown = false;
  static uint32_t downAt = 0;
  bool down = digitalRead(PIN_BOOT) == LOW;
  if (down && !prevDown) downAt = ms;
  if (!down && prevDown && ms - downAt > 30) {
    if (asleep) hw_wake();
    else { shakeFlag = true; hw_wake(); }
  }
  prevDown = down;
}
