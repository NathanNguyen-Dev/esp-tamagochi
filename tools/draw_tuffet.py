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

# ================================================================= the character
PET_W, PET_H = 180, 192   # canvas (both forms) -> zoom 1 on Home; nominal x2 screens get 120x128
PET = PET_W
GROUND = 184       # feet baseline inside the canvas
LW = 4.6           # ink line at PET size

BASE = dict(sx=1.0, sy=1.0, lift=0, tilt=0, ear_up=0, ear_lop=0, eyes="open", mouth="smile", brows=None,
            arms="rest", prop=None, sick=False, hat=True, tear=False, sweat=False, look=0, blush=True,
            head_dy=0, step=0)

POSES = {
    "idle_0": dict(),
    "idle_1": dict(sx=1.035, sy=0.955, ear_up=4, ear_lop=3, head_dy=2),
    "blink": dict(eyes="blink"),
    "happy": dict(sx=0.97, sy=1.04, lift=4, eyes="happy", mouth="open", arms="up", ear_up=-6, ear_lop=-16,
                  tilt=-4),
    "sad": dict(eyes="sad", mouth="frown", brows="sad", ear_up=22, ear_lop=14, tilt=5, sy=0.98, head_dy=3,
                tear=True, look=1),
    "sleep_0": dict(eyes="sleep", mouth="o", ear_up=30, ear_lop=10, tilt=8, hat=False, blush=True, head_dy=2),
    "sleep_1": dict(eyes="sleep", mouth="o_small", ear_up=33, ear_lop=12, tilt=8, hat=False, sx=1.035, sy=0.96,
                    head_dy=4),
    "eat_0": dict(eyes="open", mouth="open_small", arms="hold", prop="carrot_eat", ear_lop=-6, look=1),
    "eat_1": dict(eyes="happy", mouth="chew", arms="hold", prop="carrot_bit", ear_lop=-10, sx=1.03, sy=0.97,
                  ear_up=3),
    "study_0": dict(eyes="down", mouth="smile", arms="hold", prop="book", tilt=-3, look=1),
    "study_1": dict(eyes="down", mouth="smile", arms="hold", prop="book2", tilt=3, ear_up=8, ear_lop=-6, look=1),
    "sick": dict(eyes="tired", mouth="wavy", sick=True, ear_up=26, ear_lop=16, sweat=True, sy=0.97, head_dy=3,
                 blush=False),
    "water": dict(arms="can", prop="can", eyes="happy", mouth="smile", tilt=-4, ear_lop=-6),
    "harvest": dict(arms="hold", prop="carrot_hug", eyes="happy", mouth="open", lift=2, sy=1.02, ear_lop=-14,
                    ear_up=-4, tilt=-5),
    "cook": dict(arms="hold", prop="bowl", eyes="happy", mouth="smile", tilt=3, ear_lop=-6),
}


