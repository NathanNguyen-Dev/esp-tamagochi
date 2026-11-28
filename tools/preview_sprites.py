#!/usr/bin/env python3
"""Render art/preview/sheet.png (every sprite x4, labelled) and screen mockups.

Run: ~/.venvs/esp/bin/python tools/preview_sprites.py [sheet|screens|all]
"""
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from artlib import ART, LvFont, all_sprites, sprite_image  # noqa: E402

OUT = os.path.join(ART, "preview")


def sheet():
    sprites = all_sprites()
    f8 = LvFont("lv_font_unscii_8.c")
    groups = {}
    for name, d, rows in sprites:
        groups.setdefault(d, []).append((name, rows))
    W = 1480
    pad = 10
    y = 10
    placements = []
    for d in ["bunny", "crop", "item", "icon", "decor", "game", "digit"]:
        items = groups.get(d, [])
        x = pad
        rowh = 0
        placements.append(("title", d.upper(), pad, y))
        y += 16
        for name, rows in items:
            sc = 3 if len(rows[0]) >= 40 else 4
            w, h = len(rows[0]) * sc, len(rows) * sc
            cellw = max(w, f8.width(name)) + 12
            if x + cellw > W:
                x = pad
                y += rowh
                rowh = 0
            placements.append(("spr", (name, rows, sc), x, y))
            x += cellw
            rowh = max(rowh, h + 22)
        y += rowh + 10
    img = Image.new("RGBA", (W, y), (0, 0, 0, 255))
    for kind, data, x, yy in placements:
        if kind == "title":
            f8.draw(img, x, yy, data, (255, 225, 92))
        else:
            name, rows, sc = data
            im = sprite_image(rows, sc)
            img.alpha_composite(im, (x, yy))
            f8.draw(img, x, yy + im.size[1] + 4, name, (170, 160, 190))
    img.convert("RGB").save(os.path.join(OUT, "sheet.png"))
    print("sheet", img.size)


if __name__ == "__main__":
    what = sys.argv[1] if len(sys.argv) > 1 else "all"
    os.makedirs(OUT, exist_ok=True)
    if what in ("sheet", "all"):
        sheet()
    if what in ("screens", "all"):
        import mockups
        mockups.render_all(OUT)
