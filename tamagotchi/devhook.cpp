#include <Arduino.h>
#include "devhook.h"

static devhook_app_handler_t appHandler = nullptr;
static String line;
static int16_t injX = 0, injY = 0;
static uint32_t injUntil = 0;
static bool injActive = false;

void devhook_set_app_handler(devhook_app_handler_t h) { appHandler = h; }

bool devhook_touch_override(lv_indev_data_t *data) {
  if (!injActive) return false;
  data->point.x = injX;
  data->point.y = injY;
  if ((int32_t)(millis() - injUntil) < 0) {
    data->state = LV_INDEV_STATE_PR;
  } else {
    data->state = LV_INDEV_STATE_REL;  // one release report, then hand back to real touch
    injActive = false;
  }
  return true;
}

static void sendShot() {
  lv_obj_t *scr = lv_scr_act();
  lv_refr_now(NULL);
  lv_img_dsc_t *snap = lv_snapshot_take(scr, LV_IMG_CF_TRUE_COLOR);
  if (!snap) { Serial.println("ERR snapshot"); return; }
  uint32_t n = snap->data_size;
  Serial.printf("SHOT %u %u %u\n", (unsigned)snap->header.w, (unsigned)snap->header.h, (unsigned)n);
  const uint8_t *p = snap->data;
  for (uint32_t off = 0; off < n; off += 4096) {
    uint32_t len = min<uint32_t>(4096, n - off);
    Serial.write(p + off, len);
  }
  Serial.print("\nEND\n");
  Serial.flush();
  lv_snapshot_free(snap);
}

static void handle(const String &cmd) {
  if (cmd == "PING") { Serial.println("PONG"); return; }
  if (cmd == "SHOT") { sendShot(); return; }
  int x, y, ms;
  if (sscanf(cmd.c_str(), "TAP %d %d", &x, &y) == 2) {
    injX = x; injY = y; injUntil = millis() + 120; injActive = true;
    Serial.println("OK");
    return;
  }
  if (sscanf(cmd.c_str(), "HOLD %d %d %d", &x, &y, &ms) == 3) {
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
