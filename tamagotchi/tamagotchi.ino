// Tamagotchi starter for Waveshare ESP32-S3-Touch-AMOLED-1.75 (466x466 round AMOLED)
// Display: CO5300 (QSPI)  Touch: CST9217  IMU: QMI8658
// Build: see ../README.md

#include <lvgl.h>
#include "Arduino_GFX_Library.h"
#include "TouchDrvCSTXXX.hpp"
#include <SensorQMI8658.hpp>
#include <Preferences.h>
#include <Wire.h>
#include "pin_config.h"
#include "devhook.h"

// ---------------------------------------------------------------- hardware
Arduino_DataBus *bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *gfx = new Arduino_CO5300(bus, LCD_RESET, 0, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
TouchDrvCST92xx touch;
SensorQMI8658 imu;
Preferences prefs;

static volatile bool touchIrq = false;
static int16_t tx[5], ty[5];

// ---------------------------------------------------------------- pet state
struct Pet {
  float hunger = 80;     // 100 = full
  float happy = 80;
  float energy = 80;
  uint32_t ageMin = 0;   // minutes alive (while powered)
  bool asleep = false;
} pet;

// How fast stats drop, in points per minute. Tune these to taste.
const float HUNGER_DECAY = 1.0;
const float HAPPY_DECAY = 0.8;
const float ENERGY_DECAY = 0.6;
const float ENERGY_REGEN_SLEEPING = 3.0;

// ---------------------------------------------------------------- UI objects
static lv_obj_t *arcHunger, *arcHappy, *arcEnergy;
static lv_obj_t *body, *eyeL, *eyeR, *mouth, *zzz, *ageLabel, *msgLabel;
static lv_obj_t *btnSleep;

// ---------------------------------------------------------------- LVGL glue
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

static void touch_read_cb(lv_indev_drv_t *, lv_indev_data_t *data) {
  if (devhook_touch_override(data)) return;
  static lv_point_t last = {0, 0};
  data->state = LV_INDEV_STATE_REL;
  if (touchIrq) {
    touchIrq = false;
    if (touch.getPoint(tx, ty, 1)) {
      last.x = tx[0];
      last.y = ty[0];
      data->state = LV_INDEV_STATE_PR;
    }
  }
  data->point = last;
}

static void tick_cb(void *) { lv_tick_inc(2); }

// ---------------------------------------------------------------- helpers
static float clampf(float v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }

static void savePet() {
  prefs.putBytes("pet", &pet, sizeof(pet));
}

static void loadPet() {
  if (prefs.getBytesLength("pet") == sizeof(pet)) prefs.getBytes("pet", &pet, sizeof(pet));
}

static void say(const char *txt) {
  lv_label_set_text(msgLabel, txt);
}

static lv_obj_t *makeStatArc(int startDeg, lv_color_t color) {
  lv_obj_t *a = lv_arc_create(lv_scr_act());
  lv_obj_set_size(a, 450, 450);
  lv_obj_center(a);
  lv_arc_set_bg_angles(a, startDeg, startDeg + 100);
  lv_arc_set_range(a, 0, 100);
  lv_obj_remove_style(a, NULL, LV_PART_KNOB);
  lv_obj_clear_flag(a, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(a, 14, LV_PART_MAIN);
  lv_obj_set_style_arc_width(a, 14, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(a, lv_color_hex(0x222222), LV_PART_MAIN);
  lv_obj_set_style_arc_color(a, color, LV_PART_INDICATOR);
  return a;
}

static lv_obj_t *makeCircle(lv_obj_t *parent, int size, lv_color_t color) {
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_set_size(o, size, size);
  lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(o, color, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  return o;
}

// ---------------------------------------------------------------- render state -> UI
static void refreshUI() {
  lv_arc_set_value(arcHunger, (int)pet.hunger);
  lv_arc_set_value(arcHappy, (int)pet.happy);
  lv_arc_set_value(arcEnergy, (int)pet.energy);

  char buf[32];
  snprintf(buf, sizeof(buf), "Age %luh %lum", pet.ageMin / 60, pet.ageMin % 60);
  lv_label_set_text(ageLabel, buf);

  // Body color reflects overall wellbeing
  float avg = (pet.hunger + pet.happy + pet.energy) / 3;
  lv_color_t c = avg > 60 ? lv_color_hex(0x7BD389) : avg > 30 ? lv_color_hex(0xF2C14E) : lv_color_hex(0xE5625E);
  lv_obj_set_style_bg_color(body, c, 0);

  // Mouth: smile when happy, frown when sad
  if (pet.happy > 50) {
    lv_arc_set_angles(mouth, 20, 160);
    lv_obj_align(mouth, LV_ALIGN_CENTER, 0, 10);
  } else {
    lv_arc_set_angles(mouth, 200, 340);
    lv_obj_align(mouth, LV_ALIGN_CENTER, 0, 70);
  }

  // Sleeping: closed eyes, Zzz, dim screen
  int eyeH = pet.asleep ? 6 : 34;
  lv_obj_set_height(eyeL, eyeH);
  lv_obj_set_height(eyeR, eyeH);
  lv_obj_align(eyeL, LV_ALIGN_CENTER, -38, -25);
  lv_obj_align(eyeR, LV_ALIGN_CENTER, 38, -25);
  if (pet.asleep) lv_obj_clear_flag(zzz, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(zzz, LV_OBJ_FLAG_HIDDEN);
  lv_label_set_text(lv_obj_get_child(btnSleep, 0), pet.asleep ? "Wake" : "Sleep");
  gfx->setBrightness(pet.asleep ? 40 : 200);
}

// ---------------------------------------------------------------- actions
static void doFeed() {
  if (pet.asleep) { say("Shh... sleeping"); return; }
  if (pet.hunger > 95) { say("I'm full!"); pet.happy = clampf(pet.happy - 5); }
  else { pet.hunger = clampf(pet.hunger + 25); say("Yum!"); }
  refreshUI(); savePet();
}

static void doPlay() {
  if (pet.asleep) { say("Zzz..."); return; }
  if (pet.energy < 10) { say("Too tired..."); return; }
  pet.happy = clampf(pet.happy + 20);
  pet.energy = clampf(pet.energy - 10);
  pet.hunger = clampf(pet.hunger - 5);
  say("Wheee!");
  // little hop
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, body);
  lv_anim_set_values(&a, -20, -70);
  lv_anim_set_time(&a, 180);
  lv_anim_set_playback_time(&a, 180);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&a, [](void *o, int32_t v) { lv_obj_set_y((lv_obj_t *)o, v); });
  lv_anim_start(&a);
  refreshUI(); savePet();
}

static void doSleepToggle() {
  pet.asleep = !pet.asleep;
  say(pet.asleep ? "Good night" : "Good morning!");
  refreshUI(); savePet();
}

static lv_obj_t *makeButton(const char *txt, int x, int y, lv_color_t color, lv_event_cb_t cb) {
  lv_obj_t *b = lv_btn_create(lv_scr_act());
  lv_obj_set_size(b, 96, 56);
  lv_obj_align(b, LV_ALIGN_CENTER, x, y);
  lv_obj_set_style_radius(b, 28, 0);
  lv_obj_set_style_bg_color(b, color, 0);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, txt);
  lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
  lv_obj_center(l);
  return b;
}

// Blink every few seconds while awake
static void blink_cb(lv_timer_t *) {
  if (pet.asleep) return;
  lv_obj_set_height(eyeL, 6);
  lv_obj_set_height(eyeR, 6);
  lv_obj_align(eyeL, LV_ALIGN_CENTER, -38, -25);
  lv_obj_align(eyeR, LV_ALIGN_CENTER, 38, -25);
  lv_timer_t *t = lv_timer_create([](lv_timer_t *) { refreshUI(); }, 140, NULL);
  lv_timer_set_repeat_count(t, 1);
}

// Game clock: runs every 10 s
static void game_tick_cb(lv_timer_t *) {
  static uint8_t ticks = 0;
  const float m = 10.0 / 60.0;  // fraction of a minute
  pet.hunger = clampf(pet.hunger - HUNGER_DECAY * m);
  pet.happy = clampf(pet.happy - HAPPY_DECAY * m);
  if (pet.asleep) {
    pet.energy = clampf(pet.energy + ENERGY_REGEN_SLEEPING * m);
    if (pet.energy >= 100) { pet.asleep = false; say("Fully rested!"); }
  } else {
    pet.energy = clampf(pet.energy - ENERGY_DECAY * m);
  }
  if (++ticks >= 6) {  // every minute
    ticks = 0;
    pet.ageMin++;
    savePet();
  }
  if (!pet.asleep) {
    if (pet.hunger < 25) say("I'm hungry!");
    else if (pet.happy < 25) say("Play with me!");
    else if (pet.energy < 20) say("So sleepy...");
  }
  refreshUI();
}

// ---------------------------------------------------------------- build screen
static void buildUI() {
  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // Outer ring: three stat gauges (top-left, top-right, bottom)
  arcHunger = makeStatArc(150, lv_color_hex(0xFF9F43));  // orange
  arcHappy = makeStatArc(270, lv_color_hex(0xFF6B9A));   // pink
  arcEnergy = makeStatArc(30, lv_color_hex(0x54A0FF));   // blue

  lv_obj_t *legend = lv_label_create(scr);
  lv_label_set_recolor(legend, true);
  lv_label_set_text(legend, "#FF9F43 food#   #FF6B9A fun#   #54A0FF energy#");
  lv_obj_set_style_text_font(legend, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(legend, lv_color_white(), 0);
  lv_obj_align(legend, LV_ALIGN_TOP_MID, 0, 40);

  ageLabel = lv_label_create(scr);
  lv_obj_set_style_text_color(ageLabel, lv_color_hex(0x888888), 0);
  lv_obj_set_style_text_font(ageLabel, &lv_font_montserrat_16, 0);
  lv_obj_align(ageLabel, LV_ALIGN_TOP_MID, 0, 64);

  // The pet
  body = makeCircle(scr, 190, lv_color_hex(0x7BD389));
  lv_obj_align(body, LV_ALIGN_CENTER, 0, -20);

  eyeL = lv_obj_create(body);
  eyeR = lv_obj_create(body);
  for (lv_obj_t *e : {eyeL, eyeR}) {
    lv_obj_set_size(e, 26, 34);
    lv_obj_set_style_radius(e, 13, 0);
    lv_obj_set_style_bg_color(e, lv_color_hex(0x1E1E1E), 0);
    lv_obj_set_style_border_width(e, 0, 0);
    lv_obj_clear_flag(e, LV_OBJ_FLAG_CLICKABLE);
  }

  mouth = lv_arc_create(body);
  lv_obj_set_size(mouth, 80, 80);
  lv_obj_remove_style(mouth, NULL, LV_PART_KNOB);
  lv_obj_clear_flag(mouth, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_opa(mouth, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_width(mouth, 8, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(mouth, lv_color_hex(0x1E1E1E), LV_PART_INDICATOR);
  lv_arc_set_bg_angles(mouth, 0, 360);

  zzz = lv_label_create(scr);
  lv_label_set_text(zzz, "Z z z");
  lv_obj_set_style_text_font(zzz, &lv_font_montserrat_28, 0);
  lv_obj_set_style_text_color(zzz, lv_color_hex(0x54A0FF), 0);
  lv_obj_align(zzz, LV_ALIGN_CENTER, 110, -120);

  msgLabel = lv_label_create(scr);
  lv_obj_set_style_text_color(msgLabel, lv_color_white(), 0);
  lv_obj_set_style_text_font(msgLabel, &lv_font_montserrat_22, 0);
  lv_obj_align(msgLabel, LV_ALIGN_CENTER, 0, 100);
  lv_label_set_text(msgLabel, "Hi!");

  makeButton("Feed", -105, 160, lv_color_hex(0xFF9F43), [](lv_event_t *) { doFeed(); });
  makeButton("Play", 0, 172, lv_color_hex(0xFF6B9A), [](lv_event_t *) { doPlay(); });
  btnSleep = makeButton("Sleep", 105, 160, lv_color_hex(0x54A0FF), [](lv_event_t *) { doSleepToggle(); });

  // Tap the pet to pet it
  lv_obj_add_flag(body, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(body, [](lv_event_t *) {
    if (pet.asleep) return;
    pet.happy = clampf(pet.happy + 3);
    say("<3");
    refreshUI();
  }, LV_EVENT_CLICKED, NULL);

  // Gentle idle bobbing
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, body);
  lv_anim_set_values(&a, -20, -30);
  lv_anim_set_time(&a, 1200);
  lv_anim_set_playback_time(&a, 1200);
  lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
  lv_anim_set_exec_cb(&a, [](void *o, int32_t v) { lv_obj_set_y((lv_obj_t *)o, v); });
  lv_anim_start(&a);

  lv_timer_create(blink_cb, 4000, NULL);
  lv_timer_create(game_tick_cb, 10000, NULL);
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  Wire.begin(IIC_SDA, IIC_SCL);

  // Touch
  touch.setPins(TP_RESET, TP_INT);
  if (!touch.begin(Wire, 0x5A, IIC_SDA, IIC_SCL)) Serial.println("Touch not found");
  touch.setMaxCoordinates(LCD_WIDTH, LCD_HEIGHT);
  touch.setMirrorXY(true, true);
  attachInterrupt(TP_INT, [] { touchIrq = true; }, FALLING);

  // IMU for shake-to-play
  if (imu.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL)) {
    imu.configAccelerometer(SensorQMI8658::ACC_RANGE_8G, SensorQMI8658::ACC_ODR_250Hz, SensorQMI8658::LPF_MODE_0);
    imu.enableAccelerometer();
  } else {
    Serial.println("IMU not found");
  }

  // Display
  gfx->begin();
  gfx->setBrightness(200);

  lv_init();
  const uint32_t bufPx = LCD_WIDTH * LCD_HEIGHT / 8;
  lv_color_t *b1 = (lv_color_t *)heap_caps_malloc(bufPx * sizeof(lv_color_t), MALLOC_CAP_DMA);
  lv_color_t *b2 = (lv_color_t *)heap_caps_malloc(bufPx * sizeof(lv_color_t), MALLOC_CAP_DMA);
  lv_disp_draw_buf_init(&drawBuf, b1, b2, bufPx);

  static lv_disp_drv_t dd;
  lv_disp_drv_init(&dd);
  dd.hor_res = LCD_WIDTH;
  dd.ver_res = LCD_HEIGHT;
  dd.flush_cb = flush_cb;
  dd.rounder_cb = rounder_cb;
  dd.draw_buf = &drawBuf;
  lv_disp_drv_register(&dd);

  static lv_indev_drv_t id;
  lv_indev_drv_init(&id);
  id.type = LV_INDEV_TYPE_POINTER;
  id.read_cb = touch_read_cb;
  lv_indev_drv_register(&id);

  const esp_timer_create_args_t ta = {.callback = &tick_cb, .name = "lv_tick"};
  esp_timer_handle_t t;
  esp_timer_create(&ta, &t);
  esp_timer_start_periodic(t, 2000);

  prefs.begin("tama", false);
  loadPet();

  buildUI();
  refreshUI();
  Serial.println("Tamagotchi ready");
}

void loop() {
  devhook_poll();
  // Shake detection: acceleration magnitude well above 1 g
  static uint32_t lastShake = 0;
  float ax, ay, az;
  if (imu.getDataReady() && imu.getAccelerometer(ax, ay, az)) {
    float g2 = ax * ax + ay * ay + az * az;
    if (g2 > 4.0f && millis() - lastShake > 1500) {  // > 2 g
      lastShake = millis();
      doPlay();
    }
  }
  lv_timer_handler();
  delay(5);
}
