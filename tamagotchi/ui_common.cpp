#include "ui.h"
#include "pet.h"
#include "study.h"

// ------------------------------------------------------------------ scaled sprite cache
struct ScaledEntry { const lv_img_dsc_t *src; uint8_t scale; lv_img_dsc_t *dsc; };
static ScaledEntry cacheTab[400];
static int cacheN = 0;

const lv_img_dsc_t *sx(const lv_img_dsc_t *src, int scale) {
  if (!src || scale <= 1) return src;
  for (int i = 0; i < cacheN; i++)
    if (cacheTab[i].src == src && cacheTab[i].scale == scale) return cacheTab[i].dsc;
  int w = src->header.w, h = src->header.h, W = w * scale, H = h * scale;
  const int bpp = LV_IMG_PX_SIZE_ALPHA_BYTE;  // 3 (RGB565 + A8)
  uint8_t *d = (uint8_t *)heap_caps_malloc(W * H * bpp, MALLOC_CAP_SPIRAM);
  lv_img_dsc_t *dsc = (lv_img_dsc_t *)heap_caps_malloc(sizeof(lv_img_dsc_t), MALLOC_CAP_SPIRAM);
  if (!d || !dsc) return src;
  const uint8_t *s = src->data;
  for (int y = 0; y < H; y++) {
    const uint8_t *row = s + (y / scale) * w * bpp;
    uint8_t *o = d + y * W * bpp;
    for (int x = 0; x < w; x++) {
      for (int k = 0; k < scale; k++) { o[0] = row[0]; o[1] = row[1]; o[2] = row[2]; o += bpp; }
      row += bpp;
    }
  }
  *dsc = *src;
  dsc->header.w = W;
  dsc->header.h = H;
  dsc->data_size = W * H * bpp;
  dsc->data = d;
  if (cacheN < (int)(sizeof(cacheTab) / sizeof(cacheTab[0]))) cacheTab[cacheN++] = {src, (uint8_t)scale, dsc};
  return dsc;
}

// ------------------------------------------------------------------ object helpers
const char *nick() {
  static char b[12];
  strlcpy(b, P.name, sizeof(b));
  for (int i = 1; b[i]; i++) b[i] = tolower(b[i]);
  return b;
}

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

lv_obj_t *mk_circle(lv_obj_t *parent, int d, uint32_t fill, int cx, int cy, int bw, uint32_t bcol) {
  lv_obj_t *o = mk_box(parent);
  lv_obj_set_size(o, d, d);
  lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(o, COL(fill), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  if (bw) {
    lv_obj_set_style_border_width(o, bw, 0);
    lv_obj_set_style_border_color(o, COL(bcol), 0);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
  }
  place(o, cx, cy);
  return o;
}

lv_obj_t *mk_rect(lv_obj_t *parent, int x, int y, int w, int h, int r, uint32_t fill) {
  lv_obj_t *o = mk_box(parent);
  lv_obj_set_size(o, w, h);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_style_radius(o, r, 0);
  lv_obj_set_style_bg_color(o, COL(fill), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  return o;
}

void make_pressable(lv_obj_t *o, uint32_t pressedFill) {
  lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_transform_pivot_x(o, lv_pct(50), 0);
  lv_obj_set_style_transform_pivot_y(o, lv_pct(50), 0);
  lv_obj_set_style_transform_zoom(o, 240, LV_STATE_PRESSED);
  if (pressedFill) lv_obj_set_style_bg_color(o, COL(pressedFill), LV_STATE_PRESSED);
}

lv_obj_t *mk_pill_btn(lv_obj_t *parent, int cx, int cy, int w, int h, uint32_t fill, const char *txt, uint32_t txtcol,
                      lv_event_cb_t cb, void *ud) {
  lv_obj_t *b = mk_box(parent);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_radius(b, h / 2, 0);
  lv_obj_set_style_bg_color(b, COL(fill), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  place(b, cx, cy);
  lv_color_t pc = lv_color_darken(COL(fill), 40);
  make_pressable(b, 0);
  lv_obj_set_style_bg_color(b, pc, LV_STATE_PRESSED);
  lv_obj_t *l = lv_label_create(b);
  lv_obj_set_style_text_font(l, F_U16, 0);
  lv_obj_set_style_text_color(l, COL(txtcol), 0);
  lv_label_set_text(l, txt);
  lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  return b;
}

static void anim_x_cb(void *o, int32_t v) { lv_obj_set_style_translate_x((lv_obj_t *)o, v, 0); }
static void anim_y_cb(void *o, int32_t v) { lv_obj_set_style_translate_y((lv_obj_t *)o, v, 0); }
static void anim_opa_cb(void *o, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)o, v, 0); }

static int32_t path_shake(const lv_anim_t *a) {
  // 3 full oscillations, decaying
  int32_t t = lv_map(a->act_time, 0, a->time, 0, 1024);
  int32_t s = lv_trigo_sin((t * 3 * 360) / 1024);  // -32767..32767
  int32_t amp = a->end_value;
  return (s * amp / 32767) * (1024 - t / 2) / 1024;
}

void shake_obj(lv_obj_t *o, int) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_exec_cb(&a, anim_x_cb);
  lv_anim_set_values(&a, 0, 6);
  lv_anim_set_time(&a, 360);
  lv_anim_set_path_cb(&a, path_shake);
  lv_anim_set_ready_cb(&a, [](lv_anim_t *a) { lv_obj_set_style_translate_x((lv_obj_t *)a->var, 0, 0); });
  lv_anim_start(&a);
}

