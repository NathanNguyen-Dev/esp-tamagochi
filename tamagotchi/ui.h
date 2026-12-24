// UI shared declarations: palette, helpers, scenes, screens and overlays (DESIGN.md).
#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include "sprites.h"
#include "pix.h"

// ---------------------------------------------------------------- palette (DESIGN.md 2.2)
#define C_BG 0x000000
#define C_INK 0x2A1E1B
#define C_PAPER 0xFFF4DE
#define C_PAPER2 0xF3E3C3
#define C_PAPER3 0xE6D2AC
#define C_DIM 0x7A6A5E
#define C_MUTE 0xA89A8C
#define C_NAVY 0x1B2452       // "inside her monitor" backdrop of the stream games
#define C_NAVY2 0x26315F
#define C_LILAC 0xB58CC3      // her room's wall colour (shop header, plates)
#define C_RED 0xE8473E
#define C_GREEN 0x6CC24A
#define C_BLUE 0x2F6FD6
#define C_YELLOW 0xFFD23F
#define C_ORANGE 0xF58A2A
#define C_PINK 0xFF5D7A
#define C_SHINE 0x7CCBF2
#define C_TRACK 0x3A302B
#define C_DOT_OFF 0x5A4E48
#define C_COIN_TXT 0x9A6A08   // darker than spec C9961A for contrast on cream (QA n3)
#define C_TABLECLOTH 0xF4B9B2
#define C_SLEEPTXT 0x5A5F86
#define COL(h) lv_color_hex(h)

#define F_M12 (&lv_font_montserrat_12)
#define F_M14 (&lv_font_montserrat_14)
#define F_M16 (&lv_font_montserrat_16)
#define F_M20 (&lv_font_montserrat_20)
#define F_M24 (&lv_font_montserrat_24)
#define BULLET "\xE2\x80\xA2"

// ---------------------------------------------------------------- helpers (ui_common.cpp)
int art_scale(const lv_img_dsc_t *src, int nominal);           // central zoom policy (see ui_common.cpp)
const lv_img_dsc_t *sx(const lv_img_dsc_t *src, int scale);   // spr_get(): native sprite or cached resample
const lv_img_dsc_t *sz(const lv_img_dsc_t *src, int w, int h); // cached resample to an exact size
lv_obj_t *mk_box(lv_obj_t *parent);                              // unstyled, non-clickable obj
lv_obj_t *mk_img(lv_obj_t *parent, const lv_img_dsc_t *src, int scale, int cx, int cy);
void set_img(lv_obj_t *img, const lv_img_dsc_t *src, int scale);
void tint(lv_obj_t *img, uint32_t col, lv_opa_t opa = LV_OPA_COVER);
lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *f, uint32_t col, const char *txt, int cx, int cy);
lv_obj_t *mk_label_left(lv_obj_t *parent, const lv_font_t *f, uint32_t col, const char *txt, int x, int cy);
lv_obj_t *mk_circle(lv_obj_t *parent, int d, uint32_t fill, int cx, int cy, int bw = 0, uint32_t bcol = C_INK);
lv_obj_t *mk_rect(lv_obj_t *parent, int x, int y, int w, int h, int r, uint32_t fill, int bw = 0, uint32_t bcol = C_INK);
lv_obj_t *mk_pill_btn(lv_obj_t *parent, int cx, int cy, int w, int h, uint32_t fill, const char *txt, uint32_t txtcol,
                      lv_event_cb_t cb, void *ud = nullptr, const lv_font_t *f = F_M20);
lv_obj_t *mk_round_btn(lv_obj_t *parent, int d, int cx, int cy, const lv_img_dsc_t *icon, int scale, lv_event_cb_t cb,
                       void *ud = nullptr, const char *label = nullptr);
