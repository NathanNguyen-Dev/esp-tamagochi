// Shared widgets, small animations and the character animator.
#include "ui.h"
#include "pet.h"
#include "study.h"

lv_obj_t *mk_box(lv_obj_t *parent) {
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
  return o;
}

// g_* glyphs are drawn white (recolourable); on light buttons they are shown in INK
static bool white_glyph(const lv_img_dsc_t *s) {
  return s == &spr_g_back || s == &spr_g_check || s == &spr_g_close || s == &spr_g_minus || s == &spr_g_plus ||
         s == &spr_g_mute || s == &spr_g_reset || s == &spr_g_skip;
}
void glyph_ink(lv_obj_t *img) {
  lv_obj_set_style_img_recolor(img, COL(C_INK), 0);
  lv_obj_set_style_img_recolor_opa(img, LV_OPA_COVER, 0);
}

lv_obj_t *mk_img(lv_obj_t *parent, const lv_img_dsc_t *src, int cx, int cy) {
  lv_obj_t *o = lv_img_create(parent);
  lv_img_set_src(o, src);
  if (white_glyph(src)) glyph_ink(o);
  lv_obj_set_pos(o, cx - src->header.w / 2, cy - src->header.h / 2);
  return o;
}

void img_set(lv_obj_t *img, const lv_img_dsc_t *src) {
  const lv_img_dsc_t *old = (const lv_img_dsc_t *)lv_img_get_src(img);
  if (old == src) return;
  if (old && (old->header.w != src->header.w || old->header.h != src->header.h)) {
    lv_coord_t cx = lv_obj_get_x(img) + old->header.w / 2, cy = lv_obj_get_y(img) + old->header.h / 2;
    lv_obj_set_pos(img, cx - src->header.w / 2, cy - src->header.h / 2);
  }
  lv_img_set_src(img, src);
}

lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *f, uint32_t col, const char *txt, int cx, int cy, int w) {
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(col), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_width(l, w);
  lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
  lv_label_set_text(l, txt);
  lv_obj_set_pos(l, cx - w / 2, cy - f->line_height / 2);
  return l;
}

lv_obj_t *mk_label_left(lv_obj_t *parent, const lv_font_t *f, uint32_t col, const char *txt, int x, int cy) {
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(col), 0);
  lv_label_set_text(l, txt);
  lv_obj_set_pos(l, x, cy - f->line_height / 2);
  return l;
}

lv_obj_t *mk_rect(lv_obj_t *parent, int x, int y, int w, int h, int r, uint32_t fill, int bw, uint32_t bcol) {
  lv_obj_t *o = mk_box(parent);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_radius(o, r, 0);
  lv_obj_set_style_bg_color(o, COL(fill), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  if (bw) {
    lv_obj_set_style_border_width(o, bw, 0);
    lv_obj_set_style_border_color(o, COL(bcol), 0);
  }
  return o;
}

lv_obj_t *mk_circle(lv_obj_t *parent, int d, uint32_t fill, int cx, int cy, int bw, uint32_t bcol) {
  return mk_rect(parent, cx - d / 2, cy - d / 2, d, d, LV_RADIUS_CIRCLE, fill, bw, bcol);
}

static void press_cb(lv_event_t *e) {
  lv_obj_t *o = lv_event_get_current_target(e);
  bool p = lv_event_get_code(e) == LV_EVENT_PRESSED;
  lv_obj_set_style_translate_y(o, p ? 2 : 0, 0);
}
void make_pressable(lv_obj_t *o) {
  lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(o, press_cb, LV_EVENT_PRESSED, NULL);
  lv_obj_add_event_cb(o, press_cb, LV_EVENT_RELEASED, NULL);
  lv_obj_add_event_cb(o, press_cb, LV_EVENT_PRESS_LOST, NULL);
  lv_obj_set_ext_click_area(o, 4);
}

lv_obj_t *mk_btn(lv_obj_t *parent, int x, int y, int w, int h, uint32_t fill, const char *txt, uint32_t txtcol,
                 lv_event_cb_t cb, void *ud, const lv_font_t *f) {
  lv_obj_t *b = mk_rect(parent, x, y, w, h, h / 2, fill, 2);
  lv_obj_t *l = lv_label_create(b);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(txtcol), 0);
  lv_label_set_text(l, txt);
  lv_obj_center(l);
  make_pressable(b);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  return b;
}

lv_obj_t *mk_icon_btn(lv_obj_t *parent, int cx, int cy, int d, uint32_t fill, const lv_img_dsc_t *icon, lv_event_cb_t cb,
                      void *ud) {
  lv_obj_t *b = mk_circle(parent, d, fill, cx, cy, 2);
  if (icon) {
    lv_obj_t *i = lv_img_create(b);
    lv_img_set_src(i, icon);
    if (white_glyph(icon)) glyph_ink(i);
    lv_obj_center(i);
  }
  make_pressable(b);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  return b;
}

