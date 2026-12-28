"""Puts a few of the drawn screens onto the picture for the README: readme.py <folder> <out>"""
import os, sys
from PIL import Image, ImageDraw

folder, out = sys.argv[1:3]
WIDTH, EDGE = 1008, 2
ROWS = [
    ['l-03-start', 'l-06-race', 'l-12-training-best'],
    ['p-01-lobby', 'p-09-yellow', 'p-10-ended', 'p-16-idle-logo-best'],
]
rows = [[Image.open(os.path.join(folder, name + '.ppm')) for name in row] for row in ROWS]
sheet = Image.new('RGBA', (WIDTH + 2 * EDGE, 240 + 24 + 320 + 2 * EDGE))
draw = ImageDraw.Draw(sheet)
y = EDGE
for row in rows:
    gap = (WIDTH - sum(i.width for i in row)) // (len(row) - 1)
    x = EDGE
    for i in row:
        draw.rectangle((x - EDGE, y - EDGE, x + i.width + EDGE - 1, y + i.height + EDGE - 1), fill=(110, 118, 129))
        sheet.paste(i, (x, y))
        x += i.width + gap
    y += row[0].height + 24
sheet.save(out, optimize=True)
