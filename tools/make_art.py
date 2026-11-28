#!/usr/bin/env python3
"""Seed generator for the pixel art in art/.

The *source of truth* for the build is the ASCII grids in art/**/*.txt (one char per pixel,
'.' = transparent, chars mapped by art/palette.txt). This script is how those grids were
originally produced: creatures are built from shaded primitive parts + hand-drawn face/prop
stamps, icons/foods are hand-drawn and auto-outlined.

Re-running it OVERWRITES art/creature, art/icon, art/food, art/digit, art/fx.
If you hand-edit a .txt, either stop re-running this script or port the edit here.

Run: ~/.venvs/esp/bin/python tools/make_art.py
"""
import math
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, "art")

# --------------------------------------------------------------------------- palette
PALETTE = [
    # char, hex, name
    ("K", "24121F", "outline / ink (dark plum)"),
    ("W", "FFFFFF", "white / eye shine"),
    ("w", "DCDDEE", "paper shade / light grey"),
    ("g", "9294B0", "mid grey"),
    ("G", "55566E", "dark grey"),
    ("1", "CDEEFF", "lantern-blue body highlight"),
    ("2", "92CEF5", "lantern-blue body base"),
    ("3", "679FE3", "lantern-blue body shade"),
    ("4", "4565B5", "lantern-blue body deep"),
    ("c", "FFF6E2", "cream highlight (belly, shell)"),
    ("C", "F2D0A4", "cream shade"),
    ("y", "FFFBCF", "glow core"),
    ("Y", "FFE15C", "glow yellow"),
    ("O", "F5A524", "glow orange / gold"),
    ("o", "B86A12", "gold deep"),
    ("p", "FF8FB0", "blush pink"),
    ("P", "FF4D6D", "heart red-pink"),
    ("R", "B3264A", "deep red"),
    ("5", "F3E6FF", "lavender highlight"),
    ("6", "CDADF7", "lavender base"),
    ("7", "9D7AE0", "lavender shade"),
    ("8", "6649A8", "lavender deep"),
    ("s", "EAF7CF", "sick highlight"),
    ("t", "C4E3A0", "sick base"),
    ("u", "93C27C", "sick shade"),
    ("v", "5E8F5E", "sick deep"),
    ("n", "1F2E6B", "navy deep"),
    ("N", "3654AD", "navy"),
    ("b", "6F9BFF", "sky blue"),
    ("B", "C2E6FF", "ice / lens / water light"),
    ("l", "BDF27E", "leaf light"),
    ("L", "5EC24B", "leaf"),
    ("m", "2F7D3B", "leaf deep"),
    ("e", "E8AE70", "brown light (cookie, bun crust)"),
    ("E", "AD6C3B", "brown"),
    ("d", "6B3F24", "brown deep"),
    ("r", "FF6B5E", "red-orange"),
    ("q", "D63A45", "red deep"),
    ("a", "5EF0D0", "teal (UI break accent)"),
    ("A", "1FA394", "teal deep"),
]
PAL = {c: h for c, h, _ in PALETTE}

RAMPS = {
    "body": "1234",
    "belly": "ccCC",
    "glow": "yyYO",
    "lav": "5678",
    "sick": "stuv",
    "navy": "bNNn",
    "cream": "cCCe",
    "gold": "YYOo",
    "white": "WWwg",
    "pink": "ppPR",
    "window": "yyYO",
    "red": "rrqR",
}
SICK_MAP = {"1": "s", "2": "t", "3": "u", "4": "v", "5": "s", "6": "t", "7": "u", "8": "v"}

LIGHT = (-0.55, -0.75, 0.62)
_l = math.sqrt(sum(v * v for v in LIGHT))
LIGHT = tuple(v / _l for v in LIGHT)


# --------------------------------------------------------------------------- canvas helpers
def blank(w, h):
    return [["." for _ in range(w)] for _ in range(h)]


def stamp(cv, art, x0, y0, transparent="."):
    for j, row in enumerate(art):
        for i, ch in enumerate(row):
            if ch == transparent or ch == " ":
                continue
            x, y = x0 + i, y0 + j
            if 0 <= y < len(cv) and 0 <= x < len(cv[0]):
                cv[y][x] = ch


def outline(cv, ch="K", diag=False):
    h, w = len(cv), len(cv[0])
    out = [r[:] for r in cv]
    for y in range(h):
        for x in range(w):
            if cv[y][x] != ".":
                continue
            nb = [(1, 0), (-1, 0), (0, 1), (0, -1)]
            if diag:
                nb += [(1, 1), (1, -1), (-1, 1), (-1, -1)]
            for dx, dy in nb:
                xx, yy = x + dx, y + dy
                if 0 <= xx < w and 0 <= yy < h and cv[yy][xx] not in (".", ch):
                    out[y][x] = ch
                    break
    return out


def to_lines(cv):
    return ["".join(r) for r in cv]


def flip_h(art):
    return [r[::-1] for r in art]


# --------------------------------------------------------------------------- shaded parts
class Part:
    def __init__(self, kind, mat, z=0, inner=None, **kw):
        self.kind, self.mat, self.z, self.inner = kind, mat, z, inner
        self.kw = kw

    def hit(self, px, py):
        k = self.kw
        if self.kind == "ell":
            cx, cy, rx, ry = k["cx"], k["cy"], k["rx"], k["ry"]
            a = math.radians(k.get("rot", 0))
            dx, dy = px - cx, py - cy
            lx = dx * math.cos(a) + dy * math.sin(a)
            ly = -dx * math.sin(a) + dy * math.cos(a)
            nx, ny = lx / rx, ly / ry
            d = nx * nx + ny * ny
            if d > 1.0:
                return None
            nz = math.sqrt(max(0.0, 1 - d))
            # rotate normal back to screen space
            sx = nx * math.cos(a) - ny * math.sin(a)
            sy = nx * math.sin(a) + ny * math.cos(a)
            return (sx, sy, nz)
        if self.kind == "poly":
            pts = k["pts"]
            inside = False
            n = len(pts)
            for i in range(n):
                x1, y1 = pts[i]
                x2, y2 = pts[(i + 1) % n]
                if (y1 > py) != (y2 > py):
                    xi = x1 + (py - y1) * (x2 - x1) / (y2 - y1)
                    if px < xi:
                        inside = not inside
            if not inside:
                return None
            cx, cy, rx, ry = k["cx"], k["cy"], k["rx"], k["ry"]
            nx, ny = (px - cx) / rx, (py - cy) / ry
            d = min(0.95, nx * nx + ny * ny)
            return (nx, ny, math.sqrt(1 - d))
        if self.kind == "flat":  # pixel list, single ramp index
            return (0, 0, 1) if (int(px), int(py)) in k["pix"] else None
        raise ValueError(self.kind)


