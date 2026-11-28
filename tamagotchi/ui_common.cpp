#include "ui.h"
#include "pet.h"
#include "study.h"

// ------------------------------------------------------------------ sprites (v3 native-res art, DESIGN.md 2.5)
// Layout code passes the old nominal integer scales; spr_get() returns the native sprite (zoom 1) when the
// scale matches its `ns`, otherwise a cached area-averaged copy. Never zoom/rotate INDEXED sprites in LVGL.
int art_scale(const lv_img_dsc_t *src, int nominal) {
  (void)src;
#ifdef SPRITES_NATIVE_RES
  (void)nominal;
  return 1;
#else
  return nominal < 1 ? 1 : nominal;
#endif
}

// INDEXED_8BIT sprites are decoded line by line by LVGL (slow on big ones): keep a TRUE_COLOR_ALPHA copy in PSRAM.
struct TcEntry { const lv_img_dsc_t *src, *dsc; };
static TcEntry tcTab[300];
static int tcN = 0;
static const lv_img_dsc_t *tc(const lv_img_dsc_t *src) {
  if (!src || src->header.cf != LV_IMG_CF_INDEXED_8BIT) return src;
  for (int i = 0; i < tcN; i++) if (tcTab[i].src == src) return tcTab[i].dsc;
  if (tcN >= 300) return src;
  int n = src->header.w * src->header.h;
  uint8_t *out = (uint8_t *)heap_caps_malloc(n * 3, MALLOC_CAP_SPIRAM);
  lv_img_dsc_t *d = (lv_img_dsc_t *)heap_caps_malloc(sizeof(lv_img_dsc_t), MALLOC_CAP_SPIRAM);
  if (!out || !d) return src;
  const lv_color32_t *pal = (const lv_color32_t *)src->data;
  const uint8_t *idx = src->data + 256 * 4;
  for (int i = 0; i < n; i++) {
    lv_color32_t c = pal[idx[i]];
    uint16_t v = (uint16_t)(((c.ch.red & 0xF8) << 8) | ((c.ch.green & 0xFC) << 3) | (c.ch.blue >> 3));
    out[3 * i] = v & 0xFF;
    out[3 * i + 1] = v >> 8;
    out[3 * i + 2] = c.ch.alpha;
  }
  *d = *src;
  d->header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
  d->data_size = n * 3;
  d->data = out;
  tcTab[tcN++] = {src, d};
  return d;
}

const lv_img_dsc_t *sx(const lv_img_dsc_t *src, int scale) { return tc(spr_get(src, scale)); }

// arbitrary-size copy (cached), for the few places that need an in-between size
struct SizedEntry { const lv_img_dsc_t *src; int16_t w, h; const lv_img_dsc_t *dsc; };
static SizedEntry sizedTab[48];
static int sizedN = 0;
const lv_img_dsc_t *sz(const lv_img_dsc_t *src, int w, int h) {
  if (!src) return src;
  if (src->header.w == w && src->header.h == h) return src;
  for (int i = 0; i < sizedN; i++)
    if (sizedTab[i].src == src && sizedTab[i].w == w && sizedTab[i].h == h) return sizedTab[i].dsc;
  const lv_img_dsc_t *d = spr_resample(src, w, h);
  if (sizedN < 48 && d != src) sizedTab[sizedN++] = {src, (int16_t)w, (int16_t)h, d};
  return d;
}

// ------------------------------------------------------------------ object helpers
const char *nick() { return pet_name_title(); }

lv_obj_t *mk_box(lv_obj_t *parent) {
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  return o;
}

void place(lv_obj_t *o, int cx, int cy) { lv_obj_align(o, LV_ALIGN_CENTER, cx - 233, cy - 233); }

lv_obj_t *mk_img(lv_obj_t *parent, const lv_img_dsc_t *src, int scale, int cx, int cy) {
  lv_obj_t *i = lv_img_create(parent);
  lv_img_set_src(i, sx(src, scale));
  lv_obj_clear_flag(i, LV_OBJ_FLAG_CLICKABLE);
  place(i, cx, cy);
  return i;
}

