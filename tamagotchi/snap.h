// Snapshots that never trip LVGL's malloc assert: buffers come from heap_caps (PSRAM) and a failed
// allocation returns NULL (callers skip the update) instead of halting/rebooting.
#pragma once
#include <lvgl.h>
#ifdef __cplusplus
extern "C" {
#endif
lv_img_dsc_t *snap_take(lv_obj_t *obj, lv_img_cf_t cf);
void snap_free(lv_img_dsc_t *d);
// re-render into an existing descriptor/buffer of the same size (no allocation); false if it doesn't fit
bool snap_retake(lv_obj_t *obj, lv_img_cf_t cf, lv_img_dsc_t *d);
#ifdef __cplusplus
}
#endif
