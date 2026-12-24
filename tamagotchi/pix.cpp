// Pixel-art character + rooms: see pix.h.
#include "pix.h"
#include "esp_heap_caps.h"

int sky_now();   // ui_scene.cpp: 0 day, 1 dusk, 2 night

static void *pix_alloc(size_t n) {
  void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_malloc(n, MALLOC_CAP_8BIT);
}

uint32_t pix_anim_ms(bool night, uint8_t anim) {
  if (anim >= PA_N) anim = PA_IDLE;
  const pix_anim_t &a = pix_anims[night ? 1 : 0][anim];
  uint32_t t = 0;
  for (int i = 0; i < a.n; i++) t += pix_steps[a.first + i].ms;
  return t;
}

int pix_frame_at(bool night, uint8_t anim, uint32_t e) {
  if (anim >= PA_N) anim = PA_IDLE;
  const pix_anim_t &a = pix_anims[night ? 1 : 0][anim];
  uint32_t total = 0, head = 0;
  for (int i = 0; i < a.n; i++) {
    if (i < a.loop) head += pix_steps[a.first + i].ms;
    total += pix_steps[a.first + i].ms;
  }
  if (e >= total) e = head + (e - total) % (total - head);
  uint32_t acc = 0;
  for (int i = 0; i < a.n; i++) {
    acc += pix_steps[a.first + i].ms;
    if (e < acc) return pix_steps[a.first + i].frame;
  }
  return pix_steps[a.first + a.n - 1].frame;
}

int pix_anim_by_name(const char *name) {
  for (int i = 0; i < PA_N; i++)
    if (!strcmp(name, pix_anim_names[i])) return i;
  return -1;
}

// ------------------------------------------------------------------ character object
struct PixPet {
  lv_img_dsc_t dsc;
  uint8_t *buf;
  int scale;
  int frame;
  lv_timer_t *timer;
  uint8_t anim;
  int8_t night;
  uint32_t t0;
};

static PixPet *pp_of(lv_obj_t *o) { return (PixPet *)lv_obj_get_user_data(o); }

static void pp_alloc(PixPet *p, int scale) {
  if (scale < 1) scale = 1;
  int side = PIX_CANVAS * scale;
  if (p->buf) heap_caps_free(p->buf);
  p->buf = (uint8_t *)pix_alloc((size_t)side * side * 3);
  p->scale = scale;
  p->frame = -1;
  memset(&p->dsc, 0, sizeof(p->dsc));
  p->dsc.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
  p->dsc.header.w = side;
  p->dsc.header.h = side;
  p->dsc.data_size = (uint32_t)side * side * 3;
  p->dsc.data = p->buf;
  if (p->buf) memset(p->buf, 0, p->dsc.data_size);
}

static void pp_deleted(lv_event_t *e) {
  lv_obj_t *o = lv_event_get_target(e);
  PixPet *p = pp_of(o);
  if (!p) return;
  if (p->timer) lv_timer_del(p->timer);
  lv_img_cache_invalidate_src(&p->dsc);
  if (p->buf) heap_caps_free(p->buf);
  delete p;
  lv_obj_set_user_data(o, nullptr);
}

lv_obj_t *pix_pet_create(lv_obj_t *parent, int scale) {
  lv_obj_t *o = lv_img_create(parent);
  PixPet *p = new PixPet();
  memset(p, 0, sizeof(*p));
  pp_alloc(p, scale);
  lv_obj_set_user_data(o, p);
  lv_obj_add_event_cb(o, pp_deleted, LV_EVENT_DELETE, NULL);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(o, LV_OBJ_FLAG_OVERFLOW_VISIBLE);   // held items may poke out above the head
  lv_img_set_src(o, &p->dsc);
  pix_pet_frame(o, pix_frame_at(false, PA_IDLE, 0));
  return o;
}

int pix_pet_get_scale(lv_obj_t *o) { PixPet *p = pp_of(o); return p ? p->scale : 1; }

