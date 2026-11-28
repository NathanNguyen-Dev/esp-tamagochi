"""Shared helpers: load the v3 sprite PNGs (art/png, drawn by tools/draw_tuffet.py) and render LVGL bitmap fonts
with Pillow. The legacy ASCII pixel-art loaders are kept for reference only (art/<group>/*.txt is v2 history)."""
import os
import re

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, "art")
LVGL_FONT_DIR = os.path.join(ROOT, "libs", "lvgl", "src", "font")
SPRITE_DIRS = ["bunny", "crop", "item", "icon", "decor", "game", "digit"]


def load_palette():
    pal = {}
    with open(os.path.join(ART, "palette.txt")) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            ch, hx = line.split()[:2]
            pal[ch] = tuple(int(hx.lstrip("#")[i:i + 2], 16) for i in (0, 2, 4))
    return pal


def load_grid(path):
    with open(path) as f:
        rows = [l.rstrip("\n") for l in f if l.strip() and not l.startswith("#")]
    w = len(rows[0])
    for r in rows:
        if len(r) != w:
            raise ValueError(f"{path}: ragged row {r!r}")
    return rows


def all_sprites():
    """Return ordered list of (name, dir, rows)."""
    out = []
    for d in SPRITE_DIRS:
        p = os.path.join(ART, d)
        for fn in sorted(os.listdir(p)):
            if fn.endswith(".txt"):
                out.append((fn[:-4], d, load_grid(os.path.join(p, fn))))
    return out


_PAL = None


def sprite_image(rows, scale=1, pal=None, tint=None):
    global _PAL
    if pal is None:
        if _PAL is None:
            _PAL = load_palette()
        pal = _PAL
    h, w = len(rows), len(rows[0])
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = im.load()
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch == ".":
                continue
            c = pal[ch] if tint is None else tint
            px[x, y] = c + (255,)
    if scale != 1:
        im = im.resize((w * scale, h * scale), Image.NEAREST)
    return im


PNG = os.path.join(ART, "png")
_MAN = None


def manifest():
    """name -> (group, native_scale), in generation order."""
    global _MAN
    if _MAN is None:
        _MAN = {}
        with open(os.path.join(PNG, "manifest.txt")) as f:
            for line in f:
                if line.strip() and not line.startswith("#"):
                    n, g, ns = line.split()
                    _MAN[n] = (g, int(ns))
    return _MAN


def png(name):
    g, _ = manifest()[name]
    return Image.open(os.path.join(PNG, g, name + ".png")).convert("RGBA")


def scaled_size(w, h, nominal, ns):
    """Same rounding as spr_get() in sprites.c."""
    return max(1, (w * nominal + ns // 2) // ns), max(1, (h * nominal + ns // 2) // ns)


def _area_w(n, N):
    import numpy as np
    f = n / N
    M = np.zeros((N, n))
    for o in range(N):
        a0, a1 = o * f, o * f + f
        for i in range(int(a0), min(n, int(np.ceil(a1)))):
            M[o, i] = max(0.0, min(i + 1, a1) - max(i, a0))
    return M


def area_resample(im, W, H):
    """Exact fractional area average in premultiplied alpha == spr_resample() in sprites.c."""
    import numpy as np
    a = np.asarray(im).astype(np.float64)
    al = a[..., 3]
    pm = a[..., :3] * al[..., None]
    Wy, Wx = _area_w(im.size[1], H), _area_w(im.size[0], W)
    sw = Wy.sum(1)[:, None] * Wx.sum(1)[None, :]
    sa = Wy @ al @ Wx.T
    rgb = np.stack([Wy @ pm[..., c] @ Wx.T for c in range(3)], -1)
    A = sa / sw
    with np.errstate(invalid="ignore", divide="ignore"):
        rgb = np.where(sa[..., None] > 0, rgb / sa[..., None], 0)
    out = np.dstack([rgb, A])
    return Image.fromarray(np.clip(out + 0.5, 0, 255).astype(np.uint8), "RGBA")


def sprite(name, scale=None, tint=None):
    """Sprite as shown on the device when requested at nominal `scale` (None = native, zoom 1)."""
    im = png(name)
    ns = manifest()[name][1]
    if scale is not None and scale != ns:
        im = area_resample(im, *scaled_size(im.size[0], im.size[1], scale, ns))
    if tint is not None:
        a = im.getchannel("A")
        im = Image.new("RGBA", im.size, tuple(tint[:3]) + (255,))
        im.putalpha(a)
    return im


# ------------------------------------------------------------------ LVGL font renderer (for mockups)
class LvFont:
    def __init__(self, cfile):
        src = open(os.path.join(LVGL_FONT_DIR, cfile)).read()
        bm = src[src.index("glyph_bitmap[] = {"):]
        bm = bm[:bm.index("};")]
        bm = re.sub(r"/\*.*?\*/", "", bm, flags=re.S)
        self.bitmap = bytes(int(v, 16) for v in re.findall(r"0x([0-9a-fA-F]{1,2})", bm))
        self.glyphs = []
        for m in re.finditer(r"\{\.bitmap_index = (\d+), \.adv_w = (\d+), \.box_w = (\d+), \.box_h = (\d+), "
                             r"\.ofs_x = (-?\d+), \.ofs_y = (-?\d+)\}", src):
            self.glyphs.append(tuple(int(v) for v in m.groups()))
        self.bpp = int(re.search(r"\.bpp = (\d+)", src).group(1))
        self.line_height = int(re.search(r"\.line_height = (\d+)", src).group(1))
        self.base_line = int(re.search(r"\.base_line = (\d+)", src).group(1))
        self.extra = {}
        m = re.search(r"unicode_list_1\[\] = \{(.*?)\};", src, re.S)
        if m:
            offs = [int(v, 16) for v in re.findall(r"0x([0-9a-fA-F]+)", m.group(1))]
            for i, o in enumerate(offs):
                self.extra[176 + o] = 96 + i

    def glyph(self, ch):
        o = ord(ch)
        if 32 <= o < 127:
            return self.glyphs[o - 32 + 1]
        if o in self.extra:
            return self.glyphs[self.extra[o]]
        return self.glyphs[1]

    def width(self, text, spacing=0):
        return sum((self.glyph(c)[1] + 8) // 16 + spacing for c in text) - (spacing if text else 0)

    def draw(self, img, x, y, text, color, spacing=0):
        """Draw text with top-left at (x, y) (LVGL label semantics)."""
        px = img.load()
        W, H = img.size
        maxv = (1 << self.bpp) - 1
        cx = x
        for ch in text:
            bi, adv, bw, bh, ox, oy = self.glyph(ch)
            top = y + (self.line_height - self.base_line) - bh - oy
            bit = bi * 8
            for j in range(bh):
                for i in range(bw):
                    byte = self.bitmap[bit // 8]
                    shift = 8 - self.bpp - (bit % 8)
                    v = (byte >> shift) & maxv
                    bit += self.bpp
                    if v:
                        X, Y = cx + ox + i, top + j
                        if 0 <= X < W and 0 <= Y < H:
                            a = v / maxv
                            r0, g0, b0 = px[X, Y][:3]
                            px[X, Y] = (int(r0 + (color[0] - r0) * a), int(g0 + (color[1] - g0) * a),
                                        int(b0 + (color[2] - b0) * a), 255)
            cx += (adv + 8) // 16 + spacing
        return cx

    def draw_centered(self, img, cx, cy, text, color, spacing=0):
        w = self.width(text, spacing)
        self.draw(img, int(cx - w / 2), int(cy - self.line_height / 2), text, color, spacing)
