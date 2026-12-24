#!/usr/bin/env python3
"""Draw the Player icon: assets/branding/player-icon-48.rgba and player-icon-16.rgba (raw RGBA,
embedded by arch/x86_64/logo.S), plus .png previews. Needs Pillow.
An original design: a purple tile with a light play triangle and two sound-wave arcs."""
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
    img = tile(n, int(9 * u), (150, 110, 215), (92, 58, 160))
    d = ImageDraw.Draw(img)
    d.polygon([(15 * u, 11 * u), (15 * u, 37 * u), (36 * u, 24 * u)], fill=(255, 255, 255, 255))
    if detailed:
        d.arc((26 * u, 14 * u, 44 * u, 34 * u), -50, 50, fill=(255, 224, 140, 255), width=int(2.6 * u))
    return img.resize((final, final), Image.LANCZOS)


for size, detailed in ((48, True), (16, False)):
    im = draw(size, detailed)
    (OUT / f'player-icon-{size}.rgba').write_bytes(im.tobytes())
    im.save(OUT / f'player-icon-{size}.png')
print('player-icon-48 and player-icon-16 written')
