"""Fonts (VLW with four bits per pixel instead of eight) and the logo as C headers, and the pictures for the SD card.
Needs Inter in the font folder of this computer and the web repo next to this one, so the results are committed.
Run: uv run --no-project --with pillow --with fonttools --with brotli tools/assets.py"""
import os, struct, subprocess, sys, tempfile
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WEB = os.path.join(ROOT, '..', 'web', 'public')
SPONSOR = os.path.join(ROOT, '..', 'racing-club-starting-light', 'sdcard', 'sponsor')
OUT = os.path.join(ROOT, 'firmware', 'race-display', 'src')
CARD = os.path.join(ROOT, 'sdcard', 'sponsor')
SCREEN = (320, 240)
# Drawn for the whole screen, so nothing has to be added.
OWN = {'sponsor_grand_garage.png': os.path.join(ROOT, 'tools', 'grand_garage.png')}
LIB = os.path.expanduser('~/Library/Fonts')
if not os.path.exists(os.path.join(LIB, 'Inter-VariableFont_opsz,wght.ttf')):
    LIB = '/Library/Fonts'

LATIN = [c for c in list(range(0x21, 0x7F)) + list(range(0xA1, 0x180)) if c != 0xAD]
ASCII = list(range(0x21, 0x7F))
# LovyanGFX searches the glyphs, so they must be sorted.
only = lambda text: sorted({ord(c) for c in text if c != ' '})
DIGITS = only('0123456789,:+-.')
# LovyanGFX unpacks a whole glyph onto the stack, and the main loop of the board has 8 KB for everything.
GLYPH_MAX = 4096
tmp = tempfile.mkdtemp()


def chivo(weight):
    path = os.path.join(tmp, f'chivo-{weight}.ttf')
    font = TTFont(os.path.join(WEB, 'fonts', f'chivo-mono-v9-latin-{weight}.woff2'))
    font.flavor = None
    font.save(path)
    return path, None


def inter(weight, italic=False):
    name = 'Inter-Italic-VariableFont_opsz,wght.ttf' if italic else 'Inter-VariableFont_opsz,wght.ttf'
    return os.path.join(LIB, name), weight


def pack(values):
    levels = [round(v / 17) for v in values] + [0] * (len(values) % 2)
    return bytes(levels[i] << 4 | levels[i + 1] for i in range(0, len(levels), 2))


def vlw(source, size, chars):
    path, weight = source
    cmap = TTFont(path).getBestCmap()
    font = ImageFont.truetype(path, size)
    if weight:
        axes = font.get_variation_axes()
        font.set_variation_by_axes(
            [weight if a['maximum'] >= 900 else max(a['minimum'], min(a['maximum'], size)) for a in axes])
    ascent, descent = font.getmetrics()
    head, bits, count = b'', b'', 0
    for c in chars:
        if c not in cmap:
            continue
        mask, (ox, oy) = font.getmask2(chr(c), mode='L', anchor='ls')
        w, h = mask.size
        if w * h > GLYPH_MAX:
            raise SystemExit(f'{chr(c)!r} at {size} px takes {w * h} bytes of the stack, see digits()')
        head += struct.pack('>7i', c, h, w, round(font.getlength(chr(c))), -oy, ox, 0)
        bits += bytes(mask)
        count += 1
    return struct.pack('>6i', count, 11, size, 0, ascent, descent) + head + pack(bits)


def digits(source, size):
    """0 to 9 in cells of one size, for the firmware to draw without the library."""
    font = ImageFont.truetype(source[0], size)
    glyphs = [font.getmask2(c, mode='L', anchor='ls') for c in '0123456789']
    w = glyphs[0][0].size[0]
    assert w % 2 == 0 and all(mask.size[0] == w and ox == 0 for mask, (ox, _) in glyphs)
    top = min(oy for _, (_, oy) in glyphs)
    h = max(mask.size[1] + oy for mask, (_, oy) in glyphs) - top
    return w, h, b''.join(pack((bytes(w * (oy - top)) + bytes(mask)).ljust(w * h, b'\0')) for mask, (_, oy) in glyphs)


def array(name, data):
    return f'alignas(4) static const uint8_t {name}[] PROGMEM = {{{",".join(map(str, data))}}};\n'