void set_img(lv_obj_t *img, const lv_img_dsc_t *src, int scale) {
  const void *s = sx(src, scale);
  if (lv_img_get_src(img) != s) lv_img_set_src(img, s);
}

void tint(lv_obj_t *img, uint32_t col, lv_opa_t opa) {
  lv_obj_set_style_img_recolor(img, COL(col), 0);
  lv_obj_set_style_img_recolor_opa(img, opa, 0);
}

lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *f, uint32_t col, const char *txt, int cx, int cy) {
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(col), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(l, txt);
  place(l, cx, cy);
  return l;
}

lv_obj_t *mk_label_left(lv_obj_t *parent, const lv_font_t *f, uint32_t col, const char *txt, int x, int cy) {
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(col), 0);
  lv_label_set_text(l, txt);
  lv_obj_align(l, LV_ALIGN_LEFT_MID, x, cy - 233);
  return l;
}

static void style_fill(lv_obj_t *o, uint32_t fill, int bw, uint32_t bcol) {
  lv_obj_set_style_bg_color(o, COL(fill), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  if (bw) {
    lv_obj_set_style_border_width(o, bw, 0);
    lv_obj_set_style_border_color(o, COL(bcol), 0);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
  }
}

lv_obj_t *mk_circle(lv_obj_t *parent, int d, uint32_t fill, int cx, int cy, int bw, uint32_t bcol) {
  lv_obj_t *o = mk_box(parent);
  lv_obj_set_size(o, d, d);
  lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
  style_fill(o, fill, bw, bcol);
  place(o, cx, cy);
  return o;
}

lv_obj_t *mk_rect(lv_obj_t *parent, int x, int y, int w, int h, int r, uint32_t fill, int bw, uint32_t bcol) {
  lv_obj_t *o = mk_box(parent);
  lv_obj_set_size(o, w, h);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_style_radius(o, r, 0);
  style_fill(o, fill, bw, bcol);
  return o;
}

void make_pressable(lv_obj_t *o, uint32_t pressedFill) {
  lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_PRESS_LOCK | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
  lv_obj_set_style_transform_pivot_x(o, lv_pct(50), 0);
  lv_obj_set_style_transform_pivot_y(o, lv_pct(50), 0);
  lv_obj_set_style_transform_zoom(o, 240, LV_STATE_PRESSED);
  if (pressedFill) lv_obj_set_style_bg_color(o, COL(pressedFill), LV_STATE_PRESSED);
}

lv_obj_t *mk_pill_btn(lv_obj_t *parent, int cx, int cy, int w, int h, uint32_t fill, const char *txt, uint32_t txtcol,
                      lv_event_cb_t cb, void *ud, const lv_font_t *f) {
  lv_obj_t *b = mk_box(parent);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_radius(b, h / 2, 0);
  style_fill(b, fill, 3, C_INK);
  place(b, cx, cy);
  make_pressable(b, 0);
  lv_obj_set_style_bg_color(b, lv_color_darken(COL(fill), 30), LV_STATE_PRESSED);
  lv_obj_t *l = lv_label_create(b);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(txtcol), 0);
  lv_label_set_text(l, txt);
  lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  return b;
}

lv_obj_t *mk_round_btn(lv_obj_t *parent, int d, int cx, int cy, const lv_img_dsc_t *icon, int scale, lv_event_cb_t cb,
                       void *ud, const char *label) {
  lv_obj_t *b = mk_circle(parent, d, C_PAPER, cx, cy, 3, C_INK);
  make_pressable(b, C_PAPER2);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  lv_obj_t *i = lv_img_create(b);
  lv_img_set_src(i, sx(icon, scale));
  static const lv_img_dsc_t *const GLYPHS[] = {&spr_g_play, &spr_g_pause, &spr_g_reset, &spr_g_skip, &spr_g_close,
                                                &spr_g_check, &spr_g_plus, &spr_g_minus, &spr_g_back, &spr_g_mute};
  for (auto g : GLYPHS) if (g == icon) tint(i, C_INK);  // white UI glyphs are recoloured
  lv_obj_align(i, LV_ALIGN_CENTER, 0, label ? -8 : 0);
  if (label) {
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, F_M12, 0);
    lv_obj_set_style_text_color(l, COL(C_INK), 0);
    lv_label_set_text(l, label);
    lv_obj_align(l, LV_ALIGN_CENTER, 0, 26);
  }
  return b;
}

