#!/usr/bin/env python3
"""Draw the My Network icon: assets/branding/lan-icon-48.rgba and lan-icon-16.rgba (raw RGBA,
embedded by arch/x86_64/logo.S), plus .png previews.

Run by hand when the icon changes (needs Pillow). An original design: a purple rounded tile
with three white devices joined by lines to a hub. Drawn at 8x size and scaled down.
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
    img = tile(n, int(9 * u), (132, 104, 200), (78, 56, 140))
    d = ImageDraw.Draw(img)
    white = (255, 255, 255, 255)
    line = max(1, round((2.4 if detailed else 3.6) * u))
    hub = (24 * u, 26 * u)
    boxes = [(13 * u, 14 * u), (35 * u, 14 * u), (24 * u, 39 * u)]
    for bx, by in boxes:
        d.line((bx, by, hub[0], hub[1]), fill=white, width=line)
    r = (4.5 if detailed else 6) * u
    d.ellipse((hub[0] - r * 0.8, hub[1] - r * 0.8, hub[0] + r * 0.8, hub[1] + r * 0.8), fill=white)
    for bx, by in boxes:
        w, h = (8 * u, 6 * u) if detailed else (8.5 * u, 6.5 * u)
        d.rounded_rectangle((bx - w, by - h, bx + w, by + h), radius=int(2 * u), fill=white)
    return img.resize((final, final), Image.LANCZOS)


for size, detailed in ((48, True), (16, False)):
    im = draw(size, detailed)
    (OUT / f'lan-icon-{size}.rgba').write_bytes(im.tobytes())
    im.save(OUT / f'lan-icon-{size}.png')
print('lan-icon-48 and lan-icon-16 written')