def shade_idx(n, bias=0.0):
    nx, ny, nz = n
    i = nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2] + bias
    if i > 0.86:
        return 0
    if i > 0.45:
        return 1
    if i > 0.12:
        return 2
    return 3


def render_parts(parts, w=32, h=32):
    cv = blank(w, h)
    pid = [[-1] * w for _ in range(h)]
    parts = sorted(enumerate(parts), key=lambda t: t[1].z)
    for idx, p in parts:
        ramp = RAMPS[p.mat]
        bias = p.kw.get("bias", 0.0)
        for y in range(h):
            for x in range(w):
                n = p.hit(x + 0.5, y + 0.5)
                if n is None:
                    continue
                if p.kind == "flat":
                    cv[y][x] = ramp[p.kw.get("idx", 1)]
                else:
                    cv[y][x] = ramp[shade_idx(n, bias)]
                pid[y][x] = idx
    # inner outlines: where a higher part borders a lower part, darken the lower part's edge pixel
    order = {i: p.z for i, p in enumerate([q for _, q in sorted(parts)])}
    plist = [q for _, q in sorted(parts)]
    out = [r[:] for r in cv]
    for y in range(h):
        for x in range(w):
            a = pid[y][x]
            if a < 0:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                xx, yy = x + dx, y + dy
                if not (0 <= xx < w and 0 <= yy < h):
                    continue
                b = pid[yy][xx]
                if b < 0 or b == a:
                    continue
                pb = plist[b]
                if pb.inner and order[b] > order[a]:
                    out[y][x] = pb.inner if len(pb.inner) == 1 else RAMPS[plist[a].mat][3]
    return out, pid


def despeckle(cv):
    """Replace single pixels that differ from all 4 neighbours when the neighbours agree."""
    h, w = len(cv), len(cv[0])
    out = [r[:] for r in cv]
    for y in range(1, h - 1):
        for x in range(1, w - 1):
            c = cv[y][x]
            if c in ".K":
                continue
            nb = [cv[y][x + 1], cv[y][x - 1], cv[y + 1][x], cv[y - 1][x]]
            if all(n == nb[0] for n in nb) and nb[0] != c and nb[0] not in ".K":
                out[y][x] = nb[0]
    return out


# --------------------------------------------------------------------------- face stamps
# Each eye stamp: (art rows, x-offset relative to eye column). Eyes are drawn at (ex, ey).
EYES = {
    "open": ["KK", "WK", "KK", "KK"],
    "open_s": ["WK", "KK", "KK"],
    "blink": ["..", "..", "KK", ".."],
    "blink_s": ["..", "KK", ".."],
    "happy": [".KK.", "K..K", "...."],
    "sad": ["K.", ".K", "KK", "WK"],
    "sleep": ["....", "K..K", ".KK."],
    "dizzy": ["KK..", "..KK", "KK.."],
    "half": ["..", "KK", "KK", ".."],
    "look_down": ["..", "KK", "WK", "KK"],
}
MOUTHS = {
    "smile": ["K..K", ".KK."],
    "smile_s": ["K.K", ".K."],
    "open": [".KK.", "KPPK", ".KK."],
    "grin": ["KKKK", "KPPK", ".KK."],
    "chomp": ["KKKK", "KPPK", "KPPK", ".KK."],
    "munch": ["....", "KKKK", "...."],
    "frown": [".KK.", "K..K"],
    "flat": [".KK."],
    "o": [".K.", "K.K", ".K."],
    "wavy": ["K.K.", ".K.K"],
    "zz": [".KK."],
}


