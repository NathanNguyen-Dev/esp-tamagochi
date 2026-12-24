#!/usr/bin/env python3
"""Sim's stream room: two 112x84 backgrounds in the style of the artist's rooms (chunky black outlines, flat fills,
frog plushies), drawn here in code because the art pack only has a living room and a bedroom.

  art/pixel/bg/stream_room.png        OFFLINE: room lights on, screens asleep, sign / ring light / LED strip off
  art/pixel/bg/stream_room_live.png   ON AIR: room dimmed to navy, screens / sign / ring light / neon / LEDs lit

Layout (the round 466 px screen shows columns 7-105 and crops the corners; she stands at x41-73, y26-66; the page UI
covers the top centre and the bottom centre, so the props sit in two flanks):
  left   clover neon, shelf (frog plush, gacha capsule, oil can), ring light, frog beanbag
  right  ON AIR sign, desk with the stream monitor, webcam, chat monitor, keyboard, boom mic, PC tower, fan-mail crate
Positions the firmware overlays depend on are exported as constants in pixart.h by gen_pixel.py (STUDIO_* below).

Run: ~/.venvs/esp/bin/python tools/gen_stream_room.py   (then gen_pixel.py, which packs every room into the firmware)
"""
import os

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "art", "pixel", "bg")
W, H = 112, 84
SKIRT_Y = 54          # LED skirting rows 54-55; floor from 56

# rectangles the firmware draws on (x0, y0, x1, y1 inclusive, art pixels)
STUDIO_CHAT = (97, 36, 101, 47)       # chat monitor screen
STUDIO_SCREEN = (78, 37, 92, 46)      # main monitor screen
STUDIO_CRATE = (82, 64, 95, 67)       # where the envelopes stick out of the fan-mail crate

K = (0, 0, 0)
WALL, WALL_LINE, WALL_LIGHT = (0xB5, 0x8C, 0xC3), (0x9D, 0x67, 0x9D), (0xC4, 0xA0, 0xD0)
FLOOR, FLOOR_LINE = (0xEC, 0xDD, 0xBA), (0xD2, 0xC2, 0x9E)
SKIRT = (0x70, 0x46, 0x5D)
CREAM, CREAM_D, CREAM_L = (0xEC, 0xDD, 0xBA), (0xD2, 0xC2, 0x9E), (0xFD, 0xF9, 0xE6)
WOOD = (0x7D, 0x68, 0x43)
G1, G2, G3, G4 = (0x89, 0xCF, 0x75), (0x43, 0xA9, 0x67), (0xCA, 0xF4, 0xC1), (0x4F, 0x8E, 0x47)   # frog greens
PINK = (0xFF, 0xC6, 0xD9)
GREY, GREY_D, GREY_L = (0x8E, 0x86, 0x9E), (0x53, 0x47, 0x5F), (0xC9, 0xC0, 0xD2)
CASE, CASE_L = (0x3A, 0x33, 0x4C), (0x5A, 0x4E, 0x6C)
NAVY, NAVY2 = (0x01, 0x1A, 0x50), (0x06, 0x25, 0x51)
RED, RED_L = (0xE8, 0x47, 0x3E), (0xFF, 0x9A, 0x8C)
SIGN_OFF, SIGN_OFF_TXT = (0x8A, 0x68, 0xAA), (0xB5, 0x8C, 0xC3)
MINT, MINT_L, WHITE = (0x7C, 0xE8, 0xD8), (0xD8, 0xF6, 0xFE), (0xFF, 0xFF, 0xFF)
YEL, YEL_L = (0xFF, 0xD5, 0x4E), (0xFF, 0xFF, 0xC2)
BLUE = (0x4F, 0x62, 0xA6)
RUG, RUG_L, RUG_D = (0x68, 0xAA, 0x69), (0x7A, 0xD7, 0x86), (0x38, 0x6B, 0x39)
NEON_OFF, NEON_ON, NEON_CORE = (0x4F, 0x8E, 0x47), (0x7A, 0xD7, 0x86), (0xE6, 0xFF, 0xD8)
LED_PINK = (0xFF, 0x7A, 0xC8)

FONT = {  # 3x5
    "O": ["###", "#.#", "#.#", "#.#", "###"], "N": ["#.#", "###", "###", "###", "#.#"],
    "A": [".#.", "#.#", "###", "#.#", "#.#"], "I": ["###", ".#.", ".#.", ".#.", "###"],
    "R": ["##.", "#.#", "##.", "#.#", "#.#"],
}


def mix(a, b, t):
    return tuple(round(a[i] * (1 - t) + b[i] * t) for i in range(3))


