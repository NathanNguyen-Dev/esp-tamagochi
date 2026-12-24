// UI for the 320x240 CYD: 5 pages (Stats / Home / Studio / Study / Settings) behind a bottom tab bar,
// plus full-screen overlays on lv_layer_top(). Game rules live unchanged in pet.cpp / study.cpp.
#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include "sprites.h"
#include "pix.h"
#include "hw.h"

// ---------------------------------------------------------------- palette (same as the original)
#define C_BG 0x000000
#define C_INK 0x2A1E1B
#define C_PAPER 0xFFF4DE
#define C_PAPER2 0xF3E3C3
#define C_PAPER3 0xE6D2AC
#define C_DIM 0x7A6A5E
#define C_MUTE 0xA89A8C
#define C_NAVY 0x1B2452       // "inside her monitor" backdrop of the stream games
#define C_NAVY2 0x26315F
#define C_LILAC 0xB58CC3      // her room's wall colour
#define C_RED 0xE8473E
#define C_GREEN 0x6CC24A
#define C_BLUE 0x2F6FD6
#define C_YELLOW 0xFFD23F
#define C_ORANGE 0xF58A2A
#define C_PINK 0xFF5D7A
#define C_SHINE 0x7CCBF2
#define C_TRACK 0x3A302B
#define C_COIN_TXT 0x9A6A08
#define C_SLEEPTXT 0x5A5F86
#define COL(h) lv_color_hex(h)

#define F_M12 (&lv_font_montserrat_12)
#define F_M14 (&lv_font_montserrat_14)
#define F_M16 (&lv_font_montserrat_16)
#define F_M20 (&lv_font_montserrat_20)
#define F_M24 (&lv_font_montserrat_24)
#define F_M32 (&lv_font_montserrat_32)
#define BULLET "\xE2\x80\xA2"

#define PAGE_H 204   // page area above the tab bar
#define NAV_H 36

// ---------------------------------------------------------------- helpers (ui_common.cpp)
lv_obj_t *mk_box(lv_obj_t *parent);
lv_obj_t *mk_img(lv_obj_t *parent, const lv_img_dsc_t *src, int cx, int cy);
void glyph_ink(lv_obj_t *img);                          // recolour a white g_* glyph to INK
void img_set(lv_obj_t *img, const lv_img_dsc_t *src);   // change source, keep the centre
lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *f, uint32_t col, const char *txt, int cx, int cy, int w = 300);
lv_obj_t *mk_label_left(lv_obj_t *parent, const lv_font_t *f, uint32_t col, const char *txt, int x, int cy);
lv_obj_t *mk_rect(lv_obj_t *parent, int x, int y, int w, int h, int r, uint32_t fill, int bw = 0, uint32_t bcol = C_INK);
lv_obj_t *mk_circle(lv_obj_t *parent, int d, uint32_t fill, int cx, int cy, int bw = 0, uint32_t bcol = C_INK);
lv_obj_t *mk_btn(lv_obj_t *parent, int x, int y, int w, int h, uint32_t fill, const char *txt, uint32_t txtcol,
                 lv_event_cb_t cb, void *ud = nullptr, const lv_font_t *f = F_M16);
lv_obj_t *mk_icon_btn(lv_obj_t *parent, int cx, int cy, int d, uint32_t fill, const lv_img_dsc_t *icon, lv_event_cb_t cb,
                      void *ud = nullptr);
lv_obj_t *mk_bar(lv_obj_t *parent, int x, int y, int w, int h, uint32_t col);
void bar_set(lv_obj_t *bar, int v, uint32_t col);
lv_obj_t *mk_row(lv_obj_t *parent, int pad = 4);          // flex row, content sized
lv_obj_t *row_img(lv_obj_t *row, const lv_img_dsc_t *src);
lv_obj_t *row_lbl(lv_obj_t *row, const lv_font_t *f, uint32_t col, const char *txt);
void make_pressable(lv_obj_t *o);
void shake_obj(lv_obj_t *o, int amp = 5);
void anim_float_fade(lv_obj_t *o, int dy, uint32_t ms, uint32_t delay, bool del);
void anim_hop(lv_obj_t *o, int dy, uint32_t ms, int count);
const char *nick();
uint32_t ud_int(lv_event_t *e);