def face(cv, st, eyes="open", mouth="smile", blush=True, dy=0, tear=False, sweat=False):
    e = EYES[eyes + ("_s" if st.get("small_eyes") and (eyes + "_s") in EYES else "")]
    lx, rx, ey = st["eyes"]
    ew = len(e[0])
    off = (ew - 2) // 2
    stamp(cv, e, lx - off, ey + dy)
    stamp(cv, flip_h(e) if eyes in ("sad", "dizzy") else e, rx - off, ey + dy)
    if blush:
        for bx, by in st["blush"]:
            stamp(cv, ["Y.", ".Y"], bx, by + dy)  # glow freckles
    m = MOUTHS[mouth]
    mx, my = st["mouth"]
    stamp(cv, m, mx - len(m[0]) // 2, my + dy)
    if tear:
        stamp(cv, ["B", "b"], rx + 1, ey + dy + 4)
    if sweat:
        stamp(cv, [".B.", "BBb", ".b."], st["sweat"][0], st["sweat"][1] + dy)


# --------------------------------------------------------------------------- creature stages
def squash_parts(defs, s, ground=30.5):
    """defs: list of (kind, mat, z, inner, kw). Return Parts with vertical squash s (0..0.15)."""
    parts = []
    for kind, mat, z, inner, kw in defs:
        kw = dict(kw)
        if kind == "ell":
            kw["cy"] = ground - (ground - kw["cy"]) * (1 - s)
            kw["ry"] = kw["ry"] * (1 - s)
            kw["rx"] = kw["rx"] * (1 + s * 0.6)
        elif kind == "poly":
            kw["pts"] = [(x, ground - (ground - y) * (1 - s)) for x, y in kw["pts"]]
            kw["cy"] = ground - (ground - kw["cy"]) * (1 - s)
        parts.append(Part(kind, mat, z, inner, **kw))
    return parts


def E(mat, cx, cy, rx, ry, z=0, inner=None, rot=0, bias=0.0):
    return ("ell", mat, z, inner, dict(cx=cx, cy=cy, rx=rx, ry=ry, rot=rot, bias=bias))


# Each stage: parts (relative), face anchors, antenna description.
STAGES = {
    "baby": dict(
        defs=[
            E("body", 11.5, 29.6, 2.6, 1.6, z=2, inner="x"),
            E("body", 20.5, 29.6, 2.6, 1.6, z=2, inner="x"),
            E("body", 16, 22.6, 9.6, 8.2, z=1),
            E("belly", 16, 26.4, 5.4, 3.6, z=1.5, bias=0.2),
        ],
        eyes=(11, 20, 19), small_eyes=False, blush=[(8, 24), (22, 24)], mouth=(16, 24),
        sweat=(23, 16), stalk=[(16, 14), (16, 13), (17, 12), (17, 11)], bulb=(18, 8.6, 2.6, 2.6),
        book=(9, 25), squash=0.07,
    ),
    "teen": dict(  # lantern body, drooping petal ears, glowing belly window
        defs=[
            E("body", 6.2, 17.6, 2.3, 4.6, z=0.5, rot=28, inner="x"),
            E("body", 25.8, 17.6, 2.3, 4.6, z=0.5, rot=-28, inner="x"),
            E("body", 16, 20.8, 10.0, 9.6, z=1),
            E("navy", 16, 12.2, 5.6, 1.7, z=1.6, inner="x"),
            E("window", 16, 25.9, 4.8, 3.3, z=1.5, inner="x", bias=0.2),
            E("body", 7.0, 24.0, 2.0, 2.7, z=2, inner="x", rot=20),
            E("body", 25.0, 24.0, 2.0, 2.7, z=2, inner="x", rot=-20),
            E("body", 11.5, 29.7, 3.0, 1.7, z=2.5, inner="x"),
            E("body", 20.5, 29.7, 3.0, 1.7, z=2.5, inner="x"),
        ],
        eyes=(11, 19, 15), blush=[(8, 19), (22, 19)], mouth=(16, 20),
        sweat=(24, 13), stalk=[(16, 10), (16, 9), (15, 8)], bulb=(15.5, 5.4, 2.8, 2.7),
        book=(9, 23), squash=0.06,
    ),
    "sage": dict(  # Adult A — lantern roof, long hanging petal-tassels, red scholar scarf, star bulb
        defs=[
            E("body", 4.4, 19.5, 2.3, 6.6, z=0.5, rot=10, inner="x"),
            E("body", 27.6, 19.5, 2.3, 6.6, z=0.5, rot=-10, inner="x"),
            E("body", 16, 20.0, 11.6, 10.4, z=1),
            ("poly", "navy", 1.7, "x", dict(pts=[(6.5, 11.8), (25.5, 11.8), (21.5, 7.6), (10.5, 7.6)],
                                            cx=16, cy=9, rx=9, ry=3)),
            E("window", 16, 25.4, 6.0, 4.0, z=1.5, inner="x", bias=0.2),
            E("red", 16, 20.6, 10.6, 1.8, z=1.8, inner="x"),
            E("red", 21.4, 23.6, 1.6, 2.8, z=1.9, inner="x", rot=-12),
            E("body", 6.2, 24.6, 2.1, 3.0, z=2, inner="x", rot=22),
            E("body", 25.8, 24.6, 2.1, 3.0, z=2, inner="x", rot=-22),
            E("body", 11.0, 29.7, 3.2, 1.8, z=2.5, inner="x"),
            E("body", 21.0, 29.7, 3.2, 1.8, z=2.5, inner="x"),
        ],
        eyes=(10, 20, 13), blush=[(7, 16), (23, 16)], mouth=(16, 17),
        sweat=(25, 10), stalk=[], star=(13, 1),
        pin=(10, 19), book=(9, 23), squash=0.05,
    ),
    "doze": dict(  # Adult B — relaxed care
        defs=[
            E("lav", 4.6, 19.0, 2.6, 5.8, z=0, rot=22, inner="x"),
            E("lav", 27.4, 19.0, 2.6, 5.8, z=0, rot=-22, inner="x"),
            E("lav", 16, 21.6, 13.4, 9.2, z=1),
            E("belly", 16, 25.6, 8.0, 4.8, z=1.5, bias=0.2),
            E("lav", 6.0, 26.4, 2.2, 2.4, z=2, inner="x"),
            E("lav", 26.0, 26.4, 2.2, 2.4, z=2, inner="x"),
            E("lav", 10.5, 29.8, 3.4, 1.6, z=2.5, inner="x"),
            E("lav", 21.5, 29.8, 3.4, 1.6, z=2.5, inner="x"),
            ("poly", "navy", 3, "x", dict(pts=[(7.5, 14.6), (24.5, 14.6), (24.0, 10.5), (23.0, 6.0), (20.5, 5.6), (15, 6.4), (10.0, 8.6)],
                                          cx=16, cy=11, rx=9, ry=5)),
            E("white", 16, 14.2, 9.4, 1.6, z=3.5, inner="x"),
        ],
        eyes=(10, 20, 17), blush=[(7, 21), (23, 21)], mouth=(16, 22),
        sweat=(26, 13), cap_tip=True, book=(9, 24), squash=0.05, lav=True,
    ),
}

STAR = [
    "..K..",
    ".KyK.",
    "KyyYK",
    ".KYK.",
    "KK.KK",
]
STAR_BIG = [
    "...K...",
    "..KyK..",
    "KKKyYKK",
    "KyyyYOK",
    ".KyYOK.",
    ".KOKOK.",
    "KK...KK",
]
GLASSES = [
    "KKKK..KKKK",
    "KBBK..KBBK",
    "KBBKKKKBBK",
    "KKKK..KKKK",
]
BOOK = [
    "KKKKKK.KKKKKK.",
    "KqWWWWKWWWWwqK",
    "KqWggWKWggWwqK",
    "KqWWWWKWWWWwqK",
    "KqWggWKWggWwqK",
    "KqqqqqKqqqqqqK",
    ".KKKKKKKKKKKK.",
]
BOOK_FLIP = [
    "KKKKKKKKKKKKK.",
    "KqWWWWKwWWWWqK",
    "KqWggWKwWWgWqK",
    "KqWWWWKwWggWqK",
    "KqWggWKwWWWWqK",
    "KqqqqqKqqqqqqK",
    ".KKKKKKKKKKKK.",
]
PILL_HELD = ["KKK", "KrW", "KKK"]


def antenna(cv, st, glow=False, dim=False, dy=0):
    if "stalk" in st:
        for x, y in st["stalk"]:
            cv[y + dy][x] = "3" if not st.get("lav") else "7"
    if "bulb" in st:
        bx, by, rx, ry = st["bulb"]
        ramp = "YOOo" if dim else ("yyYO" if not glow else "yyyY")
        for y in range(32):
            for x in range(32):
                nx, ny = (x + 0.5 - bx) / rx, (y + 0.5 - by - dy) / ry
                if nx * nx + ny * ny <= 1:
                    cv[y][x] = ramp[shade_idx((nx, ny, math.sqrt(max(0, 1 - nx * nx - ny * ny))))]
        return (bx, by + dy, rx, ry)
    if "star" in st:
        sx, sy = st["star"]
        stamp(cv, STAR_BIG if not dim else [r.replace("y", "Y").replace("Y", "O") for r in STAR_BIG], sx, sy + dy)
        return (sx + 3.5, sy + 3.5 + dy, 3.5, 3.5)
    return None


def glow_rays(cv, center, r):
    cx, cy, rx, ry = center
    pts = [(0, -1), (-1, 0), (1, 0), (-0.75, -0.75), (0.75, -0.75)]
    for dx, dy in pts:
        x = int(cx + dx * (rx + 2.2))
        y = int(cy + dy * (ry + 2.2))
        if 0 <= x < 32 and 0 <= y < 32 and cv[y][x] == ".":
            cv[y][x] = "Y"


def build_creature(name, st, pose):
    """pose: idle_0 idle_1 blink happy sad sleep_0 sleep_1 eat_0 eat_1 study_0 study_1 sick"""
    sq = {"idle_1": st["squash"], "sleep_0": st["squash"] * 1.2, "sleep_1": st["squash"] * 0.5,
          "eat_1": st["squash"] * 0.8, "happy": -0.02, "study_1": st["squash"] * 0.4}.get(pose, 0.0)
    dy = 0
    if pose == "happy":
        dy = -1
    defs = st["defs"]
    parts = squash_parts(defs, sq)
    for p in parts:
        if p.inner == "x":
            p.inner = "deep"
    if dy:
        for p in parts:
            if p.kind == "ell":
                p.kw["cy"] += dy
            elif p.kind == "poly":
                p.kw["pts"] = [(x, y + dy) for x, y in p.kw["pts"]]
                p.kw["cy"] += dy
    cv, pid = render_parts(parts)
    cv = despeckle(cv)
    # vertical shift of face/antenna with squash (approx: face sits ~10px above ground)
    fdy = dy + int(round(sq * 9))
    sick = pose == "sick"
    glow = pose.startswith("study")
    dim = pose.startswith("sleep") or sick or st.get("lav")
    if st.get("cap_tip"):
        # nightcap tip pom-pom doubles as the (dim) lamp bulb
        pom = [".KKK.", "KyYOK", "KYOoK", ".KKK."] if not glow else [".KKK.", "KyyYK", "KyYOK", ".KKK."]
        stamp(cv, pom, 21, 2 + fdy)
        bulbc = (23.5, 4 + fdy, 1.5, 1.5)
    else:
        bulbc = antenna(cv, st, glow=glow, dim=(dim and not st.get("lav")), dy=fdy)
    if st.get("pin"):
        stamp(cv, [".O.", "OYO", ".O."], st["pin"][0], st["pin"][1] + fdy)
    cv = outline(cv)
    if glow and bulbc:
        glow_rays(cv, bulbc, 1)

    tear = sweat = False
    if pose in ("idle_0", "idle_1"):
        e, m = ("half" if st.get("lav") else "open"), "smile"
    elif pose == "blink":
        e, m = "blink", "smile"
    elif pose == "happy":
        e, m = "happy", "grin"
    elif pose == "sad":
        e, m, tear = "sad", "frown", True
    elif pose.startswith("sleep"):
        e, m = "sleep", "zz"
    elif pose == "eat_0":
        e, m = "happy", "chomp"
    elif pose == "eat_1":
        e, m = "happy", "munch"
    elif pose.startswith("study"):
        e, m = "look_down", "smile"
    elif pose == "sick":
        e, m, sweat = "dizzy", "wavy", True
    face(cv, st, e, m, blush=(pose not in ("sick", "sad")), dy=fdy, tear=tear, sweat=sweat)
    if pose.startswith("study"):
        lx, rx, ey = st["eyes"]
        stamp(cv, GLASSES, lx - 3, ey + fdy)
        bx, by = st["book"]
        stamp(cv, BOOK if pose == "study_0" else BOOK_FLIP, bx, by + int(round(sq * 4)))
    if sick:
        cv = [[SICK_MAP.get(c, c) for c in row] for row in cv]
    return cv


POSES = ["idle_0", "idle_1", "blink", "happy", "sad", "sleep_0", "sleep_1", "eat_0", "eat_1",
         "study_0", "study_1", "sick"]


# --------------------------------------------------------------------------- egg
def build_egg(frame):
    parts = [Part("ell", "cream", 1, None, cx=16, cy=20.0, rx=8.4, ry=10.2, rot=0)]
    if frame == "egg_1":
        parts = [Part("ell", "cream", 1, None, cx=16, cy=20.0, rx=8.4, ry=10.2, rot=-9)]
    cv, _ = render_parts(parts)
    # egg shape: narrower top
    for y in range(32):
        for x in range(32):
            if cv[y][x] != "." and y < 16:
                rel = (16 - y) / 7.0
                cx = 16 - (1 if frame == "egg_1" else 0) * (16 - y) / 8
                if abs(x + 0.5 - cx) > 8.4 * (1 - 0.18 * rel * rel) + 0.1:
                    cv[y][x] = "."
    # spots + zig-zag band (coral) and a glowing lamp-spot on top
    spots = [(11, 15, 2), (20, 13, 1.6), (13, 24, 1.6), (21, 22, 2.2), (16, 18.5, 1.2)]
    tilt = 1 if frame == "egg_1" else 0
    for sx, sy, r in spots:
        sx -= tilt * (20 - sy) / 8
        for y in range(32):
            for x in range(32):
                if cv[y][x] != "." and (x + 0.5 - sx) ** 2 + (y + 0.5 - sy) ** 2 <= r * r:
                    cv[y][x] = "3" if (x + 0.5 - sx) + (y + 0.5 - sy) > 0.3 else "2"
    for x in range(32):
        y = 27 + (1 if (x // 2) % 2 else 0)
        if cv[y][x] != ".":
            cv[y][x] = "3"
        if cv[y + 1][x] != "." and cv[y + 1][x] != "3":
            cv[y + 1][x] = "4" if cv[y + 1][x] in "Ce" else cv[y + 1][x]
    if frame in ("egg_crack", "egg_hatch"):
        crack = [(9, 16), (10, 17), (11, 16), (12, 17), (13, 18), (14, 17), (15, 16), (16, 17), (17, 18),
                 (18, 17), (19, 16), (20, 17), (21, 18), (22, 17), (23, 16), (14, 15), (14, 14), (13, 13),
                 (19, 15), (20, 14)]
        ch = "K" if frame == "egg_crack" else "y"
        for x, y in crack:
            if cv[y][x] != ".":
                cv[y][x] = ch
        if frame == "egg_hatch":
            for x, y in crack:
                for dx, dy in ((0, 1), (0, -1)):
                    if cv[y + dy][x] not in ".y":
                        cv[y + dy][x] = "Y"
    cv = outline(cv)
    if frame == "egg_hatch":
        rays = [(16, 2), (16, 3), (9, 5), (10, 6), (23, 5), (22, 6), (4, 15), (5, 15), (27, 15), (28, 15),
                (5, 9), (6, 10), (27, 9), (26, 10)]
        for x, y in rays:
            if cv[y][x] == ".":
                cv[y][x] = "Y"
        stamp(cv, [".y.", "yWy", ".y."], 2, 20)
        stamp(cv, [".y.", "yWy", ".y."], 27, 21)
    return cv


# --------------------------------------------------------------------------- icons / foods (hand drawn)
# Fill-only drawings (14x14 inside a 16x16 cell); outline added automatically when OUTLINE=True.
ICONS = {}
ICONS["feed"] = [  # rice bowl with steam
    "................",
    "......W..W......",
    ".....W..W.......",
    "......W..W......",
    "................",
    "....cccccccc....",
    "..cccccccCcccc..",
    ".bbbbbbbbbbbbbb.",
    ".BBBBBBBBBBBBbb.",
    "..BBpBBBBpBBbb..",
    "..bBBBBBBBBbNb..",
    "...bbbbbbbbNN...",
    ".....NNNNNN.....",
    "....NNNNNNNN....",
    "................",
    "................",
]
ICONS["play"] = [  # bouncy star-ball
    "................",
    ".....aaaaa......",
    "...aaBaaaaaa....",
    "..aBBaaaaYaaA...",
    "..aBaaaaYYaaA...",
    ".aaaaYYYYyYYAA..",
    ".aaaaaYYyYYaAA..",
    ".aaaaaaYYYaaAA..",
    ".aaaaaYYaYYaAA..",
    ".AaaaaYaaaYAAA..",
    "..AaaaaaaaAAA...",
    "..AAAaaaaAAAA...",
    "...AAAAAAAAA....",
    ".....AAAAA......",
    "................",
    "................",
]
ICONS["clean"] = [  # soap bubbles
    "................",
    "..........bbb...",
    ".........bBWBb..",
    ".........bBBBb..",
    "..........bbb...",
    "...bbbbb........",
    "..bBBWWBb...bb..",
    ".bBBWBBBBb.bWBb.",
    ".bBBBBBBBb.bBBb.",
    ".bBBBBBBBb..bb..",
    ".bBBBBBBNb......",
    "..bBBBBNNb......",
    "...bNNNNb.......",
    "....bbbb........",
    "................",
    "................",
]
ICONS["sleep"] = [  # crescent moon + star
    "................",
    ".....YYYY.......",
    "...YYYYY........",
    "..YYyYY.......y.",
    "..YyYY.......yYy",
    ".YYyY.........y.",
    ".YYYY...........",
    ".YYYY...........",
    ".YYYYY.......Y..",
    ".OYYYYY.........",
    "..OYYYYYY....YYO",
    "..OOYYYYYYYYYYO.",
    "...OOOYYYYYYOO..",
    ".....OOOOOOO....",
    "................",
    "................",
]
ICONS["med"] = [  # capsule pill
    "................",
    ".........rrr....",
    "........rWrrr...",
    ".......rWrrrrq..",
    "......rrrrrrqq..",
    ".....wrrrrrqq...",
    "....WWwrrrqq....",
    "...WWWWwqqq.....",
    "..WWWWWWw.......",
    "..WWWWWww.......",
    "..WWWWww........",
    "...wwww.........",
    "................",
    "................",
    "................",
    "................",
]
ICONS["study"] = [  # open book
    "................",
    "................",
    "..WWWW....WWWW..",
    ".WWWWWWWWWWWWWW.",
    ".WggggWWWWggggw.",
    ".WWWWWWWWWWWWWw.",
    ".WggggWWWWgggww.",
    ".WWWWWWWWWWWWWw.",
    ".WgggWWWWWgggww.",
    ".WWWWWWWWWWWWww.",
    ".qqqqqqWWqqqqqq.",
    "..qqqqqqqqqqqq..",
    "................",
    "................",
    "................",
    "................",
]
ICONS["timer"] = [  # stopwatch
    "................",
    "......PPPP......",
    ".......PP.......",
    ".....WWWWWW..P..",
    "...WWWWWWWWWWP..",
    "..WWWWWWWWWWWW..",
    "..WWWWWWKWWWWw..",
    ".WWWWWWWKWWWWWw.",
    ".WWWWWWWKWWWWWw.",
    ".WWWWWWWKKKWWWw.",
    ".WWWWWWWWWWWWww.",
    "..WWWWWWWWWWww..",
    "..wWWWWWWWWwww..",
    "...wwwwwwwwww...",
    ".....wwwwww.....",
    "................",
]
ICONS["stats"] = [  # bar chart
    "................",
    "................",
    "...........YY...",
    "...........YO...",
    "...........YO...",
    ".......aa..YO...",
    ".......aA..YO...",
    ".......aA..YO...",
    "...pp..aA..YO...",
    "...pP..aA..YO...",
    "...pP..aA..YO...",
    "...pP..aA..YO...",
    "..wwwwwwwwwwwww.",
    "................",
    "................",
    "................",
]
ICONS["settings"] = [  # gear
    "................",
    "......ww.ww.....",
    "...w..wwwww..w..",
    "..wwwwwwwwwwwww.",
    "...wwwwwwwwwww..",
    "...wwwwgggwwww..",
    ".wwwwwgg..ggwwww",
    ".wwwwwg....gwww.",
    "..wwwwg....gwww.",
    ".wwwwwgg..ggwwww",
    "...wwwwgggwwww..",
    "...wwwwwwwwwww..",
    "..wwwwwwwwwwwww.",
    "...w..wwwww..w..",
    "......ww.ww.....",
    "................",
]
ICONS["heart"] = [
    "................",
    "................",
    "...PPP...PPP....",
    "..PWWPP.PPPPP...",
    ".PPWPPPPPPPPPR..",
    ".PPPPPPPPPPPPR..",
    ".PPPPPPPPPPPPR..",
    "..PPPPPPPPPPR...",
    "...PPPPPPPPR....",
    "....PPPPPPR.....",
    ".....PPPPR......",
    "......PPR.......",
    ".......R........",
    "................",
    "................",
    "................",
]
ICONS["heart_empty"] = [
    "................",
    "................",
    "...GGG...GGG....",
    "..G...G.G...G...",
    ".G.....G.....G..",
    ".G...........G..",
    ".G...........G..",
    "..G.........G...",
    "...G.......G....",
    "....G.....G.....",
    ".....G...G......",
    "......G.G.......",
    ".......G........",
    "................",
    "................",
    "................",
]
ICONS["coin"] = [
    "................",
    ".....OOOOO......",
    "...OOYYYYYOO....",
    "..OYYyyYYYYoO...",
    "..OYyYYOOYYYo...",
    ".OYyYYYOYYYYoO..",
    ".OYyYYYOYYYYoO..",
    ".OYYYYYOYYYYoO..",
    ".OYYYYYOYYYYoO..",
    ".OYYYYOOOYYYoO..",
    "..OYYYYYYYYoo...",
    "..OoYYYYYYooO...",
    "...OOooooooO....",
    ".....OOOOO......",
    "................",
    "................",
]
ICONS["zzz"] = [
    "................",
    ".........bbbbbb.",
    ".........BBBBBb.",
    "............Bb..",
    "...........Bb...",
    "..........Bb....",
    ".........BBBBBb.",
    "...BBBB..bbbbbb.",
    "...BBBb.........",
    ".....Bb.........",
    "....Bb..........",
    "...BBBB.........",
    "...bbbb.........",
    "................",
    "................",
    "................",
]
ICONS["sparkle"] = [
    "................",
    ".......y........",
    ".......y........",
    "......yYy.......",
    "......yYy.......",
    "..yyyyYWYyyyy...",
    "......yYy.......",
    "......yYy....y..",
    ".......y....yYy.",
    ".......y.....y..",
    "..y.............",
    ".yYy............",
    "..y.............",
    "................",
    "................",
    "................",
]
ICONS["flame"] = [  # study streak
    "................",
    ".......O........",
    "......OO........",
    "......OYO.......",
    ".....OYYO..O....",
    "....OYYYYO.OO...",
    "....OYYyYOOYO...",
    "...OYYyyYYYYO...",
    "...OYyyyyYYYO...",
    "..rOYyyWyyYYOr..",
    "..rOYyWWWyYYOr..",
    "..rrOYyWyyYOrr..",
    "...rrOYYYYOrr...",
    ".....rrrrrr.....",
    "................",
    "................",
]
ICONS["bolt"] = [  # energy
    "................",
    "........YYYY....",
    ".......YYYYO....",
    "......YYYYO.....",
    ".....YYYYO......",
    "....YYYYO.......",
    "...yyyyyyyyY....",
    "....OOOYYYYO....",
    "......YYYYO.....",
    ".....YYYYO......",
    "....YYYO........",
    "...YYO..........",
    "...O............",
    "................",
    "................",
    "................",
]
ICONS["drop"] = [  # hygiene
    "................",
    ".......b........",
    "......bb........",
    "......bBb.......",
    ".....bbBbb......",
    "....bbBBBbb.....",
    "...bbBBBBBbN....",
    "...bWBBBBBbN....",
    "..bWBBBBBBbbN...",
    "..bWBBBBBBbbN...",
    "..bbWBBBBbbbN...",
    "...bbbBBbbbN....",
    "....NbbbbNN.....",
    "......NNN.......",
    "................",
    "................",
]
ICONS["food"] = [  # hunger stat: drumstick-free berry glyph (Sunberry)
    "................",
    ".........m......",
    "........mL......",
    ".......LllLL....",
    "....OOOLmLOO....",
    "...OYYYYOYYYO...",
    "..OYyyYYYYYYYO..",
    "..OYyYYYYYYYYO..",
    "..OYYYYYYYYYOO..",
    "..OYYYYYYYYOOO..",
    "..OOYYYYYYOOOo..",
    "...OOOOOOOOOo...",
    "....oOOOOOoo....",
    "......oooo......",
    "................",
    "................",
]
ICONS["home"] = [
    "................",
    ".......rr.......",
    "......rrrr......",
    ".....rrrrrr.....",
    "....rrrrrrrr....",
    "...rrrrrrrrrr...",
    "..qqqqqqqqqqqq..",
    "...cccccccccC...",
    "...ccBBccccCC...",
    "...ccBBccEEcC...",
    "...ccccccEEcC...",
    "...ccccccEeCC...",
    "...CCCCCCEECC...",
    "................",
    "................",
    "................",
]
ICONS["light"] = [  # lamp bulb (lights toggle)
    "................",
    "......YYYY......",
    "....YYyyyYYY....",
    "...YYyWyyyYYO...",
    "...YyWyyyyyYO...",
    "...YyyyyyyYYO...",
    "...YYyyyyYYOO...",
    "....YYYYYYOO....",
    ".....OYYYOO.....",
    "......OOOO......",
    "......gwwg......",
    "......gggg......",
    "......gwwg......",
    ".......GG.......",
    "................",
    "................",
]
ICONS["sick"] = [  # thermometer
    "................",
    "..........ww....",
    ".........wWWw...",
    "........wWBBw...",
    ".......wWBBw....",
    "......wWBBw.....",
    ".....wWBBw......",
    "....wWBrw.......",
    "...wWrrw........",
    "..wrrrrw........",
    "..wrrrrw........",
    "..wwrrw.........",
    "...www..........",
    "................",
    "................",
    "................",
]
ICONS["glowbug_0"] = [  # play mini-game target: a tiny light-sprite (wings up)
    "................",
    "..BB......BB....",
    ".BWBB....BBWB...",
    ".BBBBB..BBBBB...",
    "..BBBbYYbBBB....",
    "....YyyyyyY.....",
    "...YyyyyyyyY....",
    "...yyKyyyKyY....",
    "...yyKyyyKyO....",
    "...YyypyypYO....",
    "....YyyyyYO.....",
    ".....OYYOO......",
    "................",
    "................",
    "................",
    "................",
]
ICONS["glowbug_1"] = [  # wings down
    "................",
    "................",
    "................",
    "................",
    "......YYYY......",
    "....YyyyyyY.....",
    "BBBYyyyyyyyYBBB.",
    "BWBByKyyyKyBBWB.",
    ".BBByKyyyKyOBB..",
    "...YyypyypYO....",
    "....YyyyyYO.....",
    ".....OYYOO......",
    "................",
    "................",
    "................",
    "................",
]
ICONS["sponge"] = [  # clean animation prop
    "................",
    "..B.......B.....",
    ".BWB.....BWB....",
    "..B..B....B.....",
    ".....B..........",
    "..YYYYYYYYYYY...",
    ".YyyyYyyyyYyYO..",
    ".YyYyyyyYyyyYO..",
    ".YyyyyYyyyYyYO..",
    ".YYYYYYYYYYYYO..",
    ".aaaaaaaaaaaaA..",
    ".aaaaaaaaaaaaA..",
    "..AAAAAAAAAAAA..",
    "................",
    "................",
    "................",
]
ICONS["poop_0"] = [
    "................",
    ".......d........",
    "......dEe.......",
    ".....EEEE.......",
    "....dEEeEEd.....",
    "....dEEEEEd.....",
    "...dEEeeEEEd....",
    "..dEWKEEWKEEd...",
    "..dEKKEEKKEEd...",
    ".dEEEEeeEEEEEd..",
    ".dEEEEEEEEEEEd..",
    ".dddEEEEEEEddd..",
    "...ddddddddd....",
    "................",
    "................",
    "................",
]
ICONS["poop_1"] = [  # stink frame
    ".g........g.....",
    "..g..g...g......",
    ".g..g.d...g.....",
    "....g.dEe.......",
    ".....EEEE.......",
    "....dEEeEEd.....",
    "....dEEEEEd.....",
    "...dEEeeEEEd....",
    "..dEWKEEWKEEd...",
    "..dEKKEEKKEEd...",
    ".dEEEEeeEEEEEd..",
    ".dEEEEEEEEEEEd..",
    ".dddEEEEEEEddd..",
    "...ddddddddd....",
    "................",
    "................",
]
ICONS["note"] = [  # sound on
    "................",
    "........aaaaaa..",
    "........aAAAAa..",
    "........a....a..",
    "........a....a..",
    "........a....a..",
    "........a....a..",
    "........a..aaa..",
    "........a.aaaa..",
    "......aaa.aaaA..",
    ".....aaaa..AA...",
    ".....aaaA.......",
    "......AA........",
    "................",
    "................",
    "................",
]
ICONS["sun"] = [  # brightness
    "................",
    ".......Y........",
    "..Y....Y....Y...",
    "...Y.......Y....",
    "......YYY.......",
    ".....YyyyY......",
    "....YyyyyYO.....",
    ".YY.YyyyyYO.YY..",
    "....YyyyYYO.....",
    ".....YYYOO......",
    "......OOO.......",
    "...Y.......Y....",
    "..Y....Y....Y...",
    ".......Y........",
    "................",
    "................",
]
ICONS["trophy"] = [
    "................",
    "...YYYYYYYYY....",
    ".YOYyyYYYYYOYO..",
    ".Y.YyYYYYYYO.Y..",
    ".Y.YyYYYYYYO.Y..",
    "..YYYyYYYYOYY...",
    "....YYYYYYO.....",
    ".....YYYYO......",
    "......YOO.......",
    "......YOO.......",
    ".....YYOOO......",
    "....OOOOOOO.....",
    "....ddddddd.....",
    "....ddddddd.....",
    "................",
    "................",
]
ICONS["warn"] = [
    "................",
    ".......YY.......",
    "......YYYY......",
    "......YKKO......",
    ".....YYKKYO.....",
    ".....YYKKYO.....",
    "....YYYKKYYO....",
    "....YYYKKYYO....",
    "...YYYYYYYYYO...",
    "...YYYYKKYYYO...",
    "..YYYYYKKYYYYO..",
    "..OOOOOOOOOOOO..",
    "................",
    "................",
    "................",
    "................",
]
# UI glyphs: single colour (W), meant to be recoloured with lv_obj_set_style_img_recolor.
GLYPHS = {}
GLYPHS["g_play"] = [
    "................", "................", "....WW..........", "....WWWW........", "....WWWWWW......",
    "....WWWWWWWW....", "....WWWWWWWWWW..", "....WWWWWWWWWW..", "....WWWWWWWW....", "....WWWWWW......",
    "....WWWW........", "....WW..........", "................", "................", "................", "................"]
GLYPHS["g_pause"] = [
    "................", "................", "...WWWW..WWWW...", "...WWWW..WWWW...", "...WWWW..WWWW...",
    "...WWWW..WWWW...", "...WWWW..WWWW...", "...WWWW..WWWW...", "...WWWW..WWWW...", "...WWWW..WWWW...",
    "...WWWW..WWWW...", "...WWWW..WWWW...", "................", "................", "................", "................"]
GLYPHS["g_reset"] = [
    "................", "................", ".....WWWWW......", "...WWWWWWWWW....", "..WWW.....WWW...",
    "..WW.......WW...", ".WW.........WW..", ".WW.......WWWWWW", ".WW........WWWW.", ".WW.........WW..",
    "..WW............", "..WWW.....WW....", "...WWWWWWWWW....", ".....WWWWW......", "................", "................"]
GLYPHS["g_skip"] = [
    "................", "................", "..WW.....WW.WW..", "..WWWW...WW.WW..", "..WWWWWW.WW.WW..",
    "..WWWWWWWWW.WW..", "..WWWWWWWWW.WW..", "..WWWWWWWWW.WW..", "..WWWWWWWWW.WW..", "..WWWWWW.WW.WW..",
    "..WWWW...WW.WW..", "..WW.....WW.WW..", "................", "................", "................", "................"]
GLYPHS["g_close"] = [
    "................", "................", "..WW........WW..", "..WWW......WWW..", "...WWW....WWW...",
    "....WWW..WWW....", ".....WWWWWW.....", "......WWWW......", "......WWWW......", ".....WWWWWW.....",
    "....WWW..WWW....", "...WWW....WWW...", "..WWW......WWW..", "..WW........WW..", "................", "................"]
GLYPHS["g_check"] = [
    "................", "................", "................", "............WW..", "...........WWW..",
    "..........WWW...", ".........WWW....", "..WW....WWW.....", "..WWW..WWW......", "...WWWWWW.......",
    "....WWWW........", ".....WW.........", "................", "................", "................", "................"]
GLYPHS["g_plus"] = [
    "................", "................", "................", "......WWWW......", "......WWWW......",
    "......WWWW......", "..WWWWWWWWWWWW..", "..WWWWWWWWWWWW..", "..WWWWWWWWWWWW..", "......WWWW......",
    "......WWWW......", "......WWWW......", "................", "................", "................", "................"]
GLYPHS["g_minus"] = [
    "................", "................", "................", "................", "................",
    "................", "..WWWWWWWWWWWW..", "..WWWWWWWWWWWW..", "..WWWWWWWWWWWW..", "................",
    "................", "................", "................", "................", "................", "................"]
GLYPHS["g_back"] = [
    "................", "................", "......WW........", ".....WWW........", "....WWW.........",
    "...WWW..........", "..WWWWWWWWWWWW..", "..WWWWWWWWWWWW..", "...WWW..........", "....WWW.........",
    ".....WWW........", "......WW........", "................", "................", "................", "................"]
GLYPHS["g_mute"] = [
    "................", "................", ".....W..........", "....WW..........", "...WWW..........",
    "WWWWWW..W....W..", "WWWWWW...W..W...", "WWWWWW....WW....", "WWWWWW....WW....", "WWWWWW...W..W...",
    "...WWW..W....W..", "....WW..........", ".....W..........", "................", "................", "................"]

FOODS = {}
FOODS["berry"] = [  # Sunberry — meal, free
    "................",
    "........m.......",
    ".......mLl......",
    "......LLmLLL....",
    "....OOOLLLOO....",
    "...OYYYOmOYYO...",
    "..OYyyYYYYYYYO..",
    "..OYyYYYYYYYYO..",
    "..OYYYYYYYYYOO..",
    "..OYYYYYYYYYOO..",
    "..OOYYYYYYYOOo..",
    "...OOYYYYOOOo...",
    "....oOOOOOoo....",
    "......oooo......",
    "................",
    "................",
]
FOODS["bun"] = [  # Rice Bun — big meal, free
    "................",
    "................",
    "................",
    ".......cc.......",
    ".....ccccCc.....",
    "....cccccccC....",
    "...ccWcccccCC...",
    "..ccWcccccccCC..",
    "..cccccccccccC..",
    ".ccccccccccccCC.",
    ".cccmmmmmmmccCC.",
    ".CCmmmLmmmmmCCC.",
    "..CmmmmmmmmmmC..",
    "...CCmmmmmmCC...",
    "................",
    "................",
]
FOODS["cookie"] = [  # Star Cookie — snack, 5 coins
    "................",
    ".......ee.......",
    "......eEEe......",
    "......eppE......",
    ".eeeeeepWpeeeee.",
    ".eEEEeppppEEEEE.",
    "..eEEEEEEEEEEE..",
    "...eEEdEEEdEE...",
    "...eEEEEEEEEE...",
    "...eEEEEEdEEE...",
    "..eEEEdEEEEEEE..",
    "..eEEEEE.EEEEE..",
    "..eEEE.....EEE..",
    "..EEE.......EE..",
    "................",
    "................",
]
FOODS["cake"] = [  # Puff Cake — treat, 12 coins
    "................",
    ".......rr.......",
    "......rWrq......",
    "......rrqq......",
    "...WWWWWWWWWW...",
    "..WWWWWWWWWWww..",
    "..pWWpWWWpWWwp..",
    "..ppppppppppPp..",
    "..eeeeeeeeeeEe..",
    "..ppPpppppppPP..",
    "..eeeeeeeeeeEE..",
    "..eeeeeeeeeEEE..",
    "..EEEEEEEEEEEE..",
    "................",
    "................",
    "................",
]

# Pixel digits 6x10 (2px strokes), colon 2x10. Drawn in W so they can be recoloured.
DIGITS = {
    "0": [".WWWW.", "WWWWWW", "WW..WW", "WW..WW", "WW..WW", "WW..WW", "WW..WW", "WW..WW", "WWWWWW", ".WWWW."],
    "1": ["..WW..", ".WWW..", "WWWW..", "..WW..", "..WW..", "..WW..", "..WW..", "..WW..", "WWWWWW", "WWWWWW"],
    "2": [".WWWW.", "WWWWWW", "WW..WW", "....WW", "...WWW", "..WWW.", ".WWW..", "WWW...", "WWWWWW", "WWWWWW"],
    "3": [".WWWW.", "WWWWWW", "WW..WW", "....WW", "..WWW.", "..WWW.", "....WW", "WW..WW", "WWWWWW", ".WWWW."],
    "4": ["...WW.", "..WWW.", ".WWWW.", "WW.WW.", "WW.WW.", "WWWWWW", "WWWWWW", "...WW.", "...WW.", "...WW."],
    "5": ["WWWWWW", "WWWWWW", "WW....", "WWWWW.", "WWWWWW", "....WW", "....WW", "WW..WW", "WWWWWW", ".WWWW."],
    "6": [".WWWW.", "WWWWW.", "WW....", "WWWWW.", "WWWWWW", "WW..WW", "WW..WW", "WW..WW", "WWWWWW", ".WWWW."],
    "7": ["WWWWWW", "WWWWWW", "....WW", "...WWW", "..WWW.", "..WW..", ".WWW..", ".WW...", ".WW...", ".WW..."],
    "8": [".WWWW.", "WWWWWW", "WW..WW", "WW..WW", ".WWWW.", "WWWWWW", "WW..WW", "WW..WW", "WWWWWW", ".WWWW."],
    "9": [".WWWW.", "WWWWWW", "WW..WW", "WW..WW", "WWWWWW", ".WWWWW", "....WW", "....WW", ".WWWWW", ".WWWW."],
    "colon": ["..", "..", "WW", "WW", "..", "..", "WW", "WW", "..", ".."],
}


def autoline(art):
    cv = [list(r) for r in art]
    return to_lines(outline(cv))


def bite(art, n):
    """Return food art with n bites removed from the upper-right (re-outlined)."""
    cv = [list(r) for r in art]
    cv = [[("." if c == "K" else c) for c in row] for row in cv]
    bites = [(12.5, 3.5, 3.6), (8.5, 2.5, 3.6), (13.5, 9.0, 3.2)][:n]
    for bx, by, r in bites:
        for y in range(16):
            for x in range(16):
                if (x + 0.5 - bx) ** 2 + (y + 0.5 - by) ** 2 <= r * r:
                    cv[y][x] = "."
    return to_lines(outline(cv))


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
    for d in ("creature", "icon", "food", "digit"):
        p = os.path.join(ART, d)
        if os.path.isdir(p):
            for fn in os.listdir(p):
                if fn.endswith(".txt"):
                    os.remove(os.path.join(p, fn))
    for fr in ("egg_0", "egg_1", "egg_crack", "egg_hatch"):
        write(os.path.join(ART, "creature", f"{fr}.txt"), to_lines(build_egg(fr)))
    for stage, st in STAGES.items():
        for pose in POSES:
            write(os.path.join(ART, "creature", f"{stage}_{pose}.txt"), to_lines(build_creature(stage, st, pose)))
    for name, art in ICONS.items():
        write(os.path.join(ART, "icon", f"ic_{name}.txt"), autoline(art))
    for name, art in GLYPHS.items():
        write(os.path.join(ART, "icon", f"{name}.txt"), art)
    for name, art in FOODS.items():
        full = autoline(art)
        write(os.path.join(ART, "food", f"food_{name}_0.txt"), full)
        write(os.path.join(ART, "food", f"food_{name}_1.txt"), bite(full, 1))
        write(os.path.join(ART, "food", f"food_{name}_2.txt"), bite(full, 3))
    for name, art in DIGITS.items():
        write(os.path.join(ART, "digit", f"dg_{name}.txt"), art)
    print("art written")


if __name__ == "__main__":
    main()
