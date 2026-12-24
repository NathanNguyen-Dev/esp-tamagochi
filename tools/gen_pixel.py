#!/usr/bin/env python3
"""Pixel-art character, rooms and foods (art/pixel/**, drawn by studiespixelart) -> firmware data.

Input
  art/pixel/day/*.gif, art/pixel/night/*.gif   64x64 character animations (idle hi eat angry love tired sulk rude,
                                               night also has sleep)
  art/pixel/bg/living_room.png, bedroom.png    112x84 rooms (day / night)
  art/pixel/bg/stream_room*.png                her stream room, offline / on air (drawn by tools/gen_stream_room.py,
                                               which this script runs first)
  art/pixel/food/*.png                         24x24 foods

Output
  <fw>/pixart.h + <fw>/pixart.c   for fw in tamagotchi, cyd_tamagotchi (same data: everything stays at native
                                  resolution and is pixel-doubled by pix.cpp at run time)
  art/png/item/it_<food>.png      the foods as ordinary sprites (native 24 px, ns 1) + art/png/manifest.txt lines,
                                  so tools/gen_sprites.py / gen_sprites_cyd.py pick them up
  art/preview/pixel_anims.png     contact sheet of every animation (source + derived)

Derived animations (not drawn by the artist, composed here from her frames):
  chew    eat[14:]              cheer   eat[9:14] (arms up)
  study   idle + a book prop    sing    idle + a hand mic
  game    idle + headphone cups, a boom mic and a gamepad
  talk    idle + a speech bubble with moving dots
  sick    tired with a pale green face
  sleep (day)  the night sleep frames recoloured with the night->day colour map learned from the paired frames

Run: ~/.venvs/esp/bin/python tools/gen_pixel.py   (then gen_sprites.py and gen_sprites_cyd.py)
"""
import os
import sys
from collections import Counter

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_stream_room  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PIX = os.path.join(ROOT, "art", "pixel")
PNG = os.path.join(ROOT, "art", "png")
OUT_DIRS = [os.path.join(ROOT, "tamagotchi"), os.path.join(ROOT, "cyd_tamagotchi")]
CANVAS = 64
TODS = ["day", "night"]
ROOMS = ["living_room", "bedroom", "stream_room", "stream_room_live"]   # order = PIX_ROOM_* in pixart.h

# name -> loop_from (frame index the animation returns to after its last frame)
ANIMS = [("idle", 0), ("hi", 2), ("eat", 14), ("chew", 0), ("cheer", 0), ("angry", 5), ("love", 2), ("tired", 0),
         ("sulk", 8), ("rude", 10), ("sleep", 0), ("study", 0), ("sing", 0), ("game", 0), ("talk", 0), ("sick", 0)]

# foods: file -> sprite name
FOODS = [("cupcake", "cupcake"), ("berry_cupcake", "berrycup"), ("cream_roll", "roll"), ("choc_cake", "choccake"),
         ("blueberry_cake", "bluecake"), ("tiramisu", "tiramisu"), ("beef", "beef")]