lv_obj_t *mk_chip(lv_obj_t *parent, int cy, lv_obj_t **icon, lv_obj_t **label);  // content-sized pill
void chip_set(lv_obj_t *chip, lv_obj_t *icon, lv_obj_t *label, const lv_img_dsc_t *ic, uint32_t col, const char *txt);
lv_obj_t *mk_row(lv_obj_t *parent, int pad = 6);                // flex row, content sized
lv_obj_t *row_img(lv_obj_t *row, const lv_img_dsc_t *src, int scale = 1);
lv_obj_t *row_lbl(lv_obj_t *row, const lv_font_t *f, uint32_t col, const char *txt);
const char *nick();                        // nickname in Title case for copy
void place(lv_obj_t *o, int cx, int cy);   // centre at screen coords (full-screen parent)
void style_disabled(lv_obj_t *b, bool lockBadge);  // opaque muted look + lock badge
void make_pressable(lv_obj_t *o, uint32_t pressedFill);  // PAPER2 + scale 0.94 on press
void shake_obj(lv_obj_t *o, int amp = 6);
void anim_float_fade(lv_obj_t *o, int y0, int dy, uint32_t ms, uint32_t delay, bool del);
void anim_hop(lv_obj_t *o, int dy, uint32_t ms, int count);
void anim_pop(lv_obj_t *o, uint32_t delay);  // zoom 0.6 -> 1.0 overshoot

// change-guarded setters (LVGL invalidates on every style set, even with the same value)
static inline void show(lv_obj_t *o, bool v) {
  if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) == v) { if (v) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
}
static inline void g_opa(lv_obj_t *o, lv_opa_t v) { if (lv_obj_get_style_opa(o, 0) != v) lv_obj_set_style_opa(o, v, 0); }
static inline void g_img_opa(lv_obj_t *o, lv_opa_t v) { if (lv_obj_get_style_img_opa(o, 0) != v) lv_obj_set_style_img_opa(o, v, 0); }
static inline void g_bg_opa(lv_obj_t *o, lv_opa_t v) { if (lv_obj_get_style_bg_opa(o, 0) != v) lv_obj_set_style_bg_opa(o, v, 0); }
static inline void g_text_opa(lv_obj_t *o, lv_opa_t v) { if (lv_obj_get_style_text_opa(o, 0) != v) lv_obj_set_style_text_opa(o, v, 0); }
static inline void g_arc_opa(lv_obj_t *o, lv_opa_t v, lv_style_selector_t s) { if (lv_obj_get_style_arc_opa(o, s) != v) lv_obj_set_style_arc_opa(o, v, s); }
static inline void g_arc_col(lv_obj_t *o, uint32_t c, lv_style_selector_t s) { if (lv_obj_get_style_arc_color(o, s).full != lv_color_hex(c).full) lv_obj_set_style_arc_color(o, lv_color_hex(c), s); }
static inline void g_bg_col(lv_obj_t *o, uint32_t c) { if (lv_obj_get_style_bg_color(o, 0).full != lv_color_hex(c).full) lv_obj_set_style_bg_color(o, lv_color_hex(c), 0); }
static inline void g_border_col(lv_obj_t *o, uint32_t c) { if (lv_obj_get_style_border_color(o, 0).full != lv_color_hex(c).full) lv_obj_set_style_border_color(o, lv_color_hex(c), 0); }
static inline void g_border_w(lv_obj_t *o, lv_coord_t w) { if (lv_obj_get_style_border_width(o, 0) != w) lv_obj_set_style_border_width(o, w, 0); }
static inline void g_text_col(lv_obj_t *o, uint32_t c) { if (lv_obj_get_style_text_color(o, 0).full != lv_color_hex(c).full) lv_obj_set_style_text_color(o, lv_color_hex(c), 0); }
static inline void g_width(lv_obj_t *o, lv_coord_t w) { if (lv_obj_get_style_width(o, 0) != w) lv_obj_set_width(o, w); }
static inline void g_translate_x(lv_obj_t *o, lv_coord_t v) { if (lv_obj_get_style_translate_x(o, 0) != v) lv_obj_set_style_translate_x(o, v, 0); }
static inline void g_translate_y(lv_obj_t *o, lv_coord_t v) { if (lv_obj_get_style_translate_y(o, 0) != v) lv_obj_set_style_translate_y(o, v, 0); }
static inline void set_text(lv_obj_t *l, const char *s) { if (strcmp(lv_label_get_text(l), s)) lv_label_set_text(l, s); }

// Pixel digit string ("12:34") built from dg_* sprites
struct Digits {
  lv_obj_t *cont = nullptr;
  lv_obj_t *ch[8] = {};
  int scale = 2, n = 0;
  char cur[9] = {};
  uint32_t col = C_INK;
  void create(lv_obj_t *parent, int scale, int cx, int cy, uint32_t col, int maxChars = 5);
  void set(const char *s);
  void color(uint32_t c);
  void colon_visible(bool v);
};