lv_obj_t *mk_row(lv_obj_t *parent, int pad) {
  lv_obj_t *r = mk_box(parent);
  lv_obj_set_size(r, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(r, pad, 0);
  return r;
}
lv_obj_t *row_img(lv_obj_t *row, const lv_img_dsc_t *src, int scale) {
  lv_obj_t *i = lv_img_create(row);
  lv_img_set_src(i, sx(src, scale));
  return i;
}
lv_obj_t *row_lbl(lv_obj_t *row, const lv_font_t *f, uint32_t col, const char *txt) {
  lv_obj_t *l = lv_label_create(row);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(col), 0);
  lv_label_set_text(l, txt);
  return l;
}

lv_obj_t *mk_chip(lv_obj_t *parent, int cy, lv_obj_t **icon, lv_obj_t **label) {
  lv_obj_t *c = mk_box(parent);
  lv_obj_set_size(c, LV_SIZE_CONTENT, 32);
  lv_obj_set_style_radius(c, 16, 0);
  style_fill(c, C_PAPER, 2, C_INK);
  lv_obj_set_style_pad_hor(c, 15, 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(c, 6, 0);
  place(c, 233, cy);
  lv_obj_t *i = lv_img_create(c);
  lv_obj_t *l = lv_label_create(c);
  lv_obj_set_style_text_font(l, F_M16, 0);
  lv_obj_set_style_max_width(l, 168, 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
  lv_label_set_text(l, "");
  if (icon) *icon = i;
  if (label) *label = l;
  return c;
}

void chip_set(lv_obj_t *chip, lv_obj_t *icon, lv_obj_t *label, const lv_img_dsc_t *ic, uint32_t col, const char *txt) {
  if (!txt) { show(chip, false); return; }
  show(chip, true);
  if (ic) {
    show(icon, true);
    if (lv_img_get_src(icon) != sx(ic, 1)) lv_img_set_src(icon, sx(ic, 1));
  } else {
    show(icon, false);
  }
  g_text_col(label, col);
  lv_point_t sz16;
  lv_txt_get_size(&sz16, txt, F_M16, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  const lv_font_t *f = sz16.x > 158 ? F_M14 : F_M16;
  if (lv_obj_get_style_text_font(label, 0) != f) lv_obj_set_style_text_font(label, f, 0);
  set_text(label, txt);
}

static void anim_x_cb(void *o, int32_t v) { lv_obj_set_style_translate_x((lv_obj_t *)o, v, 0); }
static void anim_y_cb(void *o, int32_t v) { lv_obj_set_style_translate_y((lv_obj_t *)o, v, 0); }
static void anim_opa_cb(void *o, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)o, v, 0); }
static void anim_zoom_cb(void *o, int32_t v) { lv_obj_set_style_transform_zoom((lv_obj_t *)o, v, 0); }

static int32_t path_shake(const lv_anim_t *a) {
  int32_t t = lv_map(a->act_time, 0, a->time, 0, 1024);
  int32_t s = lv_trigo_sin((t * 3 * 360) / 1024);
  return (s * a->end_value / 32767) * (1024 - t / 2) / 1024;
}

void shake_obj(lv_obj_t *o, int amp) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_exec_cb(&a, anim_x_cb);
  lv_anim_set_values(&a, 0, amp);
  lv_anim_set_time(&a, 360);
  lv_anim_set_path_cb(&a, path_shake);
  lv_anim_set_ready_cb(&a, [](lv_anim_t *a) { lv_obj_set_style_translate_x((lv_obj_t *)a->var, 0, 0); });
  lv_anim_start(&a);
}