# ---------------------------------------------------------------- props (ASCII, '.' = transparent)
PROP_PAL = {
    "W": (0xFF, 0xFF, 0xFF),  # sticker outline (same white as the character's)
    "K": (0x21, 0x23, 0x34),  # ink
    "R": (0xBA, 0x5C, 0x5C),  # book cover
    "r": (0x8E, 0x3F, 0x46),  # book cover shade
    "P": (0xFF, 0xF1, 0xF3),  # page / hand
    "g": (0xC9, 0xB8, 0xBC),  # page line
    "S": (0xB9, 0xB4, 0xC6),  # mic / gamepad metal
    "s": (0x7C, 0x76, 0x8C),  # metal shade
    "M": (0x5A, 0xC1, 0x8D),  # mint (her right eye): headphone cups, a button
    "m": (0x35, 0x8A, 0x66),  # mint shade
    "E": (0xE8, 0x47, 0x3E),  # red button / tally light
}
BOOK = (22, 35, [   # x, y of the top-left on the 64x64 canvas
    ".WWWWWWWWWWWWWWWWW.",
    "WKKKKKKKKKKKKKKKKKW",
    "WKRRRRRRRKRRRRRRRKW",
    "WKRPPPPPRKRPPPPPRKW",
    "WKRPggPPRKRPPggPRKW",
    "WKRPPPPPRKRPPPPPRKW",
    "WKRPggPPRKRPPggPRKW",
    "WKRPPPPPRKRPPPPPRKW",
    "WKrrrrrrrKrrrrrrrKW",
    "WKKKKKKKKKKKKKKKKKW",
    ".WWWWWWWWWWWWWWWWW.",
])
MIC = (29, 32, [     # hand mic held under her chin
    ".KKK.",
    "KSSSK",
    "KSsSK",
    "KsssK",
    ".KKK.",
    "..K..",
    "..K..",
])
CUP_L = (19, 24, [   # headphone cups sit on the ends of her black hairband, so together they read as a headset
    ".KKK.",
    "KMMMK",
    "KMMMK",
    "KMmMK",
    "KMmMK",
    "KmmmK",
    ".KKK.",
])
CUP_R = (40, 26, [
    ".KKK.",
    "KMMMK",
    "KMmMK",
    "KMmMK",
    "KmmmK",
    ".KKK.",
])
BOOM = (22, 31, [    # boom mic from the left cup to her mouth
    "K....",
    ".K...",
    "..KKK",
    "...KE",
])
PAD = (25, 37, [     # gamepad in both hands
    "..KKKKKKKKKK..",
    ".KSSSSSSSSSSK.",
    "KSSKSSSSSSESSK",
    "KSKKKSSSSSSMSK",
    "KSSKSSKKSSSSSK",
    "KSSSSK..KSSSSK",
    ".KKKK....KKKK.",
])
BUBBLE = (2, 9, [    # speech bubble, tail towards her; 1-3 are the dots that light up in turn
    "..KKKKKKKKKK..",
    ".KPPPPPPPPPPK.",
    "KPPPPPPPPPPPPK",
    "KPP11P22P33PPK",
    "KPP11P22P33PPK",
    "KPPPPPPPPPPPPK",
    ".KPPPPPPPPPPK.",
    "..KKKKKKPPKK..",
    "........KPPK..",
    ".........KPK..",
    "..........K...",
])


def load_frames(path):
    im = Image.open(path)
    out = []
    for i in range(im.n_frames):
        im.seek(i)
        out.append((im.convert("RGBA").copy(), int(im.info.get("duration", 100))))
    return out


def night_tint(c):
    r, g, b = c
    return (round(r * 0.80 + 12), round(g * 0.74 + 8), round(b * 0.90 + 22))


def stamp(frame, prop, night, dy=0, pal=None):
    x0, y0, rows = prop
    im = frame.copy()
    px = im.load()
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch == ".":
                continue
            c = (pal or PROP_PAL).get(ch) or PROP_PAL[ch]
            if night and ch != "W":
                c = night_tint(c)
            px[x0 + x, y0 + y + dy] = c + (255,)
    return im


def head_dy(frame):
    """Her head bobs by a pixel in idle: props worn on the head follow it (11 = top row of the resting pose)."""
    return frame.getbbox()[1] - 11


def sickify(frame):
    """Pale green face: blend the light skin tones inside the face box toward sage."""
    im = frame.copy()
    px = im.load()
    for y in range(24, 36):
        for x in range(22, 41):
            r, g, b, a = px[x, y]
            if a and r > 200 and g > 150:          # skin / blush, not hair or eyes
                px[x, y] = (round(r * 0.55 + 150 * 0.45), round(g * 0.55 + 205 * 0.45), round(b * 0.55 + 150 * 0.45), 255)
    return im


def night_to_day_map(src):
    votes = {}
    for name in ("idle", "eat", "hi", "love", "rude", "sulk", "tired"):
        for (a, _), (b, _) in zip(src["night"][name], src["day"][name]):
            for p, q in zip(a.getdata(), b.getdata()):
                if p[3]:
                    votes.setdefault(p, Counter())[q] += 1
    return {p: c.most_common(1)[0][0] for p, c in votes.items()}


