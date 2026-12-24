"""v3 storybook restyle of every non-character asset (crops, items, icons, glyphs, decor, game, digits).

Each asset: (group, name, w, h, native_scale, fn). Sizes = old pixel-art size x native_scale, so layouts keep
their proportions. Drawn at final resolution with tufflib (fill + uniform round ink line).
"""
import math

from tufflib import (C, Pen, arc, blob, circle, curve, diff, heart, inter, oval, poly, rrect, rrect_c, star,
                     teardrop, union, xform)

REG = []


CROP_PX = 84   # native crop canvas (drawn in 72-unit space, scaled 1.25 about the soil, see _crop_wrap)


def _crop_wrap(fn):
    def g(p, w, h):
        p.c.translate(42, 82)
        p.c.scale(1.25, 1.25)
        p.c.translate(-36, -67)
        fn(p, 72, 72)
    return g


# The garden is gone (the pet is a streamer now): its crops, decor, seeds, produce and garden-game props are no
# longer drawn. Their drawing functions below are kept only so the shared helpers they use stay exercised.
RETIRED = ("crop_", "dc_", "it_seed_", "gm_basket", "gm_bug", "gm_tree", "gm_turnip", "gm_sun_big", "gm_cloud_big",
           "gm_raindrop", "it_carrot", "it_turnip", "it_pumpkin", "it_soup", "ic_garden", "ic_water", "ic_seeds",
           "ic_rain", "ic_cloud", "ic_hat", "ic_mud", "ic_market", "ic_play", "ic_food")


def asset(group, name, w, h, ns, lw):
    def deco(fn):
        if name.startswith(RETIRED):
            return fn
        if group == "crop":
            REG.append((group, name, CROP_PX, CROP_PX, ns, lw, _crop_wrap(fn)))
        else:
            REG.append((group, name, w, h, ns, lw, fn))
        return fn
    return deco


def render(entry):
    group, name, w, h, ns, lw, fn = entry
    pen = Pen(w, h, lw)
    fn(pen, w, h)
    return pen.image()


# ---------------------------------------------------------------- shared bits
def face(pen, cx, cy, s=1.0, blush=False, mouth="flat", eyes="dot", gap=None):
    """v4 deadpan: tiny wide dot eyes, tiny flat mouth, no blush."""
    gap = 6 * s if gap is None else gap
    if blush:
        for k in (-1, 1):
            pen.fill(oval(cx + k * (gap + 3.5 * s), cy + 3 * s, 5 * s, 3 * s), "blush")
    for k in (-1, 1):
        if eyes == "dot":
            pen.fill(oval(cx + k * gap * 1.15, cy, 2.3 * s, 2.7 * s), "ink")
        elif eyes == "happy":
            pen.stroke(curve([(cx + k * gap - 2 * s, cy + 1 * s), (cx + k * gap, cy - 1.2 * s),
                              (cx + k * gap + 2 * s, cy + 1 * s)]), 1.1 * s)
        elif eyes == "shut":
            pen.stroke(curve([(cx + k * gap - 2 * s, cy - 0.5 * s), (cx + k * gap + 2 * s, cy + 0.6 * s * k)]),
                       1.1 * s)
    if mouth == "flat":
        pen.stroke(curve([(cx - 1.3 * s, cy + 2.8 * s), (cx + 1.3 * s, cy + 2.8 * s)]), 1.0 * s)
    elif mouth == "smile":
        pen.stroke(curve([(cx - 1.8 * s, cy + 2.4 * s), (cx, cy + 3.6 * s), (cx + 1.8 * s, cy + 2.4 * s)]), 1.0 * s)
    elif mouth == "o":
        pen.fill(oval(cx, cy + 3.4 * s, 2.6 * s, 3 * s), "ink")
    elif mouth == "strain":
        pen.stroke(curve([(cx - 2.4 * s, cy + 3.4 * s), (cx + 2.4 * s, cy + 3.4 * s)]), 1.0 * s)


def leaf(pen, x, y, l, w, rot, col="leaf", lw=None, vein=False):
    p = xform(blob([(0, 0), (w * 0.5, -l * 0.35), (0, -l), (-w * 0.5, -l * 0.35)], 0.9), x, y, rot)
    pen.shape(p, col, lw)
    if vein:
        a = math.radians(rot - 90)
        pen.stroke(curve([(x, y), (x + math.cos(a) * l * 0.55, y + math.sin(a) * l * 0.55)]), pen.lw * 0.6)


def carrot_shape(cx, cy, L, W, rot=0):
    body = blob([(-W / 2, -L / 2), (W / 2, -L / 2), (W * 0.36, L * 0.05), (0, L / 2), (-W * 0.36, L * 0.05)], 0.8)
    return xform(body, cx, cy, rot)


def drop(pen, cx, cy, w, h, col="water", lw=None):
    pen.shape(teardrop(cx, cy, w, h), col, lw)
    pen.fill(oval(cx - w * 0.14, cy - h * 0.02, w * 0.18, h * 0.24), "white")


def cloud_path(cx, cy, w, h):
    return union(oval(cx - w * 0.22, cy + h * 0.08, w * 0.5, h * 0.66), oval(cx + w * 0.06, cy - h * 0.08, w * 0.52,
                                                                            h * 0.84),
                 oval(cx + w * 0.28, cy + h * 0.12, w * 0.42, h * 0.56), rrect_c(cx, cy + h * 0.26, w * 0.86,
                                                                                h * 0.42, h * 0.2))


def soil(pen, w, y, sw=None, sh=None):
    sw = w * 0.8 if sw is None else sw
    sh = 16 if sh is None else sh
    p = blob([(w / 2 - sw / 2, y + sh * 0.3), (w / 2 - sw * 0.3, y - sh * 0.4), (w / 2, y - sh * 0.5),
              (w / 2 + sw * 0.3, y - sh * 0.4), (w / 2 + sw / 2, y + sh * 0.3), (w / 2, y + sh * 0.5)])
    pen.shape(p, "soil")
    pen.fill(oval(w / 2 - sw * 0.18, y - sh * 0.05, sw * 0.12, sh * 0.16), "soil_tone")
    pen.fill(oval(w / 2 + sw * 0.2, y + sh * 0.08, sw * 0.1, sh * 0.14), "soil_tone")