void anim_float_fade(lv_obj_t *o, int, int dy, uint32_t ms, uint32_t delay, bool del) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_exec_cb(&a, anim_y_cb);
  lv_anim_set_values(&a, 0, -dy);
  lv_anim_set_time(&a, ms);
  lv_anim_set_delay(&a, delay);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
  lv_anim_set_exec_cb(&a, anim_opa_cb);
  lv_anim_set_values(&a, 255, 0);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
  if (del) lv_anim_set_ready_cb(&a, [](lv_anim_t *a) { lv_obj_del((lv_obj_t *)a->var); });
  lv_anim_start(&a);
}

void anim_hop(lv_obj_t *o, int dy, uint32_t ms, int count) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_exec_cb(&a, anim_y_cb);
  lv_anim_set_values(&a, 0, -dy);
  lv_anim_set_time(&a, ms);
  lv_anim_set_playback_time(&a, ms);
  lv_anim_set_repeat_count(&a, count);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
}

void anim_pop(lv_obj_t *o, uint32_t delay) {
  lv_obj_set_style_transform_pivot_x(o, lv_pct(50), 0);
  lv_obj_set_style_transform_pivot_y(o, lv_pct(50), 0);
  lv_obj_set_style_transform_zoom(o, 154, 0);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_exec_cb(&a, anim_zoom_cb);
  lv_anim_set_values(&a, 154, 256);
  lv_anim_set_time(&a, 220);
  lv_anim_set_delay(&a, delay);
  lv_anim_set_early_apply(&a, true);
  lv_anim_set_path_cb(&a, lv_anim_path_overshoot);
  lv_anim_start(&a);
}

// ------------------------------------------------------------------ digits
static const lv_img_dsc_t *digit_src(char c) {
  if (c >= '0' && c <= '9') return spr_digits[c - '0'];
  if (c == ':') return &spr_dg_colon;
  return nullptr;
}

void Digits::create(lv_obj_t *parent, int s, int cx, int cy, uint32_t c, int maxChars) {
  scale = s;
  col = c;
  n = maxChars;
  cont = mk_box(parent);
  lv_obj_set_size(cont, 10, sx(&spr_dg_0, s)->header.h);
  place(cont, cx, cy);
  for (int i = 0; i < n; i++) {
    ch[i] = lv_img_create(cont);
    lv_obj_clear_flag(ch[i], LV_OBJ_FLAG_CLICKABLE);
    tint(ch[i], col);
    lv_obj_add_flag(ch[i], LV_OBJ_FLAG_HIDDEN);
  }
  cur[0] = 0;
}

void Digits::set(const char *s) {
  if (!strcmp(s, cur)) return;
  strlcpy(cur, s, sizeof(cur));
  int x = 0, len = strlen(s);
  for (int i = 0; i < n; i++) {
    const lv_img_dsc_t *src = i < len ? digit_src(s[i]) : nullptr;
    if (!src) { show(ch[i], false); continue; }
    show(ch[i], true);
    set_img(ch[i], src, scale);
    lv_obj_set_pos(ch[i], x, 0);
    x += sx(src, scale)->header.w + art_scale(src, scale);  // glyph + 1 source px of spacing
  }
  lv_obj_set_width(cont, x > 0 ? x - art_scale(&spr_dg_0, scale) : 1);
}

void Digits::color(uint32_t c) {
  if (c == col) return;
  col = c;
  for (int i = 0; i < n; i++) tint(ch[i], c);
}

void Digits::colon_visible(bool v) {
  for (int i = 0; cur[i] && i < n; i++)
    if (cur[i] == ':') g_img_opa(ch[i], v ? LV_OPA_COVER : 60);
}

// ------------------------------------------------------------------ bunny sprite / animation
int8_t g_forcePose = -1;
uint32_t g_forceUntil = 0;

const lv_img_dsc_t *pet_sprite(uint8_t form, uint8_t pose) {
  if (form > 1) form = 1;
  if (pose >= POSE_COUNT) pose = POSE_IDLE_0;
  return spr_pet[form][pose];
}

