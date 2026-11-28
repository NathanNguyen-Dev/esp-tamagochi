// Dev/QA serial hook: lets tools/devctl.py take real on-device screenshots and inject taps.
// Protocol (115200, newline-terminated, over native USB CDC):
//   SHOT            -> "SHOT <w> <h> <nbytes>\n" + raw RGB565 little-endian + "\nEND\n"
//   TAP <x> <y>     -> simulated press for ~120 ms at (x,y), replies "OK"
//   HOLD <x> <y> <ms>
//   DRAG <x1> <y1> <x2> <y2> <ms>  -> press moving linearly from (x1,y1) to (x2,y2), then release
//   PING            -> "PONG"
//   anything else   -> passed to the app's handler (devhook_set_app_handler); it replies itself
#pragma once
#include <lvgl.h>

typedef bool (*devhook_app_handler_t)(const String &cmd);  // return true if handled

void devhook_set_app_handler(devhook_app_handler_t h);
void devhook_poll();  // call every loop()
// Call at the start of your indev read_cb; returns true if it filled `data` (injected touch).
bool devhook_touch_override(lv_indev_data_t *data);