def sprout(pen, x, y, s=1.0, col="leaf"):
    pen.stroke(curve([(x, y), (x, y - 10 * s)]), pen.lw * 1.0)
    pen.stroke(curve([(x, y), (x, y - 10 * s)]), pen.lw * 0.35, "stem")
    leaf(pen, x, y - 9 * s, 14 * s, 10 * s, -55, col)
    leaf(pen, x, y - 9 * s, 14 * s, 10 * s, 55, col)


# ================================================================= CROPS 72x72 (x3)
CW = 72
CLW = 3.4
GY = 58   # soil centre


@asset("crop", "crop_seeded", CW, CW, 3, CLW)
def _(p, w, h):
    soil(p, w, GY)
    for x, y in ((26, GY - 2), (36, GY - 4), (46, GY - 2)):
        p.shape(oval(x, y, 6, 4.5), "seed", p.lw * 0.6)


def stage1(p, w, col="leaf"):
    soil(p, w, GY)
    sprout(p, w / 2, GY - 5, 1.1, col)


for _crop in ("carrot", "turnip", "strawberry", "pumpkin"):
    asset("crop", f"crop_{_crop}_1", CW, CW, 3, CLW)(lambda p, w, h: stage1(p, w))


@asset("crop", "crop_carrot_2", CW, CW, 3, CLW)
def _(p, w, h):
    for a, l in ((-30, 26), (0, 32), (30, 26)):
        leaf(p, 36, GY - 6, l, 11, a)
    soil(p, w, GY)


@asset("crop", "crop_carrot_3", CW, CW, 3, CLW)
def _(p, w, h):
    for a, l in ((-34, 28), (-10, 34), (12, 34), (34, 28)):
        leaf(p, 36, GY - 18, l, 12, a)
    p.shape(blob([(22, GY - 18), (36, GY - 24), (50, GY - 18), (48, GY), (24, GY)]), "carrot")
    soil(p, w, GY + 2, sh=14)
    face(p, 36, GY - 13, 1.25)


@asset("crop", "crop_turnip_2", CW, CW, 3, CLW)
def _(p, w, h):
    for a in (-35, 0, 35):
        leaf(p, 36, GY - 6, 30, 17, a, vein=True)
    soil(p, w, GY)


@asset("crop", "crop_turnip_3", CW, CW, 3, CLW)
def _(p, w, h):
    for a in (-38, 0, 38):
        leaf(p, 36, GY - 22, 28, 16, a, vein=True)
    bulb = blob([(36, GY - 26), (50, GY - 18), (52, GY - 4), (36, GY + 4), (20, GY - 4), (22, GY - 18)])
    p.fill(bulb, "turnip")
    p.save()
    p.clip(bulb)
    p.fill(rrect(10, GY - 40, 52, 22, 0), "turnip_top")
    p.restore()
    p.stroke(bulb)
    soil(p, w, GY + 4, sh=12)
    face(p, 36, GY - 9, 1.2)


@asset("crop", "crop_strawberry_2", CW, CW, 3, CLW)
def _(p, w, h):
    for a in (-48, 0, 48):
        leaf(p, 36, GY - 6, 24, 18, a, vein=True)
    p.shape(star(36, GY - 24, 7, 4.5, 5), "white", p.lw * 0.7)
    p.fill(circle(36, GY - 24, 2.4), "yellow")
    soil(p, w, GY)


def berry(p, cx, cy, s=1.0, rot=0, facey=False):
    b = xform(blob([(-9, -7), (0, -9), (9, -7), (6, 5), (0, 11), (-6, 5)], 0.9), cx, cy, rot, s, s)
    p.shape(b, "berry")
    for dx, dy in ((-4, -2), (3, -3), (0, 3), (-3, 6), (4, 3)):
        if not facey:
            p.fill(xform(oval(dx, dy, 1.6, 2.2), cx, cy, rot, s, s), "seed")
    cal = xform(blob([(-8, -8), (-3, -12), (0, -9), (3, -12), (8, -8), (0, -6)], 0.5), cx, cy, rot, s, s)
    p.shape(cal, "leaf", p.lw * 0.7)
    if facey:
        face(p, cx, cy + 0.5 * s, 0.9 * s, gap=3.6 * s)


@asset("crop", "crop_strawberry_3", CW, CW, 3, CLW)
def _(p, w, h):
    for a in (-50, 0, 50):
        leaf(p, 36, GY - 8, 26, 19, a, vein=True)
    berry(p, 22, GY - 12, 1.05, 12)
    berry(p, 50, GY - 14, 1.25, -8, True)
    soil(p, w, GY + 3, sh=13)


@asset("crop", "crop_pumpkin_2", CW, CW, 3, CLW)
def _(p, w, h):
    p.stroke(curve([(36, GY - 4), (30, GY - 16), (20, GY - 22)]), p.lw * 1.6)
    p.stroke(curve([(36, GY - 4), (30, GY - 16), (20, GY - 22)]), p.lw * 0.5, "stem")
    leaf(p, 30, GY - 14, 26, 24, -40, vein=True)
    soil(p, w, GY)
    p.shape(oval(46, GY - 9, 18, 14), "leaf")
    p.stroke(curve([(46, GY - 15), (46, GY - 3)]), p.lw * 0.6)


def pumpkin(p, cx, cy, W, H, facey=False):
    for dx, ww in ((-W * 0.25, W * 0.55), (W * 0.25, W * 0.55)):
        p.shape(oval(cx + dx, cy, ww, H), "pumpkin")
    p.shape(oval(cx, cy, W * 0.5, H * 1.02), "pumpkin")
    p.shape(rrect_c(cx + 1, cy - H / 2 - 3, W * 0.12, H * 0.28, 2), "leaf_tone", p.lw * 0.8)
    if facey:
        face(p, cx, cy + H * 0.02, W / 26, gap=W * 0.17)


@asset("crop", "crop_pumpkin_3", CW, CW, 3, CLW)
def _(p, w, h):
    leaf(p, 22, GY - 10, 24, 22, -50, vein=True)
    soil(p, w, GY + 4, sh=12)
    pumpkin(p, 38, GY - 12, 42, 32, True)