// Pixel-art character with pose-set animation (pix.h; DESIGN.md 2.6)
enum PoseSet : uint8_t {
  PS_IDLE, PS_HAPPY, PS_SAD, PS_SLEEP, PS_EAT, PS_EAT_SLOW, PS_STUDY, PS_SICK, PS_BLINK, PS_STATIC, PS_PRIZE, PS_COOK,
  PS_HI, PS_ANGRY, PS_LOVE, PS_TIRED, PS_SULK, PS_RUDE, PS_CHEER,
  PS_SING, PS_GAME, PS_TALK,   // stream poses: hand mic / headset and gamepad / speech bubble (PS_STUDY = the book)
  PS_N
};
uint8_t pose_anim(uint8_t poseSet);  // PS_* -> PA_* (pixart.h)
int pet_px(int nominal, int form = -1);  // art pixel size for a nominal scale: 3 -> x4 grown, x3 little (form -1 = P.form)
struct PetView {
  lv_obj_t *img = nullptr;
  int scale = 3, cx = 233, cy = 222;   // cy = centre of the GROWN sprite; a little one keeps the same feet line
  uint8_t set = PS_IDLE;
  int8_t form = -1;   // -1 = follow P.form
  int8_t night = -1;  // -1 = follow the sky (Home), 0 = day colours, 1 = night colours
  uint8_t staticPose = PS_IDLE;        // PS_STATIC: first frame of this pose set, frozen
  uint32_t t0 = 0;
  int dx = 0, px = 0;
  int16_t holdItem = -1;          // Item held up during PS_PRIZE (-1 none)
  lv_obj_t *hold = nullptr;
  void create(lv_obj_t *parent, int scale, int cx, int cy);
  void set_pose(uint8_t s);
  void restart();                      // replay the current pose set from its first frame
  void update(uint32_t ms);
  void hop(int count = 2, int dy = 12);
};
// Self-animating character image (own timer; night: -1 follow sky, 0 day, 1 night). cy = centre of the grown sprite.
lv_obj_t *mk_pet(lv_obj_t *parent, uint8_t poseSet, int scale, int cx, int cy, int night = 0, int form = -1);
void pet_img_pose(lv_obj_t *petImg, uint8_t poseSet, int night = 0);
void pet_img_form(lv_obj_t *petImg, int nominal, int cx, int cy, int form);   // resize to little / grown
// item held up over the head (child of the character image so it follows hops)
lv_obj_t *pet_hold_add(lv_obj_t *petImg, int scale, const lv_img_dsc_t *item);
void pet_hold_place(lv_obj_t *petImg, lv_obj_t *item, int canvasX, int canvasY);  // centre item on a canvas point
void fmt_count(char *b, size_t n, uint32_t v);   // "12,345"
uint8_t ui_pose_set();               // home-style pose set for the current pet state
uint8_t stream_pose(int type = -1);  // PS_* she streams in (-1 = the running / last stream type)
extern int8_t g_forcePose;           // POSE dev command: a PS_* value (-1 = none)
extern uint32_t g_forceUntil;

// Page dots (global, on the screen layer)
void dots_create(lv_obj_t *scr);
void dots_set(int active, int y, bool onPaper);

// ---------------------------------------------------------------- scenes (ui_scene.cpp)
// Static scene pictures (disc + room or backdrop + cream frame) rendered once to an image (412x412 at 27,27).
enum SceneKind : uint8_t {
  SC_ROOM_DAY, SC_ROOM_DUSK, SC_ROOM_NIGHT,   // Home: living room by day, dusk-tinted in the evening, bedroom at night
  SC_STUDIO, SC_STUDIO_LIVE,                  // her stream room: offline / on air
  SC_PAPER, SC_KITCHEN, SC_SHOP, SC_PLAIN,
  SC_SCREEN, SC_SCREEN_FLAT,                  // stream games: the view inside her monitor (with / without a floor)
  SC_RESULT, SC_N
};
const lv_img_dsc_t *scene_get(SceneKind k);   // cached (tile scenes) or built on demand
lv_obj_t *scene_img(lv_obj_t *parent, SceneKind k);  // image object placed at (27,27)
void scene_swap(lv_obj_t *img, SceneKind from, SceneKind to);  // change a tile's scene (e.g. sky)
int sky_now();                               // 0 day, 1 dusk, 2 night (honours SKY override + lights)
// screen position of a point of a room picture (art pixel x, y of the 112x84 room; top-left of that pixel)
static inline int room_sx(int ax) { return 9 + ax * 4; }
static inline int room_sy(int ay) { return 35 + ay * 4; }
extern int8_t g_skyOverride;                 // -1 auto

