#include "snap.h"
#include <Arduino.h>

lv_img_dsc_t *snap_take(lv_obj_t *obj, lv_img_cf_t cf) {
  lv_obj_update_layout(obj);
  uint32_t sz = lv_snapshot_buf_size_needed(obj, cf);
  if (!sz) return nullptr;
  if (heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < sz + 64) {
    Serial.printf("[snap] no PSRAM block for %lu bytes\n", (unsigned long)sz);
    return nullptr;
  }
  void *buf = heap_caps_malloc(sz, MALLOC_CAP_SPIRAM);
  lv_img_dsc_t *d = (lv_img_dsc_t *)heap_caps_malloc(sizeof(lv_img_dsc_t), MALLOC_CAP_SPIRAM);
  if (!buf || !d) { free(buf); free(d); return nullptr; }
  if (lv_snapshot_take_to_buf(obj, cf, d, buf, sz) != LV_RES_OK) { free(buf); free(d); return nullptr; }
  return d;
}

void snap_free(lv_img_dsc_t *d) {
  if (!d) return;
  free((void *)d->data);
  free(d);
}

bool snap_retake(lv_obj_t *obj, lv_img_cf_t cf, lv_img_dsc_t *d) {
  if (!d) return false;
  lv_obj_update_layout(obj);
  uint32_t sz = lv_snapshot_buf_size_needed(obj, cf);
  if (!sz || sz > d->data_size) return false;
  return lv_snapshot_take_to_buf(obj, cf, d, (void *)d->data, d->data_size) == LV_RES_OK;
}
