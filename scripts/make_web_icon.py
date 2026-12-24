#!/usr/bin/env python3
"""Draw the Browser icon: assets/branding/web-icon-48.rgba and web-icon-16.rgba (raw RGBA,
embedded by arch/x86_64/logo.S), plus .png previews.

Run by hand when the icon changes (needs Pillow). An original design: a teal rounded tile
with a white globe (outline, equator, two meridians and two latitude lines). Drawn at 8x size
and scaled down.
"""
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
    img = tile(n, int(9 * u), (64, 170, 190), (28, 104, 132))
    d = ImageDraw.Draw(img)
    c, r = n / 2, (17 if detailed else 18) * u
    line = max(1, round((2.2 if detailed else 3.4) * u))
    white = (255, 255, 255, 255)
    d.ellipse((c - r, c - r, c + r, c + r), outline=white, width=line)
    d.line((c - r, c, c + r, c), fill=white, width=line)                       # equator
    d.ellipse((c - r * 0.45, c - r, c + r * 0.45, c + r), outline=white, width=line)   # meridians
    d.line((c, c - r, c, c + r), fill=white, width=line)
    if detailed:
        for k in (-0.55, 0.55):                                                 # latitudes
            y = c + r * k
            half = r * (1 - k * k) ** 0.5
            d.line((c - half, y, c + half, y), fill=white, width=line)
    return img.resize((final, final), Image.LANCZOS)


for size, detailed in ((48, True), (16, False)):
    im = draw(size, detailed)
    (OUT / f'web-icon-{size}.rgba').write_bytes(im.tobytes())
    im.save(OUT / f'web-icon-{size}.png')
print('web-icon-48 and web-icon-16 written')