void anim_float_fade(lv_obj_t *o, int y0, int dy, uint32_t ms, uint32_t delay, bool del) {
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
  else lv_anim_set_ready_cb(&a, nullptr);
  lv_anim_start(&a);
}

void anim_hop(lv_obj_t *o, int, int dy, uint32_t ms, int count) {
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
  lv_obj_set_size(cont, 10, 10 * s);
  place(cont, cx, cy);
  for (int i = 0; i < n; i++) {
    ch[i] = lv_img_create(cont);
    lv_obj_clear_flag(ch[i], LV_OBJ_FLAG_CLICKABLE);
    tint(ch[i], col);
    show(ch[i], false);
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
    x += (src->header.w + 1) * scale;
  }
  lv_obj_set_width(cont, x > 0 ? x - scale : 1);
}

void Digits::color(uint32_t c) {
  if (c == col) return;
  col = c;
  for (int i = 0; i < n; i++) tint(ch[i], c);
}

void Digits::colon_visible(bool v) {
  for (int i = 0; cur[i] && i < n; i++)
    if (cur[i] == ':') g_img_opa(ch[i], v ? LV_OPA_COVER : 70);
}

// ------------------------------------------------------------------ pet sprite / animation
int8_t g_forcePose = -1;
uint32_t g_forceUntil = 0;

const lv_img_dsc_t *pet_sprite(uint8_t form, uint8_t pose) {
  if (form == F_EGG || form > 4) {
    if (pose == POSE_IDLE_1 || pose == POSE_SLEEP_1 || pose == POSE_EAT_1 || pose == POSE_STUDY_1) return &spr_egg_1;
    return &spr_egg_0;
  }
  return spr_pet[form - 1][pose];
}

uint8_t ui_pose_set() {
  if (P.form == F_EGG) return PS_EGG;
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

void PetView::move(int x, int y) {
  cx = x;
  cy = y;
  place(img, cx, cy);
}

void PetView::set_pose(uint8_t s) {
  if (s == set) return;
  set = s;
  t0 = millis();
}

void PetView::hop(int count) {
  anim_hop(img, 0, 12, 180, count);
}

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
  }
  staticPose = p;
  return PS_STATIC;
}

void PetView::update(uint32_t ms) {
  uint8_t s = set;
  uint8_t sp = staticPose;
  if (g_forcePose >= 0 && (int32_t)(g_forceUntil - ms) > 0 && set != PS_EGG) s = forced_set(g_forcePose, sp);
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
    case PS_STATIC: pose = sp; break;
    case PS_EGG: pose = ((e / (eggFast ? 200 : 400)) & 1) ? POSE_IDLE_1 : POSE_IDLE_0; break;
  }
  uint8_t f = (s == PS_EGG) ? F_EGG : (form >= 0 ? form : P.form);
  const lv_img_dsc_t *src = pet_sprite(f, pose);
  if (src != cur) {
    cur = src;
    lv_img_set_src(img, sx(src, scale));
  }
  if (sx_ != dx) {
    dx = sx_;
    lv_obj_set_style_translate_x(img, dx, 0);
  }
}

// ------------------------------------------------------------------ page dots
static lv_obj_t *dotsCont = nullptr;
static lv_obj_t *dotObj[4];
void dots_create(lv_obj_t *scr) {
  dotsCont = mk_box(scr);
  lv_obj_set_size(dotsCont, 68, 8);
  for (int i = 0; i < 4; i++) {
    dotObj[i] = mk_box(dotsCont);
    lv_obj_set_style_bg_opa(dotObj[i], LV_OPA_COVER, 0);
    lv_obj_set_style_radius(dotObj[i], 4, 0);
  }
  dots_set(1, 444);
}
void dots_set(int active, int y) {
  int x = 0;
  for (int i = 0; i < 4; i++) {
    bool a = i == active;
    lv_obj_set_size(dotObj[i], a ? 20 : 8, 8);
    lv_obj_set_pos(dotObj[i], x, 0);
    lv_obj_set_style_bg_color(dotObj[i], COL(a ? C_TEXT : C_STROKE), 0);
    x += a ? 28 : 16;
  }
  place(dotsCont, 233, y);
}