@asset("crop", "crop_wilt", CW, CW, 3, CLW)
def _(p, w, h):
    stem = [(36, GY - 4), (37, GY - 18), (34, GY - 28), (28, GY - 30)]
    p.stroke(curve(stem), p.lw * 1.6)
    p.stroke(curve(stem), p.lw * 0.5, "B9A35E")
    lf = blob([(0, 0), (8, -5), (18, -2), (24, 8), (14, 5), (5, 4)])
    p.shape(xform(lf, 36, GY - 18, 10), "C8B26A")
    p.shape(xform(lf, 36, GY - 16, -10, -1, 1), "B9A35E")
    p.shape(xform(lf, 29, GY - 30, 60, -0.8, 0.8), "C8B26A")
    soil(p, w, GY)


# ================================================================= ITEMS 60x60 (x3)
IW = 60
ILW = 3.3


@asset("item", "it_carrot", IW, IW, 3, ILW)
def _(p, w, h):
    for a in (-30, 0, 30):
        leaf(p, 41, 18, 18, 9, 45 + a)
    p.shape(carrot_shape(27, 33, 44, 18, -135 + 180 + 180), "carrot")
    for i, (x, y) in enumerate(((28, 30), (22, 38))):
        p.stroke(curve([(x - 3, y - 3), (x + 2, y + 2)]), p.lw * 0.7)


@asset("item", "it_turnip", IW, IW, 3, ILW)
def _(p, w, h):
    for a in (-30, 0, 30):
        leaf(p, 30, 22, 18, 12, a, vein=True)
    bulb = blob([(30, 18), (46, 28), (46, 42), (30, 52), (14, 42), (14, 28)])
    p.fill(bulb, "turnip")
    p.save()
    p.clip(bulb)
    p.fill(rrect(0, 0, 60, 30, 0), "turnip_top")
    p.restore()
    p.stroke(bulb)
    p.stroke(curve([(30, 52), (31, 57)]), p.lw * 0.8)


@asset("item", "it_strawberry", IW, IW, 3, ILW)
def _(p, w, h):
    berry(p, 30, 32, 2.0)


@asset("item", "it_pumpkin", IW, IW, 3, ILW)
def _(p, w, h):
    pumpkin(p, 30, 34, 46, 34)


@asset("item", "it_apple", IW, IW, 3, ILW)
def _(p, w, h):
    p.stroke(curve([(30, 22), (31, 14), (34, 9)]), p.lw * 1.4)
    p.stroke(curve([(30, 22), (31, 14), (34, 9)]), p.lw * 0.45, "wood")
    a = blob([(30, 19), (40, 15), (49, 24), (48, 40), (38, 52), (30, 50), (22, 52), (12, 40), (11, 24), (20, 15)])
    p.shape(a, "apple")
    p.fill(oval(20, 28, 6, 9), "FFB3A8")
    leaf(p, 33, 14, 14, 9, 60)


def bowl(p, cx, cy, W, col="blue", fillcol="carrot"):
    p.shape(blob([(cx - W / 2, cy), (cx + W / 2, cy), (cx + W * 0.36, cy + W * 0.32), (cx, cy + W * 0.4),
                  (cx - W * 0.36, cy + W * 0.32)], 0.7), col)
    p.shape(oval(cx, cy, W, W * 0.2), fillcol, p.lw * 0.85)


def steam(p, xs, y0, y1, lw=None):
    lw = p.lw if lw is None else lw
    for x in xs:
        pts = [(x, y0), (x + 3, y0 - (y0 - y1) * 0.33), (x - 2, y0 - (y0 - y1) * 0.66), (x + 1, y1)]
        p.stroke(curve(pts), lw * 1.9)
        p.stroke(curve(pts), lw * 0.7, "white")


@asset("item", "it_soup", IW, IW, 3, ILW)
def _(p, w, h):
    steam(p, (22, 30, 38), 26, 8)
    bowl(p, 30, 32, 46)
    p.fill(oval(22, 31, 7, 3.5), "leaf")
    p.fill(oval(37, 32, 6, 3), "paper")


@asset("item", "it_salad", IW, IW, 3, ILW)
def _(p, w, h):
    for x, y, a in ((20, 30, -30), (30, 26, 0), (40, 30, 30), (26, 31, -10), (35, 30, 15)):
        leaf(p, x, y + 6, 18, 13, a, "leaf" if x % 20 else "8ED36B")
    p.shape(circle(24, 27, 4.5), "red", p.lw * 0.7)
    p.shape(circle(37, 25, 4), "red", p.lw * 0.7)
    p.shape(blob([(6, 32), (54, 32), (44, 50), (30, 54), (16, 50)], 0.7), "paper")
    p.stroke(curve([(14, 40), (30, 43), (46, 40)]), p.lw * 0.6, "water_tone")


@asset("item", "it_pie", IW, IW, 3, ILW)
def _(p, w, h):
    p.shape(oval(30, 44, 56, 16), "paper")
    side = rrect_c(30, 38, 46, 16, 7)
    p.shape(side, "E9A24F")
    top = oval(30, 31, 46, 20)
    p.fill(top, "berry")
    p.save()
    p.clip(top)
    for x in (18, 30, 42):
        p.shape(rrect_c(x, 31, 6, 26, 3), "F8D08A", p.lw * 0.55)
    for y in (26, 35):
        p.shape(rrect_c(30, y, 50, 5.5, 2.75), "F8D08A", p.lw * 0.55)
    p.restore()
    rim = diff(oval(30, 31, 50, 24), oval(30, 31, 40, 16))
    p.shape(rim, "F2B866", p.lw * 0.8)
    p.stroke(oval(30, 31, 50, 24))


@asset("item", "it_jam", IW, IW, 3, ILW)
def _(p, w, h):
    p.shape(rrect_c(30, 36, 34, 34, 8), "berry")
    p.fill(rrect_c(25, 34, 6, 20, 3), "F57E85")
    p.shape(rrect_c(30, 38, 20, 12, 3), "paper", p.lw * 0.7)
    p.fill(heart(30, 38, 8), "berry")
    cloth = blob([(12, 18), (30, 13), (48, 18), (46, 24), (30, 22), (14, 24)], 0.6)
    p.shape(cloth, "white")
    p.save()
    p.clip(cloth)
    for i in range(6):
        p.fill(rrect(10 + i * 8, 10, 4, 20, 0), "pink")
    p.restore()
    p.stroke(cloth)


