// Pixel-art character + rooms (art/pixel, generated into pixart.[ch] by tools/gen_pixel.py).
// The art stays at native resolution in flash (64x64 character canvas, 112x84 rooms) and is scaled by whole
// pixels at run time, so it is always crisp: never area-averaged like the storybook sprites.
#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include "pixart.h"

#define PIX_FEET_Y 51   // canvas row just below the feet (shared by every standing animation)

// frame index of `anim` after `e` ms (plays once, then loops from the animation's loop point)
int pix_frame_at(bool night, uint8_t anim, uint32_t e);
uint32_t pix_anim_ms(bool night, uint8_t anim);   // length of one full pass
int pix_anim_by_name(const char *name);           // -1 if unknown

// Character image object: an lv_img that owns a (64*scale)^2 TRUE_COLOR_ALPHA buffer (PSRAM when available).
lv_obj_t *pix_pet_create(lv_obj_t *parent, int scale);
void pix_pet_scale(lv_obj_t *o, int scale);                                // re-allocate for another size
int pix_pet_get_scale(lv_obj_t *o);
void pix_pet_show(lv_obj_t *o, uint8_t anim, bool night, uint32_t e);      // draw the frame at `e` ms (if it changed)
void pix_pet_frame(lv_obj_t *o, int frame);                                // draw one frame index
// self-animating (own 50 ms timer): night < 0 follows the sky, 0 day, 1 night
void pix_pet_auto(lv_obj_t *o, uint8_t anim, int night);

// Room picture (PIX_ROOM_*) scaled x`scale` into a w x h TRUE_COLOR image: the room is centred horizontally, its top row is at
// `top`, and the rows above / below are filled by repeating the room's first / last pixel row.
// Free with pix_free_img().
lv_img_dsc_t *pix_room_img(int room, int scale, int w, int h, int top);
void pix_free_img(lv_img_dsc_t *d);