lv_obj_t *mk_bar(lv_obj_t *parent, int x, int y, int w, int h, uint32_t col) {
  lv_obj_t *b = lv_bar_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_bg_color(b, COL(C_PAPER3), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(b, h / 2, 0);
  lv_obj_set_style_border_width(b, 1, 0);
  lv_obj_set_style_border_color(b, COL(C_INK), 0);
  lv_obj_set_style_bg_color(b, COL(col), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_radius(b, h / 2, LV_PART_INDICATOR);
  lv_bar_set_range(b, 0, 100);
  return b;
}

void bar_set(lv_obj_t *bar, int v, uint32_t col) {
  if (lv_bar_get_value(bar) != v) lv_bar_set_value(bar, v, LV_ANIM_OFF);
  if (lv_obj_get_style_bg_color(bar, LV_PART_INDICATOR).full != COL(col).full)
    lv_obj_set_style_bg_color(bar, COL(col), LV_PART_INDICATOR);
}

lv_obj_t *mk_row(lv_obj_t *parent, int pad) {
  lv_obj_t *r = mk_box(parent);
  lv_obj_set_size(r, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(r, pad, 0);
  return r;
}
lv_obj_t *row_img(lv_obj_t *row, const lv_img_dsc_t *src) {
  lv_obj_t *i = lv_img_create(row);
  lv_img_set_src(i, src);
  return i;
}
lv_obj_t *row_lbl(lv_obj_t *row, const lv_font_t *f, uint32_t col, const char *txt) {
  lv_obj_t *l = lv_label_create(row);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(col), 0);
  lv_label_set_text(l, txt);
  return l;
}

// ---------------------------------------------------------------- animations
static void ay_cb(void *o, int32_t v) { lv_obj_set_style_translate_y((lv_obj_t *)o, v, 0); }
static void aopa_cb(void *o, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)o, v, 0); }
static void del_ready(lv_anim_t *a) { lv_obj_del((lv_obj_t *)a->var); }

static int shakeAmp = 5;
static void shake_exec(void *o, int32_t p) {  // p: 0..1000 progress -> damped 2-cycle wobble
  int32_t s = lv_trigo_sin((int16_t)((p * 720 / 1000) % 360));
  lv_obj_set_style_translate_x((lv_obj_t *)o, (lv_coord_t)((int64_t)shakeAmp * s * (1000 - p) / 32767 / 1000), 0);
}
void shake_obj(lv_obj_t *o, int amp) {
  shakeAmp = amp;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_exec_cb(&a, shake_exec);
  lv_anim_set_values(&a, 0, 1000);
  lv_anim_set_time(&a, 320);
  lv_anim_set_ready_cb(&a, [](lv_anim_t *x) { lv_obj_set_style_translate_x((lv_obj_t *)x->var, 0, 0); });
  lv_anim_start(&a);
}

void anim_float_fade(lv_obj_t *o, int dy, uint32_t ms, uint32_t delay, bool del) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_exec_cb(&a, ay_cb);
  lv_anim_set_values(&a, 0, -dy);
  lv_anim_set_time(&a, ms);
  lv_anim_set_delay(&a, delay);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
  lv_anim_set_exec_cb(&a, aopa_cb);
  lv_anim_set_values(&a, 255, 0);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
  if (del) lv_anim_set_ready_cb(&a, del_ready);
  lv_anim_start(&a);
}

void anim_hop(lv_obj_t *o, int dy, uint32_t ms, int count) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_exec_cb(&a, ay_cb);
  lv_anim_set_values(&a, 0, -dy);
  lv_anim_set_time(&a, ms / 2);
  lv_anim_set_playback_time(&a, ms / 2);
  lv_anim_set_repeat_count(&a, count > 0 ? count - 1 : 0);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
}

const char *nick() { return pet_name_title(); }
uint32_t ud_int(lv_event_t *e) { return (uint32_t)(uintptr_t)lv_event_get_user_data(e); }

// ---------------------------------------------------------------- character (pix.h)
uint8_t pose_anim(uint8_t s) {
  switch (s) {
    case PS_HAPPY: return PA_LOVE;
    case PS_SAD: return PA_SULK;
    case PS_SLEEP: return PA_SLEEP;
    case PS_EAT: return PA_EAT;
    case PS_CHEW: return PA_CHEW;
    case PS_STUDY: return PA_STUDY;
    case PS_SICK: return PA_SICK;
    case PS_PRIZE: case PS_COOK: case PS_CHEER: return PA_CHEER;
    case PS_SING: return PA_SING;
    case PS_GAME: return PA_GAME;
    case PS_TALK: return PA_TALK;
    case PS_HI: return PA_HI;
    case PS_ANGRY: return PA_ANGRY;
    case PS_TIRED: return PA_TIRED;
    case PS_RUDE: return PA_RUDE;
  }
  return PA_IDLE;
}