def packet(p, w, h, top, art):
    p.shape(rrect_c(30, 32, 40, 50, 5), "paper")
    p.save()
    p.clip(rrect_c(30, 32, 40, 50, 5))
    p.fill(rrect(0, 0, 60, 17, 0), top)
    p.restore()
    p.stroke(curve([(10, 17), (50, 17)]), p.lw * 0.8)
    p.stroke(rrect_c(30, 32, 40, 50, 5))
    for x in (17, 24, 31, 38, 45):
        p.fill(circle(x, 11, 1.4), "white")
    art(p)


@asset("item", "it_seed_carrot", IW, IW, 3, ILW)
def _(p, w, h):
    def art(p):
        leaf(p, 36, 28, 10, 6, 30)
        leaf(p, 36, 28, 10, 6, 70)
        p.shape(carrot_shape(29, 37, 22, 10, -135 + 360), "carrot", p.lw * 0.8)
    packet(p, w, h, "carrot", art)


@asset("item", "it_seed_turnip", IW, IW, 3, ILW)
def _(p, w, h):
    def art(p):
        leaf(p, 30, 30, 10, 8, -25)
        leaf(p, 30, 30, 10, 8, 25)
        b = blob([(30, 28), (39, 35), (37, 44), (30, 48), (23, 44), (21, 35)])
        p.fill(b, "turnip")
        p.save()
        p.clip(b)
        p.fill(rrect(0, 0, 60, 36, 0), "turnip_top")
        p.restore()
        p.stroke(b, p.lw * 0.8)
    packet(p, w, h, "turnip_top", art)


@asset("item", "it_seed_strawberry", IW, IW, 3, ILW)
def _(p, w, h):
    packet(p, w, h, "berry", lambda p: berry(p, 30, 38, 1.15))


@asset("item", "it_seed_pumpkin", IW, IW, 3, ILW)
def _(p, w, h):
    packet(p, w, h, "pumpkin", lambda p: pumpkin(p, 30, 39, 26, 19))


# ================================================================= ICONS 40x40 (x2)
KW = 40
KLW = 2.8


def icon(name, ns=2, size=KW):
    return asset("icon", name, size, size, ns, KLW * size / KW)


def scaled(p, w):
    """Let 60px icons reuse the 40px drawing."""
    if w != KW:
        p.c.scale(w / KW, w / KW)


@icon("ic_feed")
def _(p, w, h):
    leaf(p, 26, 13, 10, 6, 30)
    leaf(p, 26, 13, 10, 6, 70)
    p.shape(carrot_shape(22, 15, 18, 8, 135), "carrot", p.lw * 0.85)
    bowl(p, 20, 21, 32)


@icon("ic_play")
def _(p, w, h):
    p.stroke(arc(20, 20, 24, 24, 180, 180), p.lw * 2.4)
    p.stroke(arc(20, 20, 24, 24, 180, 180), p.lw * 0.9, "wood")
    b = blob([(5, 19), (35, 19), (31, 34), (20, 36), (9, 34)], 0.5)
    p.fill(b, "wood")
    p.save()
    p.clip(b)
    for y in (25, 31):
        p.stroke(curve([(4, y), (36, y)]), p.lw * 0.6, "wood_tone")
    p.restore()
    p.stroke(b)
    p.shape(rrect_c(20, 19, 32, 5, 2.5), "wood_tone")


@icon("ic_bath")
def _(p, w, h):
    for x, y, r in ((14, 24, 9), (26, 22, 8), (21, 12, 6), (31, 32, 4)):
        p.shape(circle(x, y, r), "water")
        p.fill(oval(x - r * 0.35, y - r * 0.35, r * 0.5, r * 0.4), "white")


@icon("ic_sleep", 3, 60)
def _(p, w, h):
    scaled(p, w)
    m = diff(circle(20, 20, 14), circle(28, 14, 12))
    p.shape(m, "yellow", KLW)
    p.stroke(curve([(9, 21), (11, 22.5), (13, 21)]), 1.6)
    p.fill(oval(13, 26, 4, 2.4), "blush")


@icon("ic_med")
def _(p, w, h):
    b = xform(rrect_c(0, 0, 34, 14, 7), 20, 20, -40)
    p.shape(b, "F5C9A0")
    p.shape(xform(rrect_c(0, 0, 12, 12, 2.5), 20, 20, -40), "white", p.lw * 0.7)
    for dx, dy in ((-2, -2), (2, 2), (-2, 2), (2, -2)):
        p.fill(xform(circle(dx, dy, 0.9), 20, 20, -40), "grey_tone")


@icon("ic_kitchen")
def _(p, w, h):
    steam(p, (14, 21, 28), 13, 3, p.lw * 0.8)
    p.shape(rrect_c(6, 22, 6, 5, 2), "red_tone", p.lw * 0.8)
    p.shape(rrect_c(34, 22, 6, 5, 2), "red_tone", p.lw * 0.8)
    p.shape(rrect_c(20, 25, 28, 18, 6), "red")
    p.shape(rrect_c(20, 16, 32, 5, 2.5), "red_tone")
    p.fill(oval(20, 26, 8, 4), "white")


@icon("ic_market")
def _(p, w, h):
    p.shape(rrect_c(20, 27, 28, 18, 2), "paper")
    p.shape(rrect_c(20, 30, 10, 12, 2), "wood", p.lw * 0.8)
    aw = rrect_c(20, 13, 34, 10, 3)
    p.fill(aw, "white")
    p.save()
    p.clip(aw)
    for i in range(0, 5, 2):
        p.fill(rrect(3 + i * 7, 0, 7, 30, 0), "red")
    p.restore()
    p.stroke(aw)
    for i in range(5):
        p.shape(arc(6.5 + i * 6.8, 18, 6.8, 6, 0, 180), "red" if i % 2 == 0 else "white", p.lw * 0.8)


@icon("ic_garden")
def _(p, w, h):
    sprout(p, 20, 21, 0.85)
    p.shape(poly([(9, 22), (31, 22), (28, 36), (12, 36)]), "pumpkin_tone")
    p.shape(rrect_c(20, 22, 26, 6, 2), "pumpkin")


