// Pixel-art character for the CYD: see pix.h.
#include "pix.h"

int sky_now();   // ui_main.cpp: 0 day, 1 dusk, 2 night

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
  int scale;
  int frame;
  lv_timer_t *timer;
  uint8_t anim;
  int8_t night;
  uint32_t t0;
};

static PixPet *pp_of(lv_obj_t *o) { return (PixPet *)lv_obj_get_user_data(o); }

static void pp_deleted(lv_event_t *e) {
  lv_obj_t *o = lv_event_get_target(e);
  PixPet *p = pp_of(o);
  if (!p) return;
  if (p->timer) lv_timer_del(p->timer);
  delete p;
  lv_obj_set_user_data(o, nullptr);
}

// Paint the current frame: runs of one colour become filled rectangles, clipped to the area being redrawn.
static void pp_draw(lv_event_t *e) {
  lv_obj_t *o = lv_event_get_target(e);
  PixPet *p = pp_of(o);
  if (!p || p->frame < 0 || p->frame >= PIX_NFRAMES) return;
  lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
  const lv_area_t *clip = ctx->clip_area;
  lv_area_t oc;
  lv_obj_get_coords(o, &oc);
  const int s = p->scale;
  const pix_frame_t &f = pix_frames[p->frame];
  const uint8_t *src = pix_data + f.off;
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_opa = lv_obj_get_style_opa(o, 0);
  d.radius = 0;
  d.border_width = 0;
  d.shadow_width = 0;
  d.outline_width = 0;
  for (int y = 0; y < f.h; y++) {
    lv_area_t a;
    a.y1 = oc.y1 + (f.y + y) * s;
    a.y2 = a.y1 + s - 1;
    if (a.y2 < clip->y1 || a.y1 > clip->y2) continue;
    const uint8_t *row = src + y * f.w;
    int x = 0;
    while (x < f.w) {
      uint8_t ix = row[x];
      int x1 = x + 1;
      while (x1 < f.w && row[x1] == ix) x1++;
      if (ix) {
        a.x1 = oc.x1 + (f.x + x) * s;
        a.x2 = oc.x1 + (f.x + x1) * s - 1;
        if (a.x2 >= clip->x1 && a.x1 <= clip->x2) {
          d.bg_color.full = pix_pal[ix];   // palette is RGB565, same as lv_color_t here (no byte swap)
          lv_draw_rect(ctx, &d, &a);
        }
      }
      x = x1;
    }
  }
}

lv_obj_t *pix_pet_create(lv_obj_t *parent, int scale) {
  if (scale < 1) scale = 1;
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, PIX_CANVAS * scale, PIX_CANVAS * scale);
  PixPet *p = new PixPet();
  memset(p, 0, sizeof(*p));
  p->scale = scale;
  p->frame = pix_frame_at(false, PA_IDLE, 0);
  lv_obj_set_user_data(o, p);
  lv_obj_add_event_cb(o, pp_draw, LV_EVENT_DRAW_MAIN, NULL);
  lv_obj_add_event_cb(o, pp_deleted, LV_EVENT_DELETE, NULL);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(o, LV_OBJ_FLAG_OVERFLOW_VISIBLE);   // held items may poke out above the head
  return o;
}

int pix_pet_get_scale(lv_obj_t *o) { PixPet *p = pp_of(o); return p ? p->scale : 1; }

void pix_pet_scale(lv_obj_t *o, int scale) {
  PixPet *p = pp_of(o);
  if (!p || scale < 1 || p->scale == scale) return;
  p->scale = scale;
  lv_obj_set_size(o, PIX_CANVAS * scale, PIX_CANVAS * scale);
  lv_obj_invalidate(o);
}

void pix_pet_frame(lv_obj_t *o, int frame) {
  PixPet *p = pp_of(o);
  if (!p || frame == p->frame || frame < 0 || frame >= PIX_NFRAMES) return;
  p->frame = frame;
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
