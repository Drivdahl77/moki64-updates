#!/usr/bin/env python3
"""Draw Ruth's icon: assets/branding/ruth-icon-48.rgba and ruth-icon-16.rgba (raw RGBA, embedded
by arch/x86_64/logo.S), plus .png previews.

Run by hand when the icon changes (needs Pillow). An original design: a deep teal rounded tile
with a white speech bubble holding three sound bars. Drawn at 8x size and scaled down.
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
    img = tile(n, int(10 * u), (52, 148, 160), (24, 92, 112))
    d = ImageDraw.Draw(img)
    # the bubble and its tail
    d.rounded_rectangle((8 * u, 9 * u, 40 * u, 33 * u), int(9 * u), fill=(255, 255, 255, 255))
    d.polygon([(14 * u, 30 * u), (24 * u, 31 * u), (12 * u, 41 * u)], fill=(255, 255, 255, 255))
    # sound bars (a voice)
    bars = [(16, 6), (21, 10), (26, 14), (31, 8)] if detailed else [(17, 8), (24, 14), (31, 8)]
    w = 3.4 if detailed else 5
    for x, h in bars:
        d.rounded_rectangle(((x - w / 2) * u, (21 - h / 2) * u, (x + w / 2) * u, (21 + h / 2) * u), int(w / 2 * u), fill=(232, 152, 52, 255))
    return img.resize((final, final), Image.LANCZOS)


for size, detailed in ((48, True), (16, False)):
    im = draw(size, detailed)
    (OUT / f'ruth-icon-{size}.rgba').write_bytes(im.tobytes())
    im.save(OUT / f'ruth-icon-{size}.png')
print('Ruth icons written')
