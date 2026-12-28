"""Puts the drawn screens onto one picture: sheet.py <folder> <out>"""
import glob, os, sys
from PIL import Image

folder, out = sys.argv[1:3]
rows = [sorted(glob.glob(os.path.join(folder, kind + '-*.ppm'))) for kind in 'lp']
columns = 6
lines = -(-len(rows[0]) // columns)
sheet = Image.new('RGB', (columns * 328 + 8, lines * (248 + 328) + 8), (90, 90, 90))
for kind, paths in enumerate(rows):
    for i, path in enumerate(paths):
        sheet.paste(Image.open(path), (i % columns * 328 + 8, i // columns * 576 + 8 + kind * 248))
sheet.save(out)
