#include <Arduino.h>
#include "devhook.h"
#include "snap.h"

static devhook_app_handler_t appHandler = nullptr;
static String line;
static int16_t injX = 0, injY = 0;
static uint32_t injUntil = 0;
static bool injActive = false;
// DRAG: point moves linearly from (x0,y0) to (x1,y1) over the press
static int16_t dragX0, dragY0, dragX1, dragY1;
static uint32_t dragT0 = 0, dragMs = 0;
static bool dragging = false;

void devhook_set_app_handler(devhook_app_handler_t h) { appHandler = h; }

bool devhook_touch_override(lv_indev_data_t *data) {
  if (!injActive) return false;
  if (dragging) {
    uint32_t e = millis() - dragT0;
    if (e > dragMs) e = dragMs;
    injX = dragX0 + (int32_t)(dragX1 - dragX0) * (int32_t)e / (int32_t)(dragMs ? dragMs : 1);
    injY = dragY0 + (int32_t)(dragY1 - dragY0) * (int32_t)e / (int32_t)(dragMs ? dragMs : 1);
  }
  data->point.x = injX;
  data->point.y = injY;
  if ((int32_t)(millis() - injUntil) < 0) {
    data->state = LV_INDEV_STATE_PR;
  } else {
    data->state = LV_INDEV_STATE_REL;  // one release report, then hand back to real touch
    injActive = false;
    dragging = false;
  }
  return true;
}

static void sendShot() {
  lv_obj_t *scr = lv_scr_act();
  lv_refr_now(NULL);
  lv_img_dsc_t *snap = snap_take(scr, LV_IMG_CF_TRUE_COLOR);
  if (!snap) { Serial.println("ERR snapshot (no memory)"); return; }
  // Overlays live on lv_layer_top(): snapshot it with alpha and blend it over the screen.
  lv_obj_t *top = lv_layer_top();
  if (top && lv_obj_get_child_cnt(top) > 0) {
    lv_img_dsc_t *ts = snap_take(top, LV_IMG_CF_TRUE_COLOR_ALPHA);
    if (ts && ts->header.w == snap->header.w && ts->header.h == snap->header.h) {
      lv_color_t *dst = (lv_color_t *)snap->data;
      const uint8_t *src = ts->data;
      uint32_t px = (uint32_t)snap->header.w * snap->header.h;
      for (uint32_t i = 0; i < px; i++, src += LV_IMG_PX_SIZE_ALPHA_BYTE) {
        uint8_t a = src[LV_IMG_PX_SIZE_ALPHA_BYTE - 1];
        if (!a) continue;
        lv_color_t c;
        c.full = (uint16_t)(src[0] | (src[1] << 8));
        dst[i] = a == 255 ? c : lv_color_mix(c, dst[i], a);
      }
    }
    if (ts) snap_free(ts);
  }
  uint32_t n = snap->data_size;
  Serial.printf("SHOT %u %u %u\n", (unsigned)snap->header.w, (unsigned)snap->header.h, (unsigned)n);
  const uint8_t *p = snap->data;
  for (uint32_t off = 0; off < n; off += 4096) {
    uint32_t len = min<uint32_t>(4096, n - off);
    Serial.write(p + off, len);
  }
  Serial.print("\nEND\n");
  Serial.flush();
  snap_free(snap);
}

static void handle(const String &cmd) {
  if (cmd == "PING") { Serial.println("PONG"); return; }
  if (cmd == "SHOT") { sendShot(); return; }
  int x, y, ms, x2, y2;
  if (sscanf(cmd.c_str(), "DRAG %d %d %d %d %d", &x, &y, &x2, &y2, &ms) == 5) {
    dragX0 = injX = x; dragY0 = injY = y; dragX1 = x2; dragY1 = y2;
    dragMs = ms < 1 ? 1 : ms;
    dragT0 = millis();
    injUntil = dragT0 + dragMs + 60;  // hold briefly at the end point, then release
    dragging = true; injActive = true;
    Serial.println("OK");
    return;
  }
  if (sscanf(cmd.c_str(), "TAP %d %d", &x, &y) == 2) {
    dragging = false;
    injX = x; injY = y; injUntil = millis() + 120; injActive = true;
    Serial.println("OK");
    return;
  }
  if (sscanf(cmd.c_str(), "HOLD %d %d %d", &x, &y, &ms) == 3) {
    dragging = false;
    injX = x; injY = y; injUntil = millis() + ms; injActive = true;
    Serial.println("OK");
    return;
  }
  if (appHandler && appHandler(cmd)) return;
  Serial.printf("ERR unknown: %s\n", cmd.c_str());
}

void devhook_poll() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      line.trim();
      if (line.length()) handle(line);
      line = "";
    } else if (line.length() < 200) {
      line += c;
    }
  }
}