def can(p, cx, cy, s=1.0):
    p.save()
    p.tr(cx, cy)
    p.c.scale(s, s)
    p.rot(-12)
    p.shape(poly([(6, 0), (18, -10), (20, -7), (8, 5)]), "water_tone", p.lw * 0.85 / s)
    p.shape(xform(oval(0, 0, 5, 8), 19, -9, -35), "water_tone", p.lw * 0.85 / s)
    p.stroke(arc(-4, -9, 14, 12, 180, 180), p.lw * 2.0 / s)
    p.stroke(arc(-4, -9, 14, 12, 180, 180), p.lw * 0.8 / s, "water_tone")
    p.shape(rrect_c(-4, 0, 20, 17, 5), "water", p.lw / s)
    p.fill(oval(-4, 1, 8, 4.5), "white")
    p.restore()


@icon("ic_water")
def _(p, w, h):
    can(p, 18, 24, 1.15)


@icon("ic_seeds")
def _(p, w, h):
    b = blob([(12, 12), (28, 12), (34, 26), (30, 36), (10, 36), (6, 26)], 0.7)
    p.shape(b, "F2DDB0")
    p.shape(rrect_c(20, 11, 20, 6, 3), "wood")
    for x, y in ((15, 26), (21, 22), (25, 29)):
        p.shape(oval(x, y, 4.5, 6), "wood_tone", p.lw * 0.5)


@icon("ic_study")
def _(p, w, h):
    p.shape(rrect_c(20, 22, 34, 24, 4), "blue")
    lp = poly([(4, 12), (19, 14), (19, 31), (4, 29)])
    p.shape(lp, "paper", p.lw * 0.85)
    p.shape(xform(lp, sx=-1, px=20), "paper", p.lw * 0.85)
    for y in (18, 23):
        p.stroke(curve([(8, y), (15, y + 0.5)]), p.lw * 0.5, "grey_tone")
        p.stroke(curve([(25, y + 0.5), (32, y)]), p.lw * 0.5, "grey_tone")


@icon("ic_timer")
def _(p, w, h):
    p.shape(rrect_c(20, 6, 8, 5, 2), "red")
    p.shape(circle(20, 22, 14), "paper")
    p.fill(circle(20, 22, 9.5), "white")
    p.stroke(poly([(20, 22), (20, 14)], False), p.lw * 0.8)
    p.stroke(poly([(20, 22), (25, 25)], False), p.lw * 0.8)
    p.fill(circle(20, 22, 1.8), "red")


@icon("ic_stats")
def _(p, w, h):
    for i, (hh, col) in enumerate(((12, "pink"), (20, "yellow"), (28, "water"))):
        p.shape(rrect(6 + i * 10, 34 - hh, 8, hh, 2.5), col)


@icon("ic_settings")
def _(p, w, h):
    g = circle(20, 20, 12)
    for i in range(8):
        g = union(g, xform(rrect_c(0, -13, 7, 8, 2.5), 20, 20, i * 45))
    g = diff(g, circle(20, 20, 5))
    p.shape(g, "grey")


@icon("ic_heart")
def _(p, w, h):
    p.shape(heart(20, 21, 32), "pink")
    p.fill(xform(oval(0, 0, 6, 4), 12, 15, -40), "FFC2CC")


@icon("ic_heart_empty")
def _(p, w, h):
    p.shape(heart(20, 21, 32), "E6D2AC")


@icon("ic_coin")
def _(p, w, h):
    p.shape(circle(20, 20, 15), "yellow")
    p.stroke(circle(20, 20, 10), p.lw * 0.6, "yellow_tone")
    p.shape(star(20, 20, 6, 3, 5), "yellow_tone", p.lw * 0.6)


@icon("ic_food")
def _(p, w, h):
    for a in (-25, 5, 35):
        leaf(p, 27, 13, 12, 7, 45 + a)
    p.shape(carrot_shape(18, 22, 28, 12, 225 - 360 + 180), "carrot")
    p.stroke(curve([(16, 19), (20, 23)]), p.lw * 0.6)


@icon("ic_bolt")
def _(p, w, h):
    p.shape(poly([(23, 3), (9, 22), (19, 22), (15, 37), (31, 16), (21, 16), (26, 3)]), "yellow")


@icon("ic_drop")
def _(p, w, h):
    drop(p, 20, 23, 22, 32)


@icon("ic_sick")
def _(p, w, h):
    p.save()
    p.rot(-35, 20, 20)
    p.shape(rrect_c(20, 16, 9, 26, 4.5), "white")
    p.fill(rrect_c(20, 20, 3.4, 14, 1.7), "red")
    p.shape(circle(20, 30, 6), "red")
    p.restore()


@icon("ic_warn")
def _(p, w, h):
    p.shape(blob([(20, 5), (36, 33), (4, 33)], 0.25), "yellow")
    p.stroke(curve([(20, 15), (20, 23)]), p.lw * 1.1)
    p.fill(circle(20, 28.5, 1.9), "ink")


@icon("ic_mud", 3, 60)
def _(p, w, h):
    scaled(p, w)
    m = blob([(8, 22), (12, 15), (20, 16), (27, 12), (33, 18), (32, 26), (24, 29), (14, 29)], 0.8)
    p.shape(m, "soil", KLW)
    p.shape(circle(6, 14, 2.5), "soil", KLW * 0.7)
    p.shape(circle(35, 10, 2), "soil", KLW * 0.7)
    p.fill(oval(17, 21, 6, 3), "soil_tone")


@icon("ic_lock")
def _(p, w, h):
    p.stroke(arc(20, 16, 16, 18, 180, 180), p.lw * 2.4)
    p.stroke(arc(20, 16, 16, 18, 180, 180), p.lw * 0.9, "grey")
    p.stroke(poly([(12, 16), (12, 19)], False), p.lw * 2.4)
    p.stroke(poly([(28, 16), (28, 19)], False), p.lw * 2.4)
    p.shape(rrect_c(20, 26, 24, 18, 4), "yellow")
    p.fill(circle(20, 25, 2.2), "ink")
    p.stroke(poly([(20, 26), (20, 30)], False), p.lw * 0.7)


def sun(p, cx, cy, r, facey=False, lw=None):
    lw = p.lw if lw is None else lw
    for i in range(8):
        a = math.radians(i * 45)
        p.shape(xform(rrect_c(0, 0, r * 0.36, r * 0.6, r * 0.18), cx + math.cos(a) * r * 1.38,
                      cy + math.sin(a) * r * 1.38, i * 45 + 90), "yellow", lw * 0.8)
    p.shape(circle(cx, cy, r), "yellow", lw)
    if facey:
        face(p, cx, cy, r / 9, gap=r * 0.38)


