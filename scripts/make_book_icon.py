#!/usr/bin/env python3
"""Draw the Bookkeeper icon: assets/branding/book-icon-48.rgba and book-icon-16.rgba
(raw RGBA, embedded by arch/x86_64/logo.S), plus .png previews.

Run by hand when the icon changes (needs Pillow). An original design: a green
rounded tile holding a ledger sheet (a header row and grid lines) with a small
bar chart in front. Drawn at 8x size and scaled down for smooth edges.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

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
    img = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    img.alpha_composite(tile(n, round(10 * u), (86, 178, 112), (28, 104, 64)))
    glow = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    ImageDraw.Draw(glow).rounded_rectangle((2 * u, 1.5 * u, n - 2 * u, 16 * u), round(8 * u), fill=(255, 255, 255, 34))
    img.alpha_composite(glow)
    # the sheet, with a soft shadow
    x0, y0, x1, y1 = (8 * u, 8 * u, 40 * u, 38 * u) if detailed else (7 * u, 8 * u, 41 * u, 40 * u)
    shadow = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rectangle((x0 + 1.5 * u, y0 + 2 * u, x1 + 1.5 * u, y1 + 2 * u), fill=(8, 40, 20, 110))
    img.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(1.2 * u)))
    d = ImageDraw.Draw(img)
    d.rectangle((x0, y0, x1, y1), fill=(252, 254, 252, 255))
    head = 7 * u if detailed else 9 * u
    d.rectangle((x0, y0, x1, y0 + head), fill=(38, 120, 74, 255))                    # header row
    grid = (176, 200, 184, 255)
    cols = [x0 + (x1 - x0) * k / 3 for k in (1, 2)] if detailed else [x0 + (x1 - x0) / 2]
    rows = [y0 + head + (y1 - y0 - head) * k / 4 for k in (1, 2, 3)] if detailed else [y0 + head + (y1 - y0 - head) / 2]
    lw = max(1, round(0.9 * u))
    for x in cols: d.line((x, y0 + head, x, y1), fill=grid, width=lw)
    for y in rows: d.line((x0, y, x1, y), fill=grid, width=lw)
    if detailed:
        # a little bar chart in front, bottom right
        cx0, cy1 = 25 * u, 43 * u
        bars = [(0, 9, (242, 142, 43)), (5, 15, (78, 121, 167)), (10, 21, (225, 87, 89))]
        plate = Image.new('RGBA', (n, n), (0, 0, 0, 0))
        pd = ImageDraw.Draw(plate)
        pd.rounded_rectangle((cx0 - 2 * u, cy1 - 24 * u, cx0 + 17 * u, cy1 + 1.5 * u), round(2 * u), fill=(255, 255, 255, 235))
        img.alpha_composite(plate)
        d = ImageDraw.Draw(img)
        for off, h, col in bars:
            d.rectangle((cx0 + off * u, cy1 - h * u, cx0 + (off + 4) * u, cy1), fill=col + (255,))
        d.line((cx0 - 1 * u, cy1, cx0 + 16 * u, cy1), fill=(60, 70, 80, 255), width=max(1, round(1 * u)))
    return img.resize((final, final), Image.LANCZOS)


for size, detailed in ((48, True), (16, False)):
    icon = draw(size, detailed)
    (OUT / f'book-icon-{size}.rgba').write_bytes(icon.tobytes())
    icon.save(OUT / f'book-icon-{size}.png')
    print(f'wrote assets/branding/book-icon-{size}.rgba ({size}x{size} RGBA)')