class Tuffet:
    def __init__(self, form):
        self.form = form            # "kit" | "bun"
        self.kit = form == "kit"

    def draw(self, pose_name, size=PET):
        P = dict(BASE)
        P.update(POSES[pose_name])
        k = size / PET
        pen = Pen(size, round(PET_H * k), LW * k)
        pen.save()
        pen.tr(size / 2, GROUND * k)
        pen.c.scale(k, k)
        pen.c.scale(0.95, 0.95)
        if self.kit:
            pen.c.scale(0.86, 0.86)
        self.P = P
        self._char(pen, P)
        pen.restore()
        return pen.image()

    # ---------------------------------------------------------------- geometry (origin = feet centre, y up < 0)
    def _char(self, pen, P):
        kit = self.kit
        fur = "fur_sick" if P["sick"] else "fur"
        tone = "fur_sick_tone" if P["sick"] else "fur_tone"
        self.fur, self.tone = fur, tone
        pen.save()
        pen.tr(0, -P["lift"])
        pen.c.scale(P["sx"], P["sy"])

        # body proportions: kit = chubbier smaller body, bigger head
        bw = 0.86 if kit else 1.0
        neck = -44 * bw
        self.neck = neck

        # feet
        for s in (-1, 1):
            pen.shape(oval(s * 13 * bw, -5, 25 * bw, 14), fur)
        # back arms (raised)
        # body (pear)
        body = blob([(0, -60 * bw), (22 * bw, -54 * bw), (30 * bw, -28 * bw), (25 * bw, -7), (0, -4),
                     (-25 * bw, -7), (-30 * bw, -28 * bw), (-22 * bw, -54 * bw)])
        pen.fill(body, fur)
        pen.save()
        pen.clip(body)
        ov = union(rrect(-40, -36 * bw, 80, 60, 2), rrect_c(0, -38 * bw, 26 * bw, 18, 6))
        pen.fill(ov, "overall")
        pen.stroke(curve([(-40, -36 * bw), (-13 * bw, -36 * bw)]), pen.lw * 0.8)
        pen.stroke(curve([(13 * bw, -36 * bw), (40, -36 * bw)]), pen.lw * 0.8)
        pen.stroke(poly([(-13 * bw, -36 * bw), (-13 * bw, -47 * bw)], False), pen.lw * 0.8)
        pen.stroke(poly([(13 * bw, -36 * bw), (13 * bw, -47 * bw)], False), pen.lw * 0.8)
        pen.restore()
        pen.stroke(body)
        # leg notch
        pen.stroke(curve([(0, -5), (0, -15)]), pen.lw * 0.85)

        # head group
        pen.save()
        pen.tr(0, P["head_dy"])
        pen.rot(P["tilt"], 0, neck)
        self._head(pen, P)
        pen.restore()

        # front arms + props
        if P["arms"] == "rest":
            self._arm(pen, -1, "rest")
            self._arm(pen, 1, "rest")
        elif P["arms"] in ("hold", "can"):
            self._prop(pen, P)
        elif P["arms"] == "up":
            self._arm(pen, -1, "up")
            self._arm(pen, 1, "up")
        pen.restore()

    def _arm(self, pen, s, mode):
        bw = 0.86 if self.kit else 1.0
        if mode == "rest":
            pen.shape(xform(oval(0, 0, 15, 22), s * 28 * bw, -30 * bw, s * -24), self.fur)
        elif mode == "up":
            pen.shape(xform(oval(0, 0, 15, 23), s * 37 * bw, -50 * bw, s * 58), self.fur)
        elif mode == "front":
            pen.shape(xform(oval(0, 0, 15, 20), s * 14 * bw, -36 * bw, s * 30), self.fur)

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

    def _head(self, pen, P):
        kit = self.kit
        fur, tone = self.fur, self.tone
        hs = 1.0 if not kit else 1.04
        pen.save()
        pen.scale(hs, hs, 0, self.neck)
        hat = P["hat"] and not kit
        if not hat:
            self._ear_up(pen, P, hat)

        # head (mochi: wider at the cheeks)
        head = blob([(0, -131), (38, -125), (57, -100), (58, -70), (42, -47), (0, -40), (-42, -47), (-58, -70),
                     (-57, -100), (-38, -125)])
        pen.shape(head, fur)
        self._face(pen, P)

        # lop ear (right): flops over the crown and hangs down past the cheek
        lx, ly = 26, -124
        pen.save()
        pen.rot(P["ear_lop"], lx, ly)
        lop = blob([(lx - 12, ly - 2), (lx - 2, ly - 12), (lx + 16, ly - 12), (lx + 30, ly + 2), (lx + 38, ly + 26),
                    (lx + 39, ly + 50), (lx + 32, ly + 60), (lx + 24, ly + 54), (lx + 20, ly + 30), (lx + 10, ly + 10)])
        pen.shape(lop, fur)
        pen.fill(blob([(lx + 24, ly + 10), (lx + 31, ly + 26), (lx + 33, ly + 46), (lx + 29, ly + 52),
                       (lx + 25, ly + 36), (lx + 20, ly + 18)]), "ear_in")
        pen.restore()

        if hat:
            self._hat(pen, P)
        elif kit:
            self._sprout(pen, P)
        pen.restore()

    def _hat(self, pen, P):
        pen.save()
        pen.rot(7, 0, -124)
        brim = oval(4, -124, 116, 22)
        pen.shape(brim, "straw")
        pen.restore()
        # the upright ear pokes through a slit in the brim
        self._ear_up(pen, P, True)
        pen.save()
        pen.rot(7, 0, -124)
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
        sway = P["tilt"] * 0.5
        pen.save()
        pen.rot(sway, *b)
        pen.stroke(curve([b, (2, -137), (3, -144)]), pen.lw * 0.9, "ink")
        pen.stroke(curve([b, (2, -137), (3, -144)]), pen.lw * 0.35, "stem")
        lf = blob([(0, 0), (7, -7), (17, -8), (22, -3), (16, 3), (6, 3)])
        pen.shape(xform(lf, 3, -144, -28), "leaf", pen.lw * 0.8)
        pen.shape(xform(lf, 3, -144, 208, 1, -1), "leaf", pen.lw * 0.8)
        pen.restore()

    # ---------------------------------------------------------------- face
    def _face(self, pen, P):
        ink = "ink"
        ey, ex = -78, 23
        lw2 = pen.lw * 0.62
        look = P["look"] * 2.5
        if P["blush"]:
            for s in (-1, 1):
                pen.fill(oval(s * 37, -65, 16, 9), "blush")
        e = P["eyes"]
        for s in (-1, 1):
            x = s * ex
            if e == "open" or e == "down" or e == "sad":
                dy = look if e != "open" else look * 0.5
                h = 11 if e != "down" else 9.5
                pen.fill(oval(x, ey + dy, 9.4, h * 1.1), ink)
                if e != "down":
                    pen.fill(circle(x + 1.7, ey + dy - 2.6, 1.9), "white")
            elif e == "blink":
                pen.stroke(curve([(x - 5, ey + 1), (x, ey + 3), (x + 5, ey + 1)]), lw2 * 1.1)
            elif e == "happy":
                pen.stroke(curve([(x - 5.5, ey + 2), (x, ey - 3.5), (x + 5.5, ey + 2)]), lw2 * 1.1)
            elif e == "sleep":
                pen.stroke(curve([(x - 5.5, ey), (x, ey + 4), (x + 5.5, ey)]), lw2 * 1.1)
            elif e == "tired":
                lid = poly([(x - 8, ey - 1 - s * 2.5), (x + 8, ey - 1 + s * 2.5), (x + 8, ey + 9), (x - 8, ey + 9)])
                pen.fill(inter(oval(x, ey + 1.5, 8.8, 11), lid), ink)
                pen.stroke(curve([(x - 5.5, ey - 0.5 - s * 1.8), (x + 5.5, ey - 0.5 + s * 1.8)]), lw2)
        if P["brows"] == "sad":
            for s in (-1, 1):
                pen.stroke(curve([(s * 18, ey - 12), (s * 27, ey - 15)]), lw2)
        # nose + mouth
        ny = -69
        pen.fill(blob([(-4.2, ny - 1.5), (4.2, ny - 1.5), (0, ny + 3)], 0.6), "nose")
        m = P["mouth"]
        my = ny + 4.5
        if m == "smile":
            pen.stroke(curve([(-4.5, my + 1), (0, my + 3.4), (4.5, my + 1)]), lw2)
        elif m in ("open", "open_small"):
            w, h = (11, 8) if m == "open" else (8, 6)
            mouth = blob([(-w / 2, my), (w / 2, my), (w * 0.3, my + h * 0.8), (0, my + h), (-w * 0.3, my + h * 0.8)],
                         0.8)
            pen.fill(mouth, "mouth_in")
            pen.save()
            pen.clip(mouth)
            pen.fill(oval(0, my + h, w * 0.8, h * 0.9), "tongue")
            pen.restore()
            pen.stroke(mouth, lw2)
        elif m == "chew":
            for s in (-1, 1):
                pen.fill(oval(s * 33, -62, 15, 13), self.fur)
            pen.stroke(curve([(-4, my + 2), (-1.5, my + 0.5), (1.5, my + 3), (4, my + 1.5)]), lw2)
        elif m == "frown":
            pen.stroke(curve([(-4.5, my + 3), (0, my + 0.8), (4.5, my + 3)]), lw2)
        elif m in ("o", "o_small"):
            r = 2.4 if m == "o" else 1.8
            pen.shape(oval(0, my + 3, r * 2, r * 2.3), "mouth_in", lw2 * 0.9)
        elif m == "wavy":
            pen.stroke(curve([(-6, my + 2), (-3, my + 0.5), (0, my + 2.5), (3, my + 0.5), (6, my + 2)]), lw2)
        if P["tear"]:
            pen.shape(teardrop(-ex - 3, ey + 13, 6, 9), "water", lw2 * 0.8)
        if P["mouth"] == "wavy":
            pen.save()
            pen.rot(-28, 3, my + 2)
            pen.shape(rrect_c(14, my + 2, 22, 5.5, 2.75), "white", lw2 * 0.8)
            pen.shape(circle(25, my + 2, 3.4), "red", lw2 * 0.8)
            pen.restore()
        if P["sweat"]:
            pen.shape(teardrop(46, -106, 9, 13, 12), "water", lw2)

    # ---------------------------------------------------------------- props with holding hands
    def _paws(self, pen, pts, rot=(30, -30)):
        for (x, y), r in zip(pts, rot):
            pen.shape(xform(oval(0, 0, 14, 17), x, y, r), self.fur)

    def _carrot(self, pen, length=46, width=17, bite=False, lw2=3.4):
        """Carrot along -y from origin (tip at origin, leaves at -length)."""
        L, W = length, width
        for a in (-30, 0, 30):
            pen.shape(xform(blob([(0, 0), (W * 0.3, -W * 0.5), (0, -W * 1.05), (-W * 0.3, -W * 0.5)]), 0, -L + 2, a),
                      "leaf", lw2)
        body = blob([(-W / 2, -L), (W / 2, -L), (W * 0.36, -L * 0.45), (0, 0), (-W * 0.36, -L * 0.45)], 0.8)
        if bite:
            body = diff(body, union(circle(-2, -2, 6.5), circle(5, -9, 5.5)))
        pen.shape(body, "carrot")
        for i in range(2):
            y = -L * (0.4 + i * 0.25)
            pen.stroke(curve([(-W * 0.32 + i, y), (-W * 0.05 + i, y + 1)]), lw2 * 0.75)

    def _prop(self, pen, P):
        bw = 0.86 if self.kit else 1.0
        pr = P["prop"]
        lw2 = pen.lw * 0.78
        if pr in ("carrot_eat", "carrot_bit"):
            pen.save()
            pen.tr(0, -61 if pr == "carrot_eat" else -58)
            pen.rot(180)
            self._carrot(pen, 50, 20, pr == "carrot_bit", lw2)
            pen.restore()
            self._paws(pen, [(-12, -40 * bw), (12, -40 * bw)], (35, -35))
        elif pr in ("book", "book2"):
            y = -40 * bw
            pen.shape(rrect_c(0, y + 3, 72, 30, 6), "blue")
            lp = blob([(-33, y - 12), (-14, y - 13), (-2, y - 9), (-2, y + 13), (-14, y + 9), (-33, y + 10)], 0.3)
            pen.shape(lp, "paper", lw2)
            if pr == "book":
                pen.shape(xform(lp, sx=-1), "paper", lw2)
                for i in range(2):
                    pen.stroke(curve([(9, y - 3 + i * 7), (25, y - 4 + i * 7)]), lw2 * 0.55, "grey_tone")
            else:
                pen.shape(xform(lp, sx=-1), "paper", lw2)
                pen.shape(blob([(2, y - 9), (14, y - 22), (26, y - 24), (22, y - 6), (2, y + 13)], 0.3), "paper",
                          lw2)
            for i in range(2):
                pen.stroke(curve([(-25, y - 4 + i * 7), (-9, y - 3 + i * 7)]), lw2 * 0.55, "grey_tone")
            self._paws(pen, [(-33, y + 6), (33, y + 6)], (20, -20))
        elif pr == "bowl":
            y = -38 * bw
            for x in (-10, 0, 10):
                pen.stroke(curve([(x, y - 14), (x + 3, y - 21), (x - 1, y - 28), (x + 2, y - 34)]), lw2 * 1.6)
                pen.stroke(curve([(x, y - 14), (x + 3, y - 21), (x - 1, y - 28), (x + 2, y - 34)]), lw2 * 0.6,
                           "white")
            pen.shape(blob([(-31, y - 8), (31, y - 8), (24, y + 10), (0, y + 15), (-24, y + 10)], 0.7), "blue")
            pen.shape(oval(0, y - 8, 62, 11), "carrot", lw2)
            pen.fill(oval(-11, y - 9, 10, 4.5), "leaf")
            pen.fill(oval(11, y - 8, 9, 4), "paper")
            self._paws(pen, [(-31, y + 2), (31, y + 2)], (20, -20))
        elif pr == "can":
            self._arm(pen, -1, "rest")
            pen.save()
            pen.tr(40, -40)
            pen.rot(-16)
            spout = poly([(12, -4), (38, -22), (41, -17), (14, 6)])
            pen.shape(spout, "water_tone", lw2)
            pen.shape(xform(oval(0, 0, 9, 14), 40, -21, -35), "water_tone", lw2)
            pen.stroke(arc(-4, -16, 28, 22, 180, 180), lw2 * 2.2)
            pen.stroke(arc(-4, -16, 28, 22, 180, 180), lw2 * 0.8, "water_tone")
            pen.shape(rrect_c(-4, 0, 36, 30, 8), "water", lw2)
            pen.fill(oval(-4, 1, 14, 8), "white")
            pen.restore()
            for (x, y) in [(80, -48), (84, -33), (75, -26)]:
                pen.shape(teardrop(x, y, 7, 10), "water", lw2 * 0.8)
            self._paws(pen, [(24, -34 * bw)], (-30,))
        elif pr == "carrot_hug":
            pen.save()
            pen.tr(-14, -8)
            pen.rot(38)
            self._carrot(pen, 66, 28, False, lw2)
            pen.restore()
            self._paws(pen, [(-22, -36 * bw), (20, -42 * bw)], (40, -40))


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
    W = 1400
    sheet = Image.new("RGBA", (W, 1000), (169, 222, 249, 255))
    d = ImageDraw.Draw(sheet)
    d.rectangle([0, 600, W, 1000], fill=(124, 203, 90, 255))
    x = 10
    for t in (kit, bun):
        im = t.draw("idle_0")
        sheet.alpha_composite(im, (x, 20))
        x += 190
    for t in (kit, bun):
        im = down(t.draw("idle_0"), 2 / 3)
        sheet.alpha_composite(im, (x, 80))
        sil = Image.new("RGBA", im.size, (0, 0, 0, 255))
        sil.putalpha(im.getchannel("A"))
        sheet.alpha_composite(sil, (x, 210))
        x += 130
    # 3x zoom of the face for critique
    big = bun.draw("idle_0").resize((540, 540), Image.LANCZOS)
    sheet.alpha_composite(big, (x, 0))
    # expressions row
    x, y = 10, 380
    for p in ["idle_1", "blink", "happy", "sad", "sleep_0", "eat_0", "eat_1"]:
        sheet.alpha_composite(bun.draw(p), (x, y))
        x += 180
    x, y = 10, 600
    for p in ["study_0", "study_1", "sick", "water", "harvest", "cook", "happy"]:
        sheet.alpha_composite(bun.draw(p), (x, y))
        x += 180
    x, y = 10, 800
    for p in ["idle_0", "happy", "sad", "sleep_0", "eat_1", "study_0", "water", "harvest"]:
        sheet.alpha_composite(down(kit.draw(p), 2 / 3), (x, y + 40))
        x += 130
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
    with open(os.path.join(PNG, "manifest.txt"), "w") as f:
        f.write("# name group native_scale  (generated by tools/draw_tuffet.py)\n")
        for n, g, ns in man:
            f.write(f"{n} {g} {ns}\n")
    print(f"{len(man)} PNGs -> {PNG}")


if __name__ == "__main__":
    what = sys.argv[1] if len(sys.argv) > 1 else "all"
    if what in ("study", "all"):
        study(os.path.join(ART, "preview", "tuffet_study.png"))
    if what == "all":
        write_all()
