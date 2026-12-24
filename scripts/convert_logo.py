#!/usr/bin/env python3
from pathlib import Path
from PIL import Image, ImageDraw
root=Path(__file__).resolve().parents[1]
im=Image.open(root/'assets/branding/MOKI64-official-logo.png').convert('RGB')
im.thumbnail((640,480),Image.Resampling.LANCZOS)
w,h=im.size
buf=bytearray()
for r,g,b in im.getdata():
 v=((r>>3)<<11)|((g>>2)<<5)|(b>>3)
 buf.extend((v&255,v>>8))
(root/'assets/branding/mokie-splash.rgb565').write_bytes(buf)
(root/'kernel/logo_dimensions.h').write_text(f'#pragma once\n#define MOKIE_LOGO_WIDTH {w}\n#define MOKIE_LOGO_HEIGHT {h}\n')

# Match 85% of the former 341-pixel desktop logo at the default mode,
# rounded to an exact 3:2 rectangle. This also fits the smallest desktop.
source = Image.open(root / 'assets/branding/MOKI64-official-logo.png').convert('RGB')
desktop = source.resize((291, 194), Image.Resampling.LANCZOS)
branding = root / 'assets/branding'
(branding / 'mokie-desktop.rgb').write_bytes(desktop.tobytes())

# Trace Moki's head on the official art in half-resolution coordinates.
# The mask excludes the mountains, lettering, and white background.
outline = [
    (243, 5), (269, 5), (297, 16), (324, 35), (347, 57), (354, 79),
    (387, 85), (412, 93), (428, 78), (460, 64), (488, 57), (519, 58),
    (544, 70), (548, 81), (538, 94), (506, 107), (498, 137), (488, 157),
    (465, 184), (461, 210), (455, 231), (463, 249), (454, 272),
    (440, 294), (418, 308), (386, 319), (353, 321), (325, 314),
    (295, 298), (272, 278), (249, 251), (243, 231), (249, 208),
    (248, 184), (258, 159), (266, 143), (250, 129), (242, 109),
    (238, 87), (250, 73), (249, 47), (232, 31), (231, 17),
]
mask = Image.new('L', source.size)
ImageDraw.Draw(mask).polygon([(x * 2, y * 2) for x, y in outline], fill=255)
head = source.convert('RGBA')
head.putalpha(mask)
head = head.crop(mask.getbbox())
head.thumbnail((26, 26), Image.Resampling.LANCZOS)
(branding / 'moki-menu.rgba').write_bytes(head.tobytes())

with (root / 'kernel/logo_dimensions.h').open('a') as dimensions:
    for prefix, asset in [('MOKIE_DESKTOP_LOGO', desktop), ('MOKIE_MENU_ICON', head)]:
        dimensions.write(f'#define {prefix}_WIDTH {asset.width}\n')
        dimensions.write(f'#define {prefix}_HEIGHT {asset.height}\n')
