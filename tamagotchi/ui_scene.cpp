// Static storybook scenes (DESIGN.md 2.6): built from big LVGL circles once, snapshotted into a plain RGB565
// image (412x412 incl. the cream frame ring), so pages and swipes only blit pixels.
#include "ui.h"
#include "pet.h"
#include "hw.h"
#include "snap.h"

static lv_img_dsc_t *cache[SC_N];
static uint8_t refs[SC_N];
int8_t g_skyOverride = -1;

static bool persistent(SceneKind k) {
  return k == SC_MEADOW_DAY || k == SC_MEADOW_DUSK || k == SC_MEADOW_NIGHT || k == SC_FIELD || k == SC_PAPER;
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
static void sprite(lv_obj_t *disc, const lv_img_dsc_t *s, int scale, int cx, int cy) {
  lv_obj_t *i = lv_img_create(disc);
  const lv_img_dsc_t *d = sx(s, scale);
  lv_img_set_src(i, d);
  lv_obj_set_pos(i, cx - d->header.w / 2 - 35, cy - d->header.h / 2 - 35);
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

// Home rooms (pixel art by studiespixelart, pixart.h): living room by day, bedroom at night. The 112x84 picture is
// drawn x4 with its top on the disc's top edge; the strip below it repeats the last floor row.
static lv_img_dsc_t *roomTmp = nullptr;
static void room(lv_obj_t *d, int sky) {
  roomTmp = pix_room_img(sky == 2, 4, 396, 396, 0);
  if (!roomTmp) return;
  lv_obj_t *i = lv_img_create(d);
  lv_img_set_src(i, roomTmp);
  lv_obj_set_pos(i, 0, 0);
  if (sky == 1) {   // dusk: warm evening light over the living room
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
  uint32_t fill = C_SKY;
  switch (k) {
    case SC_MEADOW_DAY: room(d, 0); break;
    case SC_MEADOW_DUSK: room(d, 1); break;
    case SC_MEADOW_NIGHT: fill = C_SKY_NIGHT; room(d, 2); break;
    case SC_FIELD: circ(d, 233, 610, 460, C_HILL); break;
    case SC_FIELD_NIGHT: fill = C_SKY_NIGHT; circ(d, 233, 610, 460, C_NHILL); break;
    case SC_PAPER: fill = C_PAPER; break;
    case SC_KITCHEN:
      fill = C_PAPER;
      for (int r = 0; r < 4; r++)
        for (int c = 0; c < 16; c++)
          if ((r + c) % 2 == 0) rect(d, c * 30, 300 + r * 30, 30, 30, C_TABLECLOTH);
      rect(d, 0, 298, 466, 4, C_INK);
      break;
    case SC_SHOP: fill = C_PAPER2; break;
    case SC_MARKET_SELL:
    case SC_MARKET_BUY: {
      fill = C_PAPER2;
      uint32_t c = k == SC_MARKET_SELL ? C_RED : C_BLUE;
      rect(d, 0, 0, 466, 112, c);
      for (int i = 1; i < 8; i += 2) rect(d, 20 + i * 54, 0, 27, 112, C_PAPER);
      for (int i = 0; i < 9; i++) circ(d, 20 + i * 54 + 19, 112, 16, i % 2 == 0 ? c : C_PAPER, 0);
      rect(d, 0, 109, 466, 4, C_INK);
      break;
    }
    case SC_GAME_CATCH: circ(d, 233, 800, 440, C_HILL); break;
    case SC_GAME_PULL: circ(d, 233, 740, 440, C_HILL); circ(d, 233, 520, 150, C_SOIL); break;
    case SC_GAME_SHAKE: circ(d, 233, 790, 440, C_HILL); break;
    case SC_DONE: circ(d, 233, 765, 440, C_HILL); break;
    case SC_GROWUP: wedges(d, 12, 15, 7, 0xC9ECFC); circ(d, 233, 765, 440, C_HILL); break;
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

// swap a meadow image to another sky; frees the previous meadow if unused
void scene_swap(lv_obj_t *img, SceneKind from, SceneKind to) {
  if (from == to) return;
  lv_img_set_src(img, scene_get(to));
  refs[to]++;
  if (refs[from]) refs[from]--;
  if (!refs[from] && cache[from]) { snap_free(cache[from]); cache[from] = nullptr; }
  lv_obj_remove_event_cb(img, img_deleted);
  lv_obj_add_event_cb(img, img_deleted, LV_EVENT_DELETE, (void *)(intptr_t)to);
}

