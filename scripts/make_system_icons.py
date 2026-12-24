#!/usr/bin/env python3
"""Draw the small title-bar icons for the Files window, the Console and message boxes:
assets/branding/{files,console,info}-icon-16.rgba (raw RGBA, embedded by arch/x86_64/logo.S),
plus .png previews. Run by hand when they change (needs Pillow). Drawn at 8x and scaled down.
"""
from pathlib import Path
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parents[1] / 'assets/branding'
N = 16 * 8
u = N / 16


def files():
    img = Image.new('RGBA', (N, N), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    d.rounded_rectangle((1 * u, 2.5 * u, 7 * u, 6 * u), radius=int(u), fill=(214, 170, 72, 255))       # tab
    d.rounded_rectangle((1 * u, 4 * u, 15 * u, 14 * u), radius=int(1.2 * u), fill=(243, 210, 131, 255))  # folder
    d.rectangle((1 * u, 6 * u, 15 * u, 6.8 * u), fill=(224, 184, 88, 255))
    return img


def console():
    img = Image.new('RGBA', (N, N), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    d.rounded_rectangle((0.5 * u, 2 * u, 15.5 * u, 14 * u), radius=int(1.5 * u), fill=(16, 24, 32, 255), outline=(125, 139, 150, 255), width=int(0.8 * u))
    g = (159, 227, 166, 255); w = int(1.6 * u)
    d.line((3.5 * u, 5.5 * u, 6.5 * u, 8 * u, 3.5 * u, 10.5 * u), fill=g, width=w, joint='curve')
    d.line((8 * u, 10.5 * u, 12.5 * u, 10.5 * u), fill=g, width=w)
    return img


def info():
    img = Image.new('RGBA', (N, N), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    d.ellipse((0.5 * u, 0.5 * u, 15.5 * u, 15.5 * u), fill=(61, 154, 209, 255))
    white = (255, 255, 255, 255)
    d.ellipse((6.8 * u, 3 * u, 9.2 * u, 5.4 * u), fill=white)
    d.rounded_rectangle((6.9 * u, 6.6 * u, 9.1 * u, 12.8 * u), radius=int(0.8 * u), fill=white)
    return img


for name, fn in (('files', files), ('console', console), ('info', info)):
    im = fn().resize((16, 16), Image.LANCZOS)
    (OUT / f'{name}-icon-16.rgba').write_bytes(im.tobytes())
    im.save(OUT / f'{name}-icon-16.png')
print('files, console and info icons written')