def build_anims():
    src = {t: {} for t in TODS}
    for t in TODS:
        for fn in sorted(os.listdir(os.path.join(PIX, t))):
            if fn.endswith(".gif"):
                src[t][fn[:-4]] = load_frames(os.path.join(PIX, t, fn))
    n2d = night_to_day_map(src)
    day_sleep = []
    for im, ms in src["night"]["sleep"]:
        o = im.copy()
        o.putdata([n2d.get(p, p) if p[3] else p for p in im.getdata()])
        day_sleep.append((o, ms))
    src["day"]["sleep"] = day_sleep
    out = {}
    for t in TODS:
        s = src[t]
        night = t == "night"
        a = dict(s)
        a["chew"] = s["eat"][14:]
        a["cheer"] = s["eat"][9:14]
        a["study"] = [(stamp(im, BOOK, night), 160) for im, _ in s["idle"]]
        a["sing"] = [(stamp(im, MIC, night), ms) for im, ms in s["idle"]]
        game = []
        for im, ms in s["idle"]:
            dy = head_dy(im)
            o = stamp(stamp(stamp(im, CUP_L, night, dy), CUP_R, night, dy), BOOM, night, dy)
            game.append((stamp(o, PAD, night), ms))
        a["game"] = game
        talk = []
        for k in range(3):                       # the idle loop three times: one more dot each time
            dots = {str(d): PROP_PAL["K"] if d <= k + 1 else PROP_PAL["g"] for d in (1, 2, 3)}
            talk += [(stamp(im, BUBBLE, night, pal=dots), ms) for im, ms in s["idle"]]
        a["talk"] = talk
        a["sick"] = [(sickify(im), 160) for im, _ in s["tired"]]
        out[t] = a
    return out


