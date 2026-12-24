#!/usr/bin/env python3
"""Rasterize at the console's final cell size; never stretch a small bitmap."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
root = Path(__file__).resolve().parents[1]
font = ImageFont.truetype(str(root/'assets/fonts/DejaVuSansMono.ttf'), 16)
assert font.getlength('M') <= 10
rows = []
for c in range(128):
    im = Image.new('1', (10, 20))
    ImageDraw.Draw(im).text((0, 0), chr(c) if c >= 32 else ' ', font=font, fill=1)
    rows.append([sum(1 << (9-x) for x in range(10) if im.getpixel((x,y))) for y in range(20)])
(root/'include/console_font.hpp').write_text(
    '// DejaVu Sans Mono, directly rasterized monochrome at 16 px in 10x20 cells.\n'
    '// See assets/fonts/LICENSE.txt. No runtime scaling.\n#pragma once\n'
    'constexpr unsigned short console_font[128][20]={\n' +
    ',\n'.join('{'+','.join(map(str,row))+'}' for row in rows) + '\n};\n')
