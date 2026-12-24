#!/usr/bin/env python3
"""Draw the Calculator icon: assets/branding/calc-icon-48.rgba and calc-icon-16.rgba (raw RGBA,
embedded by arch/x86_64/logo.S), plus .png previews.

Run by hand when the icon changes (needs Pillow). An original design: an orange rounded tile
with a dark display strip and a grid of light keys. Drawn at 8x size and scaled down.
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
    img = tile(n, int(9 * u), (240, 160, 70), (196, 104, 34))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((8 * u, 7 * u, 40 * u, 17 * u), radius=int(2 * u), fill=(38, 52, 62, 255))
    if detailed:
        d.rectangle((26 * u, 10.5 * u, 36 * u, 13.5 * u), fill=(159, 227, 166, 255))
    cols, rows = (4, 3) if detailed else (3, 2)
    gx, gy, gw, gh = 8 * u, 21 * u, 32 * u, 20 * u
    gap = (2 if detailed else 3) * u
    kw, kh = (gw - gap * (cols - 1)) / cols, (gh - gap * (rows - 1)) / rows
    for r in range(rows):
        for c in range(cols):
            x, y = gx + c * (kw + gap), gy + r * (kh + gap)
            col = (61, 154, 209, 255) if (c == cols - 1 and r == rows - 1) else (255, 255, 255, 255)
            d.rounded_rectangle((x, y, x + kw, y + kh), radius=int(1.5 * u), fill=col)
    return img.resize((final, final), Image.LANCZOS)


for size, detailed in ((48, True), (16, False)):
    im = draw(size, detailed)
    (OUT / f'calc-icon-{size}.rgba').write_bytes(im.tobytes())
    im.save(OUT / f'calc-icon-{size}.png')
print('calc-icon-48 and calc-icon-16 written')