void pix_pet_scale(lv_obj_t *o, int scale) {
  PixPet *p = pp_of(o);
  if (!p || p->scale == scale) return;
  int f = p->frame;
  lv_img_cache_invalidate_src(&p->dsc);
  pp_alloc(p, scale);
  lv_img_set_src(o, &p->dsc);     // size changed: lv_img re-reads the header
  pix_pet_frame(o, f < 0 ? 0 : f);
}

void pix_pet_frame(lv_obj_t *o, int frame) {
  PixPet *p = pp_of(o);
  if (!p || !p->buf || frame == p->frame || frame < 0 || frame >= PIX_NFRAMES) return;
  p->frame = frame;
  const int s = p->scale, side = PIX_CANVAS * s;
  memset(p->buf, 0, (size_t)side * side * 3);
  const pix_frame_t &f = pix_frames[frame];
  const uint8_t *src = pix_data + f.off;
  for (int y = 0; y < f.h; y++) {
    uint8_t *row = p->buf + ((size_t)(f.y + y) * s * side + (size_t)f.x * s) * 3;
    uint8_t *d = row;
    for (int x = 0; x < f.w; x++) {
      uint8_t ix = src[y * f.w + x];
      if (ix) {
        uint16_t v = pix_pal[ix];
        for (int k = 0; k < s; k++) { d[0] = v & 0xFF; d[1] = v >> 8; d[2] = 0xFF; d += 3; }
      } else {
        d += 3 * s;
      }
    }
    for (int k = 1; k < s; k++) memcpy(row + (size_t)k * side * 3, row, (size_t)f.w * s * 3);
  }
  lv_img_cache_invalidate_src(&p->dsc);
  lv_obj_invalidate(o);
}

void pix_pet_show(lv_obj_t *o, uint8_t anim, bool night, uint32_t e) { pix_pet_frame(o, pix_frame_at(night, anim, e)); }

static void pp_timer(lv_timer_t *t) {
  lv_obj_t *o = (lv_obj_t *)t->user_data;
  PixPet *p = pp_of(o);
  if (!p) return;
  bool night = p->night < 0 ? sky_now() == 2 : p->night > 0;
  pix_pet_show(o, p->anim, night, millis() - p->t0);
}

void pix_pet_auto(lv_obj_t *o, uint8_t anim, int night) {
  PixPet *p = pp_of(o);
  if (!p) return;
  if (!p->timer) p->timer = lv_timer_create(pp_timer, 50, o);
  else if (p->anim == anim && p->night == night) return;
  p->anim = anim;
  p->night = (int8_t)night;
  p->t0 = millis();
  pp_timer(p->timer);
}

// ------------------------------------------------------------------ rooms
lv_img_dsc_t *pix_room_img(int room, int scale, int w, int h, int top) {
  const uint16_t *src = pix_bg[(room >= 0 && room < PIX_ROOM_N) ? room : 0];
  uint16_t *out = (uint16_t *)pix_alloc((size_t)w * h * 2);
  lv_img_dsc_t *d = (lv_img_dsc_t *)pix_alloc(sizeof(lv_img_dsc_t));
  if (!out || !d) { if (out) heap_caps_free(out); if (d) heap_caps_free(d); return nullptr; }
  const int x0 = (w - PIX_BG_W * scale) / 2;
  for (int y = 0; y < h; y++) {
    int sy = (y - top) / scale;
    if (y < top) sy = 0;
    if (sy >= PIX_BG_H) sy = PIX_BG_H - 1;
    const uint16_t *row = src + sy * PIX_BG_W;
    uint16_t *o = out + (size_t)y * w;
    for (int x = 0; x < w; x++) {
      int sx = (x - x0) / scale;
      if (x < x0) sx = 0;
      if (sx >= PIX_BG_W) sx = PIX_BG_W - 1;
      o[x] = row[sx];
    }
  }
  memset(d, 0, sizeof(*d));
  d->header.cf = LV_IMG_CF_TRUE_COLOR;
  d->header.w = w;
  d->header.h = h;
  d->data_size = (uint32_t)w * h * 2;
  d->data = (const uint8_t *)out;
  return d;
}

void pix_free_img(lv_img_dsc_t *d) {
  if (!d) return;
  lv_img_cache_invalidate_src(d);
  heap_caps_free((void *)d->data);
  heap_caps_free(d);
}
