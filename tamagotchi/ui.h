// UI shared declarations: palette, helpers, screens and overlays.
#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include "sprites.h"

// ---------------------------------------------------------------- palette (DESIGN.md 2.2)
#define C_BG 0x000000
#define C_SURF 0x1C1426
#define C_SURF_HI 0x2E2240
#define C_TRACK 0x2A2234
#define C_STROKE 0x3D2F52
#define C_TEXT 0xFFF6E2
#define C_DIM 0xA898BC
#define C_MUTE 0x6E6080
#define C_INK 0x24121F
#define C_FOCUS 0xFFE15C
#define C_BREAK 0x5EF0D0
#define C_LONG 0x6F9BFF
#define C_HUNGER 0xF5A524
#define C_HAPPY 0xFF7BA0
#define C_ENERGY 0x8FB4FF
#define C_DANGER 0xFF4D6D
#define C_XP 0xC2E6FF
#define C_BATT 0x7BE08A
#define C_CLEAN 0x5EF0D0
#define C_SLEEPTXT 0x8F86B0
#define C_CLEANRING 0x8FD0FF
#define C_FLAME 0xFF8A5C
#define COL(h) lv_color_hex(h)

#define F_U16 (&lv_font_unscii_16)
#define F_M12 (&lv_font_montserrat_12)
#define F_M14 (&lv_font_montserrat_14)
#define F_M16 (&lv_font_montserrat_16)
#define F_M20 (&lv_font_montserrat_20)
#define BULLET "\xE2\x80\xA2"

// ---------------------------------------------------------------- helpers (ui_common.cpp)
const lv_img_dsc_t *sx(const lv_img_dsc_t *src, int scale);   // cached nearest-neighbour upscale
lv_obj_t *mk_box(lv_obj_t *parent);                              // unstyled, non-clickable obj
lv_obj_t *mk_img(lv_obj_t *parent, const lv_img_dsc_t *src, int scale, int cx, int cy);
void set_img(lv_obj_t *img, const lv_img_dsc_t *src, int scale);
void tint(lv_obj_t *img, uint32_t col, lv_opa_t opa = LV_OPA_COVER);
lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *f, uint32_t col, const char *txt, int cx, int cy);
lv_obj_t *mk_label_left(lv_obj_t *parent, const lv_font_t *f, uint32_t col, const char *txt, int x, int cy);
lv_obj_t *mk_circle(lv_obj_t *parent, int d, uint32_t fill, int cx, int cy, int bw = 0, uint32_t bcol = 0);
lv_obj_t *mk_rect(lv_obj_t *parent, int x, int y, int w, int h, int r, uint32_t fill);  // top-left
lv_obj_t *mk_pill_btn(lv_obj_t *parent, int cx, int cy, int w, int h, uint32_t fill, const char *txt, uint32_t txtcol,
                      lv_event_cb_t cb, void *ud = nullptr);
const char *nick();                        // nickname in Title case for body copy
void place(lv_obj_t *o, int cx, int cy);
// change-guarded setters (LVGL invalidates on every style set, even with the same value)
static inline void show(lv_obj_t *o, bool v) {
  if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) == v) { if (v) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
}
static inline void g_opa(lv_obj_t *o, lv_opa_t v, lv_style_selector_t s = 0) { if (lv_obj_get_style_opa(o, s) != v) lv_obj_set_style_opa(o, v, s); }
static inline void g_img_opa(lv_obj_t *o, lv_opa_t v) { if (lv_obj_get_style_img_opa(o, 0) != v) lv_obj_set_style_img_opa(o, v, 0); }
static inline void g_bg_opa(lv_obj_t *o, lv_opa_t v) { if (lv_obj_get_style_bg_opa(o, 0) != v) lv_obj_set_style_bg_opa(o, v, 0); }
static inline void g_text_opa(lv_obj_t *o, lv_opa_t v) { if (lv_obj_get_style_text_opa(o, 0) != v) lv_obj_set_style_text_opa(o, v, 0); }
static inline void g_arc_opa(lv_obj_t *o, lv_opa_t v, lv_style_selector_t s) { if (lv_obj_get_style_arc_opa(o, s) != v) lv_obj_set_style_arc_opa(o, v, s); }
static inline void g_arc_col(lv_obj_t *o, uint32_t c, lv_style_selector_t s) { if (lv_color_to32(lv_obj_get_style_arc_color(o, s)) != lv_color_to32(lv_color_hex(c))) lv_obj_set_style_arc_color(o, lv_color_hex(c), s); }
static inline void g_bg_col(lv_obj_t *o, uint32_t c) { if (lv_obj_get_style_bg_color(o, 0).full != lv_color_hex(c).full) lv_obj_set_style_bg_color(o, lv_color_hex(c), 0); }
static inline void g_border_col(lv_obj_t *o, uint32_t c) { if (lv_obj_get_style_border_color(o, 0).full != lv_color_hex(c).full) lv_obj_set_style_border_color(o, lv_color_hex(c), 0); }
static inline void g_border_opa(lv_obj_t *o, lv_opa_t v) { if (lv_obj_get_style_border_opa(o, 0) != v) lv_obj_set_style_border_opa(o, v, 0); }
static inline void g_text_col(lv_obj_t *o, uint32_t c) { if (lv_obj_get_style_text_color(o, 0).full != lv_color_hex(c).full) lv_obj_set_style_text_color(o, lv_color_hex(c), 0); }
static inline void g_width(lv_obj_t *o, lv_coord_t w) { if (lv_obj_get_style_width(o, 0) != w) lv_obj_set_width(o, w); }
static inline void g_translate_x(lv_obj_t *o, lv_coord_t v) { if (lv_obj_get_style_translate_x(o, 0) != v) lv_obj_set_style_translate_x(o, v, 0); }   // centre at screen coords (relative to a full-screen parent)
void make_pressable(lv_obj_t *o, uint32_t pressedFill);  // SURF_HI + scale 0.94 on press
void shake_obj(lv_obj_t *o, int cx);       // +-6 px, 3x
void anim_float_fade(lv_obj_t *o, int y0, int dy, uint32_t ms, uint32_t delay, bool del);
void anim_hop(lv_obj_t *o, int baseY, int dy, uint32_t ms, int count);