lv_obj_t *pet_hold_add(lv_obj_t *petImg, uint8_t form, int scale, const lv_img_dsc_t *item) {
  if (form > 1) form = 1;
  const lv_img_dsc_t *d = sx(item, scale);
  lv_obj_t *h = lv_img_create(petImg);
  lv_img_set_src(h, d);
  lv_obj_clear_flag(h, LV_OBJ_FLAG_CLICKABLE);
  int hx = spr_pet_hold[form][0] * scale / 3, hy = spr_pet_hold[form][1] * scale / 3;  // native ns = 3
  lv_obj_set_pos(h, hx - d->header.w / 2, hy - d->header.h / 2);
  return h;
}

uint8_t ui_pose_set() {
  if (pet_asleep()) return PS_SLEEP;
  if (P.sick) return PS_SICK;
  if (study_focus_running()) return PS_STUDY;
  if (P.hunger < 25 || P.happy < 25) return PS_SAD;
  return PS_IDLE;
}

void PetView::create(lv_obj_t *parent, int s, int x, int y) {
  scale = s;
  cx = x;
  cy = y;
  img = lv_img_create(parent);
  lv_obj_clear_flag(img, LV_OBJ_FLAG_CLICKABLE);
  cur = pet_sprite(form >= 0 ? form : P.form, POSE_IDLE_0);
  lv_img_set_src(img, sx(cur, scale));
  place(img, cx, cy);
  t0 = millis();
  nextBlink = t0 + 3000;
}

void PetView::set_pose(uint8_t s) {
  if (s == set) return;
  set = s;
  t0 = millis();
}

void PetView::hop(int count, int dy) { anim_hop(img, dy, 180, count); }

static uint8_t forced_set(int8_t p, uint8_t &staticPose) {
  switch (p) {
    case POSE_IDLE_0: return PS_IDLE;
    case POSE_BLINK: return PS_BLINK;
    case POSE_HAPPY: return PS_HAPPY;
    case POSE_SAD: return PS_SAD;
    case POSE_SLEEP_0: return PS_SLEEP;
    case POSE_EAT_0: return PS_EAT;
    case POSE_STUDY_0: return PS_STUDY;
    case POSE_SICK: return PS_SICK;
    case POSE_WATER: return PS_WATER;
    case POSE_HARVEST: return PS_HARVEST;
    case POSE_COOK: return PS_COOK;
  }
  staticPose = p;
  return PS_STATIC;
}

void PetView::update(uint32_t ms) {
  uint8_t s = set;
  uint8_t sp = staticPose;
  if (g_forcePose >= 0 && (int32_t)(g_forceUntil - ms) > 0) s = forced_set(g_forcePose, sp);
  uint32_t e = ms - t0;
  uint8_t pose = POSE_IDLE_0;
  int sx_ = 0;
  switch (s) {
    case PS_IDLE:
      pose = ((e / 500) & 1) ? POSE_IDLE_1 : POSE_IDLE_0;
      if ((int32_t)(ms - nextBlink) >= 0) { blinkUntil = ms + 120; nextBlink = ms + 3000 + (esp_random() % 2000); }
      if ((int32_t)(blinkUntil - ms) > 0) pose = POSE_BLINK;
      break;
    case PS_HAPPY: pose = POSE_HAPPY; break;
    case PS_SAD: pose = (e % 4000) > 3700 ? POSE_IDLE_1 : POSE_SAD; break;
    case PS_SLEEP: pose = ((e / 1000) & 1) ? POSE_SLEEP_1 : POSE_SLEEP_0; break;
    case PS_EAT: pose = ((e / 250) & 1) ? POSE_EAT_1 : POSE_EAT_0; break;
    case PS_EAT_SLOW: pose = ((e / 700) & 1) ? POSE_EAT_1 : POSE_EAT_0; break;
    case PS_STUDY: pose = ((e / 800) & 1) ? POSE_STUDY_1 : POSE_STUDY_0; break;
    case PS_SICK:
      pose = POSE_SICK;
      if ((e % 2000) < 200) sx_ = ((e / 50) & 1) ? 2 : -2;
      break;
    case PS_BLINK: pose = POSE_BLINK; break;
    case PS_WATER: pose = POSE_WATER; break;
    case PS_HARVEST: pose = POSE_HARVEST; break;
    case PS_COOK: pose = POSE_COOK; break;
    case PS_STATIC: pose = sp; break;
  }
  uint8_t f = form >= 0 ? form : P.form;
  const lv_img_dsc_t *src = pet_sprite(f, pose);
  if (src != cur) {
    cur = src;
    lv_img_set_src(img, sx(src, scale));
  }
  bool wantHold = pose == POSE_HARVEST && holdItem >= 0 && holdItem < IT_N;
  if (wantHold) {
    const lv_img_dsc_t *it = ITEMS[holdItem].spr;
    if (!hold) hold = pet_hold_add(img, f, scale, it);
    else {
      const lv_img_dsc_t *d = sx(it, scale);
      if (lv_img_get_src(hold) != d) {
        lv_img_set_src(hold, d);
        lv_obj_set_pos(hold, spr_pet_hold[f][0] * scale / 3 - d->header.w / 2, spr_pet_hold[f][1] * scale / 3 - d->header.h / 2);
      }
    }
    show(hold, true);
  } else if (hold) {
    show(hold, false);
  }
  if (sx_ != dx) {
    dx = sx_;
    lv_obj_set_style_translate_x(img, dx, 0);
  }
}

