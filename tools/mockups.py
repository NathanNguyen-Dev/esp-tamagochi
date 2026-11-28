"""v2 "Tuffet's Garden" screen mockups (466x466, round mask), composed from the real sprites + LVGL fonts.

Coordinates here mirror DESIGN.md. Called from preview_sprites.py.
"""
import math
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from artlib import LvFont, sprite  # noqa: E402

S = 466
C = 233
SS = 4
DISC_R = 198      # scene disc radius
FRAME_W = 6       # cream frame ring 198..204


def hx(h, a=255):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)


# UI palette (DESIGN.md §2.2)
BG = hx("000000")
INK = hx("2A1E1B")
PAPER = hx("FFF4DE")
PAPER2 = hx("F3E3C3")
PAPER3 = hx("E6D2AC")
FRAME = hx("FFF4DE")
SKY = hx("A9DEF9")
SKY_DUSK = hx("F9C59A")
SKY_NIGHT = hx("26315F")
HILL_BACK = hx("3F9440")
HILL = hx("62B544")
HILL_SHADOW = hx("357F37")
SOIL = hx("9A6440")
SOIL_DARK = hx("6E4428")
RED = hx("E8473E")
BLUE = hx("2F6FD6")
YELLOW = hx("FFD23F")
GREEN = hx("6CC24A")
ORANGE = hx("F58A2A")
PINK = hx("FF5D7A")
WATER = hx("7CCBF2")
DOT_OFF = hx("5A4E48")
TXT_DIM = hx("7A6A5E")    # secondary text on paper
TXT_ON_BLACK = hx("FFF4DE")
TRACK = hx("3A302B")
MUTE = hx("A89A8C")

F = {}


def fonts():
    if not F:
        F["u16"] = LvFont("lv_font_unscii_16.c")
        F["u8"] = LvFont("lv_font_unscii_8.c")
        for n in (12, 14, 16, 20, 24, 28):
            F[n] = LvFont(f"lv_font_montserrat_{n}.c")


