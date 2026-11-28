#!/usr/bin/env python3
"""Tuffet v3: smooth storybook art, drawn at final display resolution (source of truth for all sprites).

Writes art/png/<group>/<name>.png (RGBA, straight alpha) + art/png/manifest.txt (name group native_scale).
`native_scale` = the old nominal integer zoom this PNG already includes (see DESIGN.md §9: a sprite requested at
nominal scale s is shown at round(size * s / native_scale); s == native_scale means zoom 1, no resampling).

Run: ~/.venvs/esp/bin/python tools/draw_tuffet.py [all|study]
"""
import math
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tufflib import (C, Pen, arc, blob, circle, curve, diff, heart, inter, oval, poly, rrect, rrect_c,  # noqa
                     star, teardrop, union, xform)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, "art")
PNG = os.path.join(ART, "png")

# ================================================================= the character (v4: deadpan picture-book comedy)
PET_W, PET_H = 180, 192   # canvas (both forms) -> zoom 1 on Home; nominal x2 screens get 120x128
PET = PET_W
GROUND = 184       # feet baseline inside the canvas
LW = 5.0           # ink line at PET size (before the 0.88 body scale)
BODY_K = 0.96      # bun scale inside the canvas (fills it like the v2 pixel art did; big poses auto-fit)
KIT_K = 0.90       # kit relative to bun

# arms: (x, y, rot, front)   x,y = paw centre in body space (y up < 0), rot = oval tilt
ARMS_REST = [(-29, -30, 24, True), (29, -30, -24, True)]

BASE = dict(sx=1.0, sy=1.0, lift=0, rot=0, piv=(0, 0), dx=0,
            tilt=0, head_dy=0, head_dx=0,
            ear_up=0, ear_lop=0, eyes="dot", mouth="flat", cheeks=False, brows=None,
            feet="stand", arms=ARMS_REST, prop=None, sick=False, hat="on", sweat=False, ear_front=False, boing=False, icepack=False)

POSES = {
    # deadpan default: tiny wide dot eyes, tiny flat mouth, feet a bit apart
    "idle_0": dict(),
    "idle_1": dict(sx=1.04, sy=0.95, ear_up=5, ear_lop=4, head_dy=2),
    "blink": dict(eyes="shut"),
    # stiff little jump: body rigid, feet dangling, ears + hat flying, arms stiff out
    "happy": dict(lift=16, eyes="arc", mouth="o", feet="dangle", ear_up=-8, ear_lop=-62, hat="fly",
                  arms=[(-40, -40, 72, True, 15, 30), (40, -40, -72, True, 15, 30)], sy=1.03, boing=True),
    # full-body droop: head sinks, ears flat, arms hang, eyes low
    "sad": dict(sy=0.88, sx=1.04, head_dy=10, tilt=9, ear_up=100, ear_lop=26, eyes="low", mouth="wobble",
                arms=[(-25, -20, 8, True), (25, -20, -8, True)], feet="together", hat="slip"),
    # slumped sprawl: legs splayed, head lolled, the upright ear flopped right across her face, hat on the ground
    "sleep_0": dict(sy=0.84, sx=1.05, head_dy=12, tilt=16, ear_up=-150, ear_front=True, ear_lop=18, eyes="shut",
                    mouth="o_small", hat="ground", feet="splay", arms=[(-31, -18, 50, True), (31, -18, -50, True)]),
    "sleep_1": dict(sy=0.88, sx=1.03, head_dy=10, tilt=16, ear_up=-144, ear_front=True, ear_lop=14, eyes="shut",
                    mouth="o", hat="ground", feet="splay", arms=[(-31, -20, 50, True), (31, -20, -50, True)]),
    # huge carrot, chomp then cheeks stuffed
    # empty paws at the chin: the code draws the real food (it_*) between them at spr_pet_eat_hold
    "eat_0": dict(eyes="dot", mouth="chomp", arms=[(-15, -52, 40, True), (15, -52, -40, True)], ear_lop=-4,
                  feet="apart"),
    "eat_1": dict(eyes="dot", mouth="chew", cheeks=True, arms=[(-15, -50, 40, True), (15, -50, -40, True)],
                  ear_lop=4, ear_up=4,
                  sx=1.03, sy=0.97, feet="apart"),
    # squinting into a giant book held far too close
    "study_0": dict(eyes="squint", mouth="none", prop="book_big", arms=[], tilt=-3, brows="squint"),
    "study_1": dict(eyes="squint", mouth="none", prop="book_big2", arms=[], tilt=5, head_dx=3, ear_up=14,
                    ear_lop=-10, brows="squint"),
    # woozy: mismatched eyes (spiral + low dot), lumpy ice pack flopped on her head, sweat drop, leaning
    "sick": dict(sick=True, eyes="woozy", mouth="wobble", icepack=True, hat="off", rot=5, ear_up=70, ear_lop=20, sweat=True, sy=0.96,
                 tilt=-8, arms=[(-27, -26, 14, True), (28, -28, -24, True)]),
    # giant watering can she can barely hold, leaning back, tongue out
    "water": dict(rot=-7, piv=(0, 0), dx=-5, prop="can_big", arms=[], eyes="dot", mouth="tongue", tilt=-6, ear_lop=-14,
                  ear_up=6, feet="braced"),
    # proud deadpan presentation: paws out front, the code draws the harvested crop between them (SPR_PET_HOLD)
    "harvest": dict(rot=-4, feet="apart", eyes="dot", mouth="o", ear_lop=-30, ear_up=-6, sy=1.03, tilt=-6,
                    arms=[(-22, -40, 30, True), (22, -40, -30, True)]),
    # stirring a huge pot with a spoon taller than she is
    "cook": dict(prop="pot_big", arms=[], eyes="low", mouth="tongue", tilt=4, ear_lop=-8, feet="apart"),
}