@icon("ic_sun")
def _(p, w, h):
    sun(p, 20, 20, 9.5)


@icon("ic_cloud")
def _(p, w, h):
    p.shape(cloud_path(20, 21, 34, 20), "white")


@icon("ic_rain")
def _(p, w, h):
    for x in (12, 20, 28):
        p.shape(teardrop(x, 32, 5, 8), "water", p.lw * 0.7)
    p.shape(cloud_path(20, 15, 34, 20), "cloud_tone")


def sparkle(cx, cy, r):
    return blob([(cx, cy - r), (cx + r * 0.22, cy - r * 0.22), (cx + r, cy), (cx + r * 0.22, cy + r * 0.22),
                 (cx, cy + r), (cx - r * 0.22, cy + r * 0.22), (cx - r, cy), (cx - r * 0.22, cy - r * 0.22)], 0.35)


@icon("ic_sparkle")
def _(p, w, h):
    p.shape(sparkle(18, 20, 15), "yellow")
    p.shape(sparkle(32, 8, 5), "yellow", p.lw * 0.7)


@icon("ic_star")
def _(p, w, h):
    p.shape(star(20, 21, 16, 8), "yellow")


@icon("ic_zzz")
def _(p, w, h):
    for x, y, s in ((24, 12, 1.0), (12, 28, 0.7)):
        pts = [(x - 7 * s, y - 7 * s), (x + 7 * s, y - 7 * s), (x - 7 * s, y + 7 * s), (x + 7 * s, y + 7 * s)]
        p.stroke(poly(pts, False), p.lw * 2.6 * s)
        p.stroke(poly(pts, False), p.lw * 1.1 * s, "white")


@icon("ic_flame")
def _(p, w, h):
    f = blob([(20, 3), (27, 13), (32, 24), (28, 34), (20, 37), (12, 34), (8, 24), (13, 15), (16, 19)], 0.8)
    p.shape(f, "carrot")
    p.fill(blob([(20, 18), (25, 27), (23, 33), (17, 33), (15, 27)], 0.8), "yellow")


@icon("ic_trophy")
def _(p, w, h):
    for s in (-1, 1):
        p.stroke(arc(20 + s * 12, 14, 10, 10, 90 - s * 90 - 90, 180 if s > 0 else -180), p.lw * 2.2)
        p.stroke(arc(20 + s * 12, 14, 10, 10, 90 - s * 90 - 90, 180 if s > 0 else -180), p.lw * 0.7, "yellow")
    p.shape(rrect_c(20, 34, 18, 5, 2), "wood")
    p.shape(rrect_c(20, 29, 5, 6, 1), "yellow_tone")
    p.shape(blob([(9, 7), (31, 7), (29, 19), (20, 26), (11, 19)], 0.6), "yellow")
    p.fill(star(20, 14, 4.5, 2.2), "white")


@icon("ic_note")
def _(p, w, h):
    p.stroke(poly([(15, 29), (15, 9), (31, 6), (31, 26)], False), p.lw * 2.3)
    p.stroke(poly([(15, 29), (15, 9), (31, 6), (31, 26)], False), p.lw * 0.6, "blue")
    p.shape(oval(11, 30, 10, 8), "blue")
    p.shape(oval(27, 27, 10, 8), "blue")


@icon("ic_hat")
def _(p, w, h):
    p.shape(oval(20, 25, 36, 12), "straw")
    cr = blob([(10, 25), (11, 15), (20, 10), (29, 15), (30, 25), (20, 27)])
    p.fill(cr, "straw")
    p.save()
    p.clip(cr)
    p.fill(rrect(0, 19, 40, 5, 0), "band")
    p.restore()
    p.stroke(cr)


# ================================================================= UI GLYPHS (white, recoloured) 32px (x2)
def glyph(name, ns=2):
    return asset("icon", name, 16 * ns, 16 * ns, ns, 0)


def gpen(p, w):
    p.c.scale(w / 32, w / 32)


def gstroke(p, path, width=5.2):
    p.stroke(path, width, "white")


@glyph("g_back")
def _(p, w, h):
    gpen(p, w)
    gstroke(p, poly([(7, 16), (25, 16)], False))
    gstroke(p, poly([(15, 8), (7, 16), (15, 24)], False))


@glyph("g_check")
def _(p, w, h):
    gpen(p, w)
    gstroke(p, poly([(6, 17), (13, 24), (26, 9)], False), 5.6)


@glyph("g_close")
def _(p, w, h):
    gpen(p, w)
    gstroke(p, poly([(8, 8), (24, 24)], False))
    gstroke(p, poly([(24, 8), (8, 24)], False))


@glyph("g_minus")
def _(p, w, h):
    gpen(p, w)
    gstroke(p, poly([(7, 16), (25, 16)], False))


@glyph("g_plus")
def _(p, w, h):
    gpen(p, w)
    gstroke(p, poly([(7, 16), (25, 16)], False))
    gstroke(p, poly([(16, 7), (16, 25)], False))


@glyph("g_mute")
def _(p, w, h):
    gpen(p, w)
    p.fill(blob([(3, 12), (9, 12), (16, 6), (16, 26), (9, 20), (3, 20)], 0.2), "white")
    gstroke(p, poly([(21, 12), (28, 20)], False), 3.6)
    gstroke(p, poly([(28, 12), (21, 20)], False), 3.6)


@glyph("g_pause", 3)
def _(p, w, h):
    gpen(p, w)
    p.fill(rrect_c(11, 16, 6.5, 20, 3.2), "white")
    p.fill(rrect_c(21, 16, 6.5, 20, 3.2), "white")


@glyph("g_play", 3)
def _(p, w, h):
    gpen(p, w)
    p.fill(blob([(10, 6), (26, 16), (10, 26)], 0.3), "white")


@glyph("g_reset")
def _(p, w, h):
    gpen(p, w)
    gstroke(p, arc(16, 17, 18, 18, -60, 290), 4.4)
    p.fill(blob([(21, 3), (27, 10), (19, 13)], 0.3), "white")


@glyph("g_skip")
def _(p, w, h):
    gpen(p, w)
    p.fill(blob([(6, 7), (21, 16), (6, 25)], 0.3), "white")
    p.fill(rrect_c(24, 16, 5, 18, 2.5), "white")


