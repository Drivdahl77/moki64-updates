#!/usr/bin/env python3
"""Draw the Control Panel icon: assets/branding/settings-icon-48.rgba and settings-icon-16.rgba
(raw RGBA, embedded by arch/x86_64/logo.S), plus .png previews.

Run by hand when the icon changes (needs Pillow). An original design: a slate-blue rounded
tile with a white gear and two small slider bars. Drawn at 8x size and scaled down.
"""
import math
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'assets/branding'


def tile(n, radius, top, bottom):
    t = Image.new('RGBA', (n, n))
    for y in range(n):
        k = y / (n - 1)
        t.paste(tuple(round(a + (b - a) * k) for a, b in zip(top, bottom)) + (255,), (0, y, n, y + 1))
    m = Image.new('L', (n, n), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, n - 1, n - 1), radius, fill=255)
    t.putalpha(m)
    return t


def draw(final, detailed):
    n = final * 8
    u = n / 48
    img = tile(n, int(9 * u), (96, 125, 160), (52, 73, 104))
    d = ImageDraw.Draw(img)
    cx, cy = (24 * u, 22 * u) if detailed else (24 * u, 24 * u)
    r_out, r_in, teeth = (15 * u, 11.5 * u, 8) if detailed else (19 * u, 14 * u, 6)
    pts = []
    for k in range(teeth * 4):
        a = 2 * math.pi * k / (teeth * 4)
        r = r_out if (k % 4) in (0, 1) else r_in
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    d.polygon(pts, fill=(255, 255, 255, 255))
    hole = (5 if detailed else 6.5) * u
    d.ellipse((cx - hole, cy - hole, cx + hole, cy + hole), fill=(74, 99, 132, 255))
    if detailed:   # two slider bars below the gear
        for k, (y, knob) in enumerate(((40, 30), (44.5, 16))):
            d.rounded_rectangle((9 * u, (y - 1) * u, 39 * u, (y + 1) * u), int(u), fill=(214, 226, 238, 255))
            d.ellipse(((knob - 2.2) * u, (y - 2.2) * u, (knob + 2.2) * u, (y + 2.2) * u), fill=(243, 210, 131, 255))
    return img.resize((final, final), Image.LANCZOS)


for size, detailed in ((48, True), (16, False)):
    im = draw(size, detailed)
    (OUT / f'settings-icon-{size}.rgba').write_bytes(im.tobytes())
    im.save(OUT / f'settings-icon-{size}.png')
print('wrote', OUT / 'settings-icon-48.rgba', OUT / 'settings-icon-16.rgba')