class Tuffet:
    def __init__(self, form):
        self.form = form            # "kit" | "bun"
        self.kit = form == "kit"

    def scale(self):
        return BODY_K * (KIT_K if self.kit else 1.0)

    _FIT = {}

    def fit(self, pose_name):
        """Largest factor <= 1 that keeps the pose inside the canvas (1 px margin)."""
        key = (self.form, pose_name)
        if key in Tuffet._FIT:
            return Tuffet._FIT[key]
        Tuffet._FIT[key] = self._fit(pose_name)
        return Tuffet._FIT[key]

    def _fit(self, pose_name):
        f = 1.0
        for _ in range(12):
            b = self._render(pose_name, PET, 1.0, f).getchannel("A").getbbox()
            if b[0] >= 1 and b[1] >= 1 and b[2] <= PET_W - 1 and b[3] <= PET_H - 1:
                return f
            f *= 0.975
        return f

    def draw(self, pose_name, size=PET, wobble=1.0):
        return self._render(pose_name, size, wobble, self.fit(pose_name))

    def _render(self, pose_name, size, wobble, fit):
        import zlib
        P = dict(BASE)
        P.update(POSES[pose_name])
        k = size / PET
        pen = Pen(size, round(PET_H * k), LW * k, wobble, seed=zlib.crc32(f"{self.form}/{pose_name}".encode()))
        pen.save()
        pen.tr(size / 2, GROUND * k)
        pen.c.scale(k * self.scale() * fit, k * self.scale() * fit)
        self.P = P
        self._char(pen, P)
        pen.restore()
        return pen.image()

    def anchor(self, pose_name, x, y):
        """Body-space point (paw gap) -> canvas px at zoom 1."""
        P = dict(BASE)
        P.update(POSES[pose_name])
        s = self.scale() * self.fit(pose_name)
        bw = 0.86 if self.kit else 1.0
        return PET / 2 + (P["dx"] + x * P["sx"]) * s, GROUND + (y * bw * P["sy"] - P["lift"]) * s

    def hold_anchor(self):
        """Harvest overlay item centre (canvas px, zoom 1)."""
        return self.anchor("harvest", 0, -44)

    def eat_anchor(self):
        """Eat overlay item centre (canvas px, zoom 1): between the paws, under the mouth."""
        return self.anchor("eat_0", 0, -56)

    # ---------------------------------------------------------------- body (origin = feet centre, y up < 0)
    def _char(self, pen, P):
        kit = self.kit
        self.fur = "fur_sick" if P["sick"] else "fur"
        self.tone = "fur_sick_tone" if P["sick"] else "fur_tone"
        fur = self.fur
        bw = 0.86 if kit else 1.0
        self.bw = bw
        pen.save()
        pen.tr(P["dx"], -P["lift"])
        if P["rot"]:
            pen.rot(P["rot"], *P["piv"])
        pen.c.scale(P["sx"], P["sy"])
        neck = -44 * bw
        self.neck = neck

        # feet
        ft = P["feet"]
        if ft == "dangle":
            feet = [(-9, 2, 70), (9, 2, -70)]
        elif ft == "apart":
            feet = [(-17, -5, 12), (17, -5, -12)]
        elif ft == "braced":
            feet = [(-20, -5, 18), (18, -5, -4)]
        elif ft == "together":
            feet = [(-10, -5, 0), (10, -5, 0)]
        elif ft == "tiptoe":
            feet = [(-9, -3, 62), (9, -3, -62)]
        elif ft == "splay":
            feet = [(-16, -6, 40), (16, -6, -40)]
        else:
            feet = [(-14, -5, 6), (14, -5, -6)]
        for x, y, r in feet:
            pen.shape(xform(oval(0, 0, 24 * bw, 14), x * bw, y, r), fur)

        for a in P["arms"]:
            if not a[3]:
                self._paw(pen, a)

        body = blob([(0, -60 * bw), (22 * bw, -54 * bw), (30 * bw, -28 * bw), (25 * bw, -7), (0, -4),
                     (-25 * bw, -7), (-30 * bw, -28 * bw), (-22 * bw, -54 * bw)])
        pen.fill(body, fur)
        pen.save()
        pen.clip(body)
        ov = union(rrect(-40, -36 * bw, 80, 60, 2), rrect_c(0, -38 * bw, 26 * bw, 18, 6))
        pen.fill(ov, "overall")
        lw2 = pen.lw * 0.8
        pen.stroke(curve([(-40, -36 * bw), (-13 * bw, -36 * bw)]), lw2)
        pen.stroke(curve([(13 * bw, -36 * bw), (40, -36 * bw)]), lw2)
        pen.stroke(poly([(-13 * bw, -36 * bw), (-13 * bw, -47 * bw)], False), lw2)
        pen.stroke(poly([(13 * bw, -36 * bw), (13 * bw, -47 * bw)], False), lw2)
        pen.restore()
        pen.stroke(body)
        pen.stroke(curve([(0, -5), (0, -15)]), pen.lw * 0.85)

        if P["hat"] == "ground" and not kit:
            pen.save()
            pen.rot(-12, 60, -8)
            self._hat_shape(pen, 58, 108, 0.62)
            pen.restore()
        if P["boing"]:
            for x in (-12, 0, 12):
                pen.stroke(curve([(x * 1.4, 10), (x * 1.7, 17)]), pen.lw * 0.6)

        # head
        pen.save()
        pen.tr(P["head_dx"], P["head_dy"])
        pen.rot(P["tilt"], 0, neck)
        self._head(pen, P)
        pen.restore()

        for a in P["arms"]:
            if a[3]:
                self._paw(pen, a)
        if P["prop"]:
            self._prop(pen, P)
        pen.restore()

    def _paw(self, pen, a, w=14, h=22):
        x, y, r = a[:3]
        if len(a) > 4:
            w, h = a[4], a[5]
        bw = self.bw
        pen.shape(xform(oval(0, 0, w, h), x * bw, y * bw, r), self.fur)

    # ---------------------------------------------------------------- head
    def _ear_up(self, pen, P, hat):
        fur = self.fur
        ex, ey = (-31, -124) if not hat else (-36, -120)
        ang = -10 - P["ear_up"]
        pen.save()
        pen.rot(ang, ex, ey)
        ear = blob([(ex, ey - 58), (ex + 10, ey - 50), (ex + 12.5, ey - 26), (ex + 10, ey + 4), (ex - 10, ey + 4),
                    (ex - 12.5, ey - 26), (ex - 10, ey - 50)])
        pen.shape(ear, fur)
        pen.fill(blob([(ex, ey - 49), (ex + 5, ey - 40), (ex + 5.5, ey - 20), (ex, ey - 6), (ex - 5.5, ey - 20),
                       (ex - 5, ey - 40)]), "ear_in")
        pen.restore()

    def _lop(self, pen, P):
        lx, ly = 26, -124
        pen.save()
        pen.rot(P["ear_lop"], lx, ly)
        lop = blob([(lx - 12, ly - 2), (lx - 2, ly - 12), (lx + 16, ly - 12), (lx + 30, ly + 2), (lx + 38, ly + 26),
                    (lx + 39, ly + 50), (lx + 32, ly + 60), (lx + 24, ly + 54), (lx + 20, ly + 30), (lx + 10, ly + 10)])
        pen.shape(lop, self.fur)
        pen.fill(blob([(lx + 24, ly + 10), (lx + 31, ly + 26), (lx + 33, ly + 46), (lx + 29, ly + 52),
                       (lx + 25, ly + 36), (lx + 20, ly + 18)]), "ear_in")
        pen.restore()

    def _head(self, pen, P):
        kit = self.kit
        hs = 1.0 if not kit else 1.04
        pen.save()
        pen.scale(hs, hs, 0, self.neck)
        hat = P["hat"] in ("on", "slip") and not kit
        if not hat and not P["ear_front"]:
            self._ear_up(pen, P, False)
        head = blob([(0, -131), (38, -125), (57, -100), (58, -70), (42, -47), (0, -40), (-42, -47), (-58, -70),
                     (-57, -100), (-38, -125)])
        if P["cheeks"]:
            head = union(head, oval(-44, -62, 40, 34), oval(44, -62, 40, 34))
        pen.shape(head, self.fur)
        self._face(pen, P)
        self._lop(pen, P)
        if P["ear_front"]:
            self._ear_up(pen, P, False)
        if hat:
            self._hat(pen, P)
        elif kit and not P["icepack"]:
            self._sprout(pen, P)
        if P["icepack"]:
            self._icepack(pen)
        pen.restore()
        if P["hat"] == "fly" and not kit:
            pen.save()
            pen.tr(6, -16)
            pen.rot(-14, 0, -124)
            self._hat_shape(pen, 0, 0)
            pen.restore()

    def _hat_shape(self, pen, dx, dy, s=1.0):
        pen.save()
        pen.tr(dx, dy)
        pen.scale(s, s, 0, -124)
        brim = oval(4, -124, 116, 22)
        pen.shape(brim, "straw")
        crown = blob([(-24, -126), (-24, -141), (-12, -151), (6, -153), (22, -148), (29, -138), (30, -126),
                      (3, -122)])
        pen.fill(crown, "straw")
        pen.save()
        pen.clip(crown)
        pen.fill(rrect(-40, -134, 80, 8, 0), "band")
        pen.restore()
        pen.stroke(crown)
        pen.stroke(curve([(-24, -134), (3, -130.5), (30, -134)]), pen.lw * 0.7)
        pen.restore()

    def _hat(self, pen, P):
        ang = 7 if P["hat"] == "on" else 16
        dy = 0 if P["hat"] == "on" else 7
        pen.save()
        pen.tr(0, dy)
        pen.rot(ang, 0, -124)
        brim = oval(4, -124, 116, 22)
        pen.shape(brim, "straw")
        pen.restore()
        self._ear_up(pen, P, True)
        pen.save()
        pen.tr(0, dy)
        pen.rot(ang, 0, -124)
        pen.save()
        pen.clip(diff(brim, rrect(-80, -170, 160, 46, 0)))
        pen.fill(brim, "straw")
        pen.restore()
        pen.stroke(brim)
        crown = blob([(-24, -126), (-24, -141), (-12, -151), (6, -153), (22, -148), (29, -138), (30, -126),
                      (3, -122)])
        pen.fill(crown, "straw")
        pen.save()
        pen.clip(crown)
        pen.fill(rrect(-40, -134, 80, 8, 0), "band")
        pen.restore()
        pen.stroke(crown)
        pen.stroke(curve([(-24, -134), (3, -130.5), (30, -134)]), pen.lw * 0.7)
        pen.restore()

    def _sprout(self, pen, P):
        b = (2, -129)
        sway = P["tilt"] * 0.5 + (-18 if P["hat"] == "fly" else 0)
        pen.save()
        pen.rot(sway, *b)
        pen.stroke(curve([b, (2, -137), (3, -144)]), pen.lw * 0.9, "ink")
        pen.stroke(curve([b, (2, -137), (3, -144)]), pen.lw * 0.3, "stem")
        lf = blob([(0, 0), (7, -7), (17, -8), (22, -3), (16, 3), (6, 3)])
        pen.shape(xform(lf, 3, -144, -28), "leaf", pen.lw * 0.8)
        pen.shape(xform(lf, 3, -144, 208, 1, -1), "leaf", pen.lw * 0.8)
        pen.restore()

    def _icepack(self, pen):
        """Lumpy blue ice bag flopped on her head, knotted cap, frosty ticks."""
        pen.save()
        pen.rot(-14, 0, -128)
        bag = blob([(-36, -128), (-28, -142), (-6, -148), (18, -146), (34, -136), (36, -124), (18, -119),
                    (-10, -119), (-30, -121)], 0.9)
        pen.shape(bag, "water")
        pen.fill(oval(-12, -138, 18, 6), "white")
        pen.shape(rrect_c(44, -132, 12, 14, 4), "water_tone", pen.lw * 0.8)
        pen.shape(blob([(48, -132), (60, -142), (62, -124)], 0.5), "water_tone", pen.lw * 0.8)
        for x, y, a in ((-46, -150, -30), (-20, -160, 0), (8, -160, 15)):
            pen.stroke(xform(curve([(0, 0), (0, -7)]), x, y, a), pen.lw * 0.55)
        pen.restore()

    # ---------------------------------------------------------------- face (deadpan)
    def _face(self, pen, P):
        ink = "ink"
        ey, ex = -76, 28
        lw2 = pen.lw * 0.62
        e = P["eyes"]
        for s in (-1, 1):
            x = s * ex
            if e in ("dot", "low"):
                dy = 3 if e == "low" else 0
                pen.fill(oval(x, ey + dy, 6.4, 7.4), ink)
            elif e == "shut":
                pen.stroke(curve([(x - 4.5, ey + 1), (x + 4.5, ey + 1)]), lw2 * 1.15)
            elif e == "arc":
                pen.stroke(curve([(x - 4.5, ey + 2), (x, ey - 2.5), (x + 4.5, ey + 2)]), lw2 * 1.15)
            elif e == "squint":
                pen.stroke(curve([(x - 5, ey + 1 + s * 0.5), (x + 5, ey + 1 - s * 0.5)]), lw2 * 1.4)
            elif e == "woozy":
                if s < 0:
                    sp = [(x + 6 * math.cos(t) * (t / 12.5), ey - 3 + 6 * math.sin(t) * (t / 12.5))
                          for t in [i * 0.45 for i in range(29)]]
                    pen.stroke(curve(sp), lw2 * 0.85)
                else:
                    pen.fill(oval(x, ey + 4, 6.4, 7.4), ink)
        if P["brows"] == "squint":
            for s in (-1, 1):
                pen.stroke(curve([(s * 22, ey - 10), (s * 33, ey - 8)]), lw2)
        # nose: tiny, no outline
        ny = -68
        pen.fill(oval(0, ny, 6, 4.2), "nose")
        m = P["mouth"]
        my = ny + 6
        if m == "flat":
            pen.stroke(curve([(-2.6, my), (2.6, my)]), lw2)
        elif m == "o":
            pen.shape(oval(0, my + 1, 4.6, 5.4), "mouth_in", lw2 * 0.8)
        elif m == "o_small":
            pen.fill(oval(0, my + 1, 3.4, 3.8), ink)
        elif m == "wobble":
            pen.stroke(curve([(-4, my + 1), (-1.5, my), (1.5, my + 1.4), (4, my)]), lw2)
        elif m == "tongue":
            pen.shape(xform(oval(0, 0, 5, 6.5), 3.5, my + 3.5, -20), "tongue", lw2 * 0.75)
            pen.stroke(curve([(-3, my), (3.5, my)]), lw2)
        elif m == "chomp":
            pen.shape(oval(0, my + 2, 7, 6), "mouth_in", lw2 * 0.8)
        elif m == "chew":
            pen.stroke(curve([(-3, my + 1), (-1, my), (1, my + 1.5), (3, my + 0.5)]), lw2)
            for x, y in ((-16, -50), (14, -48), (20, -44)):
                pen.fill(circle(x, y, 1.6), "fur_tone")
        if P["sweat"]:
            pen.shape(teardrop(48, -106, 9, 13, 12), "water", lw2)

    # ---------------------------------------------------------------- oversized props
    def _carrot(self, pen, L, W, bite=False, lw2=3.4):
        """Carrot along -y from origin (tip at origin, leaves at -L)."""
        for a in (-30, 0, 30):
            pen.shape(xform(blob([(0, 0), (W * 0.3, -W * 0.5), (0, -W * 1.05), (-W * 0.3, -W * 0.5)]), 0, -L + 2, a),
                      "leaf", lw2)
        body = blob([(-W / 2, -L), (W / 2, -L), (W * 0.36, -L * 0.45), (0, 0), (-W * 0.36, -L * 0.45)], 0.8)
        if bite:   # tip bitten off, two tooth scallops
            body = diff(body, union(circle(-W * 0.12, 0, W * 0.3), circle(W * 0.2, -2, W * 0.27)))
        pen.shape(body, "carrot")
        for i in range(3):
            y = -L * (0.3 + i * 0.2)
            pen.stroke(curve([(-W * 0.3 + i * 2, y), (-W * 0.02 + i * 2, y + 1)]), lw2 * 0.75)

    def _prop(self, pen, P):
        bw = self.bw
        pr = P["prop"]
        lw2 = pen.lw * 0.85
        paw = lambda x, y, r: self._paw(pen, (x, y, r, True), 15, 21)  # noqa: E731
        if pr in ("carrot_big", "carrot_bit"):
            # carrot as long as her torso, held upside-down, eaten from the tip
            pen.save()
            pen.tr(3, -72 if pr == "carrot_big" else -70)
            pen.c.scale(1, -1)
            self._carrot(pen, 46, 28, pr == "carrot_bit", lw2)
            pen.restore()
            paw(-18, -30 * bw, 30)
            paw(20, -28 * bw, -30)
        elif pr in ("book_big", "book_big2"):
            y = -60
            ang = -4 if pr == "book_big" else 7
            pen.save()
            pen.rot(ang, 0, y)
            pen.shape(rrect_c(0, y + 6, 104, 54, 6), "blue")
            pen.stroke(curve([(0, y - 20), (0, y + 32)]), lw2 * 0.9)
            # upside-down carrot on the back cover
            pen.save()
            pen.tr(-26, y + 4)
            pen.rot(180)
            pen.c.scale(0.5, 0.5)
            self._carrot(pen, 36, 16, False, lw2 * 2)
            pen.restore()
            pen.fill(rrect_c(26, y - 2, 30, 5, 2.5), "paper")
            pen.fill(rrect_c(26, y + 8, 22, 5, 2.5), "paper")
            pen.restore()
            paw(-50, y + 14, 10)
            paw(50, y + 14 + (6 if ang > 0 else -6), -10)
        elif pr == "can_big":
            # watering can bigger than her torso, held off to the right, pouring
            pen.save()
            pen.tr(42, -52)
            pen.rot(10)
            pen.c.scale(0.84, 0.84)
            spout = poly([(26, 0), (70, -22), (73, -15), (28, 14)])
            pen.shape(spout, "blue_tone", lw2)
            rose = xform(oval(0, 0, 12, 20), 72, -18, -30)
            pen.shape(rose, "blue_tone", lw2)
            pen.stroke(arc(-4, -22, 50, 40, 180, 180), lw2 * 2.6)
            pen.stroke(arc(-4, -22, 50, 40, 180, 180), lw2 * 1.0, "blue")
            pen.shape(rrect_c(-4, 6, 64, 54, 12), "blue", lw2)
            pen.fill(rrect_c(-4, 10, 26, 10, 5), "white")
            pen.restore()
            for (x, y) in [(95, -50), (100, -36), (91, -28), (98, -16)]:
                pen.shape(teardrop(x, y, 7, 10), "water", lw2 * 0.7)
            paw(20, -60 * bw, -60)
            paw(30, -38 * bw, -30)
        elif pr == "arms_up":
            pass
        elif pr == "pot_big":
            # spoon taller than her, then the huge pot in front
            pen.save()
            pen.rot(18, 10, -40)
            pen.shape(rrect_c(10, -110, 9, 150, 4.5), "wood", lw2)
            pen.restore()
            for x in (-22, 0, 22):
                pts = [(x, -66), (x + 4, -78), (x - 2, -90), (x + 2, -100)]
                pen.stroke(curve(pts), lw2 * 1.8)
                pen.stroke(curve(pts), lw2 * 0.7, "white")
            for s in (-1, 1):
                pen.shape(rrect_c(s * 50, -40, 16, 11, 4), "red_tone", lw2)
            pen.shape(rrect_c(0, -28, 92, 50, 14), "red", lw2)
            pen.shape(rrect_c(0, -54, 100, 10, 5), "red_tone", lw2)
            pen.fill(oval(0, -26, 28, 13), "white")
            paw(-2, -58, 40)
            paw(16, -60, -30)