static inline void show(lv_obj_t *o, bool v) {
  if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) == v) { if (v) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
}
static inline void set_text(lv_obj_t *l, const char *s) { if (strcmp(lv_label_get_text(l), s)) lv_label_set_text(l, s); }
static inline void g_text_col(lv_obj_t *o, uint32_t c) {
  if (lv_obj_get_style_text_color(o, 0).full != lv_color_hex(c).full) lv_obj_set_style_text_color(o, lv_color_hex(c), 0);
}
static inline void g_bg_col(lv_obj_t *o, uint32_t c) {
  if (lv_obj_get_style_bg_color(o, 0).full != lv_color_hex(c).full) lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
}
static inline void g_border_col(lv_obj_t *o, uint32_t c) {
  if (lv_obj_get_style_border_color(o, 0).full != lv_color_hex(c).full) lv_obj_set_style_border_color(o, lv_color_hex(c), 0);
}
static inline void g_opa(lv_obj_t *o, lv_opa_t v) { if (lv_obj_get_style_opa(o, 0) != v) lv_obj_set_style_opa(o, v, 0); }

// The pixel-art character (pix.h): a pose set picks one of her animations
enum PoseSet : uint8_t {
  PS_IDLE, PS_HAPPY, PS_SAD, PS_SLEEP, PS_EAT, PS_STUDY, PS_SICK, PS_STATIC, PS_PRIZE, PS_COOK, PS_PAUSED,
  PS_HI, PS_ANGRY, PS_TIRED, PS_RUDE, PS_CHEER, PS_CHEW,
  PS_SING, PS_GAME, PS_TALK   // stream poses: hand mic / headset and gamepad / speech bubble (PS_STUDY = the book)
};
uint8_t pose_anim(uint8_t poseSet);         // -> PA_* animation
// The art has one character: "little" (form 0) is drawn one art-pixel size smaller than "grown".
int pet_px(int nominal, int form = -1);     // nominal 2 -> x2 little / x3 grown
struct PetView {
  lv_obj_t *img = nullptr, *hold = nullptr;
  uint8_t set = PS_IDLE;
  int8_t form = -1;     // -1 = follow P.form
  int8_t night = -1;    // -1 = follow the sky, 0 day art, 1 night art
  int16_t holdItem = -1;   // Item held at her chest while eating, or over her head during PS_PRIZE (-1 none)
  uint32_t t0 = 0;
  int nominal = 2, cx = 0, feetY = 0, px = 0;
  void create(lv_obj_t *parent, int cx, int feetY, int nominal = 2);   // feet stand on feetY
  void set_pose(uint8_t s, int16_t item = -1);
  void restart() { t0 = millis(); }
  void update(uint32_t ms);
  void hop(int count = 2, int dy = 8);
};
// self-animating character for overlays: exact pixel `scale`, feet on feetY
lv_obj_t *mk_pet(lv_obj_t *parent, uint8_t poseSet, int scale, int cx, int feetY, int night = 0);
void pet_img_pose(lv_obj_t *petImg, uint8_t poseSet, int night = 0);
void pet_img_place(lv_obj_t *petImg, int scale, int cx, int feetY);            // resize + stand on feetY
lv_obj_t *pet_hold_add(lv_obj_t *petImg, const lv_img_dsc_t *item, int canvasX, int canvasY);   // item centred on a canvas point
void pet_hold_place(lv_obj_t *petImg, lv_obj_t *item, int canvasX, int canvasY);
uint8_t ui_pose_set();                // home-style pose set for the current pet state
uint8_t stream_pose(int type = -1);   // PS_* she streams in (-1 = the running / last stream type)
// page position of a point of a room picture (art pixel x, y of the 112x84 room; top-left of that pixel):
// pixroom.[ch] hold the rooms x3, minus 8 px on the left and 44 px at the top (tools/gen_pixel.py)
static inline int room_sx(int ax) { return ax * 3 - 8; }
static inline int room_sy(int ay) { return ay * 3 - 44; }

