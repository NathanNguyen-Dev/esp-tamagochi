// Pixel-art character (art/pixel, generated into pixart.[ch] by tools/gen_pixel.py) for the CYD.
// Same API as tamagotchi/pix.h, but the CYD has no PSRAM for scaled frame buffers: the character object
// paints its frame straight from the palette-indexed flash data, one filled rectangle per run of pixels,
// so it costs no RAM and is pixel-exact at any whole scale. The rooms are pre-scaled in flash (pixroom.[ch]).
#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include "pixart.h"
#include "pixroom.h"

#define PIX_FEET_Y 51   // canvas row just below the feet (shared by every standing animation)

int pix_frame_at(bool night, uint8_t anim, uint32_t e);   // frame after `e` ms (plays once, then loops)
uint32_t pix_anim_ms(bool night, uint8_t anim);           // length of one full pass
int pix_anim_by_name(const char *name);                   // -1 if unknown

lv_obj_t *pix_pet_create(lv_obj_t *parent, int scale);    // a (64*scale)^2 object
void pix_pet_scale(lv_obj_t *o, int scale);               // resize; keeps the object's top-left
int pix_pet_get_scale(lv_obj_t *o);
void pix_pet_show(lv_obj_t *o, uint8_t anim, bool night, uint32_t e);
void pix_pet_frame(lv_obj_t *o, int frame);
// self-animating (own 50 ms timer): night < 0 follows the sky, 0 day, 1 night
void pix_pet_auto(lv_obj_t *o, uint8_t anim, int night);