// Pixel digit string ("12:34") built from dg_* sprites
struct Digits {
  lv_obj_t *cont = nullptr;
  lv_obj_t *ch[8] = {};
  int scale = 3, n = 0;
  char cur[9] = {};
  uint32_t col = C_TEXT;
  void create(lv_obj_t *parent, int scale, int cx, int cy, uint32_t col, int maxChars = 5);
  void set(const char *s);
  void color(uint32_t c);
  void colon_visible(bool v);
};

// Pet sprite with pose-set animation (DESIGN.md section 5)
enum PoseSet : uint8_t { PS_IDLE, PS_HAPPY, PS_SAD, PS_SLEEP, PS_EAT, PS_EAT_SLOW, PS_STUDY, PS_SICK, PS_EGG, PS_BLINK, PS_STATIC };
struct PetView {
  lv_obj_t *img = nullptr;
  int scale = 5, cx = 233, cy = 222;
  uint8_t set = PS_IDLE;
  int8_t form = -1;   // -1 = follow P.form
  uint8_t staticPose = 0;
  uint32_t t0 = 0, nextBlink = 0, blinkUntil = 0;
  int dy = 0, dx = 0;
  bool hopping = false, eggFast = false;
  const lv_img_dsc_t *cur = nullptr;
  void create(lv_obj_t *parent, int scale, int cx, int cy);
  void set_pose(uint8_t s);
  void update(uint32_t ms);
  void hop(int count = 2);
  void move(int cx, int cy);
};
const lv_img_dsc_t *pet_sprite(uint8_t form, uint8_t pose);   // pose = pet_pose_t; form 0 = egg frames
uint8_t ui_pose_set();               // home-style pose for the current pet state
extern int8_t g_forcePose;           // POSE dev command (-1 = none)
extern uint32_t g_forceUntil;

// Page dots (global, on the screen layer)
void dots_create(lv_obj_t *scr);
void dots_set(int active, int y);

// ---------------------------------------------------------------- app UI
enum Tile { TILE_STATS = 0, TILE_HOME = 1, TILE_STUDY = 2, TILE_SETTINGS = 3 };
void ui_init();
void ui_goto(int tile, bool anim);
int ui_tile();
void ui_tick();                      // 50 ms animation clock
void ui_refresh();                   // state changed: refresh visible data
const char *ui_screen_name();
void ui_lock_scroll(bool lock);

// tiles
void home_build(lv_obj_t *tile);
void home_tick(uint32_t ms);
void home_refresh();
enum HomeAct { ACT_NONE, ACT_EAT, ACT_CLEAN, ACT_MED, ACT_PET, ACT_REFUSE, ACT_LIGHTS_OFF, ACT_LIGHTS_ON, ACT_HAPPY, ACT_SAD };
void home_action(uint8_t act, int arg = 0);
void home_feedback(const char *txt, const lv_img_dsc_t *icon, uint32_t col, uint32_t ms = 2500);
bool home_busy();

void study_build(lv_obj_t *tile);
void study_ui_tick(uint32_t ms);
void study_ui_refresh();
void study_show_next_time();

void stats_build(lv_obj_t *tile);
void stats_refresh();
void stats_tick(uint32_t ms);

void settings_build(lv_obj_t *tile);
void settings_refresh();
void stats_scroll(int dy);
void settings_scroll(int dy);

// overlays (lv_layer_top)
enum OvKind { OV_NONE, OV_CARE, OV_FEED, OV_PLAY, OV_RESULT, OV_HATCH, OV_EVOLVE, OV_ALERT, OV_DONE };
enum AlertKind { AL_NEGLECT, AL_RUNAWAY, AL_RESET, AL_SKIP };
OvKind ov_kind();
const char *ov_name();
void ov_close();
void ov_tick(uint32_t ms);
lv_obj_t *ov_begin(OvKind k, lv_opa_t backdrop, bool swipeClose);
void ov_open_care();
void ov_open_feed();
void ov_open_play();
void ov_open_result(int caught, bool apply);
void ov_play_tick(uint32_t ms);
void ov_play_end_now(int score);
void ov_open_hatch(bool demo);
void ov_hatch_now();
void ov_open_evolve(int from, int to, bool apply);
void ov_open_alert(AlertKind k);
void ov_open_done(bool demo);
void ov_hub_reason(const char *txt);