# ================================================================= DECOR 64x64 (x2)
DW = 64
DLW = 3.2


def decor(name):
    return asset("decor", name, DW, DW, 2, DLW)


@decor("dc_sunflower")
def _(p, w, h):
    p.stroke(curve([(32, 62), (33, 44), (32, 30)]), p.lw * 2.0)
    p.stroke(curve([(32, 62), (33, 44), (32, 30)]), p.lw * 0.8, "stem")
    leaf(p, 33, 50, 16, 10, 60, vein=True)
    leaf(p, 32, 54, 14, 9, -60, vein=True)
    for i in range(10):
        p.shape(xform(oval(0, -12, 8, 12), 32, 22, i * 36), "yellow", p.lw * 0.85)
    p.shape(circle(32, 22, 9.5), "wood")
    face(p, 32, 21, 1.3, gap=4.4)


@decor("dc_fence")
def _(p, w, h):
    for y in (30, 46):
        p.shape(rrect_c(32, y, 60, 6, 3), "paper", p.lw * 0.85)
    for x in (12, 32, 52):
        p.shape(blob([(x - 7, 60), (x - 7, 22), (x, 14), (x + 7, 22), (x + 7, 60)], 0.15), "paper")


@decor("dc_scarecrow")
def _(p, w, h):
    p.shape(rrect_c(32, 46, 5, 34, 2.5), "wood")
    p.shape(rrect_c(32, 33, 46, 5, 2.5), "wood")
    p.shape(blob([(20, 30), (44, 30), (42, 48), (22, 48)], 0.4), "blue")
    p.shape(circle(32, 21, 10), "F2DDB0")
    face(p, 32, 21, 1.1, gap=4.0)
    p.shape(oval(32, 14, 32, 7), "straw")
    p.shape(blob([(24, 14), (25, 6), (32, 3), (39, 6), (40, 14)]), "straw")


@decor("dc_birdhouse")
def _(p, w, h):
    p.shape(rrect_c(32, 50, 6, 26, 3), "wood")
    p.shape(rrect_c(32, 30, 28, 24, 4), "water")
    p.shape(circle(32, 30, 5), "ink", 0)
    p.shape(blob([(13, 22), (32, 6), (51, 22), (48, 24), (32, 12), (16, 24)], 0.2), "red")
    p.shape(rrect_c(32, 39, 10, 3, 1.5), "wood", p.lw * 0.6)


@decor("dc_gnome_pot")
def _(p, w, h):
    for x, col, a in ((22, "pink", -12), (32, "red", 0), (43, "yellow", 12)):
        p.stroke(curve([(32, 44), (x, 28)]), p.lw * 1.8)
        p.stroke(curve([(32, 44), (x, 28)]), p.lw * 0.6, "stem")
        t = xform(blob([(-7, -6), (-3, -2), (0, -8), (3, -2), (7, -6), (6, 4), (0, 8), (-6, 4)], 0.5), x, 22, a)
        p.shape(t, col)
    leaf(p, 32, 42, 14, 8, -40)
    leaf(p, 32, 42, 14, 8, 40)
    p.shape(poly([(16, 42), (48, 42), (44, 61), (20, 61)]), "pumpkin_tone")
    p.shape(rrect_c(32, 43, 36, 8, 3), "pumpkin")


@decor("dc_lamp")
def _(p, w, h):
    p.fill(circle(32, 20, 18), C("yellow", 80))
    p.shape(rrect_c(32, 46, 5, 30, 2.5), "grey_tone")
    p.shape(rrect_c(32, 22, 18, 20, 5), "FFE9A0")
    p.fill(oval(32, 23, 8, 10), "white")
    p.shape(blob([(20, 13), (32, 5), (44, 13)], 0.3), "grey_tone")
    p.shape(rrect_c(32, 33, 22, 4, 2), "grey_tone")


# ================================================================= GAME / SCENE
@asset("game", "gm_basket", 120, 72, 3, 4.4)
def _(p, w, h):
    p.stroke(arc(60, 30, 76, 48, 180, 180), p.lw * 2.6)
    p.stroke(arc(60, 30, 76, 48, 180, 180), p.lw * 1.2, "wood")
    b = blob([(6, 30), (114, 30), (106, 62), (60, 68), (14, 62)], 0.45)
    p.fill(b, "wood")
    p.save()
    p.clip(b)
    for y in (42, 54):
        p.stroke(curve([(0, y), (60, y + 3), (120, y)]), p.lw * 0.7, "wood_tone")
    for x in range(18, 110, 14):
        p.stroke(curve([(x, 32), (x + (x - 60) * 0.08, 68)]), p.lw * 0.6, "wood_tone")
    p.restore()
    p.stroke(b)
    p.shape(rrect_c(60, 30, 112, 10, 5), "wood_tone")


@asset("game", "gm_bug", 32, 32, 2, 2.6)
def _(p, w, h):
    for s in (-1, 1):
        p.stroke(curve([(16 + s * 3, 8), (16 + s * 6, 3)]), p.lw * 0.8)
    p.shape(circle(16, 10, 6), "ink", 0)
    b = circle(16, 19, 11)
    p.fill(b, "red")
    p.stroke(poly([(16, 9), (16, 30)], False), p.lw * 0.8)
    for x, y in ((11, 16), (21, 16), (11, 23), (21, 23)):
        p.fill(circle(x, y, 2.2), "ink")
    p.stroke(b)
    p.fill(circle(13.5, 9, 1.3), "white")
    p.fill(circle(18.5, 9, 1.3), "white")


def tree(p, w, h, shake=False):
    p.save()
    p.shape(blob([(84, 186), (88, 120), (96, 108), (104, 120), (108, 186)], 0.3), "wood")
    p.stroke(curve([(96, 150), (96, 172)]), p.lw * 0.6, "wood_tone")
    if shake:
        p.rot(4, 96, 150)
    can = union(circle(96, 70, 54), circle(52, 92, 36), circle(140, 92, 36), circle(70, 50, 34),
                circle(122, 50, 34), oval(96, 112, 120, 40))
    p.shape(can, "8ED36B")
    for x, y, r in ((60, 70, 9), (128, 62, 8), (100, 100, 10), (80, 36, 7), (140, 104, 7), (44, 104, 7)):
        p.fill(circle(x, y, r), "7CC461")
    p.restore()
    if shake:
        for s in (-1, 1):
            for i in range(2):
                p.stroke(curve([(96 + s * (82 + i * 8), 50 + i * 26), (96 + s * (88 + i * 8), 64 + i * 26)]),
                         p.lw * 0.8)
        leaf(p, 30, 150, 14, 9, -60)
        leaf(p, 166, 140, 14, 9, 70)


