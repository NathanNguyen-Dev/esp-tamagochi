"""Tiny Skia drawing kit for the v3 storybook art (smooth, anti-aliased, bold uniform ink lines).

Every shape is "fill, then stroke with INK" (round joins/caps), painted back to front, so overlapping
parts get the sticker-style inner outline automatically. Coordinates are floats in final pixels.
"""
import math
import random

import numpy as np
import skia
from PIL import Image


def hexc(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


# ---------------------------------------------------------------- Art direction v3 palette (DESIGN.md §2.7)
PAL = {
    "ink": "2A1E1B",
    "fur": "F4D7AE", "fur_tone": "E6BC8A", "fur_sick": "D9E3B4", "fur_sick_tone": "BFCC92",
    "ear_in": "F7AFAE", "blush": "F9A9A4", "nose": "E86F72", "mouth_in": "D9545C", "tongue": "F58C92",
    "overall": "E8574A", "overall_tone": "C9443B",
    "straw": "F7D47C", "straw_tone": "E3B256", "band": "7CC461",
    "leaf": "7CC461", "leaf_tone": "58A547", "stem": "58A547",
    "white": "FFFFFF", "paper": "FFF4DE", "cream": "FFF4DE",
    "carrot": "F58A2A", "carrot_tone": "E06F1C",
    "red": "E8473E", "red_tone": "C4352E", "pink": "FF7C92", "pink_tone": "E65A73",
    "yellow": "FFD23F", "yellow_tone": "F0B323", "blue": "5A9BEA", "blue_tone": "3F7FD0",
    "water": "8ED3F5", "water_tone": "5DB7E8", "purple": "9C7BD8", "purple_tone": "7E5FBF",
    "soil": "A86E47", "soil_tone": "7F5034", "wood": "C98B57", "wood_tone": "A86E47",
    "grey": "C9C3BD", "grey_tone": "A69E97", "cloud": "FFFFFF", "cloud_tone": "DCEFFB",
    "pumpkin": "F79A3B", "pumpkin_tone": "DC7A22", "turnip": "F7F0F5", "turnip_top": "B27AD6",
    "berry": "F0525A", "berry_tone": "CC3A44", "seed": "FFF1B8", "apple": "EE4B44", "apple_tone": "C93A35",
    "steam": "FFFFFF", "glass": "DFF3FD", "night": "26315F", "sky": "A9DEF9",
}


def C(name_or_hex, a=255):
    h = PAL.get(name_or_hex, name_or_hex)
    r, g, b = hexc(h)
    return skia.Color(r, g, b, a)


def brush_path(path, width, rnd, amp=0.13, wvar=0.16, step=0.55):
    """v4 naive hand-inked line: the stroke is a chain of round dabs whose centre wanders slightly off the curve
    (amp x width) and whose width breathes (+-wvar), with smooth low-frequency noise. Closed contours loop seamlessly."""
    out = skia.Path()
    m = skia.PathMeasure(path, False, 1)
    while True:
        L = m.getLength()
        if L > 0.01:
            closed = m.isClosed()
            n = max(2, int(L / step))
            waves = []
            for lam in (rnd.uniform(26, 44), rnd.uniform(9, 15), rnd.uniform(30, 60), rnd.uniform(11, 19)):
                k = max(1, round(L / lam)) if closed else L / lam
                waves.append((2 * math.pi * k / L, rnd.uniform(0, 2 * math.pi)))
            for i in range(n + (0 if closed else 1)):
                d = L * i / n
                pos, tan = m.getPosTan(d)
                off = amp * width * (0.7 * math.sin(waves[0][0] * d + waves[0][1]) +
                                     0.3 * math.sin(waves[1][0] * d + waves[1][1]))
                wf = 1 + wvar * (0.65 * math.sin(waves[2][0] * d + waves[2][1]) +
                                 0.35 * math.sin(waves[3][0] * d + waves[3][1]))
                if not closed:   # marker ends: a touch heavier where the pen lands/lifts
                    e = min(d, L - d)
                    wf *= 1 + 0.12 * max(0.0, 1 - e / (1.5 * width))
                out.addCircle(pos.x() - tan.y() * off, pos.y() + tan.x() * off, width / 2 * wf)
        if not m.nextContour():
            break
    return out


class Pen:
    """Wraps a skia canvas; lw = default ink line width. wobble > 0 -> hand-inked brush strokes (v4)."""

    def __init__(self, w, h, lw=4.0, wobble=1.0, seed=1):
        self.w, self.h = w, h
        self.surface = skia.Surface(w, h)
        self.c = self.surface.getCanvas()
        self.c.clear(skia.ColorTRANSPARENT)
        self.lw = lw
        self.ink = C("ink")
        self.wobble = wobble
        self.rnd = random.Random(seed)

    # transforms
    def save(self):
        self.c.save()

    def restore(self):
        self.c.restore()

    def tr(self, x, y):
        self.c.translate(x, y)

    def rot(self, deg, px=0, py=0):
        self.c.rotate(deg, px, py)

    def scale(self, sx, sy=None, px=0, py=0):
        sy = sx if sy is None else sy
        self.c.translate(px, py)
        self.c.scale(sx, sy)
        self.c.translate(-px, -py)

    # paint
    def fill(self, path, color):
        p = skia.Paint(AntiAlias=True, Color=C(color) if isinstance(color, str) else color)
        self.c.drawPath(path, p)

    def stroke(self, path, lw=None, color=None, cap=True):
        width = self.lw if lw is None else lw
        col = self.ink if color is None else (C(color) if isinstance(color, str) else color)
        if self.wobble > 0 and width > 0.6:
            # brush in device space so jitter is in real pixels whatever the transform
            m = self.c.getTotalMatrix()
            sc = math.sqrt(abs(m.getScaleX() * m.getScaleY() - m.getSkewX() * m.getSkewY())) or 1.0
            dev = skia.Path(path)
            dev.transform(m)
            bp = brush_path(dev, width * sc, self.rnd, 0.13 * self.wobble, 0.16 * self.wobble)
            self.c.save()
            self.c.resetMatrix()
            self.c.drawPath(bp, skia.Paint(AntiAlias=True, Color=col))
            self.c.restore()
            return
        p = skia.Paint(AntiAlias=True, Style=skia.Paint.kStroke_Style,
                       StrokeWidth=self.lw if lw is None else lw,
                       Color=self.ink if color is None else (C(color) if isinstance(color, str) else color),
                       StrokeJoin=skia.Paint.kRound_Join,
                       StrokeCap=skia.Paint.kRound_Cap if cap else skia.Paint.kButt_Cap)
        self.c.drawPath(path, p)

    def shape(self, path, color, lw=None):
        if color:
            self.fill(path, color)
        if lw != 0:
            self.stroke(path, lw)

    def clip(self, path):
        self.c.clipPath(path, skia.ClipOp.kIntersect, True)

    # output
    def image(self):
        img = self.surface.makeImageSnapshot()
        arr = img.toarray(colorType=skia.kRGBA_8888_ColorType, alphaType=skia.kUnpremul_AlphaType)
        return Image.fromarray(np.ascontiguousarray(arr), "RGBA")


# ---------------------------------------------------------------- path helpers
def oval(cx, cy, w, h):
    p = skia.Path()
    p.addOval(skia.Rect.MakeXYWH(cx - w / 2, cy - h / 2, w, h))
    return p


def circle(cx, cy, r):
    return oval(cx, cy, 2 * r, 2 * r)


def rrect(x, y, w, h, r):
    p = skia.Path()
    p.addRRect(skia.RRect.MakeRectXY(skia.Rect.MakeXYWH(x, y, w, h), r, r))
    return p


def rrect_c(cx, cy, w, h, r):
    return rrect(cx - w / 2, cy - h / 2, w, h, r)


def blob(pts, t=1.0):
    """Closed smooth Catmull-Rom curve through pts."""
    n = len(pts)
    p = skia.Path()
    p.moveTo(*pts[0])
    for i in range(n):
        p0, p1, p2, p3 = pts[i - 1], pts[i], pts[(i + 1) % n], pts[(i + 2) % n]
        c1 = (p1[0] + (p2[0] - p0[0]) / 6 * t, p1[1] + (p2[1] - p0[1]) / 6 * t)
        c2 = (p2[0] - (p3[0] - p1[0]) / 6 * t, p2[1] - (p3[1] - p1[1]) / 6 * t)
        p.cubicTo(*c1, *c2, *p2)
    p.close()
    return p


def curve(pts, t=1.0):
    """Open smooth Catmull-Rom curve through pts (end points duplicated)."""
    q = [pts[0]] + list(pts) + [pts[-1]]
    p = skia.Path()
    p.moveTo(*pts[0])
    for i in range(1, len(q) - 2):
        p0, p1, p2, p3 = q[i - 1], q[i], q[i + 1], q[i + 2]
        c1 = (p1[0] + (p2[0] - p0[0]) / 6 * t, p1[1] + (p2[1] - p0[1]) / 6 * t)
        c2 = (p2[0] - (p3[0] - p1[0]) / 6 * t, p2[1] - (p3[1] - p1[1]) / 6 * t)
        p.cubicTo(*c1, *c2, *p2)
    return p


def poly(pts, close=True):
    p = skia.Path()
    p.moveTo(*pts[0])
    for q in pts[1:]:
        p.lineTo(*q)
    if close:
        p.close()
    return p


def arc(cx, cy, w, h, a0, sweep):
    p = skia.Path()
    p.addArc(skia.Rect.MakeXYWH(cx - w / 2, cy - h / 2, w, h), a0, sweep)
    return p


def union(*paths):
    out = paths[0]
    for q in paths[1:]:
        out = skia.Op(out, q, skia.PathOp.kUnion_PathOp)
    return out


def inter(a, b):
    return skia.Op(a, b, skia.PathOp.kIntersect_PathOp)


def diff(a, b):
    return skia.Op(a, b, skia.PathOp.kDifference_PathOp)


def xform(path, tx=0, ty=0, rot=0, sx=1, sy=1, px=0, py=0):
    m = skia.Matrix()
    m.setTranslate(-px, -py)
    m.postScale(sx, sy)
    m.postRotate(rot)
    m.postTranslate(px + tx, py + ty)
    q = skia.Path(path)
    q.transform(m)
    return q


def teardrop(cx, cy, w, h, rot=0):
    """Drop pointing up, centred at bulb."""
    pts = [(0, -h * 0.62), (w * 0.28, -h * 0.18), (w * 0.5, h * 0.12), (w * 0.36, h * 0.33), (0, h * 0.38),
           (-w * 0.36, h * 0.33), (-w * 0.5, h * 0.12), (-w * 0.28, -h * 0.18)]
    return xform(blob(pts), cx, cy, rot)


def star(cx, cy, r, ri=None, n=5, rot=-90, round_=True):
    ri = r * 0.5 if ri is None else ri
    pts = []
    for i in range(n * 2):
        rr = r if i % 2 == 0 else ri
        a = math.radians(rot + i * 180 / n)
        pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    return blob(pts, 0.25) if round_ else poly(pts)


def heart(cx, cy, w, h=None):
    h = w * 0.9 if h is None else h
    p = skia.Path()
    x, y = cx, cy
    p.moveTo(x, y + h * 0.48)
    p.cubicTo(x - w * 0.2, y + h * 0.3, x - w * 0.5, y + h * 0.1, x - w * 0.5, y - h * 0.15)
    p.cubicTo(x - w * 0.5, y - h * 0.42, x - w * 0.25, y - h * 0.52, x - w * 0.12, y - h * 0.46)
    p.cubicTo(x - w * 0.05, y - h * 0.43, x, y - h * 0.36, x, y - h * 0.3)
    p.cubicTo(x, y - h * 0.36, x + w * 0.05, y - h * 0.43, x + w * 0.12, y - h * 0.46)
    p.cubicTo(x + w * 0.25, y - h * 0.52, x + w * 0.5, y - h * 0.42, x + w * 0.5, y - h * 0.15)
    p.cubicTo(x + w * 0.5, y + h * 0.1, x + w * 0.2, y + h * 0.3, x, y + h * 0.48)
    p.close()
    return p
