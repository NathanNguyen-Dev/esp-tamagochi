"""Screen mockups (466x466, round mask) composed from the real sprites + real LVGL fonts.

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
SS = 4  # supersampling for vector shapes


def hx(h, a=255):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)


# UI palette (see DESIGN.md §2)
BG = hx("000000")
SURF = hx("1C1426")
SURF_HI = hx("2E2240")
TRACK = hx("2A2234")
STROKE = hx("3D2F52")
TEXT = hx("FFF6E2")
DIM = hx("A898BC")
MUTE = hx("6E6080")
FOCUS = hx("FFE15C")
BREAK = hx("5EF0D0")
LONG = hx("6F9BFF")
HUNGER = hx("F5A524")
HAPPY = hx("FF7BA0")
ENERGY = hx("8FB4FF")
CLEAN = hx("5EF0D0")
DANGER = hx("FF4D6D")

F_U16 = F_U8 = F_M12 = F_M14 = F_M16 = F_M20 = F_M24 = None


def fonts():
    global F_U16, F_U8, F_M12, F_M14, F_M16, F_M20, F_M24
    if F_U16 is None:
        F_U16 = LvFont("lv_font_unscii_16.c")
        F_U8 = LvFont("lv_font_unscii_8.c")
        F_M12 = LvFont("lv_font_montserrat_12.c")
        F_M14 = LvFont("lv_font_montserrat_14.c")
        F_M16 = LvFont("lv_font_montserrat_16.c")
        F_M20 = LvFont("lv_font_montserrat_20.c")
        F_M24 = LvFont("lv_font_montserrat_24.c")


class Screen:
    def __init__(self):
        fonts()
        self.img = Image.new("RGBA", (S, S), BG)

    # ---- vector (antialiased like LVGL)
    def _vec(self, fn):
        layer = Image.new("RGBA", (S * SS, S * SS), (0, 0, 0, 0))
        fn(ImageDraw.Draw(layer), SS)
        layer = layer.resize((S, S), Image.LANCZOS)
        self.img.alpha_composite(layer)

    def circle(self, cx, cy, d, fill=None, stroke=None, sw=0):
        r = d / 2

        def f(dr, k):
            dr.ellipse([(cx - r) * k, (cy - r) * k, (cx + r) * k, (cy + r) * k], fill=fill,
                       outline=stroke, width=int(sw * k) if stroke else 0)
        self._vec(f)

    def rrect(self, x, y, w, h, rad, fill=None, stroke=None, sw=0):
        def f(dr, k):
            dr.rounded_rectangle([x * k, y * k, (x + w) * k - 1, (y + h) * k - 1], radius=rad * k, fill=fill,
                                 outline=stroke, width=int(sw * k) if stroke else 0)
        self._vec(f)

    def arc(self, r_outer, width, a0, a1, color, rounded=True, cx=C, cy=C):
        """LVGL angles: 0 = 3 o'clock, clockwise."""
        def f(dr, k):
            ro = r_outer * k
            box = [cx * k - ro, cy * k - ro, cx * k + ro, cy * k + ro]
            dr.arc(box, a0, a1, fill=color, width=int(width * k))
            if rounded:
                rm = (r_outer - width / 2) * k
                for a in (a0, a1):
                    t = math.radians(a)
                    px, py = cx * k + rm * math.cos(t), cy * k + rm * math.sin(t)
                    rr = width * k / 2
                    dr.ellipse([px - rr, py - rr, px + rr, py + rr], fill=color)
        self._vec(f)

    def ellipse(self, cx, cy, w, h, fill):
        def f(dr, k):
            dr.ellipse([(cx - w / 2) * k, (cy - h / 2) * k, (cx + w / 2) * k, (cy + h / 2) * k], fill=fill)
        self._vec(f)

    def overlay(self, color):
        self.img.alpha_composite(Image.new("RGBA", (S, S), color))

    # ---- raster
    def spr(self, name, cx, cy, scale, tint=None, alpha=255, dim=None):
        im = sprite(name, scale, tint=tint)
        if dim is not None:  # LVGL img_recolor with opa
            col = Image.new("RGBA", im.size, dim[:3] + (255,))
            a = im.getchannel("A")
            im = Image.blend(im, col, dim[3] / 255)
            im.putalpha(a)
        if alpha != 255:
            im.putalpha(im.getchannel("A").point(lambda v: v * alpha // 255))
        self.img.alpha_composite(im, (int(cx - im.size[0] / 2), int(cy - im.size[1] / 2)))
        return im.size

    def text(self, font, cx, cy, s, color, align="center", spacing=0):
        if align == "center":
            font.draw_centered(self.img, cx, cy, s, color, spacing)
        elif align == "left":
            font.draw(self.img, int(cx), int(cy - font.line_height / 2), s, color, spacing)
        else:
            font.draw(self.img, int(cx - font.width(s, spacing)), int(cy - font.line_height / 2), s, color, spacing)

    def digits(self, s, cx, cy, scale, color=TEXT):
        widths = [(2 if ch == ":" else 6) for ch in s]
        total = (sum(widths) + (len(s) - 1)) * scale
        x = cx - total / 2
        for ch, w in zip(s, widths):
            name = "dg_colon" if ch == ":" else f"dg_{ch}"
            im = sprite(name, scale, tint=color[:3])
            self.img.alpha_composite(im, (int(x), int(cy - 5 * scale)))
            x += (w + 1) * scale

    def page_dots(self, active, n=4, y=444):
        xs = []
        w_total = (n - 1) * 16 + 20
        x = C - w_total / 2
        for i in range(n):
            if i == active:
                self.rrect(x, y - 4, 20, 8, 4, fill=TEXT)
                x += 20 + 8
            else:
                self.circle(x + 4, y, 8, fill=STROKE)
                x += 16
        return xs

    def save(self, path):
        im = self.img.copy()
        mask = Image.new("L", (S * SS, S * SS), 0)
        ImageDraw.Draw(mask).ellipse([0, 0, S * SS - 1, S * SS - 1], fill=255)
        mask = mask.resize((S, S), Image.LANCZOS)
        bezel = Image.new("RGBA", (S, S), (38, 36, 44, 255))
        out = Image.composite(im, bezel, mask)
        out.convert("RGB").save(path)


# ------------------------------------------------------------------ shared widgets
STAT_ARCS = [  # name, start, end, color, icon, icon angle
    ("hunger", 200, 240, HUNGER, "ic_food", 220),
    ("happy", 120, 160, HAPPY, "ic_heart", 140),
    ("energy", 300, 340, ENERGY, "ic_bolt", 320),
    ("clean", 20, 60, CLEAN, "ic_drop", 40),
]


def stat_ring(sc, values, alpha=255):
    for name, a0, a1, col, icon, mid in STAT_ARCS:
        sc.arc(218, 10, a0, a1, TRACK[:3] + (alpha,))
        v = values[name]
        if v > 0:
            col2 = DANGER if v < 25 else col
            # fill grows from the end nearest the icon outward: start -> start + v%
            sc.arc(218, 10, a0, a0 + (a1 - a0) * v / 100, col2[:3] + (alpha,))
        t = math.radians(mid)
        ix, iy = C + 184 * math.cos(t), C + 184 * math.sin(t)
        sc.spr(icon, ix, iy, 2, alpha=alpha if v >= 25 else alpha)
        if v < 25:
            sc.circle(ix + 13, iy - 13, 10, fill=DANGER[:3] + (alpha,))
            sc.text(F_U8, ix + 13, iy - 12, "!", TEXT)


def home_top(sc, clock="14:32", coins=128, batt=87, dim=False, timer=None):
    col = TEXT if not dim else hx("6E6080")
    sc.digits(clock, C, 58, 3, col)
    # info row: coins | battery
    y = 92
    if timer:
        sc.rrect(C - 62, y - 14, 124, 28, 14, fill=SURF, stroke=FOCUS, sw=2)
        sc.spr("ic_study", C - 38, y, 1)
        sc.text(F_M16, C + 10, y, timer, FOCUS)
        return
    sc.spr("ic_coin", 172, y, 1, alpha=255 if not dim else 120)
    sc.text(F_M16, 184, y, str(coins), col if not dim else MUTE, align="left")
    bx = 252
    sc.rrect(bx, y - 6, 22, 12, 3, stroke=col if not dim else MUTE, sw=2)
    sc.rrect(bx + 22, y - 3, 3, 6, 1, fill=col if not dim else MUTE)
    sc.rrect(bx + 3, y - 3, int(16 * batt / 100), 6, 1, fill=hx("7BE08A") if not dim else MUTE)
    sc.text(F_M16, bx + 30, y, f"{batt}%", col if not dim else MUTE, align="left")


def chip(sc, y, text, color=DIM, icon=None, font=None):
    font = font or F_M16
    w = font.width(text) + 28 + (22 if icon else 0)
    sc.rrect(C - w / 2, y - 15, w, 30, 15, fill=SURF)
    x = C - w / 2 + 14
    if icon:
        sc.spr(icon, x + 8, y, 1)
        x += 22
    sc.text(font, x, y, text, color, align="left")


def care_button(sc, icon="ic_heart", ring=STROKE, alpha=255):
    sc.circle(C, 392, 68, fill=SURF[:3] + (alpha,), stroke=ring[:3] + (alpha,), sw=3)
    sc.spr(icon, C, 392, 2, alpha=alpha)


# ------------------------------------------------------------------ screens
PET_Y = 222
VALS_OK = dict(hunger=78, happy=86, energy=64, clean=90)


def scr_home(out, form="teen", pose="idle_0", vals=VALS_OK, msg=None, poops=0, name="home", timer=None):
    sc = Screen()
    stat_ring(sc, vals)
    home_top(sc, timer=timer)
    sc.ellipse(C, PET_Y + 78, 110, 14, SURF)
    for i, (px, py) in enumerate([(104, 282), (362, 282), (66, 236)][:poops]):
        sc.spr("ic_poop_0" if i % 2 == 0 else "ic_poop_1", px, py, 3)
    sc.spr(f"{form}_{pose}", C, PET_Y, 5)
    if msg:
        chip(sc, 334, msg[0], msg[1], msg[2] if len(msg) > 2 else None)
    care_button(sc)
    sc.page_dots(1)
    sc.save(os.path.join(out, f"screen_{name}.png"))


def scr_home_sleep(out):
    sc = Screen()
    stat_ring(sc, dict(hunger=60, happy=80, energy=35, clean=85), alpha=70)
    home_top(sc, clock="23:48", dim=True)
    sc.ellipse(C, PET_Y + 78, 110, 14, hx("0E0A14"))
    sc.spr("teen_sleep_0", C, PET_Y, 5, dim=hx("0B0B2A", 150))
    sc.spr("ic_zzz", 318, 140, 3, alpha=230)
    sc.spr("ic_zzz", 352, 102, 2, alpha=120)
    chip(sc, 334, "Sleeping • lights off", hx("8F86B0"))
    care_button(sc, icon="ic_light", ring=hx("2A2234"), alpha=200)
    sc.page_dots(1)
    sc.save(os.path.join(out, "screen_home_sleep.png"))


CARE_ITEMS = [  # angle, icon, label, ring color, enabled
    (-90, "ic_feed", "FEED", HUNGER, True),
    (-30, "ic_play", "PLAY", BREAK, True),
    (30, "ic_clean", "CLEAN", hx("8FD0FF"), True),
    (90, "ic_light", "LIGHTS", FOCUS, True),
    (150, "ic_med", "MEDS", DANGER, False),
    (210, "ic_study", "STUDY", hx("FFE15C"), True),
]


def scr_care(out):
    sc = Screen()
    stat_ring(sc, VALS_OK, alpha=60)
    sc.spr("teen_idle_0", C, PET_Y, 5, alpha=60)
    sc.overlay(hx("000000", 150))
    for ang, icon, label, ring, en in CARE_ITEMS:
        t = math.radians(ang)
        x, y = C + 148 * math.cos(t), C + 148 * math.sin(t)
        a = 255 if en else 90
        sc.circle(x, y, 88, fill=SURF[:3] + (a,), stroke=ring[:3] + (a,), sw=3)
        sc.spr(icon, x, y - 8, 3, alpha=a)
        sc.text(F_M12, x, y + 28, label, (TEXT if en else MUTE))
    sc.circle(C, C, 104, fill=SURF_HI)
    sc.text(F_U16, C, C - 16, "CARE", TEXT)
    sc.spr("g_close", C, C + 18, 2, tint=DIM[:3])
    sc.save(os.path.join(out, "screen_care.png"))


FOODS = [  # name, label, price, angle
    ("berry", "SUNBERRY", 0, -135),
    ("bun", "RICE BUN", 0, -45),
    ("cookie", "STAR COOKIE", 5, 135),
    ("cake", "PUFF CAKE", 12, 45),
]


def scr_feed(out):
    sc = Screen()
    sc.overlay(hx("000000", 255))
    for food, label, price, ang in FOODS:
        t = math.radians(ang)
        x, y = C + 138 * math.cos(t), C + 138 * math.sin(t)
        sel = food == "cookie"
        sc.circle(x, y, 116, fill=SURF, stroke=(FOCUS if sel else STROKE), sw=3)
        sc.spr(f"food_{food}_0", x, y - 12, 4)
        if price:
            w = F_M16.width(str(price)) + 22
            sc.spr("ic_coin", x - w / 2 + 8, y + 34, 1)
            sc.text(F_M16, x - w / 2 + 20, y + 34, str(price), FOCUS, align="left")
        else:
            sc.text(F_M14, x, y + 34, "FREE", BREAK)
    sc.circle(C, C, 120, fill=SURF_HI)
    sc.text(F_M14, C, C - 30, "STAR COOKIE", TEXT)
    sc.text(F_M12, C, C - 10, "+20 joy  +10 food", DIM)
    sc.rrect(C - 40, C + 10, 80, 34, 17, fill=FOCUS)
    sc.text(F_U16, C, C + 27, "EAT", hx("24121F"))
    sc.save(os.path.join(out, "screen_feed.png"))


def scr_eat(out):
    sc = Screen()
    stat_ring(sc, dict(hunger=52, happy=86, energy=64, clean=90))
    home_top(sc)
    sc.ellipse(C, PET_Y + 78, 110, 14, SURF)
    sc.spr("teen_eat_0", C, PET_Y, 5)
    sc.spr("food_bun_1", C + 92, PET_Y + 40, 3)
    sc.spr("ic_heart", C - 92, PET_Y - 64, 2)
    chip(sc, 334, "Yum! +40 food", HUNGER, "ic_food")
    care_button(sc)
    sc.page_dots(1)
    sc.save(os.path.join(out, "screen_eat.png"))


def scr_clean(out):
    sc = Screen()
    stat_ring(sc, dict(hunger=78, happy=70, energy=64, clean=30))
    home_top(sc)
    sc.ellipse(C, PET_Y + 78, 110, 14, SURF)
    sc.spr("teen_happy", C, PET_Y, 5)
    sc.spr("ic_poop_0", 362, 282, 3)
    sc.spr("ic_sponge", 300, 276, 4)
    for x, y in [(90, 220), (130, 290), (165, 170), (110, 250)]:
        sc.spr("ic_sparkle", x, y, 2)
    chip(sc, 334, "Scrub scrub!", CLEAN, "ic_drop")
    care_button(sc)
    sc.page_dots(1)
    sc.save(os.path.join(out, "screen_clean.png"))


def scr_play(out):
    sc = Screen()
    sc.arc(222, 8, 0, 360, TRACK, rounded=False)
    sc.arc(222, 8, 270, 270 + 360 * 0.62, BREAK)
    sc.spr("ic_glowbug_0", C - 30, 64, 2)
    sc.text(F_U16, C + 14, 64, "x 7", TEXT)
    sc.text(F_M14, C, 92, "13 s", DIM)
    for (x, y, f, a) in [(140, 170, 0, 255), (330, 200, 1, 255), (205, 280, 0, 150), (300, 300, 1, 255)]:
        sc.circle(x, y, 70, fill=hx("FFE15C", 28))
        sc.spr(f"ic_glowbug_{f}", x, y, 4, alpha=a)
    sc.spr("ic_sparkle", 255, 140, 3)
    sc.spr("teen_happy", C, 370, 3)
    sc.save(os.path.join(out, "screen_play.png"))


def scr_play_result(out):
    sc = Screen()
    sc.circle(C, C, 380, fill=SURF, stroke=STROKE, sw=3)
    sc.spr("teen_happy", C, 128, 4)
    sc.text(F_U16, C, 210, "GREAT CATCH!", FOCUS)
    sc.text(F_M20, C, 244, "12 glowbugs", TEXT)
    sc.spr("ic_heart", C - 70, 280, 1)
    sc.text(F_M16, C - 58, 280, "+30", HAPPY, align="left")
    sc.spr("ic_coin", C + 12, 280, 1)
    sc.text(F_M16, C + 24, 280, "+4", FOCUS, align="left")
    sc.rrect(C - 130, 318, 120, 56, 28, fill=SURF_HI)
    sc.text(F_U16, C - 70, 346, "AGAIN", TEXT)
    sc.rrect(C + 10, 318, 120, 56, 28, fill=BREAK)
    sc.text(F_U16, C + 70, 346, "DONE", hx("24121F"))
    sc.save(os.path.join(out, "screen_play_result.png"))


def study_base(sc, mode, frac, digits, pose, label, label_col, ring_col, pips, primary="pause", sub=None,
               ring_alpha=255, digit_col=TEXT):
    sc.arc(222, 14, 0, 360, TRACK, rounded=False)
    if frac > 0:
        a1 = 270 + 360 * frac
        sc.arc(222, 14, 270, a1, ring_col[:3] + (ring_alpha,))
        t = math.radians(a1)
        kx, ky = C + 215 * math.cos(t), C + 215 * math.sin(t)
        sc.circle(kx, ky, 30, fill=ring_col[:3] + (60,))
        sc.circle(kx, ky, 18, fill=ring_col[:3] + (ring_alpha,))
        sc.circle(kx, ky, 8, fill=TEXT)
    # cycle pips
    for i in range(4):
        x = C - 27 + i * 18
        st = pips[i]
        if st == 2:
            sc.circle(x, 46, 10, fill=FOCUS)
        elif st == 1:
            sc.circle(x, 46, 10, stroke=FOCUS, sw=2, fill=hx("FFE15C", 70))
        else:
            sc.circle(x, 46, 10, fill=STROKE)
    sc.text(F_U16, C, 72, label, label_col)
    sc.spr(pose, C, 154, 4)
    sc.digits(digits, C, 252, 5, digit_col)
    if sub:
        sub(sc)
    # controls
    sc.circle(145, 352, 60, fill=SURF, stroke=STROKE, sw=2)
    sc.spr("g_reset", 145, 352, 2, tint=DIM[:3])
    sc.circle(C, 352, 76, fill=ring_col)
    sc.spr("g_pause" if primary == "pause" else "g_play", C + (0 if primary == "pause" else 2), 352, 3,
           tint=(36, 18, 31))
    sc.circle(321, 352, 60, fill=SURF, stroke=STROKE, sw=2)
    sc.spr("g_skip", 321, 352, 2, tint=DIM[:3])
    # today line
    sc.spr("ic_flame", C - 66, 400, 1)
    sc.text(F_M16, C - 54, 400, "3", TEXT, align="left")
    sc.text(F_M14, C - 36, 400, "•  50 min today", DIM, align="left")
    sc.page_dots(2, y=426)


def scr_study(out):
    def preset(sc):
        sc.rrect(C - 70, 290, 140, 30, 15, fill=SURF, stroke=STROKE, sw=2)
        sc.text(F_M14, C, 305, "25 / 5  •  x4", DIM)

    sc = Screen()
    study_base(sc, "idle", 0, "25:00", "teen_idle_0", "READY?", DIM, FOCUS, [0, 0, 0, 0], primary="play", sub=preset)
    sc.save(os.path.join(out, "screen_study_idle.png"))

    def focus_sub(sc):
        sc.text(F_M14, C, 305, "Session 2 of 4", DIM)

    sc = Screen()
    study_base(sc, "focus", 0.27, "18:14", "teen_study_0", "FOCUS", FOCUS, FOCUS, [2, 1, 0, 0], sub=focus_sub)
    sc.save(os.path.join(out, "screen_study_focus.png"))

    sc = Screen()
    study_base(sc, "paused", 0.27, "18:14", "teen_idle_1", "PAUSED", DIM, FOCUS, [2, 1, 0, 0], primary="play",
               sub=focus_sub, ring_alpha=110, digit_col=MUTE)
    sc.save(os.path.join(out, "screen_study_paused.png"))

    def brk_sub(sc):
        sc.text(F_M14, C, 305, "Stretch & sip water", DIM)

    sc = Screen()
    study_base(sc, "break", 0.55, "02:15", "teen_eat_1", "BREAK", BREAK, BREAK, [2, 2, 0, 0], sub=brk_sub)
    sc.save(os.path.join(out, "screen_study_break.png"))

    sc = Screen()
    study_base(sc, "long", 0.2, "12:00", "teen_sleep_0", "LONG BREAK", LONG, LONG, [2, 2, 2, 2],
               sub=lambda s: s.text(F_M14, C, 305, "4 sessions done!", DIM))
    sc.save(os.path.join(out, "screen_study_longbreak.png"))

    # celebration
    sc = Screen()
    sc.arc(222, 14, 0, 360, FOCUS, rounded=False)
    for i, (x, y) in enumerate([(92, 190), (374, 176), (84, 276), (384, 270), (128, 120), (338, 118)]):
        sc.spr("ic_sparkle", x, y, 3 if i % 2 == 0 else 2)
    for i in range(4):
        sc.circle(C - 27 + i * 18, 46, 10, fill=FOCUS if i < 2 else STROKE)
    sc.text(F_U16, C, 80, "SESSION DONE!", FOCUS)
    sc.spr("teen_happy", C, 170, 4)
    sc.digits("25:00", C, 266, 3, FOCUS)
    sc.rrect(C - 120, 302, 240, 40, 20, fill=SURF)
    sc.text(F_M16, C - 96, 322, "+25 XP", hx("C2E6FF"), align="left")
    sc.spr("ic_coin", C - 10, 322, 1)
    sc.text(F_M16, C + 2, 322, "+5", FOCUS, align="left")
    sc.spr("ic_heart", C + 46, 322, 1)
    sc.text(F_M16, C + 58, 322, "+10", HAPPY, align="left")
    sc.rrect(C - 90, 356, 180, 52, 26, fill=BREAK)
    sc.text(F_U16, C, 382, "BREAK 5:00", hx("24121F"))
    sc.save(os.path.join(out, "screen_study_done.png"))


def scr_stats(out):
    sc = Screen()
    sc.spr("teen_idle_0", C, 86, 3)
    sc.text(F_U16, C, 146, "MOCHI", TEXT)
    sc.text(F_M14, C, 167, "Lumbit • Teen • Day 3", DIM)
    # xp bar
    sc.rrect(113, 182, 240, 12, 4, fill=TRACK)
    sc.rrect(113, 182, int(240 * 230 / 400), 12, 4, fill=hx("C2E6FF"))
    sc.text(F_M12, C, 207, "230 / 400 XP  •  adult in ~1 day", DIM)
    tiles = [
        ("ic_timer", "12h 30m", "focus total", FOCUS),
        ("ic_flame", "5 days", "study streak", hx("FF8A5C")),
        ("ic_heart", "86%", "care score", HAPPY),
        ("ic_trophy", "42", "sessions", hx("C2E6FF")),
        ("ic_food", "14 g", "weight", HUNGER),
        ("ic_sick", "0", "times sick", BREAK),
    ]
    for i, (icon, val, lab, col) in enumerate(tiles):
        r, c = divmod(i, 2)
        x = 103 + c * 134
        y = 226 + r * 56
        sc.rrect(x, y, 128, 50, 14, fill=SURF)
        sc.spr(icon, x + 22, y + 25, 2)
        sc.text(F_M20, x + 42, y + 18, val, TEXT, align="left")
        sc.text(F_M12, x + 42, y + 37, lab, DIM, align="left")
    sc.page_dots(0, y=446)
    sc.save(os.path.join(out, "screen_stats.png"))


def scr_settings(out):
    sc = Screen()
    sc.text(F_U16, C, 60, "SETTINGS", TEXT)
    y = 88
    rows = [
        ("ic_sun", "Brightness", "slider"),
        ("ic_note", "Sound", "switch_on"),
        ("ic_timer", "Focus", "25 min"),
        ("ic_sleep", "Break", "5 min"),
        ("ic_flame", "Long break", "15 min"),
    ]
    for icon, label, kind in rows:
        sc.rrect(83, y, 300, 60, 16, fill=SURF)
        sc.spr(icon, 109, y + 30, 2)
        if kind == "slider":
            sc.text(F_M16, 133, y + 18, label, TEXT, align="left")
            sc.rrect(133, y + 36, 230, 8, 4, fill=TRACK)
            sc.rrect(133, y + 36, 160, 8, 4, fill=FOCUS)
            sc.circle(293, y + 40, 22, fill=TEXT)
        elif kind.startswith("switch"):
            sc.text(F_M16, 133, y + 30, label, TEXT, align="left")
            sc.rrect(303, y + 15, 60, 30, 15, fill=BREAK)
            sc.circle(348, y + 30, 24, fill=TEXT)
        else:
            sc.text(F_M16, 133, y + 30, label, TEXT, align="left")
            sc.circle(263, y + 30, 40, fill=SURF_HI)
            sc.spr("g_minus", 263, y + 30, 1, tint=DIM[:3])
            sc.text(F_M14, 312, y + 30, kind, TEXT)
            sc.circle(361, y + 30, 40, fill=SURF_HI)
            sc.spr("g_plus", 361, y + 30, 1, tint=DIM[:3])
        y += 68
    # fade at bottom (scroll hint)
    for i in range(30):
        sc.img.alpha_composite(Image.new("RGBA", (S, 1), (0, 0, 0, int(255 * i / 30))), (0, 400 + i))
    sc.rrect(0, 430, S, 36, 0, fill=BG)
    sc.page_dots(3, y=446)
    sc.save(os.path.join(out, "screen_settings.png"))


def scr_settings_reset(out):
    sc = Screen()
    sc.text(F_U16, C, 60, "SETTINGS", TEXT)
    y = 100
    rows = [("ic_coin", "Long every", "4"), ("ic_play", "Auto breaks", "on"), ("ic_heart", "Name: Mochi", "next")]
    for icon, label, kind in rows:
        sc.rrect(83, y, 300, 60, 16, fill=SURF)
        sc.spr(icon, 109, y + 30, 2)
        sc.text(F_M16, 133, y + 30, label, TEXT, align="left")
        if kind == "on":
            sc.rrect(303, y + 15, 60, 30, 15, fill=BREAK)
            sc.circle(348, y + 30, 24, fill=TEXT)
        elif kind == "next":
            sc.text(F_M14, 360, y + 30, "Rename", DIM, align="right")
        else:
            sc.circle(263, y + 30, 40, fill=SURF_HI)
            sc.spr("g_minus", 263, y + 30, 1, tint=DIM[:3])
            sc.text(F_M14, 312, y + 30, kind, TEXT)
            sc.circle(361, y + 30, 40, fill=SURF_HI)
            sc.spr("g_plus", 361, y + 30, 1, tint=DIM[:3])
        y += 68
    sc.rrect(83, y, 300, 60, 16, fill=hx("3A1020"), stroke=DANGER, sw=2)
    sc.rrect(85, y + 2, 120, 56, 14, fill=hx("6A1A30"))
    sc.spr("ic_warn", 109, y + 30, 2)
    sc.text(F_M16, 133, y + 30, "Hold to reset pet", DANGER, align="left")
    y += 68
    sc.text(F_M12, C, y + 14, "Lumbit v1.0  •  ESP32-S3", MUTE)
    sc.page_dots(3, y=446)
    sc.save(os.path.join(out, "screen_settings_reset.png"))


def scr_evolve(out):
    sc = Screen()
    for i in range(16):
        a = i * 22.5
        sc.arc(230, 120, a - 4, a + 4, hx("FFE15C", 26), rounded=False)
    sc.circle(C, C - 10, 230, fill=hx("FFE15C", 20))
    sc.circle(C, C - 10, 170, fill=hx("FFE15C", 24))
    sc.spr("sage_happy", C, 200, 5)
    for x, y, s in [(110, 130, 3), (360, 150, 2), (340, 300, 3), (120, 290, 2), (233, 70, 2)]:
        sc.spr("ic_sparkle", x, y, s)
    sc.text(F_U16, C, 330, "CONGRATS!", FOCUS)
    sc.text(F_M16, C, 358, "Mochi grew into", TEXT)
    sc.text(F_U16, C, 384, "SAGELUME", hx("C2E6FF"))
    sc.save(os.path.join(out, "screen_evolve.png"))


def scr_evolve_flash(out):
    sc = Screen()
    for i in range(16):
        a = i * 22.5 + 11
        sc.arc(230, 120, a - 4, a + 4, hx("FFFFFF", 22), rounded=False)
    sc.spr("teen_idle_0", C, 200, 5, tint=(255, 246, 226))
    sc.text(F_U16, C, 330, "WHAT?!", TEXT)
    sc.text(F_M16, C, 358, "Mochi is evolving!", DIM)
    sc.save(os.path.join(out, "screen_evolve_flash.png"))


def scr_hatch(out):
    sc = Screen()
    sc.circle(C, 210, 220, fill=hx("FFE15C", 16))
    sc.ellipse(C, 290, 110, 14, SURF)
    sc.spr("egg_crack", C, 210, 5)
    sc.text(F_U16, C, 92, "GLOW EGG", FOCUS)
    sc.text(F_M16, C, 334, "Something's moving inside!", TEXT)
    sc.text(F_M14, C, 358, "Tap to keep it warm", DIM)
    sc.rrect(C - 80, 384, 160, 10, 5, fill=TRACK)
    sc.rrect(C - 80, 384, 124, 10, 5, fill=FOCUS)
    sc.save(os.path.join(out, "screen_hatch.png"))


def scr_alert(out):
    sc = Screen()
    stat_ring(sc, dict(hunger=8, happy=12, energy=40, clean=20), alpha=60)
    sc.overlay(hx("000000", 140))
    sc.circle(C, C, 372, fill=SURF, stroke=DANGER, sw=3)
    sc.spr("teen_sad", C, 118, 3)
    sc.spr("ic_warn", C + 74, 96, 2)
    sc.text(F_U16, C, 182, "MOCHI NEEDS YOU", DANGER)
    for i, line in enumerate(["Mochi has been hungry and", "lonely for a long time. Care", "for it soon or it may wander", "off to find a cozier home."]):
        sc.text(F_M14, C, 214 + i * 20, line, TEXT)
    sc.rrect(C - 90, 310, 180, 56, 28, fill=DANGER)
    sc.text(F_U16, C, 338, "CARE NOW", TEXT)
    sc.text(F_M12, C, 386, "Runs away in 11 h", DIM)
    sc.save(os.path.join(out, "screen_alert.png"))


def scr_sheet_states(out):
    """Contact sheet of home states for quick review."""
    names = ["home", "home_hungry", "home_sick", "home_dirty", "home_sleep", "home_study"]
    ims = [Image.open(os.path.join(out, f"screen_{n}.png")) for n in names]
    sheet = Image.new("RGB", (466 * 3, 466 * 2), (20, 20, 24))
    for i, im in enumerate(ims):
        sheet.paste(im, ((i % 3) * 466, (i // 3) * 466))
    sheet.save(os.path.join(out, "states_home.png"))


def render_all(out):
    scr_home(out)
    scr_home(out, pose="sad", vals=dict(hunger=12, happy=40, energy=55, clean=70),
             msg=("I'm hungry...", HUNGER, "ic_food"), name="home_hungry")
    scr_home(out, pose="sick", vals=dict(hunger=50, happy=30, energy=40, clean=22),
             msg=("Mochi feels sick", DANGER, "ic_sick"), poops=1, name="home_sick")
    scr_home(out, pose="idle_1", vals=dict(hunger=60, happy=55, energy=64, clean=18),
             msg=("It's getting messy!", CLEAN, "ic_drop"), poops=3, name="home_dirty")
    scr_home(out, form="sage", pose="study_0", msg=("Focusing with you", FOCUS, "ic_study"),
             name="home_study", timer="18:14")
    scr_home(out, form="baby", pose="happy", name="home_baby")
    scr_home(out, form="doze", pose="idle_0", name="home_doze")
    scr_home_sleep(out)
    scr_care(out)
    scr_feed(out)
    scr_eat(out)
    scr_clean(out)
    scr_play(out)
    scr_play_result(out)
    scr_study(out)
    scr_stats(out)
    scr_settings(out)
    scr_settings_reset(out)
    scr_evolve_flash(out)
    scr_evolve(out)
    scr_hatch(out)
    scr_alert(out)
    scr_sheet_states(out)
    print("screens written")