# ================================================================= study sheet
def checker(w, h, a=(235, 245, 250), b=(222, 236, 244)):
    im = Image.new("RGBA", (w, h))
    px = im.load()
    for y in range(h):
        for x in range(w):
            px[x, y] = (a if ((x // 12 + y // 12) % 2) else b) + (255,)
    return im


def down(im, f):
    return im.resize((round(im.size[0] * f), round(im.size[1] * f)), Image.BOX)


def study(path):
    from PIL import ImageDraw
    kit, bun = Tuffet("kit"), Tuffet("bun")
    names = list(POSES)
    W = 8 * 182 + 10
    sheet = Image.new("RGBA", (W, 1010), (184, 132, 92, 255))      # picture-book brown
    d = ImageDraw.Draw(sheet)
    d.rectangle([0, 404, W, 610], fill=(169, 222, 249, 255))
    d.rectangle([0, 610, W, 1010], fill=(108, 191, 74, 255))
    for i, n in enumerate(names):
        x, y = 10 + (i % 8) * 182, 6 + (i // 8) * 198
        sheet.alpha_composite(bun.draw(n), (x, y))
    for i, n in enumerate(names):
        x, y = 10 + (i % 8) * 182, 408 + (i // 8) * 140
        if i // 8 == 0:
            sheet.alpha_composite(down(kit.draw(n), 2 / 3), (x + 30, y))
        else:
            sheet.alpha_composite(down(kit.draw(n), 2 / 3), (x + 30, y + 4))
    x = 10
    for n in ("idle_0", "happy", "sad", "sleep_0", "eat_1", "study_0", "water", "sick"):
        im = down(bun.draw(n), 2 / 3)
        sheet.alpha_composite(im, (x + 28, 700))
        sil = Image.new("RGBA", im.size, (42, 30, 27, 255))
        sil.putalpha(im.getchannel("A"))
        sheet.alpha_composite(sil, (x + 28, 860))
        x += 182
    sheet.convert("RGB").save(path)
    print("study ->", path)


def write_all():
    import shutil
    import draw_assets
    if os.path.isdir(PNG):
        shutil.rmtree(PNG)
    man = []
    for form in ("kit", "bun"):
        t = Tuffet(form)
        os.makedirs(os.path.join(PNG, "bunny"), exist_ok=True)
        for pose in POSES:
            name = f"{form}_{pose}"
            t.draw(pose).save(os.path.join(PNG, "bunny", name + ".png"))
            man.append((name, "bunny", 3))
    for entry in draw_assets.REG:
        group, name, w, h, ns = entry[:5]
        os.makedirs(os.path.join(PNG, group), exist_ok=True)
        draw_assets.render(entry).save(os.path.join(PNG, group, name + ".png"))
        man.append((name, group, ns))
    with open(os.path.join(PNG, "anchors.txt"), "w") as f:
        f.write("# kind form x y  (overlay item centre, native px from the pet sprite's top-left)\n")
        for form in ("kit", "bun"):
            for kind, (x, y) in (("hold", Tuffet(form).hold_anchor()), ("eat", Tuffet(form).eat_anchor())):
                f.write(f"{kind} {form} {round(x)} {round(y)}\n")
    with open(os.path.join(PNG, "manifest.txt"), "w") as f:
        f.write("# name group native_scale  (generated by tools/draw_tuffet.py)\n")
        for n, g, ns in man:
            f.write(f"{n} {g} {ns}\n")
    print(f"{len(man)} PNGs -> {PNG}")


if __name__ == "__main__":
    what = sys.argv[1] if len(sys.argv) > 1 else "all"
    if what in ("study", "all"):
        study(os.path.join(ART, "preview", "tuffet_study_v4.png"))
    if what == "all":
        write_all()