def dim(c):
    """Room light off: a navy wash, the way the artist's bedroom treats night."""
    return mix(c, (0x10, 0x14, 0x48), 0.52)


class Canvas:
    """Paints colours; a pixel painted with lit=... is an emitter when the room is live (never dimmed)."""

    def __init__(self, live):
        self.live = live
        self.c = [[WALL] * W for _ in range(H)]
        self.e = [[False] * W for _ in range(H)]

    def p(self, x, y, c, lit=None):
        x, y = int(x), int(y)
        if 0 <= x < W and 0 <= y < H:
            if self.live and lit is not None:
                self.c[y][x], self.e[y][x] = lit, True
            else:
                self.c[y][x], self.e[y][x] = c, False

    def rect(self, x0, y0, x1, y1, c, lit=None):            # inclusive
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.p(x, y, c, lit)

    def box(self, x0, y0, x1, y1, fill, lit=None, line=K):  # outlined box, corners knocked off like her furniture
        self.rect(x0 + 1, y0, x1 - 1, y1, line)
        self.rect(x0, y0 + 1, x1, y1 - 1, line)
        self.rect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, fill, lit)

    def art(self, x0, y0, rows, pal):
        for y, row in enumerate(rows):
            for x, ch in enumerate(row):
                if ch != ".":
                    self.p(x0 + x, y0 + y, pal[ch])

    def text(self, x0, y0, s, c, lit=None):
        x = x0
        for ch in s:
            if ch == " ":
                x += 2
                continue
            for yy, row in enumerate(FONT[ch]):
                for xx, b in enumerate(row):
                    if b == "#":
                        self.p(x + xx, y0 + yy, c, lit)
            x += 4

    def shape(self, test, fill, lit=None, line=K, bounds=(0, 0, W - 1, H - 1)):
        """Filled shape (test(x, y) -> bool) with a 1 px outline around it."""
        x0, y0, x1, y1 = bounds
        inside = {(x, y) for y in range(y0 - 1, y1 + 2) for x in range(x0 - 1, x1 + 2) if test(x, y)}
        for (x, y) in inside:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                if (x + dx, y + dy) not in inside:
                    self.p(x + dx, y + dy, line)
        for (x, y) in inside:
            self.p(x, y, fill, lit)

    def image(self):
        im = Image.new("RGB", (W, H))
        px = im.load()
        for y in range(H):
            for x in range(W):
                c = self.c[y][x]
                px[x, y] = dim(c) if self.live and not self.e[y][x] else c
        return im


def ell(cx, cy, rx, ry):
    return lambda x, y: ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1.0


def any_of(*fs):
    return lambda x, y: any(f(x, y) for f in fs)


FROG_PAL = {"K": K, "G": G1, "g": G2, "L": G3, "P": PINK}
FROG = [   # shelf plush, 9 x 8
    ".KK...KK.",
    "KGGKKKGGK",
    "KGKGGGKGK",
    "KGGGGGGGK",
    "KPGGGGGPK",
    "KGLLLLLGK",
    "KgLLLLLgK",
    ".KKKKKKK.",
]
CAPSULE = [".KKK.", "KYYYK", "KKKKK", "KBBBK", ".KKK."]
OILCAN = ["...KK", ".KKK.", "KSSSK", "KSRSK", "KSSSK", ".KKK."]
CLOVER13 = [   # four heart-shaped leaves
    "..###...###..",
    ".#####.#####.",
    "#############",
    "#############",
    ".###########.",
    "..####.####..",
    "...#######...",
    "..####.####..",
    ".###########.",
    "#############",
    "#############",
    ".#####.#####.",
    "..###...###..",
]


def clover_test(x0, y0):
    return lambda x, y: 0 <= y - y0 < 13 and 0 <= x - x0 < 13 and CLOVER13[y - y0][x - x0] == "#"