// ---------------------------------------------------------------- navigation (ui_main.cpp)
enum Tile { TILE_STATS = 0, TILE_HOME = 1, TILE_STUDIO = 2, TILE_STUDY = 3, TILE_SETTINGS = 4 };
void ui_init();
void ui_goto(int tile);
int ui_tile();
void ui_tick();
void ui_refresh();
int sky_now();                        // 0 day, 1 dusk, 2 night

// pages
void home_build(lv_obj_t *page);
void home_tick(uint32_t ms);
void home_refresh();
enum HomeAct { ACT_NONE, ACT_EAT, ACT_POLISH, ACT_MED, ACT_PET, ACT_LIGHTS_OFF, ACT_LIGHTS_ON, ACT_HAPPY, ACT_SAD,
               ACT_PRIZE, ACT_COOK, ACT_HI, ACT_ANGRY, ACT_RUDE, ACT_REFUSE };
void home_action(uint8_t act, int arg = 0);
void home_feedback(const char *txt, const lv_img_dsc_t *icon, uint32_t col, uint32_t ms = 2500);
bool home_busy();

// STUDIO page: her stream room (ui_studio.cpp)
void studio_build(lv_obj_t *page);
void studio_ui_tick(uint32_t ms);
void studio_ui_refresh();
void studio_ui_events(uint32_t petEvents);   // PEV_LIVE / PEV_SUPERCHAT / PEV_GOAL
void studio_enter();                 // the page is shown: stream-end party and / or waiting raiders
void studio_party();                 // the stream just ended: fans cheer (then a raid, if one is waiting)
void studio_go_live(int type);       // 3-2-1 countdown, then the stream (focus timer) starts

void study_build(lv_obj_t *page);
void study_ui_tick(uint32_t ms);
void study_ui_refresh();

void stats_build(lv_obj_t *page);
void stats_refresh();

void settings_build(lv_obj_t *page);
void settings_refresh();

// ---------------------------------------------------------------- overlays (ui_overlays.cpp, ui_games.cpp)
enum OvKind {
  OV_NONE, OV_CARE, OV_FEED, OV_GAMES, OV_GOLIVE, OV_SHOP, OV_KITCHEN, OV_COOKING, OV_AIM, OV_KARAOKE, OV_GACHA, OV_RESULT,
  OV_DONE, OV_GROWUP, OV_ALERT, OV_WELCOME, OV_MSG, OV_PUZZLE
};
enum AlertKind { AL_NEGLECT, AL_LEAVES, AL_RESET, AL_SKIP, AL_STOP };
OvKind ov_kind();
void ov_close();
void ov_tick(uint32_t ms);
lv_obj_t *ov_begin(OvKind k, lv_opa_t backdrop);
lv_obj_t *ov_card(lv_obj_t *root, int w, int h, uint32_t border = C_INK);  // centred PAPER card
void ov_close_btn(lv_obj_t *card);                                         // round x in the card corner
void ov_open_care();
void ov_open_feed();
void ov_open_games();
void ov_open_golive();               // stream type picker (Studio "Go live")
void ov_open_shop();
void ov_open_kitchen();
void ov_open_cooking(int recipe, bool burnt);
void ov_open_game(int which);   // 0 aim (OV_AIM), 1 karaoke (OV_KARAOKE), 2 gacha (OV_GACHA), 3 blob pop (OV_PUZZLE)
void ov_open_result(int game, int n);
void ov_games_tick(uint32_t ms);
void ov_open_growup();
void ov_open_alert(AlertKind k);
void ov_open_done();
void ov_open_welcome();
void ov_open_msg(const char *title, const char *body);
extern bool g_shakeEvent;      // BOOT press, consumed by the Gacha game
