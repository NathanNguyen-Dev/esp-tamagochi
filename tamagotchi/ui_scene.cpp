// Static scenes: the pixel-art rooms and a few flat backdrops, built once and snapshotted into a plain RGB565
// image (412x412 incl. the cream frame ring), so pages and swipes only blit pixels.
#include "ui.h"
#include "pet.h"
#include "hw.h"
#include "snap.h"

static lv_img_dsc_t *cache[SC_N];
static uint8_t refs[SC_N];
int8_t g_skyOverride = -1;

static bool persistent(SceneKind k) {
  return k == SC_ROOM_DAY || k == SC_ROOM_DUSK || k == SC_ROOM_NIGHT || k == SC_STUDIO || k == SC_STUDIO_LIVE || k == SC_PAPER;
}

int sky_now() {
  if (g_skyOverride >= 0) return g_skyOverride;
  if (P.lightsOff) return 2;
  int h = hw_hour(now_s());
  if (h >= 17 && h < 20) return 1;
  if (h >= 20 || h < 6) return 2;
  return 0;
}

// circle given in screen coords, created inside the disc (disc origin = screen 35,35)
static lv_obj_t *circ(lv_obj_t *disc, int cx, int cy, int r, uint32_t fill, int bw = 3) {
  lv_obj_t *o = mk_box(disc);
  lv_obj_set_size(o, 2 * r, 2 * r);
  lv_obj_set_pos(o, cx - r - 35, cy - r - 35);
  lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(o, COL(fill), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  if (bw) {
    lv_obj_set_style_border_width(o, bw, 0);
    lv_obj_set_style_border_color(o, COL(C_INK), 0);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
  }
  return o;
}
static lv_obj_t *rect(lv_obj_t *disc, int x, int y, int w, int h, uint32_t fill) {
  return mk_rect(disc, x - 35, y - 35, w, h, 0, fill);
}
static void wedges(lv_obj_t *disc, int n, float offset, float half, uint32_t col) {
  for (int i = 0; i < n; i++) {
    lv_obj_t *a = lv_arc_create(disc);
    lv_obj_remove_style_all(a);
    lv_obj_set_size(a, 396, 396);
    lv_obj_set_pos(a, 0, 0);
    float c = i * 360.0f / n + offset;
    lv_arc_set_bg_angles(a, (int)(c - half + 360) % 360, (int)(c + half + 360) % 360);
    lv_obj_set_style_arc_width(a, 198, LV_PART_MAIN);
    lv_obj_set_style_arc_color(a, COL(col), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_MAIN);
  }
}

// Rooms (pixart.h): the artist's living room and bedroom for Home, and the stream room (tools/gen_stream_room.py).
// The 112x84 picture is drawn x4 with its top on the disc's top edge (room_sx / room_sy in ui.h give the screen
// position of an art pixel); the strip below it repeats the last floor row.
static lv_img_dsc_t *roomTmp = nullptr;
static void room(lv_obj_t *d, int which, bool dusk = false) {
  roomTmp = pix_room_img(which, 4, 396, 396, 0);
  if (!roomTmp) return;
  lv_obj_t *i = lv_img_create(d);
  lv_img_set_src(i, roomTmp);
  lv_obj_set_pos(i, 0, 0);
  if (dusk) {   // warm evening light over the living room
    lv_obj_t *o = mk_rect(d, 0, 0, 396, 396, 0, 0xF58A2A);
    lv_obj_set_style_bg_opa(o, 56, 0);
  }
}

static lv_img_dsc_t *build(SceneKind k) {
  uint32_t t0 = millis();
  lv_obj_t *root = mk_box(lv_scr_act());
  lv_obj_set_size(root, 412, 412);
  lv_obj_set_pos(root, 27, 27);
  lv_obj_set_style_bg_color(root, COL(0), 0);
  lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
  lv_obj_t *d = mk_box(root);
  lv_obj_set_size(d, 396, 396);
  lv_obj_set_pos(d, 8, 8);
  lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_clip_corner(d, true, 0);
  lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
  uint32_t fill = C_PAPER;
  switch (k) {
    case SC_ROOM_DAY: room(d, PIX_ROOM_LIVING); break;
    case SC_ROOM_DUSK: room(d, PIX_ROOM_LIVING, true); break;
    case SC_ROOM_NIGHT: room(d, PIX_ROOM_BEDROOM); break;
    case SC_STUDIO: room(d, PIX_ROOM_STUDIO); break;
    case SC_STUDIO_LIVE: room(d, PIX_ROOM_STUDIO_LIVE); break;
    case SC_PAPER: break;
    case SC_PLAIN: fill = C_PAPER2; break;
    case SC_KITCHEN:
      for (int r = 0; r < 4; r++)
        for (int c = 0; c < 16; c++)
          if ((r + c) % 2 == 0) rect(d, c * 30, 300 + r * 30, 30, 30, C_TABLECLOTH);
      rect(d, 0, 298, 466, 4, C_INK);
      break;
    case SC_SHOP:   // a shop counter in her room's colours
      fill = C_PAPER2;
      rect(d, 0, 0, 466, 112, C_LILAC);
      for (int i = 0; i < 9; i++) circ(d, 20 + i * 54 + 19, 112, 16, i % 2 == 0 ? C_LILAC : C_PAPER, 0);
      rect(d, 0, 109, 466, 4, C_INK);
      break;
    case SC_SCREEN:   // inside her monitor: navy with faint scan bands and a floor line (the stream games)
      fill = C_NAVY;
      for (int y = 60; y < 440; y += 40) rect(d, 0, y, 466, 2, C_NAVY2);
      rect(d, 0, 372, 466, 60, C_NAVY2);
      rect(d, 0, 370, 466, 3, 0x52CCFB);
      break;
    case SC_SCREEN_FLAT:
      fill = C_NAVY;
      for (int y = 60; y < 440; y += 40) rect(d, 0, y, 466, 2, C_NAVY2);
      break;
    case SC_RESULT: fill = C_YELLOW; wedges(d, 12, 0, 6, 0xFFE27A); break;
    default: break;
  }
  lv_obj_set_style_bg_color(d, COL(fill), 0);
  lv_obj_t *fr = mk_box(root);
  lv_obj_set_size(fr, 408, 408);
  lv_obj_set_pos(fr, 2, 2);
  lv_obj_set_style_radius(fr, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(fr, 6, 0);
  lv_obj_set_style_border_color(fr, COL(C_PAPER), 0);
  lv_obj_set_style_border_opa(fr, LV_OPA_COVER, 0);
  lv_obj_update_layout(root);
  lv_img_dsc_t *snap = snap_take(root, LV_IMG_CF_TRUE_COLOR);
  lv_obj_del(root);
  if (roomTmp) { pix_free_img(roomTmp); roomTmp = nullptr; }
  (void)t0;
  return snap;
}

const lv_img_dsc_t *scene_get(SceneKind k) {
  if (!cache[k]) cache[k] = build(k);
  return cache[k];
}

static void img_deleted(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  if (refs[k]) refs[k]--;
  if (!refs[k] && !persistent((SceneKind)k) && cache[k]) {
    snap_free(cache[k]);
    cache[k] = nullptr;
  }
}

static lv_obj_t *allScenes[16];
static int nScenes = 0;
void scene_debug_hide(bool h) { for (int i = 0; i < nScenes; i++) show(allScenes[i], !h); }

lv_obj_t *scene_img(lv_obj_t *parent, SceneKind k) {
  lv_obj_t *i = lv_img_create(parent);
  if (nScenes < 16 && persistent(k)) allScenes[nScenes++] = i;
  lv_img_set_src(i, scene_get(k));
  lv_obj_set_pos(i, 27, 27);
  lv_obj_clear_flag(i, LV_OBJ_FLAG_CLICKABLE);
  refs[k]++;
  lv_obj_add_event_cb(i, img_deleted, LV_EVENT_DELETE, (void *)(intptr_t)k);
  return i;
}

// swap a tile's scene for another (Home sky, Studio on air); frees the previous one if unused
void scene_swap(lv_obj_t *img, SceneKind from, SceneKind to) {
  if (from == to) return;
  lv_img_set_src(img, scene_get(to));
  refs[to]++;
  if (refs[from]) refs[from]--;
  if (!refs[from] && cache[from]) { snap_free(cache[from]); cache[from] = nullptr; }
  lv_obj_remove_event_cb(img, img_deleted);
  lv_obj_add_event_cb(img, img_deleted, LV_EVENT_DELETE, (void *)(intptr_t)to);
}