def draw(live):
    cv = Canvas(live)
    # ---- wall planks
    for y in (8, 21, 34, 47):
        cv.rect(0, y, W - 1, y, WALL_LINE)
        cv.rect(0, y + 1, W - 1, y + 1, WALL_LIGHT)
    # ---- floor: cream boards (row 83 stays one flat colour: the firmware repeats it below the picture)
    cv.rect(0, SKIRT_Y + 2, W - 1, H - 1, FLOOR)
    for y in (63, 72):
        cv.rect(0, y, W - 1, y, FLOOR_LINE)
    for x, y0, y1 in ((20, 56, 62), (62, 56, 62), (98, 56, 62), (8, 64, 71), (44, 64, 71), (84, 64, 71), (26, 73, 82), (70, 73, 82)):
        cv.rect(x, y0, x, y1, FLOOR_LINE)
    # ---- skirting board = the LED strip: clover green -> mint -> pink when live
    for x in range(W):
        t = x / (W - 1)
        led = mix(NEON_ON, MINT, t * 2) if t < 0.5 else mix(MINT, LED_PINK, (t - 0.5) * 2)
        cv.p(x, SKIRT_Y, SKIRT, led)
        cv.p(x, SKIRT_Y + 1, SKIRT, mix(led, WHITE, 0.4))
    cv.rect(0, SKIRT_Y - 1, W - 1, SKIRT_Y - 1, WALL_LINE)
    # ---- clover rug (four lobes, seen from the front)
    rug = any_of(ell(45, 67, 12, 5), ell(67, 67, 12, 5), ell(56, 63.5, 9, 3.2), ell(56, 70.5, 9, 3.2))
    cv.shape(rug, RUG, bounds=(30, 58, 82, 76))
    inner = any_of(ell(45, 67, 9, 3.4), ell(67, 67, 9, 3.4), ell(56, 64, 6, 2), ell(56, 70, 6, 2))
    for y in range(58, 77):
        for x in range(30, 83):
            if inner(x, y):
                cv.p(x, y, RUG_L)
    cv.rect(54, 66, 58, 68, RUG_D)

    # ================= left flank
    # clover neon
    cv.shape(clover_test(18, 20), NEON_OFF, NEON_ON, bounds=(18, 20, 30, 32))
    if live:
        for y, row in enumerate(CLOVER13):          # bright tube core
            for x, b in enumerate(row):
                if b == "#" and 0 < y < 12 and 0 < x < 12 and all(
                        CLOVER13[y + dy][x + dx] == "#" for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    cv.p(18 + x, 20 + y, NEON_CORE, NEON_CORE)
    cv.rect(24, 33, 24, 36, K)                       # its cable
    # shelf with her things
    cv.box(8, 46, 31, 48, CREAM)
    cv.rect(10, 49, 10, 51, K)
    cv.rect(11, 49, 11, 50, K)
    cv.rect(29, 49, 29, 51, K)
    cv.rect(28, 49, 28, 50, K)
    cv.art(10, 38, FROG, FROG_PAL)
    cv.art(20, 41, CAPSULE, {"K": K, "Y": YEL, "B": BLUE})
    cv.art(26, 40, OILCAN, {"K": K, "S": GREY, "R": RED})
    # ring light on a stand
    rcx, rcy = 36, 39
    cv.rect(36, 44, 36, 66, K)
    cv.rect(34, 67, 38, 67, K)
    cv.p(33, 68, K)
    cv.p(39, 68, K)
    cv.shape(lambda x, y: 2.0 <= ((x - rcx) ** 2 + (y - rcy) ** 2) ** 0.5 <= 4.3, GREY_L, YEL_L, bounds=(31, 34, 41, 44))
    if live:
        for x, y in ((35, 36), (37, 36), (33, 38), (39, 40), (35, 42), (37, 42)):
            cv.p(x, y, WHITE, WHITE)
    # frog beanbag
    bag = any_of(ell(19.5, 69, 10, 6.5), ell(14, 63, 3, 2.6), ell(25, 63, 3, 2.6))
    cv.shape(bag, G1, bounds=(8, 59, 31, 77))
    for y in range(60, 77):
        for x in range(9, 31):
            if ell(19.5, 71, 6, 4)(x, y):
                cv.p(x, y, G3)
    cv.rect(13, 63, 14, 64, K)
    cv.rect(25, 63, 26, 64, K)
    cv.rect(11, 67, 12, 68, PINK)
    cv.rect(27, 67, 28, 68, PINK)
    for x, y in ((18, 66), (19, 67), (20, 67), (21, 66)):
        cv.p(x, y, G4)

    # ================= right flank
    # ON AIR sign
    cv.box(73, 23, 96, 31, SIGN_OFF, RED)
    cv.text(75, 25, "ON AIR", SIGN_OFF_TXT, WHITE)
    cv.rect(84, 20, 85, 22, K)
    # desk
    cv.box(72, 50, 106, 53, CREAM)
    cv.rect(74, 51, 104, 51, CREAM_L)
    for x in (75, 102):
        cv.rect(x, 54, x + 1, 66, K)
    # PC tower under the desk
    cv.box(92, 55, 100, 66, CASE)
    cv.rect(94, 57, 94, 59, CASE_L, MINT)
    cv.rect(94, 60, 94, 62, CASE_L, LED_PINK)
    cv.rect(94, 63, 94, 64, CASE_L, NEON_ON)
    cv.rect(97, 57, 98, 57, GREY_D, RED)
    # main monitor + webcam
    x0, y0, x1, y1 = STUDIO_SCREEN
    cv.box(x0 - 2, y0 - 2, x1 + 2, y1 + 2, CASE)
    cv.rect(x0, y0, x1, y1, NAVY, MINT)
    cv.rect(x0, y0, x1, y0, NAVY2, MINT_L)
    cv.rect(84, 49, 86, 49, K)
    cv.rect(82, 49, 88, 49, K)
    cv.box(83, 32, 87, 34, CASE)
    cv.p(85, 33, GREY_D, RED)
    if live:   # her stream: avatar pane, a progress bar, a live dot
        cv.rect(x0 + 1, y0 + 2, x0 + 7, y1 - 1, BLUE, (0x2F, 0x6F, 0xD6))
        cv.rect(x0 + 2, y0 + 4, x0 + 6, y1 - 1, BLUE, (0x8A, 0x68, 0xAA))
        cv.rect(x0 + 3, y0 + 5, x0 + 5, y1 - 2, BLUE, (0xFF, 0xE9, 0xE4))
        cv.rect(x0 + 9, y0 + 3, x1 - 1, y0 + 3, BLUE, WHITE)
        cv.rect(x0 + 9, y0 + 5, x1 - 3, y0 + 5, BLUE, WHITE)
        cv.rect(x0 + 9, y0 + 7, x1 - 2, y0 + 8, BLUE, YEL_L)
        cv.rect(x1 - 2, y0 + 1, x1 - 1, y0 + 1, BLUE, RED)
    else:      # standby: a small sleeping "z"
        for x, y in ((83, 40), (84, 40), (85, 40), (85, 41), (84, 42), (83, 43), (84, 43), (85, 43)):
            cv.p(x, y, BLUE)
    # vertical chat monitor
    x0, y0, x1, y1 = STUDIO_CHAT
    cv.box(x0 - 2, y0 - 2, x1 + 2, y1 + 2, CASE)
    cv.rect(x0, y0, x1, y1, NAVY, (0x12, 0x22, 0x5E))
    cv.rect(98, 49, 100, 49, K)
    # keyboard
    cv.rect(77, 49, 81, 49, K)
    cv.box(77, 48, 81, 50, GREY_L, GREY_L)
    # boom mic reaching towards her
    cv.rect(75, 46, 76, 50, K)
    cv.p(75, 45, K)
    cv.p(74, 44, K)
    cv.box(71, 37, 75, 44, GREY)
    cv.rect(72, 38, 74, 39, GREY_L)
    cv.rect(72, 41, 74, 41, GREY_D)
    cv.rect(72, 43, 74, 43, GREY_D, RED)
    # fan-mail crate
    cv.box(81, 67, 96, 77, WOOD)
    cv.rect(82, 70, 95, 70, K)
    cv.rect(82, 74, 95, 74, K)
    cv.rect(87, 71, 90, 73, PINK)

    im = cv.image()
    if not live:
        return im

    # ---- light cast by the emitters on the dimmed room: two flat bands each, no smooth gradients
    px = im.load()

    def glow(cx, cy, r, col, strength):
        for y in range(max(0, int(cy - r)), min(H, int(cy + r) + 1)):
            for x in range(max(0, int(cx - r)), min(W, int(cx + r) + 1)):
                if cv.e[y][x]:
                    continue
                d = ((x - cx) ** 2 + ((y - cy) * 1.1) ** 2) ** 0.5
                if d <= r:
                    px[x, y] = mix(px[x, y], col, strength * (1.0 if d <= r * 0.55 else 0.5))

    glow(85, 42, 15, MINT, 0.26)          # monitor
    glow(99, 42, 8, MINT, 0.14)
    glow(84.5, 27, 15, RED, 0.24)         # sign
    glow(36, 39, 12, YEL_L, 0.30)         # ring light
    glow(24, 26, 12, NEON_ON, 0.26)       # clover neon
    for x in range(W):                    # LED strip wash on the wall and the floor
        c = cv.c[SKIRT_Y][x]
        for yy, s in ((SKIRT_Y - 1, 0.42), (SKIRT_Y - 2, 0.24), (SKIRT_Y - 3, 0.12), (SKIRT_Y + 2, 0.34), (SKIRT_Y + 3, 0.18)):
            if not cv.e[yy][x] and cv.c[yy][x] != K:
                px[x, yy] = mix(px[x, yy], c, s)
    return im


def main():
    os.makedirs(OUT, exist_ok=True)
    for live, name in ((False, "stream_room"), (True, "stream_room_live")):
        im = draw(live)
        im.save(os.path.join(OUT, name + ".png"))
        print(name, im.size, len(im.getcolors(99999)), "colours")


if __name__ == "__main__":
    main()
