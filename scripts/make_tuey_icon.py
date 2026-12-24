#!/usr/bin/env python3
"""Draw the Wordsmith icon (the word processor, formerly TUEY 64): assets/branding/tuey-icon-48.rgba and tuey-icon-16.rgba
(raw RGBA, row by row, embedded by arch/x86_64/logo.S), plus .png previews.

Run by hand when the icon changes (needs Pillow). An original design: a blue
rounded tile holding a white page with a folded corner, a bold serif "W", a few
lines of text and a pencil. Drawn at 8x size and scaled down for smooth edges.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'assets/branding'
SERIF_BOLD = ROOT / 'assets/fonts/tuey/DejaVuSerif-Bold.ttf'


def gradient_tile(size, radius, top, bottom):
    tile = Image.new('RGBA', (size, size))
    for y in range(size):
        t = y / (size - 1)
        tile.paste(tuple(round(a + (b - a) * t) for a, b in zip(top, bottom)) + (255,), (0, y, size, y + 1))
    mask = Image.new('L', (size, size), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size - 1, size - 1), radius, fill=255)
    tile.putalpha(mask)
    return tile


def draw(final, detailed):
    s = 8                      # supersampling factor
    n = final * s
    u = n / 48                 # design units: the 48 px icon
    img = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    img.alpha_composite(gradient_tile(n, round(10 * u), (79, 160, 199), (27, 78, 108)))
    # soft highlight along the top of the tile (drawn on its own layer so it blends)
    glow = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    ImageDraw.Draw(glow).rounded_rectangle((2 * u, 1.5 * u, n - 2 * u, 16 * u), round(8 * u), fill=(255, 255, 255, 34))
    img.alpha_composite(glow)
    # page with a shadow and a folded top-right corner
    if detailed:
        px0, py0, px1, py1, fold = 11 * u, 6 * u, 35 * u, 42 * u, 8 * u
    else:                      # the small icon: a wider page, no lines or pencil
        px0, py0, px1, py1, fold = 9 * u, 6 * u, 39 * u, 42 * u, 10 * u
    shadow = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    ImageDraw.Draw(shadow).polygon([(px0 + 1.5 * u, py0 + 2 * u), (px1 - fold + 1.5 * u, py0 + 2 * u),
                                    (px1 + 1.5 * u, py0 + fold + 2 * u), (px1 + 1.5 * u, py1 + 2 * u),
                                    (px0 + 1.5 * u, py1 + 2 * u)], fill=(8, 28, 40, 110))
    img.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(1.2 * u)))
    d = ImageDraw.Draw(img)
    d.polygon([(px0, py0), (px1 - fold, py0), (px1, py0 + fold), (px1, py1), (px0, py1)], fill=(252, 253, 255, 255))
    d.polygon([(px1 - fold, py0), (px1 - fold, py0 + fold), (px1, py0 + fold)], fill=(196, 214, 226, 255))
    # the letter W (for Wordsmith)
    font = ImageFont.truetype(str(SERIF_BOLD), round((13 if detailed else 21) * u))
    if detailed:
        d.text((px0 + 2 * u, py0 + 3.5 * u), 'W', font=font, fill=(27, 78, 108, 255))
    else:
        d.text(((px0 + px1) / 2, (py0 + py1) / 2 + 1 * u), 'W', font=font, fill=(27, 78, 108, 255), anchor='mm')
    if detailed:
        # lines of text
        for i, (x0, x1) in list(enumerate([(26, 31), (26, 30), (14, 31), (14, 29), (14, 31), (14, 24)]))[2:]:  # the W fills the top row
            y = (10.5 + i * 4.6 if i < 2 else 12 + i * 4.6) * u
            d.rounded_rectangle((x0 * u, y, x1 * u, y + 1.6 * u), round(0.8 * u), fill=(150, 176, 194, 255))
        # pencil, lying diagonally across the lower right corner
        pencil = Image.new('RGBA', (n, n), (0, 0, 0, 0))
        pd = ImageDraw.Draw(pencil)
        cx, cy, length, width = 33 * u, 35 * u, 26 * u, 6 * u
        x0 = cx - length / 2
        pd.rectangle((x0, cy - width / 2, x0 + 4 * u, cy + width / 2), fill=(232, 120, 132, 255))               # eraser
        pd.rectangle((x0 + 4 * u, cy - width / 2, x0 + 5.5 * u, cy + width / 2), fill=(190, 196, 204, 255))    # ferrule
        pd.rectangle((x0 + 5.5 * u, cy - width / 2, x0 + 20 * u, cy + width / 2), fill=(246, 190, 64, 255))   # body
        pd.rectangle((x0 + 5.5 * u, cy - width / 2, x0 + 20 * u, cy - width / 6), fill=(252, 214, 110, 255))  # highlight
        pd.polygon([(x0 + 20 * u, cy - width / 2), (x0 + length, cy), (x0 + 20 * u, cy + width / 2)], fill=(236, 204, 160, 255))
        pd.polygon([(x0 + 23.6 * u, cy - width * 0.2), (x0 + length, cy), (x0 + 23.6 * u, cy + width * 0.2)], fill=(52, 56, 64, 255))
        pencil = pencil.rotate(-40, resample=Image.BICUBIC, center=(cx, cy))
        shade = Image.new('RGBA', (n, n), (0, 0, 0, 0))
        shade.paste((8, 28, 40, 90), mask=pencil.getchannel('A').point(lambda a: a))
        img.alpha_composite(shade.filter(ImageFilter.GaussianBlur(1.0 * u)).transform((n, n), Image.AFFINE, (1, 0, -1.2 * u, 0, 1, -1.6 * u)))
        img.alpha_composite(pencil)
    return img.resize((final, final), Image.LANCZOS)


for size, detailed in ((48, True), (16, False)):
    icon = draw(size, detailed)
    (OUT / f'tuey-icon-{size}.rgba').write_bytes(icon.tobytes())
    icon.save(OUT / f'tuey-icon-{size}.png')
    print(f'wrote assets/branding/tuey-icon-{size}.rgba ({size}x{size} RGBA)')
