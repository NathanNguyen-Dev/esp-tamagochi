#!/usr/bin/env python3
"""Seed generator for the v2 "storybook garden" art in art/.

Source of truth for the build = the ASCII grids in art/<dir>/*.txt ('.' = transparent, other chars mapped
by art/palette.txt). This script draws them from flat vector shapes with bold ink outlines:
  * every sprite gets a 2 px rounded OUTER outline (ink),
  * parts flagged edge=True get a 1 px INNER line where they overlap earlier parts,
  * 'shade' adds a 1-2 px flat crescent on the lower-right of a part (the only shading used).

Re-running OVERWRITES art/{bunny,crop,item,icon,decor,game,digit}. Edit this file, not the .txt, if you
want to keep re-running it.

Run: ~/.venvs/esp/bin/python tools/make_art.py
"""
import math
import os
import shutil

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, "art")
DIRS = ["bunny", "crop", "item", "icon", "decor", "game", "digit"]

# --------------------------------------------------------------------------- palette
PALETTE = [
    ("K", "2A1E1B", "ink (outlines, eyes)"),
    ("W", "FFFFFF", "white"),
    ("c", "FFF4DE", "cream / paper / muzzle"),
    ("C", "EED9B4", "cream shade"),
    ("f", "F3D3A6", "fur (biscuit)"),
    ("F", "DDB07C", "fur shade"),
    ("i", "F7A9A8", "inner ear pink"),
    ("p", "FF8C8C", "blush"),
    ("n", "D9645E", "nose"),
    ("r", "E8473E", "red (overalls, tomato, strawberry)"),
    ("R", "B8302B", "red shade"),
    ("y", "FFD23F", "yellow (buttons, coin, sun)"),
    ("Y", "E5A823", "yellow shade / gold"),
    ("h", "F7DC84", "straw"),
    ("H", "D8AE4E", "straw shade"),
    ("b", "2F6FD6", "primary blue (hat band, can, book)"),
    ("B", "1F4C9E", "blue shade"),
    ("w", "7CCBF2", "water / sky blue"),
    ("u", "D2F0FF", "water light"),
    ("g", "6CC24A", "leaf green"),
    ("G", "3E8E3A", "leaf shade"),
    ("l", "A6E07A", "leaf light"),
    ("o", "F58A2A", "carrot / pumpkin orange"),
    ("O", "C9621A", "orange shade"),
    ("v", "A274D9", "turnip purple"),
    ("V", "754CB0", "turnip shade"),
    ("s", "A0693F", "soil / wood"),
    ("S", "6E4428", "soil shade / dark wood"),
    ("t", "D49A5C", "light wood / bread"),
    ("e", "BFC2D0", "grey"),
    ("E", "858AA3", "grey shade"),
    ("q", "DCE7BE", "sick fur"),
    ("Q", "B9C98F", "sick fur shade"),
    ("P", "FF5D7A", "heart pink"),
    ("m", "8B5A3C", "mud"),
]
PAL = {c: h for c, h, _ in PALETTE}


# --------------------------------------------------------------------------- shapes (predicates)
def ell(cx, cy, rx, ry, rot=0.0):
    a = math.radians(rot)
    ca, sa = math.cos(a), math.sin(a)

    def f(x, y):
        dx, dy = x - cx, y - cy
        lx = dx * ca + dy * sa
        ly = -dx * sa + dy * ca
        return (lx / rx) ** 2 + (ly / ry) ** 2 <= 1.0
    return f


def rect(x0, y0, x1, y1, r=0.0):
    def f(x, y):
        if not (x0 <= x <= x1 and y0 <= y <= y1):
            return False
        if r <= 0:
            return True
        cx = min(max(x, x0 + r), x1 - r)
        cy = min(max(y, y0 + r), y1 - r)
        return (x - cx) ** 2 + (y - cy) ** 2 <= r * r
    return f


def poly(pts):
    def f(x, y):
        inside = False
        n = len(pts)
        for i in range(n):
            x1, y1 = pts[i]
            x2, y2 = pts[(i + 1) % n]
            if (y1 > y) != (y2 > y):
                xi = x1 + (y - y1) * (x2 - x1) / (y2 - y1)
                if x < xi:
                    inside = not inside
        return inside
    return f


def seg(x0, y0, x1, y1, w):
    """Thick line (capsule) of width w."""
    def f(x, y):
        dx, dy = x1 - x0, y1 - y0
        L = dx * dx + dy * dy
        t = 0 if L == 0 else max(0, min(1, ((x - x0) * dx + (y - y0) * dy) / L))
        px, py = x0 + t * dx, y0 + t * dy
        return (x - px) ** 2 + (y - py) ** 2 <= (w / 2) ** 2
    return f


def arcstroke(cx, cy, r, a0, a1, w):
    """Stroke along a circle arc, angles in degrees (0 = right, 90 = down)."""
    def f(x, y):
        d = math.hypot(x - cx, y - cy)
        if abs(d - r) > w / 2:
            return False
        a = math.degrees(math.atan2(y - cy, x - cx)) % 360
        if a1 - a0 >= 360:
            return True
        lo, hi = a0 % 360, a1 % 360
        return (lo <= a <= hi) if lo <= hi else (a >= lo or a <= hi)
    return f


def AND(*fs):
    return lambda x, y: all(f(x, y) for f in fs)


def OR(*fs):
    return lambda x, y: any(f(x, y) for f in fs)


def NOT(f):
    return lambda x, y: not f(x, y)