class Screen:
    def __init__(self):
        fonts()
        self.img = Image.new("RGBA", (S, S), BG)

    def _vec(self, fn, clip_disc=False):
        layer = Image.new("RGBA", (S * SS, S * SS), (0, 0, 0, 0))
        fn(ImageDraw.Draw(layer), SS)
        layer = layer.resize((S, S), Image.LANCZOS)
        if clip_disc:
            m = Image.new("L", (S * SS, S * SS), 0)
            ImageDraw.Draw(m).ellipse([(C - DISC_R) * SS, (C - DISC_R) * SS, (C + DISC_R) * SS, (C + DISC_R) * SS],
                                      fill=255)
            m = m.resize((S, S), Image.LANCZOS)
            a = Image.composite(layer.getchannel("A"), Image.new("L", (S, S), 0), m)
            layer.putalpha(a)
        self.img.alpha_composite(layer)

    def circle(self, cx, cy, d, fill=None, stroke=None, sw=0, clip=False):
        r = d / 2
        self._vec(lambda dr, k: dr.ellipse([(cx - r) * k, (cy - r) * k, (cx + r) * k, (cy + r) * k], fill=fill,
                                           outline=stroke, width=int(sw * k) if stroke else 0), clip)

    def ellipse(self, cx, cy, w, h, fill=None, stroke=None, sw=0, clip=False):
        self._vec(lambda dr, k: dr.ellipse([(cx - w / 2) * k, (cy - h / 2) * k, (cx + w / 2) * k, (cy + h / 2) * k],
                                           fill=fill, outline=stroke, width=int(sw * k) if stroke else 0), clip)

    def rrect(self, x, y, w, h, rad, fill=None, stroke=None, sw=0, clip=False):
        self._vec(lambda dr, k: dr.rounded_rectangle([x * k, y * k, (x + w) * k - 1, (y + h) * k - 1], radius=rad * k,
                                                     fill=fill, outline=stroke,
                                                     width=int(sw * k) if stroke else 0), clip)

    def polygon(self, pts, fill, clip=False):
        self._vec(lambda dr, k: dr.polygon([(x * k, y * k) for x, y in pts], fill=fill), clip)

    def arc(self, r_outer, width, a0, a1, color, rounded=True, cx=C, cy=C):
        def f(dr, k):
            ro = r_outer * k
            dr.arc([cx * k - ro, cy * k - ro, cx * k + ro, cy * k + ro], a0, a1, fill=color, width=int(width * k))
            if rounded:
                rm = (r_outer - width / 2) * k
                for a in (a0, a1):
                    t = math.radians(a)
                    px, py = cx * k + rm * math.cos(t), cy * k + rm * math.sin(t)
                    rr = width * k / 2
                    dr.ellipse([px - rr, py - rr, px + rr, py + rr], fill=color)
        self._vec(f)

    def overlay(self, color):
        self.img.alpha_composite(Image.new("RGBA", (S, S), color))

    def spr(self, name, cx, cy, scale, tint=None, alpha=255, dim=None):
        im = sprite(name, scale, tint=tint)
        if dim is not None:
            col = Image.new("RGBA", im.size, dim[:3] + (255,))
            a = im.getchannel("A")
            im = Image.blend(im, col, dim[3] / 255)
            im.putalpha(a)
        if alpha != 255:
            im.putalpha(im.getchannel("A").point(lambda v: v * alpha // 255))
        self.img.alpha_composite(im, (int(cx - im.size[0] / 2), int(cy - im.size[1] / 2)))

    def text(self, size, cx, cy, s, color, align="center"):
        font = F[size]
        if align == "center":
            font.draw_centered(self.img, cx, cy, s, color)
        elif align == "left":
            font.draw(self.img, int(cx), int(cy - font.line_height / 2), s, color)
        else:
            font.draw(self.img, int(cx - font.width(s)), int(cy - font.line_height / 2), s, color)

    def tw(self, size, s):
        return F[size].width(s)

    def digits(self, s, cx, cy, scale, color=INK):
        # mirrors Digits::set(): glyph width + 1 px (sprites are native-res; spr_get(src, scale))
        ims = [sprite("dg_colon" if ch == ":" else f"dg_{ch}", scale, tint=color[:3]) for ch in s]
        total = sum(im.size[0] for im in ims) + (len(s) - 1)
        x = cx - total / 2
        for im in ims:
            self.img.alpha_composite(im, (int(x), int(cy - im.size[1] / 2)))
            x += im.size[0] + 1

    def page_dots(self, active, n=5, y=446, on_paper=False):
        w_total = (n - 1) * 14 + 22
        x = C - w_total / 2
        for i in range(n):
            if i == active:
                self.rrect(x, y - 4, 22, 8, 4, fill=INK if on_paper else PAPER)
                x += 22 + 6
            else:
                self.circle(x + 4, y, 8, fill=PAPER3 if on_paper else DOT_OFF)
                x += 14

    def save(self, path):
        mask = Image.new("L", (S * SS, S * SS), 0)
        ImageDraw.Draw(mask).ellipse([0, 0, S * SS - 1, S * SS - 1], fill=255)
        mask = mask.resize((S, S), Image.LANCZOS)
        out = Image.composite(self.img, Image.new("RGBA", (S, S), (38, 36, 44, 255)), mask)
        out.convert("RGB").save(path)


# ------------------------------------------------------------------ building blocks
def _anchors():
    anc = {}
    for line in open(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "art", "png",
                                  "anchors.txt")):
        if line.strip() and not line.startswith("#"):
            kind, f, x, y = line.split()
            anc[(kind, f)] = (int(x), int(y))
    return anc


def harvest(sc, form, cx, cy, scale, item, pose="harvest", kind="hold"):
    """Empty-paw pose + it_* overlay at spr_pet_hold / spr_pet_eat_hold (v4)."""
    sc.spr(f"{form}_{pose}", cx, cy, scale)
    ax, ay = _anchors()[(kind, form)]
    k = scale / 3
    sc.spr(item, cx + (ax - 90) * k, cy + (ay - 96) * k, scale if kind == "hold" else scale - 1)


def eating(sc, form, cx, cy, scale, item, pose="eat_1"):
    harvest(sc, form, cx, cy, scale, item, pose, "eat")


def disc(sc, fill):
    sc.circle(C, C, DISC_R * 2, fill=fill)


def frame(sc):
    sc.circle(C, C, (DISC_R + FRAME_W / 2) * 2, stroke=FRAME, sw=FRAME_W)


def hills(sc, top=282, night=False, field=False):
    back = hx("3F6B3A") if night else HILL_BACK
    front = hx("4F7F45") if night else HILL
    sc.circle(110, top + 360, 720, fill=back, stroke=INK, sw=3, clip=True)      # back hill: centre (110,642) r 360
    sc.circle(330, top + 478, 940, fill=front, stroke=INK, sw=3, clip=True)     # front hill: centre (330,760) r 470
    if not field:
        # v3 cuteness pass: tiny static meadow flowers (Ø7 PAPER/PINK/YELLOW circles, no border), DESIGN.md §2.6
        for x, y, col in MEADOW_FLOWERS:
            sc.circle(x, y + top - 282, 7, fill=hx("C9D9E8") if night else col)


MEADOW_FLOWERS = [(76, 330, PAPER), (150, 352, PINK), (300, 338, PAPER), (352, 318, YELLOW), (404, 352, PINK),
                  (118, 300, YELLOW), (262, 378, PAPER)]


def sky_scene(sc, sky=SKY, night=False, top=282):
    disc(sc, sky)
    if night:
        for x, y, s in [(120, 120, 1), (170, 80, 1), (300, 90, 1), (380, 170, 1), (90, 200, 1), (250, 140, 1)]:
            sc.spr("ic_star", x, y, s)
        sc.spr("ic_sleep", 345, 128, 3)
    hills(sc, top, night)


def chip(sc, y, text, color=INK, icon=None, size=16, fill=PAPER):
    w = sc.tw(size, text) + 30 + (26 if icon else 0)
    sc.rrect(C - w / 2, y - 16, w, 32, 16, fill=fill, stroke=INK, sw=2)
    x = C - w / 2 + 15
    if icon:
        sc.spr(icon, x + 10, y, 1)
        x += 26
    sc.text(size, x, y, text, color, align="left")


def btn(sc, cx, cy, d, icon, scale=2, fill=PAPER, ring=INK, alpha=255, label=None):
    sc.circle(cx, cy, d, fill=fill[:3] + (alpha,), stroke=ring[:3] + (alpha,), sw=3)
    sc.spr(icon, cx, cy - (8 if label else 0), scale, alpha=alpha, tint=INK[:3] if icon.startswith("g_") else None)
    if label:
        sc.text(12, cx, cy + 26, label, INK if alpha == 255 else MUTE)


def pill(sc, cx, cy, w, h, text, fill, tcol=INK, size=16):
    sc.rrect(cx - w / 2, cy - h / 2, w, h, h / 2, fill=fill, stroke=INK, sw=3)
    sc.text(size, cx, cy, text, tcol)


STAT_ARCS = [  # name, start, end, colour, icon, mid angle
    ("hunger", 200, 240, ORANGE, "ic_food", 220),
    ("happy", 120, 160, PINK, "ic_heart", 140),
    ("energy", 300, 340, YELLOW, "ic_bolt", 320),
    ("clean", 20, 60, WATER, "ic_drop", 40),
]


def stat_ring(sc, v, alpha=255):
    for name, a0, a1, col, icon, mid in STAT_ARCS:
        sc.arc(219, 9, a0, a1, TRACK[:3] + (alpha,))
        val = v[name]
        if val > 0:
            sc.arc(219, 9, a0, a0 + (a1 - a0) * val / 100, (RED if val < 25 else col)[:3] + (alpha,))
        t = math.radians(mid)
        ix, iy = C + 172 * math.cos(t), C + 172 * math.sin(t)
        sc.circle(ix, iy, 40, fill=PAPER[:3] + (alpha,), stroke=(RED if val < 25 else INK)[:3] + (alpha,), sw=3)
        sc.spr(icon, ix, iy, 1, alpha=alpha)


def clock_row(sc, clock="14:32", coins=128, batt=87, col=INK, timer=None):
    sc.digits(clock, C, 62, 2, col)
    if timer:
        sc.rrect(C - 64, 87, 128, 28, 14, fill=PAPER, stroke=RED, sw=3)
        sc.spr("ic_study", C - 40, 101, 1)
        sc.text(16, C + 10, 101, timer, RED)
        return
    sc.rrect(C - 82, 87, 164, 28, 14, fill=PAPER, stroke=INK, sw=2)
    sc.spr("ic_coin", C - 62, 101, 1)
    sc.text(16, C - 48, 101, str(coins), INK, align="left")
    bx = C + 12
    sc.rrect(bx, 95, 22, 12, 3, stroke=INK, sw=2)
    sc.rrect(bx + 22, 98, 3, 6, 1, fill=INK)
    sc.rrect(bx + 3, 98, int(16 * batt / 100), 6, 1, fill=GREEN)
    sc.text(16, bx + 30, 101, f"{batt}%", INK, align="left")


def care_button(sc, icon="ic_heart", alpha=255):
    btn(sc, C, 398, 68, icon, 2, alpha=alpha)


PET_Y = 222
VOK = dict(hunger=78, happy=86, energy=64, clean=90)


# ------------------------------------------------------------------ HOME
def scr_home(out, form="bun", pose="idle_0", vals=VOK, msg=None, mess=0, name="home", timer=None, decor=True):
    sc = Screen()
    sky_scene(sc)
    sc.spr("gm_cloud_big", 116, 196, 2)
    sc.spr("gm_cloud_big", 350, 186, 1)
    if decor:
        sc.spr("dc_fence", 98, 262, 2)
        sc.spr("dc_sunflower", 372, 262, 2)
    sc.ellipse(C, PET_Y + 92, 120, 16, fill=HILL_SHADOW)
    for i, (mx, my) in enumerate([(148, 322), (322, 326), (110, 296)][:mess]):
        sc.spr("ic_mud", mx, my, 3)
    sc.spr(f"{form}_{pose}", C, PET_Y, 3)
    frame(sc)
    stat_ring(sc, vals)
    clock_row(sc, timer=timer)
    if msg:
        chip(sc, 346, msg[0], msg[1], msg[2] if len(msg) > 2 else None)
    care_button(sc)
    sc.page_dots(1)
    sc.save(os.path.join(out, f"screen_{name}.png"))


def scr_home_night(out):
    sc = Screen()
    sky_scene(sc, SKY_NIGHT, night=True)
    sc.spr("dc_lamp", 372, 262, 2)
    sc.ellipse(C, PET_Y + 92, 120, 16, fill=hx("33572F"))
    sc.spr("bun_sleep_0", C, PET_Y, 3, dim=hx("1A2350", 110))
    sc.spr("ic_zzz", 316, 132, 2)
    sc.spr("ic_zzz", 346, 100, 1)
    frame(sc)
    stat_ring(sc, dict(hunger=60, happy=80, energy=35, clean=85), alpha=90)
    clock_row(sc, clock="23:48", col=PAPER)
    chip(sc, 346, "Sleeping • lights off", hx("5A5F86"))
    care_button(sc, "ic_sleep", alpha=230)
    sc.page_dots(1)
    sc.save(os.path.join(out, "screen_home_night.png"))


CARE_ITEMS = [  # angle, icon, label, enabled
    (-90, "ic_feed", "FEED", True),
    (-30, "ic_play", "GAMES", True),
    (30, "ic_bath", "BATH", True),
    (90, "ic_sleep", "SLEEP", True),
    (150, "ic_med", "MEDS", False),
    (210, "ic_kitchen", "COOK", True),
]


def scr_care(out):
    sc = Screen()
    sky_scene(sc)
    sc.spr("bun_idle_0", C, PET_Y, 3)
    frame(sc)
    sc.overlay(hx("000000", 165))
    for ang, icon, label, en in CARE_ITEMS:
        t = math.radians(ang)
        x, y = C + 148 * math.cos(t), C + 148 * math.sin(t)
        btn(sc, x, y, 88, icon, 2, alpha=255 if en else 110, label=label)
    sc.circle(C, C, 104, fill=YELLOW, stroke=INK, sw=3)
    sc.text(20, C, C - 14, "Care", INK)
    sc.spr("g_close", C, C + 18, 2, tint=INK[:3])
    sc.save(os.path.join(out, "screen_care.png"))


PANTRY = [("carrot", 5), ("strawberry", 3), ("apple", 2), ("soup", 1), ("pie", 1), ("salad", 0)]


def scr_feed(out):
    sc = Screen()
    disc(sc, PAPER2)
    frame(sc)
    for i, (it, n) in enumerate(PANTRY):
        t = math.radians(-90 + i * 60)
        x, y = C + 142 * math.cos(t), C + 142 * math.sin(t)
        sel = it == "soup"
        sc.circle(x, y, 92, fill=PAPER if n else PAPER3, stroke=RED if sel else INK, sw=4 if sel else 3)
        sc.spr(f"it_{it}", x, y - 4, 3, alpha=255 if n else 90)
        sc.rrect(x + 14, y + 22, 34, 22, 11, fill=INK if n else MUTE)
        sc.text(14, x + 31, y + 33, f"x{n}", PAPER)
    sc.circle(C, C, 150, fill=PAPER, stroke=INK, sw=3)
    sc.text(16, C, C - 44, "Carrot Soup", INK)
    sc.text(12, C, C - 22, "+45 food  +10 joy", TXT_DIM)
    pill(sc, C, C + 14, 96, 40, "Eat", RED, PAPER, 20)
    sc.text(12, C, C + 52, "tap a dish", TXT_DIM)
    sc.save(os.path.join(out, "screen_feed.png"))


# ------------------------------------------------------------------ GARDEN
PLOTS = [(130, 204), (233, 204), (336, 204), (130, 296), (233, 296), (336, 296)]


def plot(sc, cx, cy, crop=None, badge=None):
    sc.rrect(cx - 46, cy - 18, 92, 40, 14, fill=SOIL, stroke=INK, sw=3)
    for dx in (-24, 0, 24):
        sc.rrect(cx + dx - 8, cy - 2, 16, 4, 2, fill=SOIL_DARK)
    if crop:
        sc.spr(crop, cx, cy - 24, 3)
    if badge:
        icon, ring = badge
        sc.circle(cx + 38, cy - 50, 30, fill=PAPER, stroke=ring, sw=2)
        sc.spr(icon, cx + 38, cy - 50, 1)


def garden_base(sc, title="Garden"):
    disc(sc, SKY)
    sc.circle(C, 610, 920, fill=HILL, stroke=INK, sw=3, clip=True)
    sc.spr("dc_scarecrow", 82, 240, 2) if False else None
    sc.text(20, C, 62, title, INK)
    sc.rrect(C - 50, 82, 100, 26, 13, fill=PAPER, stroke=INK, sw=2)
    sc.spr("ic_coin", C - 30, 95, 1)
    sc.text(16, C - 16, 95, "128", INK, align="left")
    sc.spr("ic_sun", C - 82, 64, 2)


def scr_garden(out):
    sc = Screen()
    garden_base(sc)
    crops = [("crop_carrot_3", ("ic_sparkle", YELLOW)), ("crop_strawberry_2", ("ic_drop", BLUE)),
             ("crop_pumpkin_1", None), ("crop_turnip_3", ("ic_sparkle", YELLOW)), ("crop_seeded", None),
             (None, ("g_plus", INK))]
    for (x, y), (cr, bd) in zip(PLOTS, crops):
        if cr is None:
            plot(sc, x, y)
            sc.circle(x, y - 26, 36, fill=PAPER, stroke=INK, sw=2)
            sc.spr("g_plus", x, y - 26, 1, tint=INK[:3])
        else:
            plot(sc, x, y, cr, bd)
    frame(sc)
    btn(sc, 165, 364, 60, "ic_water", 2)
    btn(sc, 233, 370, 60, "ic_play", 2)
    btn(sc, 301, 364, 60, "ic_market", 2)
    sc.page_dots(2)
    sc.save(os.path.join(out, "screen_garden.png"))


SEEDS = [("carrot", "Carrot", 2, "30 min", -135), ("turnip", "Turnip", 3, "1 h", -45),
         ("pumpkin", "Pumpkin", 10, "4 h", 45), ("strawberry", "Strawberry", 6, "2 h", 135)]


def scr_plant(out):
    sc = Screen()
    garden_base(sc)
    frame(sc)
    sc.overlay(hx("000000", 160))
    for key, nm, price, t, ang in SEEDS:
        a = math.radians(ang)
        x, y = C + 140 * math.cos(a), C + 140 * math.sin(a)
        sel = key == "carrot"
        sc.circle(x, y, 112, fill=PAPER, stroke=RED if sel else INK, sw=4 if sel else 3)
        sc.spr(f"it_seed_{key}", x, y - 16, 2)
        sc.spr("ic_coin", x - 12, y + 28, 1)
        sc.text(14, x, y + 28, str(price), INK, align="left")
        sc.text(12, x, y + 44, t, TXT_DIM)
    sc.circle(C, C, 128, fill=PAPER, stroke=INK, sw=3)
    sc.text(16, C, C - 34, "Carrot seeds", INK)
    sc.text(12, C, C - 14, "ready in 30 min", TXT_DIM)
    pill(sc, C, C + 22, 96, 40, "Plant", GREEN, INK, 20)
    sc.save(os.path.join(out, "screen_plant.png"))


def scr_garden_rain(out):
    sc = Screen()
    garden_base(sc)
    for (x, y), cr in zip(PLOTS, ["crop_carrot_3", "crop_strawberry_3", "crop_pumpkin_2", "crop_turnip_3",
                                  "crop_carrot_1", "crop_turnip_1"]):
        plot(sc, x, y, cr)
    for i in range(22):
        x = 70 + (i * 53) % 330
        y = 130 + (i * 37) % 190
        sc.spr("gm_raindrop", x, y, 2)
    sc.spr("gm_cloud_big", 150, 140, 2)
    sc.spr("gm_cloud_big", 316, 128, 2)
    frame(sc)
    chip(sc, 360, "Study rain! +1 growth", BLUE, "ic_rain")
    sc.page_dots(2)
    sc.save(os.path.join(out, "screen_garden_rain.png"))


def scr_market(out):
    sc = Screen()
    disc(sc, PAPER2)
    # awning: scallops across the top of the disc
    sc.rrect(0, 0, S, 112, 0, fill=RED, clip=True)
    for i in range(8):
        x0 = 20 + i * 54
        if i % 2:
            sc.rrect(x0, 0, 27, 112, 0, fill=PAPER, clip=True)
    for i in range(9):
        sc.circle(20 + i * 54 + 27 / 2 + 6, 112, 32, fill=RED if i % 2 == 0 else PAPER, clip=True)
    sc.ellipse(C, 112, 470, 6, fill=INK, clip=True)
    pill(sc, C, 70, 140, 44, "Market", PAPER, INK, 24)
    # tabs
    sc.rrect(C - 110, 132, 108, 36, 18, fill=YELLOW, stroke=INK, sw=3)
    sc.text(16, C - 56, 150, "Sell", INK)
    sc.rrect(C + 2, 132, 108, 36, 18, fill=PAPER, stroke=INK, sw=3)
    sc.text(16, C + 56, 150, "Buy", TXT_DIM)
    cards = [("carrot", 8, 3), ("turnip", 2, 6), ("strawberry", 5, 9), ("pumpkin", 1, 25), ("apple", 6, 4),
             ("jam", 1, 30)]
    for i, (it, n, price) in enumerate(cards):
        r, c = divmod(i, 2)
        x = 107 + c * 130
        y = 180 + r * 66
        sc.rrect(x, y, 122, 58, 14, fill=PAPER, stroke=INK, sw=2)
        sc.spr(f"it_{it}", x + 28, y + 29, 2)
        sc.text(14, x + 56, y + 19, f"x{n}", TXT_DIM, align="left")
        sc.spr("ic_coin", x + 64, y + 40, 1)
        sc.text(16, x + 76, y + 40, str(price), INK, align="left")
    frame(sc)
    pill(sc, C, 396, 150, 40, "Sell all  +94", GREEN, INK, 16)
    sc.save(os.path.join(out, "screen_market.png"))


def scr_market_buy(out):
    sc = Screen()
    disc(sc, PAPER2)
    sc.rrect(0, 0, S, 112, 0, fill=BLUE, clip=True)
    for i in range(8):
        if i % 2:
            sc.rrect(20 + i * 54, 0, 27, 112, 0, fill=PAPER, clip=True)
    for i in range(9):
        sc.circle(20 + i * 54 + 27 / 2 + 6, 112, 32, fill=BLUE if i % 2 == 0 else PAPER, clip=True)
    pill(sc, C, 70, 140, 44, "Market", PAPER, INK, 24)
    sc.rrect(C - 110, 132, 108, 36, 18, fill=PAPER, stroke=INK, sw=3)
    sc.text(16, C - 56, 150, "Sell", TXT_DIM)
    sc.rrect(C + 2, 132, 108, 36, 18, fill=YELLOW, stroke=INK, sw=3)
    sc.text(16, C + 56, 150, "Buy", INK)
    cards = [("it_seed_carrot", "2"), ("it_seed_strawberry", "6"), ("dc_sunflower", "40"), ("dc_birdhouse", "60"),
             ("dc_scarecrow", "90"), ("dc_lamp", "lock")]
    for i, (it, price) in enumerate(cards):
        r, c = divmod(i, 2)
        x = 107 + c * 130
        y = 180 + r * 66
        sc.rrect(x, y, 122, 58, 14, fill=PAPER, stroke=INK, sw=2)
        sc.spr(it, x + 30, y + 29, 2 if it.startswith("it_") else 1)
        if price == "lock":
            sc.spr("ic_lock", x + 84, y + 29, 1)
            sc.text(12, x + 84, y + 46, "Lv 5", TXT_DIM)
        else:
            sc.spr("ic_coin", x + 70, y + 29, 1)
            sc.text(16, x + 82, y + 29, price, INK, align="left")
    frame(sc)
    sc.rrect(C - 56, 380, 112, 30, 15, fill=PAPER, stroke=INK, sw=2)
    sc.spr("ic_coin", C - 34, 395, 1)
    sc.text(16, C - 20, 395, "128", INK, align="left")
    sc.save(os.path.join(out, "screen_market_buy.png"))


RECIPES = [("soup", "Carrot Soup", [("carrot", 2)], -135), ("salad", "Garden Salad", [("carrot", 1), ("turnip", 1)], -45),
           ("pie", "Pumpkin Pie", [("pumpkin", 1), ("apple", 1)], 45), ("jam", "Jam Toast", [("strawberry", 3)], 135)]


def scr_kitchen(out):
    sc = Screen()
    disc(sc, PAPER)
    # checked tablecloth band
    for r in range(4):
        for c in range(16):
            if (r + c) % 2 == 0:
                sc.rrect(c * 30, 300 + r * 30, 30, 30, 0, fill=hx("F4B9B2"), clip=True)
    sc.ellipse(C, 300, 500, 4, fill=INK, clip=True)
    for key, nm, ings, ang in RECIPES:
        a = math.radians(ang)
        x, y = C + 138 * math.cos(a), C + 138 * math.sin(a)
        ok = key != "pie"
        sel = key == "soup"
        sc.circle(x, y, 96, fill=PAPER, stroke=RED if sel else INK, sw=4 if sel else 3)
        sc.spr(f"it_{key}", x, y - 14, 2, alpha=255 if ok else 110)
        ix = x - (len(ings) * 34 - 4) / 2
        for it, n in ings:
            sc.spr(f"it_{it}", ix + 10, y + 24, 1, alpha=255 if ok else 110)
            sc.text(12, ix + 22, y + 26, f"{n}", INK if ok else RED, align="left")
            ix += 34
    sc.spr("gm_pot_big", C, 222, 3)
    sc.text(20, C, 146, "Kitchen", INK)
    pill(sc, C, 300, 110, 42, "Cook", RED, PAPER, 20)
    frame(sc)
    sc.save(os.path.join(out, "screen_kitchen.png"))


def scr_cooking(out):
    sc = Screen()
    disc(sc, PAPER)
    for r in range(4):
        for c in range(16):
            if (r + c) % 2 == 0:
                sc.rrect(c * 30, 300 + r * 30, 30, 30, 0, fill=hx("F4B9B2"), clip=True)
    sc.ellipse(C, 300, 500, 4, fill=INK, clip=True)
    sc.spr("bun_cook", C, 200, 3)
    for x, y in [(130, 120), (340, 130), (120, 250), (350, 240)]:
        sc.spr("ic_sparkle", x, y, 2)
    frame(sc)
    chip(sc, 346, "Carrot Soup is ready!", RED, "it_soup")
    sc.save(os.path.join(out, "screen_cooking.png"))


# ------------------------------------------------------------------ MINI-GAMES
def timer_ring(sc, frac, col):
    sc.arc(219, 9, 0, 360, TRACK, rounded=False)
    sc.arc(219, 9, 270, 270 + 360 * frac, col)


def scr_game_catch(out):
    sc = Screen()
    disc(sc, SKY)
    sc.circle(C, 800, 880, fill=HILL, stroke=INK, sw=3, clip=True)
    for x, y in [(150, 150), (290, 210), (210, 92)]:
        sc.spr("it_carrot", x, y, 2)
    sc.spr("gm_bug", 330, 130, 2)
    sc.spr("bun_happy", 300, 312, 2) if False else None
    sc.spr("gm_basket", 210, 356, 3)
    sc.spr("it_carrot", 196, 322, 2)
    frame(sc)
    timer_ring(sc, 0.58, ORANGE)
    sc.rrect(C - 60, 46, 120, 32, 16, fill=PAPER, stroke=INK, sw=2)
    sc.spr("it_carrot", C - 34, 62, 1)
    sc.text(16, C - 18, 62, "x 12", INK, align="left")
    sc.save(os.path.join(out, "screen_game_catch.png"))


def scr_game_pull(out):
    sc = Screen()
    disc(sc, SKY)
    sc.circle(C, 740, 880, fill=HILL, stroke=INK, sw=3, clip=True)
    sc.circle(C, 520, 300, fill=SOIL, stroke=INK, sw=3, clip=True)
    # timing meter on an arc above
    sc.arc(176, 18, 200, 340, PAPER)
    sc.arc(176, 18, 200, 340, TRACK) if False else None
    sc.arc(173, 12, 202, 338, hx("E6D2AC"), rounded=True)
    sc.arc(173, 12, 280, 300, GREEN, rounded=True)
    t = math.radians(256)
    sc.circle(C + 167 * math.cos(t), C + 167 * math.sin(t), 28, fill=RED, stroke=INK, sw=3)
    sc.spr("gm_turnip_pull_0", 290, 310, 4)
    sc.spr("kit_harvest", 150, 300, 2) if False else None
    sc.spr("bun_happy", 150, 300, 2)
    frame(sc)
    sc.text(20, C, 120, "Pull!", INK)
    for i in range(5):
        sc.circle(C - 36 + i * 18, 148, 12, fill=GREEN if i < 2 else PAPER, stroke=INK, sw=2)
    sc.save(os.path.join(out, "screen_game_pull.png"))


def scr_game_shake(out):
    sc = Screen()
    disc(sc, SKY)
    sc.circle(C, 790, 880, fill=HILL, stroke=INK, sw=3, clip=True)
    sc.spr("gm_tree_shake", C, 196, 3)
    for x, y in [(180, 150), (270, 120), (300, 190), (200, 210), (236, 168)]:
        sc.spr("it_apple", x, y, 2)
    sc.spr("it_apple", 160, 280, 2)
    sc.spr("it_apple", 320, 300, 2)
    sc.spr("gm_basket", C, 356, 2)
    frame(sc)
    timer_ring(sc, 0.4, RED)
    sc.rrect(C - 108, 40, 216, 34, 17, fill=YELLOW, stroke=INK, sw=3)
    sc.text(16, C, 57, "Shake the board!", INK)
    sc.rrect(C - 48, 378 + 18, 96, 28, 14, fill=PAPER, stroke=INK, sw=2)
    sc.spr("it_apple", C - 26, 410, 1)
    sc.text(16, C - 12, 410, "x 7", INK, align="left")
    sc.save(os.path.join(out, "screen_game_shake.png"))


def scr_game_result(out):
    sc = Screen()
    disc(sc, YELLOW)
    for i in range(12):
        a = i * 30
        sc.arc(198, 198, a - 6, a + 6, hx("FFE27A"), rounded=False)
    sc.circle(C, C, 340, fill=PAPER, stroke=INK, sw=3)
    harvest(sc, "bun", C, 140, 2, "it_carrot")
    sc.text(24, C, 222, "Great haul!", INK)
    sc.text(16, C, 252, "12 carrots caught", TXT_DIM)
    sc.spr("it_carrot", C - 76, 286, 1)
    sc.text(16, C - 62, 286, "+12", ORANGE, align="left")
    sc.spr("ic_heart", C - 4, 286, 1)
    sc.text(16, C + 10, 286, "+30", PINK, align="left")
    sc.spr("ic_coin", C + 58, 286, 1)
    sc.text(16, C + 72, 286, "+4", hx("C9961A"), align="left")
    pill(sc, C - 62, 340, 112, 48, "Again", PAPER, INK, 16)
    pill(sc, C + 62, 340, 112, 48, "Done", GREEN, INK, 16)
    frame(sc)
    sc.save(os.path.join(out, "screen_game_result.png"))


# ------------------------------------------------------------------ STUDY
MODE = {"focus": RED, "break": GREEN, "long": BLUE, "idle": RED}


def study_base(sc, mode, frac, digits, pose, label, pips, primary="pause", sub=None, paused=False):
    disc(sc, PAPER)
    col = MODE[mode]
    sc.arc(219, 12, 0, 360, TRACK, rounded=False)
    if frac > 0:
        a1 = 270 + 360 * frac
        sc.arc(219, 12, 270, a1, col[:3] + ((120,) if paused else (255,)))
        t = math.radians(a1)
        sc.circle(C + 213 * math.cos(t), C + 213 * math.sin(t), 22, fill=col, stroke=PAPER, sw=4)
    frame(sc)
    for i in range(4):
        x = C - 27 + i * 18
        st = pips[i]
        sc.circle(x, 52, 12, fill=RED if st == 2 else (hx("F7B3AD") if st == 1 else PAPER3), stroke=INK, sw=2)
    sc.text(20, C, 80, label, col if mode != "idle" else TXT_DIM)
    if pose.endswith(("eat_0", "eat_1")):
        eating(sc, pose[:3], C, 160, 2, "it_strawberry", pose[4:])
    else:
        sc.spr(pose, C, 160, 2)
    sc.digits(digits, C, 252, 3, MUTE if paused else INK)
    if sub:
        sub(sc)
    btn(sc, 147, 346, 60, "g_reset", 2)
    sc.circle(C, 346, 76, fill=col, stroke=INK, sw=3)
    sc.spr("g_pause" if primary == "pause" else "g_play", C + (0 if primary == "pause" else 2), 346, 3,
           tint=PAPER[:3])
    btn(sc, 319, 346, 60, "g_skip", 2)
    sc.spr("ic_flame", C - 70, 394, 1)
    sc.text(16, C - 56, 394, "3", INK, align="left")
    sc.text(14, C - 40, 394, "•  50 min today", TXT_DIM, align="left")
    sc.page_dots(3, y=422, on_paper=True)


def recolor_glyphs_ink(sc):
    pass


def scr_study(out):
    def preset(sc):
        sc.rrect(C - 74, 284, 148, 32, 16, fill=PAPER2, stroke=INK, sw=2)
        sc.text(14, C, 300, "25 / 5  •  x4", INK)

    sc = Screen()
    study_base(sc, "idle", 0, "25:00", "bun_idle_0", "Ready to focus?", [0, 0, 0, 0], primary="play", sub=preset)
    sc.save(os.path.join(out, "screen_study_idle.png"))

    def fsub(sc):
        sc.spr("ic_garden", C - 82, 300, 1)
        sc.text(14, C - 66, 300, "Session 2 of 4 • growing", TXT_DIM, align="left")

    sc = Screen()
    study_base(sc, "focus", 0.27, "18:14", "bun_study_0", "Focus", [2, 1, 0, 0], sub=fsub)
    sc.save(os.path.join(out, "screen_study_focus.png"))

    sc = Screen()
    study_base(sc, "focus", 0.27, "18:14", "bun_idle_1", "Paused", [2, 1, 0, 0], primary="play", sub=fsub,
               paused=True)
    sc.save(os.path.join(out, "screen_study_paused.png"))

    sc = Screen()
    study_base(sc, "break", 0.55, "02:15", "bun_eat_1", "Break", [2, 2, 0, 0],
               sub=lambda s: s.text(14, C, 300, "Stretch & sip water", TXT_DIM))
    sc.save(os.path.join(out, "screen_study_break.png"))

    sc = Screen()
    study_base(sc, "long", 0.2, "12:00", "bun_sleep_0", "Long break", [2, 2, 2, 2],
               sub=lambda s: s.text(14, C, 300, "4 sessions done!", TXT_DIM))
    sc.save(os.path.join(out, "screen_study_longbreak.png"))

    # celebration: sun + rain over a mini garden
    sc = Screen()
    disc(sc, SKY)
    sc.circle(C, 765, 880, fill=HILL, stroke=INK, sw=3, clip=True)
    sc.spr("gm_sun_big", 330, 116, 2)
    sc.spr("gm_cloud_big", 140, 110, 2)
    for x, y in [(110, 150), (140, 176), (170, 150), (125, 200)]:
        sc.spr("gm_raindrop", x, y, 2)
    harvest(sc, "bun", C, 198, 3, "it_turnip")
    frame(sc)
    sc.arc(219, 12, 0, 360, RED, rounded=False)
    sc.text(24, C, 64, "Session done!", INK)
    sc.rrect(C - 132, 300, 264, 40, 20, fill=PAPER, stroke=INK, sw=2)
    sc.text(16, C - 112, 320, "+25 XP", BLUE, align="left")
    sc.spr("ic_coin", C - 26, 320, 1)
    sc.text(16, C - 12, 320, "+5", hx("C9961A"), align="left")
    sc.spr("ic_rain", C + 34, 320, 1)
    sc.text(16, C + 48, 320, "watered", BLUE, align="left")
    pill(sc, C, 374, 176, 48, "Break 5:00", GREEN, INK, 20)
    sc.save(os.path.join(out, "screen_study_done.png"))


# ------------------------------------------------------------------ STATS / SETTINGS
def scr_stats(out):
    sc = Screen()
    disc(sc, PAPER)
    frame(sc)
    sc.spr("bun_happy", C, 106, 2)
    sc.text(24, C, 178, "Tuffet", INK)
    sc.text(14, C, 200, "Grown bunny • Day 12 • Lv 6", TXT_DIM)
    sc.rrect(113, 212, 240, 12, 6, fill=PAPER3, stroke=INK, sw=2)
    sc.rrect(115, 214, int(236 * 0.62), 8, 4, fill=GREEN)
    sc.text(12, C, 236, "310 / 500 XP to Lv 7", TXT_DIM)
    tiles = [("ic_timer", "12h 30m", "focused"), ("ic_flame", "5 days", "streak"),
             ("it_carrot", "86", "harvested"), ("ic_kitchen", "14", "dishes"),
             ("ic_heart", "92%", "care score"), ("ic_trophy", "42", "sessions")]
    for i, (icon, val, lab) in enumerate(tiles):
        r, c = divmod(i, 2)
        x = 111 + c * 124
        y = 252 + r * 46
        sc.rrect(x, y, 120, 42, 14, fill=PAPER2, stroke=INK, sw=2)
        sc.spr(icon, x + 20, y + 21, 1)
        sc.text(16, x + 36, y + 14, val, INK, align="left")
        sc.text(12, x + 36, y + 30, lab, TXT_DIM, align="left")
    sc.page_dots(0)
    sc.save(os.path.join(out, "screen_stats.png"))


def setting_rows(sc, rows, y):
    for icon, label, kind in rows:
        sc.rrect(83, y, 300, 58, 16, fill=PAPER2, stroke=INK, sw=2)
        sc.spr(icon, 109, y + 29, 1)
        if kind == "slider":
            sc.text(16, 133, y + 17, label, INK, align="left")
            sc.rrect(133, y + 34, 226, 10, 5, fill=PAPER3, stroke=INK, sw=2)
            sc.rrect(135, y + 36, 150, 6, 3, fill=YELLOW)
            sc.circle(287, y + 39, 22, fill=PAPER, stroke=INK, sw=3)
        elif kind in ("on", "off"):
            sc.text(16, 133, y + 29, label, INK, align="left")
            sc.rrect(301, y + 14, 60, 30, 15, fill=GREEN if kind == "on" else PAPER3, stroke=INK, sw=2)
            sc.circle(346 if kind == "on" else 316, y + 29, 22, fill=PAPER, stroke=INK, sw=2)
        elif kind == "danger":
            pass
        else:
            sc.text(16, 133, y + 29, label, INK, align="left")
            sc.circle(263, y + 29, 38, fill=PAPER, stroke=INK, sw=2)
            sc.spr("g_minus", 263, y + 29, 1, tint=INK[:3])
            sc.text(14, 312, y + 29, kind, INK)
            sc.circle(361, y + 29, 38, fill=PAPER, stroke=INK, sw=2)
            sc.spr("g_plus", 361, y + 29, 1, tint=INK[:3])
        y += 66
    return y


def scr_settings(out):
    sc = Screen()
    disc(sc, PAPER)
    sc.text(20, C, 64, "Settings", INK)
    setting_rows(sc, [("ic_sun", "Brightness", "slider"), ("ic_note", "Sound", "on"),
                      ("ic_timer", "Focus", "25 min"), ("ic_sleep", "Break", "5 min"),
                      ("ic_flame", "Long break", "15 min")], 90)
    for i in range(34):
        sc.img.alpha_composite(Image.new("RGBA", (S, 1), PAPER[:3] + (int(255 * i / 34),)), (0, 388 + i))
    sc.rrect(0, 421, S, 45, 0, fill=PAPER, clip=True)
    frame(sc)
    sc.page_dots(4)
    sc.save(os.path.join(out, "screen_settings.png"))


def scr_settings_reset(out):
    sc = Screen()
    disc(sc, PAPER)
    sc.text(20, C, 64, "Settings", INK)
    y = setting_rows(sc, [("ic_coin", "Long every", "4"), ("ic_play", "Auto breaks", "on"),
                          ("ic_heart", "Name: Tuffet", "danger")], 96)
    sc.text(14, 359, y - 66 + 29, "Rename", TXT_DIM, align="right")
    sc.rrect(83, y, 300, 58, 16, fill=hx("FBD9D4"), stroke=RED, sw=3)
    sc.rrect(86, y + 3, 120, 52, 13, fill=hx("F6A79E"))
    sc.spr("ic_warn", 109, y + 29, 1)
    sc.text(16, 133, y + 29, "Hold to reset", RED, align="left")
    sc.text(12, C, y + 84, "Tuffet's Garden v2.0 • ESP32-S3", TXT_DIM)
    frame(sc)
    sc.page_dots(4)
    sc.save(os.path.join(out, "screen_settings_reset.png"))


# ------------------------------------------------------------------ ALERTS / GROW UP
def scr_alert(out):
    sc = Screen()
    sky_scene(sc)
    frame(sc)
    sc.overlay(hx("000000", 150))
    sc.circle(C, C, 372, fill=PAPER, stroke=RED, sw=4)
    sc.spr("bun_sad", C, 116, 2)
    sc.text(20, C, 190, "Tuffet needs you", RED)
    for i, line in enumerate(["Tuffet has been hungry and", "lonely for a long time. Care",
                              "for her soon or she may go", "to stay at Grandma's farm."]):
        sc.text(14, C, 220 + i * 20, line, INK)
    pill(sc, C, 322, 180, 52, "Care now", RED, PAPER, 20)
    sc.text(12, C, 370, "Leaves in 11 h", TXT_DIM)
    sc.save(os.path.join(out, "screen_alert.png"))


def scr_growup(out):
    sc = Screen()
    disc(sc, SKY)
    for i in range(12):
        a = i * 30 + 15
        sc.arc(198, 198, a - 7, a + 7, hx("C9ECFC"), rounded=False)
    sc.circle(C, 765, 880, fill=HILL, stroke=INK, sw=3, clip=True)
    sc.spr("bun_happy", C, 196, 3)
    for x, y, s in [(110, 140, 2), (356, 150, 2), (340, 270, 1), (120, 270, 1), (C, 70, 2)]:
        sc.spr("ic_sparkle", x, y, s)
    frame(sc)
    sc.rrect(C - 140, 318, 280, 76, 24, fill=PAPER, stroke=INK, sw=3)
    sc.text(24, C, 342, "Tuffet grew up!", INK)
    sc.text(14, C, 370, "She earned a gardener's straw hat", TXT_DIM)
    sc.save(os.path.join(out, "screen_growup.png"))


def scr_welcome(out):
    sc = Screen()
    sky_scene(sc)
    sc.spr("gm_sun_big", 352, 150, 2)
    sc.spr("dc_gnome_pot", 100, 262, 2)
    sc.ellipse(C, PET_Y + 92, 120, 16, fill=HILL_SHADOW)
    sc.spr("kit_happy", C, PET_Y, 3)
    frame(sc)
    sc.rrect(C - 150, 328, 300, 84, 24, fill=PAPER, stroke=INK, sw=3)
    sc.text(20, C, 350, "Meet Tuffet!", INK)
    sc.text(14, C, 374, "A little garden bunny kit.", TXT_DIM)
    sc.text(14, C, 394, "Tap to say hi", RED)
    sc.save(os.path.join(out, "screen_welcome.png"))


def contact(out, names, fn):
    ims = [Image.open(os.path.join(out, f"screen_{n}.png")) for n in names]
    cols = 3
    sh = Image.new("RGB", (466 * cols, 466 * ((len(ims) + cols - 1) // cols)), (20, 20, 24))
    for i, im in enumerate(ims):
        sh.paste(im, ((i % cols) * 466, (i // cols) * 466))
    sh.save(os.path.join(out, fn))


def render_all(out):
    for f in os.listdir(out):
        if f.startswith("screen_") or f.startswith("states_"):
            os.remove(os.path.join(out, f))
    scr_home(out)
    scr_home(out, pose="sad", vals=dict(hunger=12, happy=40, energy=55, clean=70),
             msg=("I'm hungry...", ORANGE, "ic_food"), name="home_hungry")
    scr_home(out, pose="sick", vals=dict(hunger=50, happy=30, energy=40, clean=22),
             msg=("Tuffet feels sick", RED, "ic_sick"), mess=1, name="home_sick")
    scr_home(out, pose="idle_1", vals=dict(hunger=60, happy=55, energy=64, clean=18),
             msg=("All muddy!", BLUE, "ic_drop"), mess=3, name="home_dirty")
    scr_home(out, pose="study_0", msg=("Studying with you", RED, "ic_study"), name="home_study", timer="18:14")
    scr_home(out, form="kit", pose="happy", name="home_kit", decor=False)
    scr_home(out, pose="water", msg=("Watering the garden", BLUE, "ic_water"), name="home_water")
    scr_home_night(out)
    scr_care(out)
    scr_feed(out)
    scr_garden(out)
    scr_plant(out)
    scr_garden_rain(out)
    scr_market(out)
    scr_market_buy(out)
    scr_kitchen(out)
    scr_cooking(out)
    scr_game_catch(out)
    scr_game_pull(out)
    scr_game_shake(out)
    scr_game_result(out)
    scr_study(out)
    scr_stats(out)
    scr_settings(out)
    scr_settings_reset(out)
    scr_alert(out)
    scr_growup(out)
    scr_welcome(out)
    contact(out, ["home", "home_hungry", "home_sick", "home_dirty", "home_night", "home_study"], "states_home.png")
    contact(out, ["garden", "plant", "garden_rain", "market", "market_buy", "kitchen", "cooking", "feed", "care"],
            "states_farm.png")
    contact(out, ["game_catch", "game_pull", "game_shake", "game_result", "study_idle", "study_focus",
                  "study_break", "study_done", "stats"], "states_more.png")
    print("screens written")