def main():
    gen_stream_room.main()
    anims = build_anims()

    # ---- global palette (index 0 = transparent)
    pal = [(0, 0, 0)]
    lut = {}
    frames = []          # (x, y, w, h, bytes)
    frame_ix = {}
    steps = []           # (frame, ms)
    table = {}           # (tod, anim) -> (first, n, loop)
    for ti, t in enumerate(TODS):
        for name, loop in ANIMS:
            first = len(steps)
            for im, ms in anims[t][name]:
                assert im.size == (CANVAS, CANVAS)
                bb = im.getbbox() or (0, 0, 1, 1)
                crop = im.crop(bb)
                data = bytearray()
                for p in crop.getdata():
                    if p[3] < 128:
                        data.append(0)
                        continue
                    c = p[:3]
                    if c not in lut:
                        lut[c] = len(pal)
                        pal.append(c)
                    data.append(lut[c])
                key = (bb, bytes(data))
                if key not in frame_ix:
                    frame_ix[key] = len(frames)
                    frames.append((bb[0], bb[1], bb[2] - bb[0], bb[3] - bb[1], bytes(data)))
                steps.append((frame_ix[key], ms))
            n = len(steps) - first
            assert loop < n, (name, loop, n)
            table[(ti, name)] = (first, n, loop)
    assert len(pal) <= 255, len(pal)
    blob = bytearray()
    offs = []
    for x, y, w, h, d in frames:
        offs.append(len(blob))
        blob += d

    def rgb565(c):
        return ((c[0] & 0xF8) << 8) | ((c[1] & 0xFC) << 3) | (c[2] >> 3)

    bgs = []
    for name in ROOMS:
        im = Image.open(os.path.join(PIX, "bg", name + ".png")).convert("RGB")
        bgs.append((name, im.size, [rgb565(p) for p in im.getdata()]))

    # ---- C output
    up = [n.upper() for n, _ in ANIMS]
    h = ["// AUTO-GENERATED by tools/gen_pixel.py from art/pixel -- do not edit.",
         "#pragma once", "#include <stdint.h>", "", "#ifdef __cplusplus", 'extern "C" {', "#endif", "",
         f"// {len(frames)} unique character frames ({len(blob)} bytes, 1 byte/px palette index, cropped), "
         f"{len(steps)} steps, {len(pal)} colours.",
         f"#define PIX_CANVAS {CANVAS}",
         f"#define PIX_NCOL {len(pal)}",
         f"#define PIX_NFRAMES {len(frames)}",
         "typedef enum {"] + [f"  PA_{u}," for u in up] + ["  PA_N", "} pix_anim_id_t;", "",
         "typedef struct { uint8_t x, y, w, h; uint32_t off; } pix_frame_t;   // rect on the 64x64 canvas",
         "typedef struct { uint16_t frame, ms; } pix_step_t;",
         "typedef struct { uint16_t first; uint8_t n, loop; } pix_anim_t;      // after the last step, go to `loop`",
         "extern const uint16_t pix_pal[PIX_NCOL];        // RGB565, index 0 = transparent",
         "extern const pix_frame_t pix_frames[PIX_NFRAMES];",
         "extern const uint8_t pix_data[];",
         "extern const pix_step_t pix_steps[];",
         "extern const pix_anim_t pix_anims[2][PA_N];     // [0 day | 1 night][anim]",
         "extern const char *const pix_anim_names[PA_N];", "",
         f"#define PIX_BG_W {bgs[0][1][0]}", f"#define PIX_BG_H {bgs[0][1][1]}",
         "enum { PIX_ROOM_LIVING, PIX_ROOM_BEDROOM, PIX_ROOM_STUDIO, PIX_ROOM_STUDIO_LIVE, PIX_ROOM_N };",
         "extern const uint16_t *const pix_bg[PIX_ROOM_N];             // RGB565, PIX_BG_W * PIX_BG_H each",
         "// stream room: rectangles the firmware draws on (art pixels, inclusive): x0, y0, x1, y1",
         "#define STUDIO_SCREEN_RECT %d, %d, %d, %d" % gen_stream_room.STUDIO_SCREEN,
         "#define STUDIO_CHAT_RECT %d, %d, %d, %d" % gen_stream_room.STUDIO_CHAT,
         "#define STUDIO_CRATE_RECT %d, %d, %d, %d" % gen_stream_room.STUDIO_CRATE, "",
         "#ifdef __cplusplus", "}", "#endif", ""]

    def rows(vals, fmt, per):
        return ["  " + ",".join(fmt % v for v in vals[i:i + per]) + "," for i in range(0, len(vals), per)]

    c = ["// AUTO-GENERATED by tools/gen_pixel.py from art/pixel -- do not edit.", '#include "pixart.h"', "",
         "const uint16_t pix_pal[PIX_NCOL] = {"] + rows([rgb565(p) for p in pal], "0x%04x", 12) + ["};",
         "const pix_frame_t pix_frames[PIX_NFRAMES] = {"]
    c += ["  " + " ".join(f"{{{x},{y},{w},{hh},{o}}}," for (x, y, w, hh, _), o in list(zip(frames, offs))[i:i + 6])
          for i in range(0, len(frames), 6)]
    c += ["};", "const uint8_t pix_data[] = {"] + rows(list(blob), "%d", 40) + ["};", "const pix_step_t pix_steps[] = {"]
    c += ["  " + " ".join(f"{{{f},{ms}}}," for f, ms in steps[i:i + 12]) for i in range(0, len(steps), 12)]
    c += ["};", "const pix_anim_t pix_anims[2][PA_N] = {"]
    for ti in range(2):
        c.append("  {" + ", ".join("{%d,%d,%d}" % table[(ti, n)] for n, _ in ANIMS) + "},")
    c += ["};", "const char *const pix_anim_names[PA_N] = {" + ", ".join(f'"{n}"' for n, _ in ANIMS) + "};"]
    for name, _, d in bgs:
        c += [f"static const uint16_t bg_{name}[PIX_BG_W * PIX_BG_H] = {{"] + rows(d, "0x%04x", 16) + ["};"]
    c += ["const uint16_t *const pix_bg[PIX_ROOM_N] = {" + ", ".join("bg_" + n for n, _, _ in bgs) + "};"]
    c.append("")
    for d in OUT_DIRS:
        if not os.path.isdir(d):
            continue
        with open(os.path.join(d, "pixart.h"), "w") as f:
            f.write("\n".join(h))
        with open(os.path.join(d, "pixart.c"), "w") as f:
            f.write("\n".join(c))

    # ---- CYD rooms: the CYD has no PSRAM for a run-time scaled copy, so its 320x204 Home backdrop is stored
    # ready-made in flash: the room x3 (336x252) cropped to the page (8 px off each side, 44 px off the top).
    cyd = os.path.join(ROOT, "cyd_tamagotchi")
    if os.path.isdir(cyd):
        CW, CH, CS, OX, OY = 320, 204, 3, 8, 44
        rc = ["// AUTO-GENERATED by tools/gen_pixel.py from art/pixel/bg -- do not edit.", '#include "pixroom.h"', ""]
        for fn, cname in (("living_room", "pix_room_day"), ("bedroom", "pix_room_night"),
                          ("stream_room", "pix_room_studio"), ("stream_room_live", "pix_room_studio_live")):
            im = Image.open(os.path.join(PIX, "bg", fn + ".png")).convert("RGB")
            im = im.resize((im.width * CS, im.height * CS), Image.NEAREST).crop((OX, OY, OX + CW, OY + CH))
            by = []
            for px in im.getdata():
                v = rgb565(px)
                by += [v & 0xFF, v >> 8]
            rc += [f"static const uint8_t {cname}_map[] = {{"] + rows(by, "%d", 40) + ["};",
                   f"const lv_img_dsc_t {cname} = {{", "  .header.cf = LV_IMG_CF_TRUE_COLOR,", "  .header.always_zero = 0,",
                   "  .header.reserved = 0,", f"  .header.w = {CW},", f"  .header.h = {CH},",
                   f"  .data_size = {CW * CH * 2},", f"  .data = {cname}_map,", "};", ""]
        with open(os.path.join(cyd, "pixroom.c"), "w") as f:
            f.write("\n".join(rc))
        with open(os.path.join(cyd, "pixroom.h"), "w") as f:
            f.write("\n".join(["// AUTO-GENERATED by tools/gen_pixel.py -- do not edit.",
                               "// Backdrops for the 320x204 CYD page: the 112x84 rooms x3, cropped.", "#pragma once",
                               "#include <lvgl.h>", "", "#ifdef __cplusplus", 'extern "C" {', "#endif", "",
                               "extern const lv_img_dsc_t pix_room_day;     // living room", 
                               "extern const lv_img_dsc_t pix_room_night;   // bedroom",
                               "extern const lv_img_dsc_t pix_room_studio;       // stream room, offline",
                               "extern const lv_img_dsc_t pix_room_studio_live;  // stream room, on air", "",
                               "#ifdef __cplusplus", "}", "#endif", ""]))

    # ---- foods -> ordinary sprites (native 24 px, ns 1)
    man_path = os.path.join(PNG, "manifest.txt")
    with open(man_path) as f:
        man = f.read().splitlines()
    have = {l.split()[0] for l in man if l and not l.startswith("#")}
    for fn, name in FOODS:
        im = Image.open(os.path.join(PIX, "food", fn + ".png")).convert("RGBA")
        im.save(os.path.join(PNG, "item", f"it_{name}.png"))
        if f"it_{name}" not in have:
            last_item = max(i for i, l in enumerate(man) if l.endswith(" item 3") or l.endswith(" item 1"))
            man.insert(last_item + 1, f"it_{name} item 1")
    with open(man_path, "w") as f:
        f.write("\n".join(man) + "\n")

    # ---- her cooking-stream beef: the artist's (burnt) fried beef recoloured into raw beef and a good steak
    beef = Image.open(os.path.join(PIX, "food", "beef.png")).convert("RGBA")
    RAW = {(47, 1, 1): (110, 16, 36), (89, 0, 30): (168, 36, 56), (139, 63, 38): (214, 72, 80), (127, 68, 72): (232, 120, 128),
           (94, 46, 30): (190, 56, 66), (215, 185, 176): (255, 236, 230), (139, 114, 107): (240, 190, 190)}
    STEAK = {(47, 1, 1): (84, 40, 20), (89, 0, 30): (128, 66, 32), (139, 63, 38): (176, 104, 52), (127, 68, 72): (198, 130, 72),
             (94, 46, 30): (150, 84, 40), (215, 185, 176): (250, 226, 170), (139, 114, 107): (222, 180, 120)}
    for name, cmap in (("rawbeef", RAW), ("steak", STEAK)):
        o = beef.copy()
        o.putdata([cmap.get(px[:3], px[:3]) + (px[3],) for px in beef.getdata()])
        o.save(os.path.join(PNG, "item", f"it_{name}.png"))
    with open(man_path) as f:
        man = f.read().splitlines()
    # the garden is gone: its sprites are no longer listed (so no longer compiled into either firmware)
    RETIRED = ("crop_", "dc_", "it_seed_", "gm_basket", "gm_bug", "gm_tree", "gm_turnip", "gm_sun_big", "gm_cloud_big",
               "gm_raindrop", "it_carrot", "it_turnip", "it_pumpkin", "it_soup", "ic_garden", "ic_water", "ic_seeds",
               "ic_rain", "ic_cloud", "ic_hat", "ic_mud", "ic_market", "ic_play", "ic_food")
    man = [l for l in man if not l.startswith(RETIRED)]
    for name in ("rawbeef", "steak"):
        if not any(l.split()[:1] == [f"it_{name}"] for l in man):
            man.insert(max(i for i, l in enumerate(man) if l.startswith("it_")) + 1, f"it_{name} item 1")
    with open(man_path, "w") as f:
        f.write("\n".join(man) + "\n")

    # ---- lucky four-leaf clover (her motif) for the catch game: drawn here, 24 px like the foods
    clover = Image.new("RGBA", (24, 24), (0, 0, 0, 0))
    dark, mid, lite = (27, 77, 43, 255), (76, 176, 80, 255), (150, 222, 128, 255)
    for cx, cy in ((7, 7), (16, 7), (7, 16), (16, 16)):
        for y in range(24):
            for x in range(24):
                d2 = (x - cx) ** 2 + (y - cy) ** 2
                if d2 <= 30:
                    clover.putpixel((x, y), dark if d2 > 19 else mid)
        clover.putpixel((cx - 1, cy - 2), lite)
        clover.putpixel((cx - 2, cy - 1), lite)
    for i in range(5):   # stem
        clover.putpixel((18 + i // 2, 18 + i), dark)
    for x, y in ((11, 11), (12, 11), (11, 12), (12, 12)):
        clover.putpixel((x, y), dark)
    clover.save(os.path.join(PNG, "item", "it_clover.png"))
    with open(man_path) as f:
        man = f.read().splitlines()
    if not any(l.split()[:1] == ["it_clover"] for l in man):
        man.insert(max(i for i, l in enumerate(man) if l.startswith("it_")) + 1, "it_clover item 1")
        with open(man_path, "w") as f:
            f.write("\n".join(man) + "\n")

    # ---- studio / stream-game icons (storybook style like the other 40 px icons: drawn x4 and smoothed down)
    from PIL import ImageDraw
    INK, CREAM = (42, 30, 27, 255), (255, 244, 222, 255)
    RED, PINKC, BLUEC, YEL, GRN = (232, 71, 62, 255), (255, 93, 122, 255), (47, 111, 214, 255), (255, 210, 63, 255), (108, 194, 74, 255)

    def icon(name, paint, px=40):
        im = Image.new("RGBA", (160, 160), (0, 0, 0, 0))
        paint(ImageDraw.Draw(im))
        im.resize((px, px), Image.LANCZOS).save(os.path.join(PNG, "icon", name + ".png"))
        with open(man_path) as f:
            m = f.read().splitlines()
        if not any(l.split()[:1] == [name] for l in m):
            m.insert(max(i for i, l in enumerate(m) if l.startswith("ic_")) + 1, f"{name} icon {px // 20}")
            with open(man_path, "w") as f:
                f.write("\n".join(m) + "\n")

    def p_target(d):
        d.ellipse((12, 12, 148, 148), fill=RED, outline=INK, width=12)
        d.ellipse((44, 44, 116, 116), fill=CREAM)
        d.ellipse((66, 66, 94, 94), fill=RED)

    def p_capsule(d):
        d.pieslice((20, 20, 140, 140), 180, 360, fill=YEL)      # a toy capsule: yellow lid, blue base, a star inside
        d.pieslice((20, 20, 140, 140), 0, 180, fill=BLUEC)
        d.ellipse((20, 20, 140, 140), outline=INK, width=12)
        d.rectangle((28, 77, 132, 83), fill=INK)
        d.polygon((80, 96, 86, 110, 100, 110, 89, 119, 93, 132, 80, 124, 67, 132, 71, 119, 60, 110, 74, 110), fill=CREAM)
        d.ellipse((44, 40, 62, 54), fill=CREAM)

    def p_blob(d):
        d.ellipse((8, 62, 78, 132), fill=BLUEC, outline=INK, width=10)
        d.ellipse((82, 62, 152, 132), fill=YEL, outline=INK, width=10)
        d.ellipse((45, 14, 115, 84), fill=GRN, outline=INK, width=10)
        for cx, cy in ((43, 97), (117, 97), (80, 49)):
            d.ellipse((cx - 14, cy - 6, cx - 4, cy + 6), fill=INK)
            d.ellipse((cx + 4, cy - 6, cx + 14, cy + 6), fill=INK)

    def p_mail(d):
        d.rounded_rectangle((12, 34, 148, 128), radius=14, fill=CREAM, outline=INK, width=12)
        d.line((18, 42, 80, 88, 142, 42), fill=INK, width=12, joint="curve")
        d.ellipse((98, 84, 122, 104), fill=PINKC)
        d.ellipse((116, 84, 140, 104), fill=PINKC)
        d.polygon((99, 98, 139, 98, 119, 122), fill=PINKC)

    def p_live(d):
        d.rounded_rectangle((10, 40, 110, 124), radius=16, fill=RED, outline=INK, width=12)
        d.polygon((104, 70, 150, 46, 150, 118, 104, 94), fill=RED, outline=INK)
        d.line((104, 70, 150, 46, 150, 118, 104, 94), fill=INK, width=12, joint="curve")
        d.ellipse((44, 66, 76, 98), fill=CREAM)

    GREYC, GREYD, MINTC, BROWN = (190, 184, 200, 255), (122, 106, 94, 255), (90, 193, 141, 255), (176, 104, 52, 255)

    def p_cake(d):       # hunger badge: a cupcake (was a carrot)
        d.polygon((40, 84, 120, 84, 108, 146, 52, 146), fill=YEL, outline=INK)
        d.line((40, 84, 120, 84, 108, 146, 52, 146, 40, 84), fill=INK, width=11, joint="curve")
        d.line((66, 92, 70, 140), fill=INK, width=6)
        d.line((94, 92, 90, 140), fill=INK, width=6)
        d.ellipse((26, 38, 134, 96), fill=PINKC, outline=INK, width=11)
        d.ellipse((48, 18, 112, 70), fill=PINKC, outline=INK, width=11)
        d.rectangle((50, 56, 110, 76), fill=PINKC)
        d.ellipse((68, 4, 92, 28), fill=RED, outline=INK, width=8)

    def p_shop(d):       # shop: a shopping bag with a clover
        d.arc((54, 14, 106, 78), 180, 360, fill=INK, width=11)
        d.rounded_rectangle((24, 50, 136, 148), radius=14, fill=CREAM, outline=INK, width=12)
        for cx, cy in ((70, 90), (90, 90), (70, 110), (90, 110)):
            d.ellipse((cx - 13, cy - 13, cx + 13, cy + 13), fill=GRN)
        d.line((92, 112, 104, 130), fill=GRN, width=8)

    def p_pad(d):        # play: a gamepad
        d.rounded_rectangle((10, 44, 150, 124), radius=36, fill=GREYC, outline=INK, width=12)
        d.rectangle((38, 76, 68, 88), fill=INK)
        d.rectangle((47, 67, 59, 97), fill=INK)
        d.ellipse((96, 62, 116, 82), fill=RED)
        d.ellipse((112, 84, 132, 104), fill=MINTC)

    def p_chat(d):       # free talk: a speech bubble
        d.rounded_rectangle((10, 20, 150, 112), radius=30, fill=CREAM, outline=INK, width=12)
        d.polygon((44, 106, 44, 146, 84, 106), fill=CREAM)
        d.line((44, 108, 44, 146, 84, 110), fill=INK, width=12, joint="curve")
        for cx in (50, 80, 110):
            d.ellipse((cx - 9, 57, cx + 9, 75), fill=INK)

    def p_mic(d):        # karaoke: a hand mic
        d.line((74, 84, 34, 148), fill=INK, width=44)
        d.line((72, 88, 38, 142), fill=RED, width=22)
        d.ellipse((50, 6, 142, 98), fill=GREYC, outline=INK, width=12)
        d.line((62, 40, 126, 78), fill=GREYD, width=7)
        d.line((76, 24, 136, 58), fill=GREYD, width=7)
        d.line((104, 20, 68, 84), fill=GREYD, width=7)
        d.line((124, 34, 90, 92), fill=GREYD, width=7)
        d.ellipse((50, 6, 142, 98), outline=INK, width=12)

    def p_dust(d):       # dust bunnies (she is a robot: she gets dusty, not muddy)
        for (x0, y0, x1, y1) in ((14, 66, 78, 126), (56, 44, 132, 116), (92, 76, 148, 130)):
            d.ellipse((x0, y0, x1, y1), fill=GREYC, outline=INK, width=9)
        d.ellipse((30, 76, 126, 118), fill=GREYC)
        d.line((30, 30, 30, 52), fill=GREYD, width=7)
        d.line((19, 41, 41, 41), fill=GREYD, width=7)
        d.line((126, 22, 126, 38), fill=GREYD, width=6)
        d.line((118, 30, 134, 30), fill=GREYD, width=6)

    for nm, fn in (("ic_target", p_target), ("ic_capsule", p_capsule), ("ic_blob", p_blob), ("ic_mail", p_mail), ("ic_live", p_live),
                   ("ic_cake", p_cake), ("ic_shop", p_shop), ("ic_pad", p_pad), ("ic_chat", p_chat), ("ic_mic", p_mic)):
        icon(nm, fn)
    icon("ic_dust", p_dust, 60)

    # ---- preview sheet
    z = 2
    names = [n for n, _ in ANIMS]
    cols = max(len(anims[t][n]) for t in TODS for n in names)
    sheet = Image.new("RGBA", (cols * CANVAS * z, len(names) * 2 * CANVAS * z), (0, 0, 0, 255))
    for ti, t in enumerate(TODS):
        bgc = (150, 190, 150, 255) if ti == 0 else (86, 78, 128, 255)
        for ai, n in enumerate(names):
            y = (ai * 2 + ti) * CANVAS * z
            sheet.paste(bgc, (0, y, sheet.width, y + CANVAS * z))
            for i, (im, _) in enumerate(anims[t][n]):
                sheet.alpha_composite(im.resize((CANVAS * z, CANVAS * z), Image.NEAREST), (i * CANVAS * z, y))
    os.makedirs(os.path.join(ROOT, "art", "preview"), exist_ok=True)
    sheet.save(os.path.join(ROOT, "art", "preview", "pixel_anims.png"))
    print(f"{len(frames)} frames, {len(blob)} bytes pixel data, {len(steps)} steps, {len(pal)} colours; "
          f"{len(FOODS)} foods -> art/png/item; pixart.[ch] -> {', '.join(os.path.basename(d) for d in OUT_DIRS)}")


if __name__ == "__main__":
    sys.exit(main())