int pet_px(int nominal, int form) {
  if (form < 0) form = P.form;
  int px = nominal + (form ? 1 : 0);
  return px < 1 ? 1 : px;
}

uint8_t stream_pose(int type) {
  static const uint8_t POSE[ST_N] = {PS_STUDY, PS_SING, PS_GAME, PS_TALK};
  if (type < 0) type = P.streamType;
  return POSE[(type >= 0 && type < ST_N) ? type : 0];
}

// Home-style mood: on air -> her stream pose, hungry -> angry, unhappy / neglected -> sulking, worn out or late -> tired
uint8_t ui_pose_set() {
  if (pet_asleep()) return PS_SLEEP;
  if (P.sick) return PS_SICK;
  if (study_focus_running()) return P.energy < 20 ? PS_TIRED : stream_pose();   // low battery: she lags on stream
  if (P.hunger < 25) return PS_ANGRY;
  if (P.happy < 25 || P.neglectH >= 12) return PS_SAD;
  if (P.energy < 20 || pet_is_night()) return PS_TIRED;
  return PS_IDLE;
}

void pet_img_place(lv_obj_t *o, int scale, int cx, int feetY) {
  pix_pet_scale(o, scale);
  lv_obj_set_pos(o, cx - (PIX_CANVAS / 2) * scale, feetY - PIX_FEET_Y * scale);
}

void pet_hold_place(lv_obj_t *petImg, lv_obj_t *item, int canvasX, int canvasY) {
  const lv_img_dsc_t *d = (const lv_img_dsc_t *)lv_img_get_src(item);
  int s = pix_pet_get_scale(petImg);
  lv_obj_set_pos(item, canvasX * s - (d ? d->header.w / 2 : 0), canvasY * s - (d ? d->header.h / 2 : 0));
}

lv_obj_t *pet_hold_add(lv_obj_t *petImg, const lv_img_dsc_t *item, int canvasX, int canvasY) {
  lv_obj_t *h = lv_img_create(petImg);
  lv_img_set_src(h, item);
  pet_hold_place(petImg, h, canvasX, canvasY);
  return h;
}

void pet_img_pose(lv_obj_t *petImg, uint8_t poseSet, int night) { pix_pet_auto(petImg, pose_anim(poseSet), night); }

lv_obj_t *mk_pet(lv_obj_t *parent, uint8_t poseSet, int scale, int cx, int feetY, int night) {
  lv_obj_t *o = pix_pet_create(parent, scale);
  pet_img_place(o, scale, cx, feetY);
  pet_img_pose(o, poseSet, night);
  return o;
}

void PetView::create(lv_obj_t *parent, int x, int fy, int nom) {
  cx = x;
  feetY = fy;
  nominal = nom;
  px = pet_px(nominal, form);
  img = pix_pet_create(parent, px);
  pet_img_place(img, px, cx, feetY);
  t0 = millis();
}

void PetView::set_pose(uint8_t s, int16_t item) {
  if (s != set) { set = s; t0 = millis(); }
  if (item != holdItem) {
    holdItem = item;
    if (hold) { lv_obj_del(hold); hold = nullptr; }
  }
}

void PetView::hop(int count, int dy) { anim_hop(img, dy, 360, count); }

void PetView::update(uint32_t ms) {
  int want = pet_px(nominal, form);
  if (want != px) {   // grew up (or a new little one arrived)
    px = want;
    pet_img_place(img, px, cx, feetY);
    if (hold) { lv_obj_del(hold); hold = nullptr; }
  }
  uint32_t dt = (int32_t)(ms - t0) < 0 ? 0 : ms - t0;   // a pose set after the caller sampled ms starts at 0
  bool nt = night < 0 ? sky_now() == 2 : night > 0;
  pix_pet_show(img, pose_anim(set), nt, dt);
  // The food: held at her chest, lifted to her mouth as her arms go up, gone once she chews.
  // A prize is held over her head, between the raised arms.
  bool wantHold = holdItem >= 0 && holdItem < IT_N && ((set == PS_EAT && dt < 1400) || set == PS_PRIZE);
  if (wantHold && !hold) hold = pet_hold_add(img, ITEMS[holdItem].spr, 32, 42);
  else if (!wantHold && hold) { lv_obj_del(hold); hold = nullptr; }
  if (hold) pet_hold_place(img, hold, 32, set == PS_PRIZE ? 6 : (dt >= 900 ? 35 : 42));
}
