#!/usr/bin/env python3
"""Convert the v3 sprite PNGs (art/png/**, drawn by tools/draw_tuffet.py) into LVGL 8.4 image descriptors.

Output: tamagotchi/sprites.h + tamagotchi/sprites.c   (LV_COLOR_DEPTH 16, LV_COLOR_16_SWAP 0)

Formats (picked per sprite, whichever is smaller):
  * LV_IMG_CF_INDEXED_8BIT : 256 x lv_color32_t palette (B,G,R,A; per-entry alpha) + 1 byte/px.
                             Drawn by LVGL's built-in decoder at zoom 1 (line by line). Used for almost everything.
  * LV_IMG_CF_TRUE_COLOR_ALPHA : RGB565 LE + A8, 3 bytes/px (tiny sprites where a 1 KB palette doesn't pay).

Size contract (DESIGN.md §2.5 / §9): every PNG is drawn at its *largest* use. Each sprite carries a native scale
`ns` (the old nominal integer zoom it already includes). spr_get(src, nominal) returns src itself when
nominal == ns (zoom 1, the normal case) and otherwise a cached, area-averaged TRUE_COLOR_ALPHA copy of size
round(w * nominal / ns) in PSRAM.  Nothing is ever pixel-doubled any more.

Naming: art/png/<group>/<name>.png -> `const lv_img_dsc_t spr_<name>;` (names unchanged since v2).
Also emitted: pose enum + spr_pet[PET_FORM_COUNT][POSE_COUNT], spr_digits[10], spr_all[]/spr_ns[] tables.

Run: ~/.venvs/esp/bin/python tools/gen_sprites.py
"""
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from artlib import PNG, ROOT, manifest  # noqa: E402

OUT_DIR = os.path.join(ROOT, "tamagotchi")
FORMS = ["kit", "bun"]
POSES = ["idle_0", "idle_1", "blink", "happy", "sad", "sleep_0", "sleep_1", "eat_0", "eat_1",
         "study_0", "study_1", "sick", "water", "harvest", "cook"]


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def quantize(im):
    """RGBA -> (palette[256][4] RGBA straight, indices[h*w]). Quantised in premultiplied space."""
    a = np.asarray(im).astype(np.float32)
    al = a[..., 3:4] / 255.0
    pm = a.copy()
    pm[..., :3] = a[..., :3] * al
    pm_img = Image.fromarray(np.clip(pm + 0.5, 0, 255).astype(np.uint8), "RGBA")
    uniq = np.unique(np.asarray(pm_img).reshape(-1, 4), axis=0)
    if len(uniq) <= 256:
        pal = uniq
        lut = {tuple(c): i for i, c in enumerate(pal)}
        idx = np.array([lut[tuple(c)] for c in np.asarray(pm_img).reshape(-1, 4)], dtype=np.uint8)
    else:
        q = pm_img.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
        p = q.getpalette(rawmode="RGBA")
        pal = np.array(p, dtype=np.uint8).reshape(-1, 4)
        idx = np.asarray(q).reshape(-1).astype(np.uint8)
    # un-premultiply palette
    out = []
    for c in pal:
        r, g, b, al_ = [int(v) for v in c]
        if al_ == 0:
            out.append((0, 0, 0, 0))
        else:
            out.append((min(255, round(r * 255 / al_)), min(255, round(g * 255 / al_)), min(255, round(b * 255 / al_)),
                        al_))
    while len(out) < 256:
        out.append((0, 0, 0, 0))
    return out, idx


