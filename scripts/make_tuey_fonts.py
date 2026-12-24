#!/usr/bin/env python3
"""Generate assets/fonts/tuey-fonts.bin: TUEY 64's rich-text fonts.

Run by hand when the fonts or sizes change (needs Pillow with FreeType). The
generated file is committed and embedded in the kernel by arch/x86_64/logo.S,
so a normal build does not run this script.

Eleven families (see FAMILIES; the order is the family number stored in
documents, so only ever add to the end), each regular, bold, italic and bold
italic, at eight point sizes, ASCII 32..126, with 4-bit anti-aliased coverage
(16 levels, two pixels per byte, high nibble first, each row starting on a new
byte). Layout (little-endian), read by tuey::Fonts in include/tuey.hpp:

  0   "TUFN"
  4   u16 version=2, u16 faces=44, u16 sizes=8, u16 first=32, u16 count=95, u16 0
  16  u16 pixel size for each of the 8 sizes
  32  u32 offset of each face/size table, index = face*8 + size,
      face = family*4 + bold + 2*italic
  table: i16 ascent, i16 descent, i16 underline offset below baseline,
         i16 underline thickness, then 95 glyphs of 12 bytes:
         u16 advance in 1/64 px, i16 x offset, i16 y offset of the top row
         from the baseline (negative is above), u8 width, u8 height,
         u32 offset of height*((width+1)/2) coverage bytes
Licenses for every font are in assets/fonts/tuey/licenses/.
"""
from pathlib import Path
import struct, sys
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
FONTS = ROOT / 'assets/fonts/tuey'
FAMILIES = [   # file names: regular, bold, italic, bold italic
    ['DejaVuSans.ttf', 'DejaVuSans-Bold.ttf', 'DejaVuSans-Oblique.ttf', 'DejaVuSans-BoldOblique.ttf'],
    ['DejaVuSerif.ttf', 'DejaVuSerif-Bold.ttf', 'DejaVuSerif-Italic.ttf', 'DejaVuSerif-BoldItalic.ttf'],
    ['DejaVuSansMono.ttf', 'DejaVuSansMono-Bold.ttf', 'DejaVuSansMono-Oblique.ttf', 'DejaVuSansMono-BoldOblique.ttf'],
] + [[f'{stem}-{style}{ext}' for style in styles] for stem, styles, ext in [
    ('LiberationSans', ['Regular', 'Bold', 'Italic', 'BoldItalic'], '.ttf'),
    ('LiberationSerif', ['Regular', 'Bold', 'Italic', 'BoldItalic'], '.ttf'),
    ('Carlito', ['Regular', 'Bold', 'Italic', 'BoldItalic'], '.ttf'),
    ('Caladea', ['Regular', 'Bold', 'Italic', 'BoldItalic'], '.ttf'),
    ('Inter', ['Regular', 'Bold', 'Italic', 'BoldItalic'], '.otf'),
    ('FiraSans', ['Regular', 'Bold', 'Italic', 'BoldItalic'], '.ttf'),
    ('CrimsonText', ['Regular', 'Bold', 'Italic', 'BoldItalic'], '.ttf'),
    ('texgyrepagella', ['regular', 'bold', 'italic', 'bolditalic'], '.otf'),
]]
POINTS = [8, 10, 11, 12, 14, 18, 24, 36]          # must match tuey::point_sizes
PIXELS = [round(p * 4 / 3) for p in POINTS]       # 96 dots per inch
GAMMA = 0.75                                      # same stroke weight as tuey_font.hpp
lut = [round(15 * (v / 255) ** GAMMA) for v in range(256)]   # 8-bit coverage to 4-bit

tables, bitmaps = [], bytearray()
for family in FAMILIES:
    for name in family:
        for px in PIXELS:
            font = ImageFont.truetype(str(FONTS / name), px, layout_engine=ImageFont.Layout.BASIC)
            # Advances are measured unhinted (at a large size, scaled down) so text keeps
            # its true proportions; hinting would round each width to whole pixels.
            big = ImageFont.truetype(str(FONTS / name), 2048, layout_engine=ImageFont.Layout.BASIC)
            ascent, descent = font.getmetrics()
            # Never let a glyph reach past its line: some fonts draw brackets or accents
            # beyond their declared ascent and descent.
            for code in range(33, 127):
                l, t, r, bot = font.getbbox(chr(code), anchor='ls')
                ascent, descent = max(ascent, -t), max(descent, bot)
            head = struct.pack('<hhhh', ascent, descent, max(1, round(px * 0.09)), max(1, round(px * 0.06)))
            glyphs = []
            for code in range(32, 127):
                ch = chr(code)
                advance = round(big.getlength(ch) * px * 64 / 2048)
                l, t, r, b = font.getbbox(ch, anchor='ls')
                w, h = max(0, r - l), max(0, b - t)
                if code == 32 or not w or not h:
                    glyphs.append((advance, 0, 0, 0, 0, 0)); continue
                if w > 255 or h > 255: sys.exit(f'glyph too large: {name} {px} {ch!r}')
                im = Image.new('L', (w, h), 0)
                ImageDraw.Draw(im).text((-l, -t), ch, font=font, fill=255, anchor='ls')
                glyphs.append((advance, l, t, w, h, len(bitmaps)))
                levels = im.tobytes().translate(bytes(lut))
                for row in range(h):
                    line = levels[row * w:(row + 1) * w] + b'\0'
                    bitmaps.extend((line[i] << 4) | line[i + 1] for i in range(0, w, 2))
            tables.append((head, glyphs))

header_size = 32 + 4 * len(tables)
table_size = 8 + 95 * 12
bitmap_base = header_size + table_size * len(tables)
out = bytearray(b'TUFN' + struct.pack('<HHHHHH', 2, len(tables) // 8, 8, 32, 95, 0) + struct.pack('<8H', *PIXELS))
for i in range(len(tables)):
    out += struct.pack('<I', header_size + i * table_size)
for head, glyphs in tables:
    out += head
    for advance, x, y, w, h, off in glyphs:
        out += struct.pack('<HhhBBI', advance, x, y, w, h, bitmap_base + off if w else 0)
assert len(out) == bitmap_base
out += bitmaps
(ROOT / 'assets/fonts/tuey-fonts.bin').write_bytes(out)
print(f'wrote assets/fonts/tuey-fonts.bin: {len(out)} bytes, {len(tables)} face/size tables')
