#!/usr/bin/env python3
"""Render art/preview/sheet.png (every v3 sprite at native size, labelled) and screen mockups.

Run: ~/.venvs/esp/bin/python tools/preview_sprites.py [sheet|screens|all]
"""
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from artlib import ART, LvFont, manifest, sprite  # noqa: E402

OUT = os.path.join(ART, "preview")


def sheet():
    man = manifest()
    f8 = LvFont("lv_font_montserrat_12.c")
    groups = {}
    for name, (g, ns) in man.items():
        groups.setdefault(g, []).append(name)
    W = 1480
    pad = 12
    y = 10
    placements = []
    for d in ["bunny", "crop", "item", "icon", "decor", "game", "digit"]:
        items = groups.get(d, [])
        x = pad
        rowh = 0
        placements.append(("title", d.upper() + "  (native size, zoom 1)", pad, y))
        y += 20
        for name in items:
            im = sprite(name, tint=(42, 30, 27) if name.startswith(("g_", "dg_")) else None)
            w, h = im.size
            cellw = max(w, f8.width(name)) + 14
            if x + cellw > W:
                x = pad
                y += rowh
                rowh = 0
            placements.append(("spr", (name, im), x, y))
            x += cellw
            rowh = max(rowh, h + 24)
        y += rowh + 10
    img = Image.new("RGBA", (W, y), (255, 244, 222, 255))
    for kind, data, x, yy in placements:
        if kind == "title":
            f8.draw(img, x, yy, data, (232, 71, 62))
        else:
            name, im = data
            img.alpha_composite(im, (x, yy))
            f8.draw(img, x, yy + im.size[1] + 4, name, (122, 106, 94))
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