def encode(im):
    """-> (cf, bytes, max_err) choosing the smaller format."""
    w, h = im.size
    n = w * h
    src = np.asarray(im).astype(np.int32)
    if n + 1024 < 3 * n:
        pal, idx = quantize(im)
        data = bytearray()
        for r, g, b, a in pal:
            data += bytes((b, g, r, a))
        data += idx.tobytes()
        rec = np.array(pal, dtype=np.int32)[idx].reshape(h, w, 4)
        err = np.abs((rec[..., :3] - src[..., :3]) * src[..., 3:4] // 255).max()
        err = max(err, np.abs(rec[..., 3] - src[..., 3]).max())
        return "LV_IMG_CF_INDEXED_8BIT", bytes(data), int(err)
    data = bytearray()
    for r, g, b, a in src.reshape(-1, 4):
        if a == 0:
            data += b"\x00\x00\x00"
        else:
            v = rgb565(int(r), int(g), int(b))
            data += bytes((v & 0xFF, v >> 8, int(a)))
    return "LV_IMG_CF_TRUE_COLOR_ALPHA", bytes(data), 0


RUNTIME_C = r'''
// ------------------------------------------------------------------ runtime helpers
#include <string.h>
#if defined(ESP_PLATFORM)
#include "esp_heap_caps.h"
static void *spr_alloc(size_t n) {
  void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_malloc(n, MALLOC_CAP_8BIT);
}
#else
#include <stdlib.h>
static void *spr_alloc(size_t n) { return malloc(n); }
#endif

int spr_native_scale(const lv_img_dsc_t *src) {
  for (int i = 0; i < SPR_COUNT; i++)
    if (spr_all[i] == src) return spr_ns[i];
  return 1;
}

// straight-alpha RGBA8 of pixel i
static void spr_px(const lv_img_dsc_t *s, int i, int *r, int *g, int *b, int *a) {
  const uint8_t *d = s->data;
  if (s->header.cf == LV_IMG_CF_INDEXED_8BIT) {
    const uint8_t *c = d + 4 * d[1024 + i];
    *b = c[0]; *g = c[1]; *r = c[2]; *a = c[3];
  } else {
    uint16_t v = (uint16_t)(d[3 * i] | (d[3 * i + 1] << 8));
    *r = ((v >> 11) & 31) * 255 / 31; *g = ((v >> 5) & 63) * 255 / 63; *b = (v & 31) * 255 / 31; *a = d[3 * i + 2];
  }
}

const lv_img_dsc_t *spr_resample(const lv_img_dsc_t *src, int W, int H) {
  if (!src || W <= 0 || H <= 0) return src;
  if (W == (int)src->header.w && H == (int)src->header.h) return src;
  const int w = src->header.w, h = src->header.h;
  uint8_t *out = (uint8_t *)spr_alloc((size_t)W * H * 3);
  lv_img_dsc_t *dsc = (lv_img_dsc_t *)spr_alloc(sizeof(lv_img_dsc_t));
  if (!out || !dsc) return src;
  const float fx = (float)w / W, fy = (float)h / H;
  for (int oy = 0; oy < H; oy++) {
    float y0 = oy * fy, y1 = y0 + fy;
    for (int ox = 0; ox < W; ox++) {
      float x0 = ox * fx, x1 = x0 + fx;
      float sr = 0, sg = 0, sb = 0, sa = 0, sw = 0;
      for (int y = (int)y0; y < h && y < y1; y++) {
        float wy = (y + 1 < y1 ? y + 1 : y1) - (y > y0 ? y : y0);
        for (int x = (int)x0; x < w && x < x1; x++) {
          float wx = (x + 1 < x1 ? x + 1 : x1) - (x > x0 ? x : x0);
          int r, g, b, a;
          spr_px(src, y * w + x, &r, &g, &b, &a);
          float k = wx * wy, ka = k * a;
          sr += r * ka; sg += g * ka; sb += b * ka; sa += ka; sw += k;
        }
      }
      uint8_t *o = out + 3 * (oy * W + ox);
      int A = sw > 0 ? (int)(sa / sw + 0.5f) : 0;
      if (A <= 0) { o[0] = o[1] = o[2] = 0; continue; }
      int R = (int)(sr / sa + 0.5f), G = (int)(sg / sa + 0.5f), B = (int)(sb / sa + 0.5f);
      uint16_t v = (uint16_t)(((R & 0xF8) << 8) | ((G & 0xFC) << 3) | (B >> 3));
      o[0] = v & 0xFF; o[1] = v >> 8; o[2] = A > 255 ? 255 : A;
    }
  }
  memset(dsc, 0, sizeof(*dsc));
  dsc->header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
  dsc->header.w = W;
  dsc->header.h = H;
  dsc->data_size = (uint32_t)W * H * 3;
  dsc->data = out;
  return dsc;
}

typedef struct { const lv_img_dsc_t *src; uint8_t nominal; const lv_img_dsc_t *dsc; } spr_cache_t;
static spr_cache_t spr_cache[SPR_CACHE_MAX];
static int spr_cache_n = 0;

const lv_img_dsc_t *spr_get(const lv_img_dsc_t *src, int nominal) {
  if (!src) return src;
  int ns = spr_native_scale(src);
  if (nominal <= 0 || nominal == ns) return src;
  for (int i = 0; i < spr_cache_n; i++)
    if (spr_cache[i].src == src && spr_cache[i].nominal == nominal) return spr_cache[i].dsc;
  if (spr_cache_n >= SPR_CACHE_MAX) return src;
  int W = (src->header.w * nominal + ns / 2) / ns, H = (src->header.h * nominal + ns / 2) / ns;
  const lv_img_dsc_t *d = spr_resample(src, W < 1 ? 1 : W, H < 1 ? 1 : H);
  if (d != src) spr_cache[spr_cache_n++] = (spr_cache_t){src, (uint8_t)nominal, d};
  return d;
}
'''


def main():
    man = manifest()
    names = list(man.keys())
    for f in FORMS:
        for p in POSES:
            assert f"{f}_{p}" in man, f"missing {f}_{p}"
    sprites = []
    for n in names:
        g, ns = man[n]
        im = Image.open(os.path.join(PNG, g, n + ".png")).convert("RGBA")
        cf, data, err = encode(im)
        sprites.append((n, g, ns, im.size, cf, data, err))

    total = sum(len(s[5]) for s in sprites)
    worst = max(sprites, key=lambda s: s[6])
    h = ["// AUTO-GENERATED by tools/gen_sprites.py from art/png (drawn by tools/draw_tuffet.py) -- do not edit.",
         "#pragma once", "#include <lvgl.h>", "", "#ifdef __cplusplus", 'extern "C" {', "#endif", "",
         f"// {len(sprites)} sprites, {total} bytes const flash. v3 storybook art drawn at final resolution.",
         "// Formats: LV_IMG_CF_INDEXED_8BIT (palette w/ alpha) or LV_IMG_CF_TRUE_COLOR_ALPHA (RGB565 LE + A8).",
         "//",
         "// SIZE CONTRACT (DESIGN.md 2.5 / 9): sprites are drawn at ZOOM 1. Each sprite already includes its",
         "// largest nominal scale `ns` (comment after each name). To show a sprite at the old nominal scale s use",
         "// spr_get(src, s): returns src itself when s == ns, otherwise a cached area-averaged TRUE_COLOR_ALPHA copy",
         "// sized round(w*s/ns) x round(h*s/ns) (PSRAM). Never use lv_img_set_zoom/angle on an INDEXED sprite",
         "// (LVGL can't transform it line-by-line); object-level style transform_zoom (layer) is fine.",
         "#define SPR_NATIVE 1",
         "#define SPRITES_NATIVE_RES 1   // ui_common.cpp art_scale() -> 1",
         f"#define SPR_COUNT {len(sprites)}",
         "#define SPR_CACHE_MAX 384"]
    by_dir = {}
    for s in sprites:
        by_dir.setdefault(s[1], []).append(s)
    for d, items in by_dir.items():
        h.append(f"\n// ---- {d}")
        for n, g, ns, (w, hh), cf, data, err in items:
            h.append(f"extern const lv_img_dsc_t spr_{n};  // {w}x{hh} ns={ns}")
    h += ["", "typedef enum {"] + [f"  PET_FORM_{f.upper()}," for f in FORMS] + ["  PET_FORM_COUNT", "} pet_form_t;", ""]
    h += ["typedef enum {"] + [f"  POSE_{p.upper()}," for p in POSES] + ["  POSE_COUNT", "} pet_pose_t;", ""]
    anchors = {}
    with open(os.path.join(PNG, "anchors.txt")) as f:
        for line in f:
            if line.strip() and not line.startswith("#"):
                kind, fm, x, y = line.split()
                anchors[(kind, fm)] = (int(x), int(y))
    h += ["// Item overlays (v4): POSE_HARVEST and POSE_EAT_0/1 show EMPTY paws. Draw the real it_* sprite on top,",
          "// centred at the anchor (native px from the pet sprite's top-left; multiply by nominal/3, e.g. pet at x2 ->",
          "// x 2/3).  harvest: item at the pet's nominal scale.  eat: item at (pet nominal - 1), it sits under the mouth.",
          "extern const int16_t spr_pet_hold[PET_FORM_COUNT][2];      // harvest",
          "extern const int16_t spr_pet_eat_hold[PET_FORM_COUNT][2];  // eat_0 / eat_1", ""]
    h += ["// spr_pet[form][pose]  (all 180x192, ns=3: zoom 1 on Home, spr_get(.., 2) -> 120x128 elsewhere)",
          "extern const lv_img_dsc_t *const spr_pet[PET_FORM_COUNT][POSE_COUNT];",
          "// digits 0-9 (36x54, ns=3, white, recolourable) and colon (12x54)",
          "extern const lv_img_dsc_t *const spr_digits[10];",
          "// every sprite + its native scale (same order)",
          "extern const lv_img_dsc_t *const spr_all[SPR_COUNT];",
          "extern const uint8_t spr_ns[SPR_COUNT];", "",
          "int spr_native_scale(const lv_img_dsc_t *src);",
          "// sprite at old nominal integer scale (== ns -> src itself, zoom 1)",
          "const lv_img_dsc_t *spr_get(const lv_img_dsc_t *src, int nominal);",
          "// uncached area-average resample to any size (TRUE_COLOR_ALPHA, heap/PSRAM; caller keeps it)",
          "const lv_img_dsc_t *spr_resample(const lv_img_dsc_t *src, int w, int h);", "",
          "#ifdef __cplusplus", "}", "#endif", ""]

    c = ["// AUTO-GENERATED by tools/gen_sprites.py from art/png -- do not edit by hand.",
         '#include "sprites.h"', "",
         "#if LV_COLOR_DEPTH != 16 || LV_COLOR_16_SWAP != 0",
         '#error "sprites.c expects LV_COLOR_DEPTH 16 and LV_COLOR_16_SWAP 0 (re-generate otherwise)"',
         "#endif", "",
         "#ifndef LV_ATTRIBUTE_MEM_ALIGN", "#define LV_ATTRIBUTE_MEM_ALIGN", "#endif",
         "#ifndef LV_ATTRIBUTE_LARGE_CONST", "#define LV_ATTRIBUTE_LARGE_CONST", "#endif", ""]
    for n, g, ns, (w, hh), cf, data, err in sprites:
        c.append(f"// {g}/{n}.png  {w}x{hh} ns={ns}")
        c.append(f"static LV_ATTRIBUTE_MEM_ALIGN LV_ATTRIBUTE_LARGE_CONST const uint8_t spr_{n}_map[] = {{")
        for i in range(0, len(data), 32):
            c.append("  " + ",".join(f"0x{b:02x}" for b in data[i:i + 32]) + ",")
        c.append("};")
        c.append(f"const lv_img_dsc_t spr_{n} = {{")
        c.append(f"  .header.cf = {cf},")
        c.append("  .header.always_zero = 0,")
        c.append("  .header.reserved = 0,")
        c.append(f"  .header.w = {w},")
        c.append(f"  .header.h = {hh},")
        c.append(f"  .data_size = {len(data)},")
        c.append(f"  .data = spr_{n}_map,")
        c.append("};")
        c.append("")
    c.append("const lv_img_dsc_t *const spr_pet[PET_FORM_COUNT][POSE_COUNT] = {")
    for f in FORMS:
        c.append("  {" + ", ".join(f"&spr_{f}_{p}" for p in POSES) + "},")
    c.append("};")
    for sym, kind in (("spr_pet_hold", "hold"), ("spr_pet_eat_hold", "eat")):
        c.append(f"const int16_t {sym}[PET_FORM_COUNT][2] = {{" +
                 ", ".join(f"{{{anchors[(kind, f)][0]}, {anchors[(kind, f)][1]}}}" for f in FORMS) + "};")
    c.append("const lv_img_dsc_t *const spr_digits[10] = {" + ", ".join(f"&spr_dg_{i}" for i in range(10)) + "};")
    c.append("const lv_img_dsc_t *const spr_all[SPR_COUNT] = {")
    for i in range(0, len(sprites), 6):
        c.append("  " + " ".join(f"&spr_{s[0]}," for s in sprites[i:i + 6]))
    c.append("};")
    c.append("const uint8_t spr_ns[SPR_COUNT] = {" + ",".join(str(s[2]) for s in sprites) + "};")
    c.append(RUNTIME_C)
    with open(os.path.join(OUT_DIR, "sprites.h"), "w") as f:
        f.write("\n".join(h))
    with open(os.path.join(OUT_DIR, "sprites.c"), "w") as f:
        f.write("\n".join(c))
    nidx = sum(1 for s in sprites if s[4].endswith("INDEXED_8BIT"))
    print(f"{len(sprites)} sprites ({nidx} indexed), {total} bytes ({total / 1024:.0f} KB) -> tamagotchi/sprites.[ch]; "
          f"worst quantisation error {worst[6]} ({worst[0]})")


if __name__ == "__main__":
    main()