HEAD = '#pragma once\n#include <stdint.h>\n#ifndef PROGMEM\n#define PROGMEM\n#endif\n'


def fonts():
    bold, regular = chivo('700'), chivo('regular')
    sets = {
        'title18': (inter(700, True), 18, only('RENNEN ERGEBNIS AUFSTELLUNG STARTAUFSTELLUNG LOS! FRÜHSTART GELBE ROTE FLAGGE')),
        'info18': (bold, 18, LATIN),
        'pos20': (bold, 20, DIGITS),
        'name20': (inter(700), 20, LATIN),
        'gap17': (regular, 17, ASCII),
        'label22': (inter(600), 22, only('Runde Training Update Im Ziel auf Platz 0123456789/:·')),
        'label15': (inter(600), 15, LATIN),
        'time34': (bold, 34, ASCII),
        'time50': (bold, 50, DIGITS),
        'time60': (bold, 60, DIGITS),
        'time72': (bold, 72, DIGITS),
        'time92': (bold, 92, DIGITS),
    }
    total = 0
    with open(os.path.join(OUT, 'fonts.h'), 'w') as f:
        f.write(HEAD)
        for name, (source, size, chars) in sets.items():
            data = vlw(source, size, chars)
            f.write(array('font_' + name, data))
            total += len(data)
        w, h, data = digits(bold, 130)
        f.write(f'#define PLACE_W {w}\n#define PLACE_H {h}\n')
        f.write(array('digits_place', data))
        total += len(data)
    print('fonts', total)


def logo():
    with open(os.path.join(OUT, 'logo.h'), 'w') as f:
        f.write(HEAD)
        for name, width in (('landscape', 272), ('portrait', 208)):
            png = os.path.join(tmp, name + '.png')
            subprocess.run(['rsvg-convert', '-w', str(width * 4), os.path.join(WEB, 'logo.svg'), '-o', png], check=True)
            alpha = Image.open(png).convert('RGBA').getchannel('A')
            alpha = alpha.resize((width, round(width * alpha.height / alpha.width)), Image.Resampling.LANCZOS)
            packed = pack(alpha.tobytes())
            f.write(f'#define LOGO_{name.upper()}_W {width}\n#define LOGO_{name.upper()}_H {alpha.height}\n')
            f.write(array('logo_' + name, packed))
            print('logo', name, alpha.size, len(packed))


def edge(picture, y):
    """The color of a row, None if it has more than one."""
    row = sorted(picture.crop((0, y, picture.width, y + 1)).get_flattened_data())
    color = row[len(row) // 2]
    strays = sum(max(abs(a - b) for a, b in zip(pixel, color)) > 24 for pixel in row)
    return color if strays < len(row) / 50 else None


def fill(picture, name):
    """Continues the picture above and below, so that it covers the whole screen."""
    space = (SCREEN[1] - picture.height) // 2
    last = picture.height - 1
    above, below = edge(picture, 1), edge(picture, last - 1)
    full = Image.new('RGB', SCREEN, below)
    if above:
        full.paste(above, (0, 0, SCREEN[0], space))
    elif name == 'sponsor_michelin.png':
        yellow, blue = picture.getpixel((2, 2)), picture.getpixel((SCREEN[0] - 3, 2))
        border = lambda y: next(x for x in range(SCREEN[0]) if picture.getpixel((x, y))[2] > 110)
        low, high = border(40), border(2)
        at = lambda y: high + (low - high) * (y - 2) / 38
        full.paste(blue, (0, 0, SCREEN[0], space))
        ImageDraw.Draw(full).polygon([(0, 0), (at(-space), 0), (at(0), space), (0, space)], fill=yellow)
    full.paste(picture, (0, space))
    return full


def card():
    os.makedirs(CARD, exist_ok=True)
    for name in sorted(os.listdir(SPONSOR)):
        if name.endswith('.png'):
            picture = Image.open(os.path.join(SPONSOR, name)).convert('RGB').transpose(Image.Transpose.ROTATE_270)
            picture = Image.open(OWN[name]).convert('RGB') if name in OWN else fill(picture, name)
            picture.save(os.path.join(CARD, name[:-4] + '.jpg'), quality=92, subsampling=0, optimize=True)
    print('card', len(os.listdir(CARD)))


fonts()
logo()
card()