// ---------------------------------------------------------------- app UI
enum Tile { TILE_STATS = 0, TILE_HOME = 1, TILE_STUDIO = 2, TILE_STUDY = 3, TILE_SETTINGS = 4 };
void ui_init();
void ui_goto(int tile, bool anim);
int ui_tile();
void ui_tick();
void ui_refresh();
const char *ui_screen_name();
void ui_lock_scroll(bool lock);

// tiles
void home_build(lv_obj_t *tile);
void home_tick(uint32_t ms);
void home_refresh();
enum HomeAct { ACT_NONE, ACT_EAT, ACT_POLISH, ACT_MED, ACT_PET, ACT_REFUSE, ACT_LIGHTS_OFF, ACT_LIGHTS_ON, ACT_HAPPY, ACT_SAD,
               ACT_PRIZE, ACT_COOK, ACT_HI, ACT_ANGRY, ACT_RUDE };
void home_action(uint8_t act, int arg = 0);
void home_feedback(const char *txt, const lv_img_dsc_t *icon, uint32_t col, uint32_t ms = 2500);
bool home_busy();

// STUDIO tile: her stream room (ui_studio.cpp)
void studio_build(lv_obj_t *tile);
void studio_ui_tick(uint32_t ms);
void studio_ui_refresh();
void studio_ui_events(uint32_t petEvents);   // PEV_LIVE / PEV_SUPERCHAT / PEV_GOAL
void studio_enter();                 // the tile is shown: stream-end party and / or waiting raiders
void studio_party();                 // the stream just ended: fans cheer (then a raid, if one is waiting)
void studio_go_live(int type);       // 3-2-1 countdown, then the stream (focus timer) starts
bool studio_shake();                 // a shake while raiders wait welcomes them; true if it was used

void study_build(lv_obj_t *tile);
void study_ui_tick(uint32_t ms);
void study_ui_refresh();
void study_show_next_time();

void stats_build(lv_obj_t *tile);
void stats_refresh();
void stats_tick(uint32_t ms);
void stats_scroll(int dy);

void settings_build(lv_obj_t *tile);
void settings_refresh();
void settings_scroll(int dy);

// overlays (lv_layer_top)
enum OvKind {
  OV_NONE, OV_CARE, OV_FEED, OV_GAMES, OV_GOLIVE, OV_SHOP, OV_KITCHEN, OV_COOKING, OV_AIM, OV_KARAOKE, OV_GACHA, OV_RESULT,
  OV_DONE, OV_GROWUP, OV_ALERT, OV_WELCOME, OV_GOODNIGHT, OV_PUZZLE
};
enum AlertKind { AL_NEGLECT, AL_LEAVES, AL_RESET, AL_SKIP, AL_STOP, AL_POWER, AL_OFF };
OvKind ov_kind();
const char *ov_name();
void ov_close();
void ov_tick(uint32_t ms);
lv_obj_t *ov_begin(OvKind k, lv_opa_t backdrop, bool swipeClose);
lv_obj_t *ov_root();
uint32_t ov_t0();
void ov_hub_reason(const char *txt);
void ov_open_care();
void ov_open_feed();
void ov_open_games();
void ov_open_golive();               // stream type wheel (Studio "Go live")
void ov_open_shop();
void ov_open_kitchen();
void ov_open_cooking(int recipe, bool burnt);
void ov_open_game(int which);        // 0 aim (OV_AIM), 1 karaoke (OV_KARAOKE), 2 gacha (OV_GACHA), 3 blob pop (OV_PUZZLE)
void ov_game_end_now(int score);
void ov_open_result(int game, int n, bool apply);
void ov_games_tick(uint32_t ms);
void ov_shop_tick(uint32_t ms);
void ov_shop_refresh();               // coins changed while the shop is open
void ov_open_growup(bool apply);
void ov_open_alert(AlertKind k);
void ov_open_done(bool demo);
void ov_open_welcome();
void ov_open_goodnight(bool off);   // short bedtime card before deep sleep / power off