// ------------------------------------------------------------------ page dots
static lv_obj_t *dotsCont = nullptr;
static lv_obj_t *dotObj[5];
void dots_create(lv_obj_t *scr) {
  dotsCont = mk_box(scr);
  lv_obj_set_size(dotsCont, 4 * 14 + 22, 8);
  for (int i = 0; i < 5; i++) {
    dotObj[i] = mk_box(dotsCont);
    lv_obj_set_style_bg_opa(dotObj[i], LV_OPA_COVER, 0);
    lv_obj_set_style_radius(dotObj[i], 4, 0);
  }
  dots_set(1, 446, false);
}
void dots_set(int active, int y, bool onPaper) {
  int x = 0;
  for (int i = 0; i < 5; i++) {
    bool a = i == active;
    lv_obj_set_size(dotObj[i], a ? 22 : 8, 8);
    lv_obj_set_pos(dotObj[i], x, 0);
    lv_obj_set_style_bg_color(dotObj[i], COL(a ? (onPaper ? C_INK : C_PAPER) : (onPaper ? C_PAPER3 : C_DOT_OFF)), 0);
    x += a ? 28 : 14;
  }
  place(dotsCont, 233, y);
}

// Disabled look: opaque muted fill (scene never shows through), muted icon + label, small lock badge.
void style_disabled(lv_obj_t *b, bool lockBadge) {
  lv_obj_set_style_bg_color(b, COL(C_PAPER3), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(b, COL(C_MUTE), 0);
  uint32_t n = lv_obj_get_child_cnt(b);
  for (uint32_t i = 0; i < n; i++) {
    lv_obj_t *c = lv_obj_get_child(b, i);
    if (lv_obj_check_type(c, &lv_img_class)) {
      lv_obj_set_style_img_recolor(c, COL(C_PAPER3), 0);
      lv_obj_set_style_img_recolor_opa(c, 130, 0);
    } else if (lv_obj_check_type(c, &lv_label_class)) {
      lv_obj_set_style_text_color(c, COL(C_DIM), 0);
    }
  }
  if (lockBadge) {
    lv_coord_t w = lv_obj_get_style_width(b, 0);
    lv_obj_t *lb = mk_circle(b, 26, C_PAPER, 0, 0, 2, C_MUTE);
    lv_obj_align(lb, LV_ALIGN_CENTER, w * 30 / 100, -w * 30 / 100);
    lv_obj_t *li = lv_img_create(lb);
    lv_img_set_src(li, sx(&spr_ic_lock, 1));
    lv_obj_center(li);
  }
}