@asset("game", "gm_tree", 192, 192, 3, 5.0)
def _(p, w, h):
    tree(p, w, h)


@asset("game", "gm_tree_shake", 192, 192, 3, 5.0)
def _(p, w, h):
    tree(p, w, h, True)


def turnip_big(p, cx, cy, s, eyes, mouth):
    for a in (-32, 0, 32):
        leaf(p, cx, cy - 22 * s, 34 * s, 22 * s, a, vein=True)
    bulb = blob([(cx, cy - 26 * s), (cx + 26 * s, cy - 12 * s), (cx + 28 * s, cy + 10 * s), (cx + 14 * s, cy + 26 * s),
                 (cx, cy + 32 * s), (cx - 14 * s, cy + 26 * s), (cx - 28 * s, cy + 10 * s),
                 (cx - 26 * s, cy - 12 * s)])
    p.fill(bulb, "turnip")
    p.save()
    p.clip(bulb)
    p.fill(rrect(cx - 40 * s, cy - 40 * s, 80 * s, 34 * s, 0), "turnip_top")
    p.restore()
    p.stroke(bulb)
    p.stroke(curve([(cx, cy + 32 * s), (cx + 2 * s, cy + 40 * s)]), p.lw * 0.8)
    face(p, cx, cy + 6 * s, 2.3 * s, eyes=eyes, mouth=mouth, gap=10 * s)


@asset("game", "gm_turnip_pull_0", 128, 128, 4, 4.6)
def _(p, w, h):
    turnip_big(p, 64, 84, 1.3, "shut", "strain")
    soil(p, w, 110, 122, 36)


@asset("game", "gm_turnip_pull_1", 128, 128, 4, 4.6)
def _(p, w, h):
    turnip_big(p, 64, 72, 1.25, "happy", "o")
    for x, y, r in ((24, 108, 5), (100, 104, 4), (38, 118, 3), (90, 118, 4)):
        p.shape(circle(x, y, r), "soil", p.lw * 0.7)


@asset("game", "gm_sun_big", 64, 64, 2, 3.2)
def _(p, w, h):
    sun(p, 32, 32, 16, True)


@asset("game", "gm_cloud_big", 80, 40, 2, 3.2)
def _(p, w, h):
    p.shape(cloud_path(40, 21, 72, 34), "white")
    face(p, 44, 27, 1.15, gap=7)


@asset("game", "gm_raindrop", 16, 24, 2, 2.2)
def _(p, w, h):
    drop(p, 8, 14, 12, 18)


@asset("game", "gm_pot_big", 96, 96, 3, 4.4)
def _(p, w, h):
    steam(p, (34, 48, 62), 30, 6, p.lw * 0.9)
    for s in (-1, 1):
        p.shape(rrect_c(48 + s * 40, 56, 14, 10, 4), "red_tone")
    p.shape(rrect_c(48, 62, 76, 46, 14), "red")
    p.shape(rrect_c(48, 40, 84, 10, 5), "red_tone")
    p.fill(oval(48, 64, 26, 12), "white")
    p.fill(heart(48, 64, 10), "red")


# ================================================================= DIGITS 36x54 (x3), white
DGW, DGH = 36, 54
DSW = 9.0   # stroke


def dg(name, w=DGW):
    return asset("digit", name, w, DGH, 3, 0)


def dstroke(p, path):
    p.stroke(path, DSW, "white")


x0, x1, y0, y1 = 7.5, 28.5, 7, 47
ym = 27


@dg("dg_0")
def _(p, w, h):
    dstroke(p, rrect(x0, y0, x1 - x0, y1 - y0, 10.5))


@dg("dg_1")
def _(p, w, h):
    dstroke(p, poly([(11, 14), (20, y0), (20, y1)], False))


@dg("dg_2")
def _(p, w, h):
    pth = curve([(x0, 15), (13, y0 + 1), (21, y0), (x1, 14), (x1 - 2, 23), (x0, y1)], 0.9)
    pth.lineTo(x1, y1)
    dstroke(p, pth)


@dg("dg_3")
def _(p, w, h):
    dstroke(p, curve([(x0, 12), (14, y0), (23, y0 + 0.5), (x1 - 1, 15), (24, ym - 1), (16, ym)], 0.9))
    dstroke(p, curve([(16, ym), (25, ym + 2), (x1, 37), (24, y1 - 0.5), (14, y1), (x0, 42)], 0.9))


@dg("dg_4")
def _(p, w, h):
    dstroke(p, poly([(23, y1), (23, y0), (x0, 33), (x1 + 1, 33)], False))


@dg("dg_5")
def _(p, w, h):
    pth = poly([(x1, y0), (x0 + 1, y0), (x0, 25)], False)
    dstroke(p, pth)
    dstroke(p, curve([(x0, 25), (16, 22), (25, 24), (x1, 34), (25, 44), (16, y1), (x0, 43)], 0.9))


@dg("dg_6")
def _(p, w, h):
    dstroke(p, curve([(25, y0), (14, 13), (x0, 26), (x0, 37)], 0.9))
    dstroke(p, oval(18, 36, x1 - x0, 22))


@dg("dg_7")
def _(p, w, h):
    dstroke(p, poly([(x0, y0), (x1, y0), (14, y1)], False))


@dg("dg_8")
def _(p, w, h):
    dstroke(p, oval(18, 17, 18, 20))
    dstroke(p, oval(18, 37, 22, 20))


@dg("dg_9")
def _(p, w, h):
    p.save()
    p.rot(180, 18, 27)
    dstroke(p, curve([(25, y0), (14, 13), (x0, 26), (x0, 37)], 0.9))
    dstroke(p, oval(18, 36, x1 - x0, 22))
    p.restore()


@dg("dg_colon", 12)
def _(p, w, h):
    p.fill(circle(6, 18, 5), "white")
    p.fill(circle(6, 38, 5), "white")