# --------------------------------------------------------------------------- canvas
class Canvas:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.px = [["." for _ in range(w)] for _ in range(h)]
        self.pid = [[-1] * w for _ in range(h)]
        self.n = 0
        self.edges = []  # (pid, ink)

    def fill(self, shape, col, edge=False, shade=None, sdx=1.4, sdy=1.4, clip=None, ink="K"):
        pid = self.n
        self.n += 1
        cells = []
        for y in range(self.h):
            for x in range(self.w):
                X, Y = x + 0.5, y + 0.5
                if shape(X, Y) and (clip is None or clip(X, Y)):
                    c = col
                    if shade and not shape(X + sdx, Y + sdy):
                        c = shade
                    cells.append((x, y, c))
        under = {}
        for x, y, c in cells:
            under[(x, y)] = self.pid[y][x]
            self.px[y][x] = c
            self.pid[y][x] = pid
        if edge:
            # 1px ink on this part's own border where it sits over an earlier part
            for x, y, c in cells:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    xx, yy = x + dx, y + dy
                    if 0 <= xx < self.w and 0 <= yy < self.h:
                        q = self.pid[yy][xx]
                        if q != pid and q >= 0 and q < pid:
                            self.px[y][x] = ink
                            break
        return pid

    def put(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = c
            if self.pid[y][x] < 0:
                self.pid[y][x] = 999

    def stamp(self, art, x0, y0):
        for j, row in enumerate(art):
            for i, ch in enumerate(row):
                if ch != ".":
                    self.put(x0 + i, y0 + j, ch)

    def line(self, pts, c="K"):
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            n = max(abs(x1 - x0), abs(y1 - y0), 1)
            for k in range(n + 1):
                self.put(int(round(x0 + (x1 - x0) * k / n)), int(round(y0 + (y1 - y0) * k / n)), c)

    def outline(self, width=2, ink="K"):
        for it in range(width):
            src = [r[:] for r in self.px]
            nb = [(1, 0), (-1, 0), (0, 1), (0, -1)]
            if it == 0:
                nb += [(1, 1), (1, -1), (-1, 1), (-1, -1)]
            for y in range(self.h):
                for x in range(self.w):
                    if src[y][x] != ".":
                        continue
                    for dx, dy in nb:
                        xx, yy = x + dx, y + dy
                        if 0 <= xx < self.w and 0 <= yy < self.h and src[yy][xx] != ".":
                            self.px[y][x] = ink
                            break

    def recolor(self, mapping):
        self.px = [[mapping.get(c, c) for c in row] for row in self.px]

    def lines(self):
        return ["".join(r) for r in self.px]


# --------------------------------------------------------------------------- the bunny: "Tuffet"
GROUND = 61.0


class Geo:
    """Maps design coords (grown bunny, 64x64) to a scaled form (kit)."""

    def __init__(self, s=1.0, hs=1.0, dy=0.0, squash=0.0):
        self.s, self.hs, self.dy, self.sq = s, hs, dy, squash

    def P(self, x, y, head=False):
        s = self.s * (self.hs if head else 1.0)
        # head scales about the neck point so a big-headed kit still sits on its body
        if head:
            nx, ny = 32 + 0, self.Y(41)
            return nx + (x - 32) * s, ny + (y - 41) * s
        return 32 + (x - 32) * s, self.Y(y)

    def Y(self, y):
        yy = GROUND - (GROUND - y) * self.s * (1 - self.sq)
        return yy + self.dy

    def R(self, r, head=False):
        return r * self.s * (self.hs if head else 1.0)


def bunny(form, pose):
    kit = form == "kit"
    sq = {"idle_1": 0.04, "sleep_0": 0.06, "sleep_1": 0.03, "eat_1": 0.03, "study_1": 0.02}.get(pose, 0.0)
    dy = -2 if pose in ("happy", "harvest") else 0
    g = Geo(s=0.74 if kit else 1.0, hs=1.12 if kit else 1.0, dy=dy, squash=sq)
    cv = Canvas(64, 64)
    sick = pose == "sick"

    def E(x, y, rx, ry, rot=0, head=False):
        cx, cy = g.P(x, y, head)
        return ell(cx, cy, g.R(rx, head), g.R(ry, head) * (1 - (0 if head else sq * 0.5)), rot)

    def PT(x, y, head=False):
        return g.P(x, y, head)

    arms = "down"
    if pose in ("happy",):
        arms = "up"
    elif pose in ("eat_0", "eat_1", "study_0", "study_1", "cook", "harvest"):
        arms = "front"
    elif pose == "water":
        arms = "water"

    # ---- ears behind head
    sad = pose in ("sad", "sick")
    sleepy = pose.startswith("sleep")
    up_rot = -14 if not (sad or sleepy) else -48
    up_x, up_y = (24.5, 9) if not (sad or sleepy) else (17.5, 15)
    cv.fill(E(up_x, up_y, 4.2, 10.5, up_rot, head=True), "f", shade="F")
    cv.fill(E(up_x + 0.3, up_y + 1.2, 1.9, 7.2, up_rot, head=True), "i")

    # ---- arms behind body (water: left arm down, right holds can)
    def arm(side, kind):
        sx = -1 if side == "L" else 1
        if kind == "down":
            return E(32 + sx * 13.5, 47.5, 3.6, 6.0, -sx * 28)
        if kind == "up":
            return E(32 + sx * 17.5, 37.5, 3.4, 6.2, sx * 40)
        if kind == "front":
            return E(32 + sx * 6.5, 46.0, 4.2, 3.4, 0)
        raise ValueError(kind)

    # ---- body
    cv.fill(E(25.5, 58.8, 6.2, 3.2), "f", edge=True, shade="F")   # feet
    cv.fill(E(38.5, 58.8, 6.2, 3.2), "f", edge=True, shade="F")
    torso = E(32, 49.5, 12.5, 10.5)
    if arms in ("down", "water"):
        cv.fill(arm("L", "down"), "f", shade="F")
        if arms == "down":
            cv.fill(arm("R", "down"), "f", shade="F")
    if arms == "up":
        cv.fill(arm("L", "up"), "f", shade="F")
        cv.fill(arm("R", "up"), "f", shade="F")
    cv.fill(torso, "f", edge=True, shade="F")
    # overalls: lower torso + bib + straps
    ox0, oy = PT(0, 45.0)
    over = AND(torso, lambda x, y: y >= oy)
    cv.fill(over, "r", shade="R", edge=False)
    bx0, by0 = PT(25.8, 40.5)
    bx1, by1 = PT(38.2, 46)
    cv.fill(AND(torso, rect(bx0, by0, bx1, by1, 1.5)), "r", shade="R")
    # pocket + buttons + patch
    px0, py0 = PT(28.5, 47.5)
    px1, py1 = PT(35.5, 52)
    cv.fill(rect(px0, py0, px1, py1, 1), "R")
    for bx in (27.2, 36.8):
        x, y = PT(bx, 42.4)
        cv.fill(ell(x, y, 1.3, 1.3), "y")
    x, y = PT(39.5, 55.5)
    cv.fill(ell(x, y, 2.2, 1.6, -20), "g", edge=True)
    # waist line
    ly = int(PT(0, 45.0)[1])
    for xx in range(64):
        if cv.px[ly][xx] in "rR" and cv.px[ly - 1][xx] in "fF":
            pass

    # ---- head
    head = E(32, 27.5, 16.5, 13.8, head=True)
    cv.fill(head, "f", edge=True, shade="F")
    # lop ear (right) hangs in front of the head side
    cv.fill(E(46.8, 24.0, 3.9, 10.5, -34, head=True), "f", edge=True, shade="F")

    # ---- hat (grown only)
    if not kit:
        cv.fill(ell(*PT(32, 12.8, True), g.R(10.5, True), g.R(7.4, True)), "h", shade="H",
                clip=lambda x, y: y <= PT(0, 16.5, True)[1])
        band = AND(ell(*PT(32, 12.8, True), g.R(10.5, True), g.R(7.4, True)),
                   lambda x, y: PT(0, 9.6, True)[1] <= y <= PT(0, 12.4, True)[1])
        cv.fill(band, "b")
        cv.fill(ell(*PT(32, 16.6, True), g.R(20.5, True), g.R(4.3, True), -4), "h", edge=True, shade="H")
        fx, fy = PT(38.0, 10.8, True)
        cv.fill(ell(fx, fy, 2.3, 2.3), "r", edge=True)
        cv.put(int(fx), int(fy), "y")
        # straw weave ticks on brim
        for tx in (18, 24, 40, 46):
            x, y = PT(tx, 17.2, True)
            cv.put(int(x), int(y), "H")
    else:
        # kit: a little sprout tuft instead of the hat
        tx, ty = PT(32, 13.6, True)
        cv.fill(ell(tx - 2.2, ty - 2.5, 2.2, 3.4, -35), "g", edge=True, shade="G")
        cv.fill(ell(tx + 2.2, ty - 2.5, 2.2, 3.4, 35), "g", edge=True, shade="G")

    # ---- front arms (over body)
    if arms == "front":
        cv.fill(arm("L", "front"), "f", edge=True, shade="F")
        cv.fill(arm("R", "front"), "f", edge=True, shade="F")
    if arms == "water":
        cv.fill(E(45.5, 45.0, 3.6, 5.5, 50), "f", edge=True, shade="F")

    # ---- face
    fx = lambda x: int(round(PT(x, 0, True)[0]))  # noqa: E731
    fy = lambda y: int(round(PT(32, y, True)[1]))  # noqa: E731
    eyeL, eyeR, ey = fx(25.5), fx(37.5), fy(27)
    def eye_dot(x, y):
        cv.stamp(["KK", "KK", "KK"] if not kit else ["KK", "KK"], x, y)

    look = pose.startswith("study")
    if pose in ("idle_0", "idle_1", "water", "cook", "eat_1") or look:
        eye_dot(eyeL, ey + (1 if look else 0))
        eye_dot(eyeR, ey + (1 if look else 0))
    elif pose == "blink" or sleepy:
        for x in (eyeL, eyeR):
            cv.stamp(["K..K", ".KK."] if sleepy else ["KKKK"], x - 1, ey + 1)
    elif pose in ("happy", "harvest", "eat_0"):
        for x in (eyeL, eyeR):
            cv.stamp([".KK.", "K..K"], x - 1, ey)
    elif pose == "sad":
        cv.stamp(["K...", ".K..", "..KK", "..KK"], eyeL - 2, ey - 2)
        cv.stamp(["...K", "..K.", "KK..", "KK.."], eyeR, ey - 2)
    elif sick:
        cv.stamp(["K..", ".KK", "K.."], eyeL - 1, ey)
        cv.stamp(["..K", "KK.", "..K"], eyeR, ey)

    # blush (round, soft) + nose + mouth
    if not sick:
        for x in (fx(21.5), fx(40.0)):
            cv.stamp(["ppp" if kit else "pppp", "ppp" if kit else "pppp"], x, fy(31.2))
    nx, ny = fx(31.5), fy(31.0)
    cv.stamp(["nn"], nx, ny)
    mx, my = nx, ny + 2
    if pose in ("happy", "harvest"):
        cv.stamp(["KKKK", "KrrK", ".KK."], mx - 1, my)
    elif pose == "eat_0":
        cv.stamp([".KK.", "KrrK", ".KK."], mx - 1, my)
    elif pose == "eat_1":
        cv.stamp(["KKKK"], mx - 1, my + 1)
    elif pose == "sad" or sick:
        cv.stamp([".KK.", "K..K"], mx - 1, my + 1)
    elif sleepy:
        cv.stamp([".K.", "K.K", ".K."], mx - 0, my)
    else:  # dot-and-curve smile
        cv.stamp(["K..K", ".KK."], mx - 1, my)

    # ---- props
    if pose == "sad":
        cv.stamp(["w", "u"], eyeR + 2, ey + 3)
    if look:  # round glasses + book
        for x in (eyeL, eyeR):
            cv.fill(arcstroke(x + 1, ey + 2.0, 3.6, 0, 360, 1.2), "K")
        cv.line([(eyeL + 5, ey + 1), (eyeR - 3, ey + 1)])
        bx0, by0 = PT(22.5, 40.0)
        bx1, by1 = PT(41.5, 51.5)
        cv.fill(rect(bx0, by0, bx1, by1, 1.2), "b", edge=True, shade="B")
        cv.fill(rect(bx0 + 2.5, by0 + 2.5, bx1 - 2.5, by0 + 4.6, 0.5), "y")
        cv.fill(rect(32 - 0.5, by0, 32 + 0.5, by1), "B")
        if pose == "study_1":  # a page turning
            cv.fill(poly([(32, by0 - 3), (40, by0 - 5), (40.5, by0 + 1), (32, by0 + 1)]), "c", edge=True)
        cv.fill(arm("L", "front"), "f", edge=True, shade="F")
        cv.fill(arm("R", "front"), "f", edge=True, shade="F")
    if pose.startswith("eat"):
        # carrot held to the mouth
        cx0, cy0 = PT(36, 37)
        tip = (cx0 + 11, cy0 + 9)
        car = poly([(cx0 - 3.2, cy0 + 1.2), (cx0 + 1.5, cy0 - 3.0), tip])
        if pose == "eat_1":
            car = AND(car, NOT(ell(cx0 - 1.5, cy0 - 1.5, 3.2, 3.2)))
        cv.fill(car, "o", edge=True, shade="O")
        cv.fill(ell(cx0 + 2.5, cy0 - 4.5, 1.6, 3.4, 40), "g", edge=True)
        cv.fill(arm("R", "front"), "f", edge=True, shade="F")
    if pose == "harvest":
        # big carrot held up in both paws, leaves on top
        cx0, cy0 = PT(32, 36)
        cv.fill(ell(cx0 - 3, cy0 - 3, 2.4, 5, -25), "g", edge=True, shade="G")
        cv.fill(ell(cx0 + 3, cy0 - 3, 2.4, 5, 25), "g", edge=True, shade="G")
        cv.fill(poly([(cx0 - 7, cy0 + 1), (cx0 + 7, cy0 + 1), (cx0 + 1, cy0 + 18), (cx0 - 1, cy0 + 18)]), "o",
                edge=True, shade="O")
        for k in (5, 9, 13):
            cv.line([(int(cx0) - 4 + k // 4, int(cy0) + k), (int(cx0) - 2 + k // 4, int(cy0) + k)], "O")
        cv.fill(E(32 - 8, 42.5, 4, 3.4), "f", edge=True, shade="F")
        cv.fill(E(32 + 8, 42.5, 4, 3.4), "f", edge=True, shade="F")
    if pose == "cook":
        # steaming soup bowl in both paws
        bx, by = PT(32, 45)
        cv.fill(AND(ell(bx, by, 10, 7), lambda x, y: y >= by - 1), "b", edge=True, shade="B")
        cv.fill(ell(bx, by - 1, 9.5, 2.4), "o", edge=True)
        cv.fill(ell(bx - 3, by - 1.4, 1.5, 0.9), "g")
        for sx in (-4, 1, 5):
            cv.line([(int(bx) + sx, int(by) - 4), (int(bx) + sx - 1, int(by) - 6), (int(bx) + sx, int(by) - 8)], "W")
        cv.fill(E(32 - 10.5, 46.5, 3.2, 3.0), "f", edge=True, shade="F")
        cv.fill(E(32 + 10.5, 46.5, 3.2, 3.0), "f", edge=True, shade="F")
    if pose == "water":
        # watering can on the right, spout pointing right-down
        cx0, cy0 = PT(51, 47)
        cv.fill(seg(cx0 + 3, cy0 - 2, cx0 + 11, cy0 - 7, 2.6), "b", edge=True)
        cv.fill(arcstroke(cx0 - 1, cy0 - 5.5, 4, 180, 360, 1.6), "B")
        cv.fill(rect(cx0 - 6, cy0 - 4, cx0 + 4, cy0 + 5, 2), "b", edge=True, shade="B")
        cv.fill(rect(cx0 - 4, cy0 - 1, cx0 + 2, cy0 + 1, 0.5), "u")
        for k, (dx_, dy_) in enumerate(((12, -3), (13, 1), (11, 4))):
            cv.put(int(cx0 + dx_), int(cy0 + dy_), "w")
            cv.put(int(cx0 + dx_), int(cy0 + dy_ + 1), "u")
    if sick:
        # thermometer + sweat drop
        x, y = mx + 2, my + 1
        cv.fill(seg(x, y, x + 7, y + 3, 1.6), "W", edge=True)
        cv.fill(ell(x + 7.5, y + 3.3, 1.4, 1.4), "r")
        cv.stamp([".w.", "wuw", "www"], fx(45), fy(18))
        cv.recolor({"f": "q", "F": "Q"})
    cv.outline(2)
    return cv.lines()


BUNNY_POSES = ["idle_0", "idle_1", "blink", "happy", "sad", "sleep_0", "sleep_1", "eat_0", "eat_1",
               "study_0", "study_1", "sick", "water", "harvest", "cook"]


# --------------------------------------------------------------------------- crops (24x24, plot sprites)
def crop(kind, stage):
    """stage: 0 seeded mound, 1 sprout, 2 growing, 3 ripe, 'wilt'."""
    cv = Canvas(24, 24)
    base = 21.0  # soil line
    if stage == 0:
        cv.fill(ell(12, base, 7.5, 3.2), "s", edge=True, shade="S")
        cv.stamp(["S.S"], 10, int(base) - 1)
        cv.outline(2)
        return cv.lines()
    if stage == "wilt":
        cv.fill(seg(12, base, 13, base - 7, 1.8), "C")
        cv.fill(ell(9.5, base - 6, 3.2, 1.6, 30), "H", edge=True)
        cv.fill(ell(15.5, base - 4, 3.2, 1.6, -40), "H", edge=True)
        cv.fill(ell(12, base + 0.5, 6.5, 2.4), "s", edge=True, shade="S")
        cv.outline(2)
        return cv.lines()
    if stage == 1:
        cv.fill(seg(12, base, 12, base - 7, 1.6), "G")
        cv.fill(ell(8.6, base - 8, 3.8, 2.2, 25), "g", edge=True, shade="G")
        cv.fill(ell(15.4, base - 8, 3.8, 2.2, -25), "l", edge=True, shade="g")
        cv.fill(ell(12, base + 0.5, 6.5, 2.4), "s", edge=True, shade="S")
        cv.outline(2)
        return cv.lines()
    leafcol = {"carrot": "g", "turnip": "g", "strawberry": "g", "pumpkin": "g"}[kind]
    if kind in ("carrot", "turnip"):
        n = 3 if stage == 2 else 4
        for k in range(n):
            a = -50 + k * (100 / (n - 1))
            L = 9.0 if stage == 2 else 12.0
            t = math.radians(a - 90)
            cx, cy = 12 + math.cos(t) * L * 0.5, base - 5 + math.sin(t) * L * 0.5
            cv.fill(ell(cx, cy, 2.2, L / 2, a), leafcol if k % 2 else "l", edge=True, shade="G")
        if stage == 3:
            if kind == "carrot":
                cv.fill(OR(ell(12, base - 4, 5.2, 2.6), poly([(6.8, base - 4), (17.2, base - 4), (12.5, base + 3)])), "o", edge=True, shade="O")
                cv.line([(10, int(base) - 1), (11, int(base) - 1)], "O")
            else:
                cv.fill(ell(12, base - 3, 6.5, 5.5), "W", edge=True, shade="e")
                cv.fill(AND(ell(12, base - 3, 6.5, 5.5), lambda x, y: y <= base - 3.5), "v", shade="V")
        cv.fill(AND(ell(12, base + 1.2, 8, 2.6), lambda x, y: y >= base), "s", edge=True, shade="S")
    elif kind == "strawberry":
        cv.fill(ell(7.5, base - 8, 4.4, 2.8, -30), "g", edge=True, shade="G")
        cv.fill(ell(16.5, base - 8, 4.4, 2.8, 30), "l", edge=True, shade="g")
        cv.fill(ell(12, base - 11, 3, 4.4), "g", edge=True, shade="G")
        if stage == 2:
            cv.fill(ell(17, base - 1.5, 1.6, 1.6), "W", edge=True)
            cv.put(17, int(base) - 2, "y")
        if stage == 3:
            for (x, y) in ((7, base - 3), (17, base - 3.5)):
                cv.fill(poly([(x - 3.6, y - 3), (x + 3.6, y - 3), (x + 0.5, y + 3.6), (x - 0.5, y + 3.6)]), "r",
                        edge=True, shade="R")
                cv.put(int(x) - 1, int(y) - 1, "y")
                cv.put(int(x) + 1, int(y) + 1, "y")
        cv.fill(ell(12, base + 1, 7.5, 2.2), "s", edge=True, shade="S")
    elif kind == "pumpkin":
        cv.fill(seg(4, base - 2, 9, base - 9, 1.4), "G")
        cv.fill(ell(6.5, base - 9, 3, 2.2, 20), "g", edge=True, shade="G")
        if stage == 2:
            cv.fill(ell(14, base - 2.5, 4.2, 3.4), "l", edge=True, shade="g")
            cv.fill(ell(18.5, base - 7, 2.6, 2.0, -20), "g", edge=True, shade="G")
        else:
            cv.fill(ell(14, base - 4, 7.5, 5.8), "o", edge=True, shade="O")
            cv.fill(ell(14, base - 4, 2.6, 5.8), "o", edge=True)
            cv.fill(seg(14, base - 9.5, 15.5, base - 12, 1.8), "G", edge=True)
        cv.fill(ell(12, base + 1.2, 9, 2.0), "s", edge=True, shade="S")
    cv.outline(2)
    return cv.lines()


# --------------------------------------------------------------------------- items 20x20 (produce, dishes, seeds)
def item(name):
    cv = Canvas(20, 20)
    F = cv.fill
    if name == "carrot":
        F(poly([(5, 6), (11.5, 4.5), (15.5, 17.5)]), "o", edge=True, shade="O")
        cv.line([(8, 8), (9, 8)], "O"); cv.line([(10, 11), (11, 11)], "O")
        F(ell(7.5, 3.5, 1.5, 3, -30), "g", edge=True, shade="G")
        F(ell(10.5, 3.2, 1.5, 3, 25), "l", edge=True, shade="g")
    elif name == "turnip":
        F(ell(10, 11.5, 6, 5.2), "W", edge=True, shade="e")
        F(AND(ell(10, 11.5, 6, 5.2), lambda x, y: y <= 11), "v", shade="V")
        F(seg(10, 16, 10.5, 18.5, 1), "e")
        F(ell(7.5, 4, 1.6, 3.2, -25), "g", edge=True, shade="G")
        F(ell(12.5, 4, 1.6, 3.2, 25), "l", edge=True, shade="g")
    elif name == "strawberry":
        F(poly([(3.5, 7), (16.5, 7), (11, 18), (9, 18)]), "r", edge=True, shade="R")
        F(ell(10, 7.2, 6.6, 3.6), "r", shade="R")
        for x, y in ((7, 9), (12, 9), (9, 12), (13, 13), (10, 15), (6, 11)):
            cv.put(x, y, "y")
        F(ell(7, 4.5, 2.6, 1.4, 20), "g", edge=True)
        F(ell(13, 4.5, 2.6, 1.4, -20), "g", edge=True)
        F(seg(10, 4.5, 10, 2, 1.2), "G")
    elif name == "pumpkin":
        F(ell(10, 11.5, 7.6, 6), "o", edge=True, shade="O")
        F(ell(10, 11.5, 2.8, 6), "o", edge=True)
        F(seg(10, 6, 11.5, 2.5, 2), "G", edge=True)
        F(ell(14, 4.5, 2, 1.2, -20), "g")
    elif name == "apple":
        F(ell(10, 11.5, 6.8, 6.3), "r", edge=True, shade="R")
        F(ell(7.5, 9.0, 1.4, 1.8), "W")
        F(seg(10, 6, 11, 2.5, 1.4), "S")
        F(ell(13.5, 4, 2.6, 1.4, -25), "g", edge=True, shade="G")
    elif name == "soup":
        F(AND(ell(10, 11, 8, 6.5), lambda x, y: y >= 10), "b", edge=True, shade="B")
        F(ell(10, 10.5, 7.6, 2.3), "o", edge=True)
        F(ell(7.5, 10.4, 1.4, 0.8), "g")
        F(ell(12, 10.6, 1.2, 0.8), "O")
        F(rect(6, 17, 14, 18.5, 0.6), "B")
        for sx in (7, 10, 13):
            cv.line([(sx, 7), (sx - 1, 5), (sx, 3)], "W")
    elif name == "salad":
        F(AND(ell(10, 11, 8, 6.5), lambda x, y: y >= 10.5), "W", edge=True, shade="e")
        F(ell(7, 9.5, 3.2, 2.4), "g", edge=True, shade="G")
        F(ell(12.5, 9, 3.2, 2.4), "l", edge=True, shade="g")
        F(ell(10, 8, 2, 1.6), "r", edge=True)
        F(ell(14.5, 10.4, 1.6, 1.2), "o", edge=True)
        F(ell(5.6, 10.6, 1.4, 1.1), "v", edge=True)
    elif name == "jam":  # strawberry jam toast
        F(rect(3, 5, 17, 17, 3), "t", edge=True, shade="s")
        F(ell(6, 5.5, 3.2, 2.8), "t"); F(ell(14, 5.5, 3.2, 2.8), "t")
        F(rect(5.5, 7.5, 14.5, 14.8, 2), "r", edge=True, shade="R")
        cv.put(8, 9, "p"); cv.put(9, 9, "p")
    elif name == "pie":  # pumpkin pie slice
        F(poly([(2, 15), (18, 15), (18, 10), (6, 5)]), "o", edge=True, shade="O")
        F(rect(2, 14, 18, 17.5, 1), "t", edge=True, shade="s")
        F(ell(12, 8.5, 2, 1.4), "W", edge=True)
    elif name.startswith("seed_"):
        crop_ = name[5:]
        col = {"carrot": "o", "turnip": "v", "strawberry": "r", "pumpkin": "o"}[crop_]
        F(rect(4, 2.5, 16, 18, 1.5), "c", edge=True, shade="C")
        F(rect(4, 2.5, 16, 5.5, 0.5), col)
        cv.line([(5, 4), (15, 4)], {"o": "O", "v": "V", "r": "R"}[col])
        cv.cells = None
        sub = item(crop_)
        # paste the crop picture shrunk 2:1 into the packet window
        for y in range(0, 20, 2):
            for x in range(0, 20, 2):
                ch = sub[y][x]
                if ch not in ".":
                    cv.put(5 + x // 2, 7 + y // 2, ch)
    cv.outline(2)
    return cv.lines()


ITEMS = ["carrot", "turnip", "strawberry", "pumpkin", "apple", "soup", "salad", "jam", "pie",
         "seed_carrot", "seed_turnip", "seed_strawberry", "seed_pumpkin"]


# --------------------------------------------------------------------------- icons 20x20
def icon(name):
    cv = Canvas(20, 20)
    F = cv.fill
    if name == "heart":
        F(OR(ell(6.7, 7.5, 4.3, 4.3), ell(13.3, 7.5, 4.3, 4.3), poly([(2.6, 9), (17.4, 9), (10, 17.6)])), "P",
          shade="r")
        F(ell(6, 6.3, 1.4, 1.2), "W")
    elif name == "heart_empty":
        F(OR(ell(6.7, 7.5, 4.3, 4.3), ell(13.3, 7.5, 4.3, 4.3), poly([(2.6, 9), (17.4, 9), (10, 17.6)])), "e",
          shade="E")
    elif name == "coin":
        F(ell(10, 10, 7.6, 7.6), "y", shade="Y")
        F(rect(8.8, 5.5, 11.2, 14.5, 1), "Y")
    elif name == "food":  # hunger stat (carrot)
        return item("carrot")
    elif name == "bolt":
        F(poly([(11.5, 1.5), (4, 11), (9.2, 11), (7.5, 18.5), (16, 8), (10.6, 8)]), "y", shade="Y")
    elif name == "drop":
        F(OR(ell(10, 12.5, 5.6, 5.6), poly([(10, 2), (4.9, 11), (15.1, 11)])), "w", shade="b")
        F(ell(8, 12.5, 1.2, 2), "u")
    elif name == "feed":
        return item("soup")
    elif name == "play":  # games: basket of carrots
        return game("basket_s")
    elif name == "bath":
        F(ell(6.5, 11, 4.8, 4.8), "u", edge=True)
        F(ell(13.5, 7, 3.6, 3.6), "u", edge=True)
        F(ell(14, 14.5, 3, 3), "u", edge=True)
        for x, y in ((5, 9), (12, 5), (13, 13)):
            cv.put(x, y, "W")
    elif name == "sleep":  # moon
        F(AND(ell(10, 10, 7.6, 7.6), NOT(ell(14, 7, 6.4, 6.4))), "y", shade="Y")
    elif name == "med":  # bandage / plaster
        F(rect(2.5, 6.5, 17.5, 13.5, 3.5), "C", edge=True, shade="t", clip=None)
        F(rect(7, 6.5, 13, 13.5), "c", edge=True)
        for x, y in ((9, 9), (11, 9), (9, 11), (11, 11)):
            cv.put(x, y, "C")
    elif name == "kitchen":  # cooking pot
        F(rect(3.5, 8, 16.5, 17, 3), "r", edge=True, shade="R")
        F(rect(2, 7, 18, 9.5, 1), "R", edge=True)
        F(rect(8.5, 4.5, 11.5, 7.5, 1), "R", edge=True)
        for sx in (6, 13):
            cv.line([(sx, 4), (sx - 1, 2), (sx, 0)], "W")
    elif name == "market":  # striped stall awning
        F(rect(3, 9, 17, 17.5, 0.5), "t", edge=True, shade="s")
        F(rect(5, 11, 15, 14, 0.5), "o", edge=True)
        F(poly([(1.5, 9.5), (18.5, 9.5), (16.5, 3), (3.5, 3)]), "r", edge=True)
        for x0 in (6, 12):
            F(poly([(x0 - 0.5, 9.5), (x0 + 2.5, 9.5), (x0 + 2, 3), (x0 - 0.2, 3)]), "c")
    elif name == "garden":  # sprout in pot
        F(rect(5, 11, 15, 18, 1), "o", edge=True, shade="O")
        F(rect(4, 10, 16, 12.5, 1), "O", edge=True)
        F(seg(10, 10, 10, 5, 1.4), "G")
        F(ell(7, 5, 3, 1.8, 25), "g", edge=True, shade="G")
        F(ell(13, 4, 3, 1.8, -25), "l", edge=True, shade="g")
    elif name == "water":  # watering can
        F(seg(13, 9, 18, 4, 2.2), "b", edge=True)
        F(arcstroke(8.5, 7, 3.6, 180, 360, 1.6), "B")
        F(rect(3, 8, 14, 17, 2.5), "b", edge=True, shade="B")
        F(rect(5, 11, 11, 13, 0.6), "u")
    elif name == "seeds":  # seed bag tied with string, sprout on top
        F(OR(ell(10, 13.5, 6.8, 5.2), poly([(5, 13), (15, 13), (12.5, 7), (7.5, 7)])), "t", edge=True, shade="s")
        F(rect(7, 6.5, 13, 8, 0.5), "r")
        F(seg(10, 6.5, 10, 3, 1.2), "G")
        F(ell(7.8, 3.2, 2.2, 1.3, 20), "g", edge=True)
        F(ell(12.2, 3.0, 2.2, 1.3, -20), "l", edge=True)
        for x, y in ((8, 13), (11, 15), (12, 12)):
            cv.put(x, y, "s")
    elif name == "basket":
        return game("basket_s")
    elif name == "study":  # book
        F(rect(3, 4, 17, 16.5, 1.5), "b", edge=True, shade="B")
        F(rect(5, 6.5, 15, 9, 0.5), "y")
        F(rect(3, 15, 17, 17.5, 0.5), "c", edge=True)
    elif name == "timer":  # stopwatch
        F(ell(10, 11, 7, 7), "c", edge=True, shade="C")
        F(rect(8.5, 1.5, 11.5, 4.5, 1), "r", edge=True)
        cv.line([(10, 7), (10, 11), (13, 11)])
    elif name == "stats":
        F(rect(3, 11, 6.5, 17), "P", edge=True)
        F(rect(8.3, 7, 11.8, 17), "y", edge=True)
        F(rect(13.5, 3, 17, 17), "w", edge=True)
    elif name == "settings":  # gear
        teeth = OR(*[seg(10 + 4.5 * math.cos(math.radians(a)), 10 + 4.5 * math.sin(math.radians(a)),
                         10 + 8 * math.cos(math.radians(a)), 10 + 8 * math.sin(math.radians(a)), 3.4)
                     for a in range(0, 360, 45)])
        F(AND(OR(ell(10, 10, 6.2, 6.2), teeth), NOT(ell(10, 10, 2.4, 2.4))), "e", shade="E")
    elif name == "sun":
        for a in range(0, 360, 45):
            t = math.radians(a)
            F(seg(10 + 6.4 * math.cos(t), 10 + 6.4 * math.sin(t), 10 + 8.4 * math.cos(t), 10 + 8.4 * math.sin(t),
                  1.8), "y")
        F(ell(10, 10, 4.8, 4.8), "y", shade="Y")
    elif name == "cloud":
        F(OR(ell(6.5, 12, 4.4, 3.6), ell(11, 9.5, 5, 4.8), ell(15, 12.5, 3.6, 3.2), rect(5, 12, 16, 15.5, 1.5)),
          "W", shade="e")
    elif name == "rain":
        F(OR(ell(6.5, 8, 4.4, 3.6), ell(11, 5.5, 5, 4.8), ell(15, 8.5, 3.6, 3.2), rect(5, 8, 16, 11.5, 1.5)),
          "e", shade="E")
        for x, y in ((6, 15), (10, 17), (14, 15)):
            F(ell(x, y, 1.1, 1.8), "w")
    elif name == "sparkle":
        F(OR(poly([(10, 1), (12, 8), (19, 10), (12, 12), (10, 19), (8, 12), (1, 10), (8, 8)])), "y", shade="Y")
        F(ell(10, 10, 1.4, 1.4), "W")
    elif name == "star":
        pts = []
        for k in range(10):
            r = 8.6 if k % 2 == 0 else 3.8
            t = math.radians(-90 + k * 36)
            pts.append((10 + r * math.cos(t), 10.6 + r * math.sin(t)))
        F(poly(pts), "y", shade="Y")
    elif name == "zzz":
        cv.stamp(["KKKKKK", "....K.", "...K..", "..K...", ".K....", "KKKKKK"], 9, 1)
        cv.stamp(["KKKK", "..K.", ".K..", "KKKK"], 3, 12)
        cv.recolor({"K": "W"})
    elif name == "flame":
        F(OR(ell(10, 12.5, 5.8, 5.6), poly([(10, 1.5), (4.6, 11), (15.4, 11)]), poly([(15, 3.5), (12, 9), (16, 9)])),
          "o", shade="r")
        F(OR(ell(10, 14, 3, 3.2), poly([(10, 7.5), (7.2, 13), (12.8, 13)])), "y")
    elif name == "trophy":
        F(rect(5, 2.5, 15, 10, 4), "y", edge=True, shade="Y")
        F(arcstroke(4.5, 6, 2.6, 90, 270, 1.6), "Y")
        F(arcstroke(15.5, 6, 2.6, 270, 90, 1.6), "Y")
        F(rect(8.8, 10, 11.2, 14), "Y")
        F(rect(5.5, 14, 14.5, 17.5, 1), "s", edge=True, shade="S")
    elif name == "warn":
        F(poly([(10, 1.5), (18.8, 17.5), (1.2, 17.5)]), "y", shade="Y")
        cv.stamp(["KK", "KK", "KK", "KK", "..", "KK"], 9, 7)
    elif name == "sick":  # thermometer
        F(seg(6, 14, 14, 4, 3.4), "W", edge=True, shade="e")
        F(ell(5.5, 14.5, 2.8, 2.8), "r", edge=True)
        F(seg(6.5, 13.5, 10.5, 8.5, 1.4), "r")
    elif name == "note":
        F(ell(6, 15, 3.4, 2.6, -15), "b")
        F(ell(14, 13, 3.4, 2.6, -15), "b")
        F(rect(8.2, 4, 9.6, 15), "b")
        F(rect(16.2, 2, 17.6, 13), "b")
        F(poly([(8.2, 4), (17.6, 2), (17.6, 5), (8.2, 7)]), "b")
    elif name == "hat":  # decoration shop category / wardrobe
        F(ell(10, 9.5, 5.5, 4.6), "h", clip=lambda x, y: y <= 12, shade="H")
        F(AND(ell(10, 9.5, 5.5, 4.6), lambda x, y: 9 <= y <= 11), "b")
        F(ell(10, 12.6, 9, 2.4), "h", edge=True, shade="H")
    elif name == "mud":  # mess
        F(OR(ell(10, 12, 7.8, 4.2), ell(5, 9, 2.2, 1.8), ell(15.5, 8.5, 1.8, 1.5), ell(3, 14, 1.6, 1.3)), "m",
          shade="S")
        F(ell(8, 11, 2, 1), "s")
    elif name == "lock":
        F(arcstroke(10, 8, 4, 180, 360, 2.2), "E")
        F(rect(4.5, 8, 15.5, 17, 2), "y", edge=True, shade="Y")
        cv.stamp(["KK", "KK", ".K"], 9, 11)
    cv.outline(2)
    return cv.lines()


ICONS = ["heart", "heart_empty", "coin", "food", "bolt", "drop", "feed", "play", "bath", "sleep", "med", "kitchen",
         "market", "garden", "water", "seeds", "study", "timer", "stats", "settings", "sun", "cloud", "rain",
         "sparkle", "star", "zzz", "flame", "trophy", "warn", "sick", "note", "hat", "mud", "lock"]


# --------------------------------------------------------------------------- decor 32x32 (garden decorations)
def decor(name):
    cv = Canvas(32, 32)
    F = cv.fill
    if name == "sunflower":
        F(seg(16, 30, 16, 13, 2.2), "G")
        F(ell(11.5, 22, 4.2, 2.2, 30), "g", edge=True, shade="G")
        F(ell(20.5, 19, 4.2, 2.2, -30), "l", edge=True, shade="g")
        for a in range(0, 360, 30):
            t = math.radians(a)
            F(ell(16 + 6.4 * math.cos(t), 10 + 6.4 * math.sin(t), 3.4, 1.9, a), "y", edge=True, shade="Y")
        F(ell(16, 10, 4.6, 4.6), "S", edge=True)
        for x, y in ((15, 9), (17, 11), (15, 11)):
            cv.put(x, y, "s")
    elif name == "fence":
        for x in (4, 13, 22):
            F(poly([(x, 30), (x + 6, 30), (x + 6, 12), (x + 3, 8.5), (x, 12)]), "c", edge=True, shade="C")
        F(rect(1, 15, 31, 18), "C", edge=True)
        F(rect(1, 23, 31, 26), "C", edge=True)
        for x in (4, 13, 22):
            F(poly([(x, 30), (x + 6, 30), (x + 6, 12), (x + 3, 8.5), (x, 12)]), "c", edge=True, shade="C")
    elif name == "scarecrow":
        F(seg(16, 31, 16, 10, 2.4), "s")
        F(seg(4, 16, 28, 16, 2.4), "s")
        F(rect(10, 13, 22, 25, 2), "b", edge=True, shade="B")
        F(rect(14, 17, 18, 21, 0.5), "y")
        F(ell(16, 9, 5, 4.6), "c", edge=True, shade="C")
        F(ell(16, 5.2, 8.5, 1.8), "h", edge=True, shade="H")
        F(ell(16, 3.6, 4.4, 2.6), "h", clip=lambda x, y: y <= 4.8, shade="H")
        cv.put(14, 9, "K"); cv.put(18, 9, "K")
        cv.line([(15, 11), (17, 11)])
        for x in (5, 27):
            F(ell(x, 16, 1.5, 2.4), "h")
    elif name == "birdhouse":
        F(seg(16, 31, 16, 18, 2.4), "s")
        F(rect(9, 11, 23, 22, 1), "w", edge=True, shade="b")
        F(poly([(6.5, 12.5), (25.5, 12.5), (16, 4)]), "r", edge=True, shade="R")
        F(ell(16, 16.5, 2.4, 2.4), "K")
        F(rect(15, 19.5, 17, 20.5), "S")
    elif name == "gnome_pot":  # flower pot with tulips
        F(rect(9, 20, 23, 30, 1.5), "o", edge=True, shade="O")
        F(rect(7.5, 18, 24.5, 21.5, 1), "O", edge=True)
        for x, c in ((11, "r"), (16, "y"), (21, "P")):
            F(seg(x, 19, x, 9, 1.4), "G")
            F(OR(ell(x, 8, 2.8, 3.4), poly([(x - 2.8, 7), (x - 1.5, 3.5), (x, 6), (x + 1.5, 3.5), (x + 2.8, 7)])), c,
              edge=True)
        F(ell(8.5, 15, 2.2, 1.2, 30), "g")
    elif name == "lamp":  # garden lantern
        F(seg(16, 31, 16, 14, 2.2), "S")
        F(rect(11, 6, 21, 15, 1.5), "y", edge=True, shade="Y")
        F(rect(13, 8, 19, 13, 0.5), "W")
        F(poly([(9.5, 6.5), (22.5, 6.5), (16, 1.5)]), "S", edge=True)
        F(rect(11, 15, 21, 16.5), "S")
    cv.outline(2)
    return cv.lines()


DECOR = ["sunflower", "fence", "scarecrow", "birdhouse", "gnome_pot", "lamp"]


# --------------------------------------------------------------------------- mini-game + scene sprites
def game(name):
    if name == "basket_s":
        cv = Canvas(20, 20)
        cv.fill(arcstroke(10, 10, 6, 180, 360, 1.8), "s")
        cv.fill(poly([(2, 10), (18, 10), (16, 18), (4, 18)]), "t", edge=True, shade="s")
        cv.line([(4, 13), (16, 13)], "s")
        cv.outline(2)
        return cv.lines()
    if name == "basket":
        cv = Canvas(40, 24)
        cv.fill(arcstroke(20, 13, 12, 180, 360, 2.2), "s", shade="S")
        cv.fill(poly([(2, 11), (38, 11), (34, 22), (6, 22)]), "t", edge=True, shade="s")
        cv.fill(rect(1, 10, 39, 13.5, 1.5), "s", edge=True)
        for x in range(9, 32, 5):
            cv.line([(x, 15), (x, 20)], "s")
        cv.outline(2)
        return cv.lines()
    if name == "bug":  # a beetle to avoid in Carrot Catch
        cv = Canvas(16, 16)
        cv.fill(ell(8, 9.5, 5.6, 5.0), "r", shade="R")
        cv.fill(ell(8, 4.4, 3, 2.4), "K")
        cv.line([(8, 5), (8, 14)])
        for x, y in ((5, 9), (11, 9), (6, 12), (10, 12)):
            cv.put(x, y, "K")
        cv.put(6, 4, "W"); cv.put(10, 4, "W")
        cv.outline(2)
        return cv.lines()
    if name in ("tree", "tree_shake"):
        cv = Canvas(64, 64)
        off = 1.5 if name == "tree_shake" else 0.0
        cv.fill(poly([(27, 62), (37, 62), (35, 36), (29, 36)]), "s", shade="S")
        cv.fill(seg(31, 44, 23, 36, 3), "s")
        crown = OR(ell(32 + off, 22, 22, 15), ell(17 + off, 30, 10, 8), ell(47 + off, 30, 10, 8),
                   ell(32 + off, 9, 14, 7.5))
        cv.fill(crown, "g", shade="G", sdx=2.2, sdy=2.2)
        for (x, y) in ((22, 14), (40, 12), (30, 24), (46, 26), (16, 28)):
            cv.fill(ell(x + off, y, 3.2, 2.2), "l")
        cv.outline(2)
        return cv.lines()
    if name in ("turnip_pull_0", "turnip_pull_1"):  # big turnip being pulled (0 in ground, 1 popped out)
        cv = Canvas(32, 32)
        up = 0 if name.endswith("0") else -9
        for k, a in enumerate((-35, 0, 35)):
            t = math.radians(a - 90)
            cv.fill(ell(16 + math.cos(t) * 5, 13 + up + math.sin(t) * 5, 2.4, 6.5, a), "g" if k % 2 else "l",
                    edge=True, shade="G")
        cv.fill(ell(16, 22 + up, 8, 7), "W", edge=True, shade="e")
        cv.fill(AND(ell(16, 22 + up, 8, 7), lambda x, y: y <= 21 + up), "v", shade="V")
        cv.fill(seg(16, 28 + up, 17, 31 + up, 1.2), "e")
        if not up:
            cv.fill(AND(ell(16, 30, 14, 5), lambda x, y: y >= 24), "s", edge=True, shade="S")
        cv.outline(2)
        return cv.lines()
    if name == "sun_big":
        cv = Canvas(32, 32)
        for a in range(0, 360, 30):
            t = math.radians(a)
            cv.fill(seg(16 + 10 * math.cos(t), 16 + 10 * math.sin(t), 16 + 13.5 * math.cos(t),
                        16 + 13.5 * math.sin(t), 2.4), "y")
        cv.fill(ell(16, 16, 8, 8), "y", shade="Y")
        cv.stamp(["K...K"], 13, 15)
        cv.stamp(["K.K", ".K."], 14, 18)
        cv.put(12, 18, "p"); cv.put(20, 18, "p")
        cv.outline(2)
        return cv.lines()
    if name == "cloud_big":
        cv = Canvas(40, 20)
        cv.fill(OR(ell(11, 12, 8, 6), ell(20, 8.5, 9, 7.5), ell(29, 12, 7.5, 5.5), rect(5, 11, 35, 17, 3)), "W",
                shade="e")
        cv.outline(2)
        return cv.lines()
    if name == "raindrop":
        cv = Canvas(8, 12)
        cv.fill(OR(ell(4, 7.5, 2.6, 2.6), poly([(4, 1), (1.6, 7), (6.4, 7)])), "w", shade="b")
        cv.outline(1)
        return cv.lines()
    if name == "pot_big":  # kitchen centrepiece
        cv = Canvas(32, 32)
        cv.fill(rect(4, 12, 28, 29, 5), "r", edge=True, shade="R")
        cv.fill(rect(1.5, 10, 30.5, 14, 1.5), "R", edge=True)
        cv.fill(ell(1.5, 18, 2, 3), "R", edge=True)
        cv.fill(ell(30.5, 18, 2, 3), "R", edge=True)
        cv.fill(rect(13, 6, 19, 10, 1.5), "R", edge=True)
        cv.fill(ell(16, 21, 4, 2.2), "c")
        for sx in (8, 16, 24):
            cv.line([(sx, 5), (sx - 1, 3), (sx, 1)], "W")
        cv.outline(2)
        return cv.lines()
    raise KeyError(name)


def item_mask(name, ox, oy):
    rows = item(name)
    pts = {(x, y) for y, r in enumerate(rows) for x, ch in enumerate(r) if ch not in ".K"}

    def f(x, y):
        return (int(x) - ox, int(y) - oy) in pts and False
    return f


GAMES = ["basket", "bug", "tree", "tree_shake", "turnip_pull_0", "turnip_pull_1", "sun_big", "cloud_big",
         "raindrop", "pot_big"]

# --------------------------------------------------------------------------- digits 12x18 (white, recolour)
def _ring(cx, cy, rx, ry, w):
    return AND(ell(cx, cy, rx + w / 2, ry + w / 2), NOT(ell(cx, cy, max(0.1, rx - w / 2), max(0.1, ry - w / 2))))


W3 = 3.0
DIGIT_STROKES = {
    "0": lambda: _ring(6, 9, 3.9, 6.9, W3),
    "1": lambda: OR(seg(6.8, 2, 6.8, 16, W3), seg(6.8, 2.2, 3.4, 5, W3), seg(3, 16, 10, 16, W3)),
    "2": lambda: OR(arcstroke(6, 5.6, 3.6, 180, 35, W3), seg(9, 7.8, 2.2, 15.8, W3), seg(2.2, 16, 10.2, 16, W3)),
    "3": lambda: OR(arcstroke(6, 5.4, 3.5, 200, 95, W3), arcstroke(6, 12.4, 3.9, 265, 160, W3),
                    seg(5.5, 8.7, 6.5, 8.7, W3)),
    "4": lambda: OR(seg(8.4, 2, 8.4, 16, W3), seg(8.4, 2, 2, 11.6, W3), seg(2, 11.6, 10.8, 11.6, W3)),
    "5": lambda: OR(seg(10, 2, 3.2, 2, W3), seg(3.2, 2, 2.8, 8.2, W3), arcstroke(6, 11.8, 4.0, 220, 150, W3)),
    "6": lambda: OR(_ring(6, 11.9, 3.7, 3.6, W3), arcstroke(11.6, 11.6, 9.4, 182, 243, W3)),
    "7": lambda: OR(seg(2, 2, 10.2, 2, W3), seg(10.2, 2, 4.4, 16, W3)),
    "8": lambda: OR(_ring(6, 5.2, 3.2, 3.0, W3), _ring(6, 12.6, 3.8, 3.4, W3)),
    "9": lambda: (lambda f6: (lambda x, y: f6(12 - x, 18.2 - y)))(DIGIT_STROKES["6"]()),
}


HAND_DIGITS = {
    "6": ["............", ".....WWWW...", "....WWWWW...", "...WWWW.....", "..WWWW......", ".WWWW.......",
          ".WWW........", ".WWWWWWWW...", ".WWWWWWWWW..", ".WWWW..WWWW.", ".WWW....WWW.", ".WWW....WWW.",
          ".WWW....WWW.", ".WWWW..WWWW.", "..WWWWWWWW..", "...WWWWWW...", "....WWWW....", "............"],
}
HAND_DIGITS["9"] = [r[::-1] for r in HAND_DIGITS["6"][::-1]]


def digit(k):
    if k in HAND_DIGITS:
        return HAND_DIGITS[k]
    if k == "colon":
        return ["....", "....", "....", ".WW.", "WWWW", "WWWW", ".WW.", "....", "....", "....", ".WW.", "WWWW",
                "WWWW", ".WW.", "....", "....", "....", "...."]
    f = DIGIT_STROKES[k]()
    rows = []
    N = 6
    for y in range(18):
        r = ""
        for x in range(12):
            hit = sum(f(x + (i + 0.5) / N, y + (j + 0.5) / N) for i in range(N) for j in range(N))
            r += "W" if hit >= N * N * 0.45 else "."
        rows.append(r)
    rows[17] = "." * 12
    return rows


# --------------------------------------------------------------------------- write
def write(path, lines):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    w = len(lines[0])
    for l in lines:
        assert len(l) == w, (path, l, len(l), w)
        for ch in l:
            assert ch == "." or ch in PAL, (path, ch)
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def main():
    with open(os.path.join(ART, "palette.txt"), "w") as f:
        f.write("# char hex name   ('.' = transparent). Shared by every file under art/.\n")
        for c, h, n in PALETTE:
            f.write(f"{c} #{h} {n}\n")
    for d in DIRS + ["creature", "food"]:
        p = os.path.join(ART, d)
        if os.path.isdir(p):
            shutil.rmtree(p)
    for form in ("kit", "bun"):
        for pose in BUNNY_POSES:
            write(os.path.join(ART, "bunny", f"{form}_{pose}.txt"), bunny(form, pose))
    for kind in ("carrot", "turnip", "strawberry", "pumpkin"):
        for st in (1, 2, 3):
            write(os.path.join(ART, "crop", f"crop_{kind}_{st}.txt"), crop(kind, st))
    write(os.path.join(ART, "crop", "crop_seeded.txt"), crop("carrot", 0))
    write(os.path.join(ART, "crop", "crop_wilt.txt"), crop("carrot", "wilt"))
    for name in ITEMS:
        write(os.path.join(ART, "item", f"it_{name}.txt"), item(name))
    for name in ICONS:
        write(os.path.join(ART, "icon", f"ic_{name}.txt"), icon(name))
    from make_glyphs import GLYPHS
    for name, rows in GLYPHS.items():
        write(os.path.join(ART, "icon", f"{name}.txt"), rows)
    for name in DECOR:
        write(os.path.join(ART, "decor", f"dc_{name}.txt"), decor(name))
    for name in GAMES:
        write(os.path.join(ART, "game", f"gm_{name}.txt"), game(name))
    for k in list("0123456789") + ["colon"]:
        write(os.path.join(ART, "digit", f"dg_{k}.txt"), digit(k))
    print("art written")


if __name__ == "__main__":
    import sys
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    main()
