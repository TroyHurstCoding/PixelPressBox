#!/usr/bin/env python3
"""LED-look contact sheet of some sim frames, as the panel shows them (ledmodel.py).

  python3 sheet.py 'out/A*.ppm' /path/to/sheet.png [--raw] [--night] [--both]

--raw: the colours as drawn (no panel model). --night: at night brightness. --both: day and night side by side.
"""
import glob, sys
from PIL import Image, ImageDraw
from ledmodel import DAY, NIGHT, panel_image

S = 8
args = [a for a in sys.argv[1:] if not a.startswith("--")]
raw, night, both = "--raw" in sys.argv, "--night" in sys.argv, "--both" in sys.argv
files = sorted(glob.glob(args[0]))
levels = [None] if raw else [DAY, NIGHT] if both else [NIGHT] if night else [DAY]


def tile(im, label):
    w, h = im.size
    s = S if w >= h else S // 2
    t = Image.new("RGB", (64 * S, 32 * S + 14), (12, 12, 12))
    d = ImageDraw.Draw(t)
    ox = (64 * S - w * s) // 2
    src = im.load()
    for y in range(h):
        for x in range(w):
            c = src[x, y]
            d.ellipse([ox + x * s + 1, y * s + 1, ox + x * s + s - 2, y * s + s - 2], fill=c if sum(c) else (24, 24, 24))
    d.text((4, 32 * S + 1), label, fill=(200, 200, 200))
    return t


tiles = []
for f in files:
    im = Image.open(f).convert("RGB")
    name = f.split("/")[-1]
    for b in levels:
        tiles.append(tile(im if b is None else panel_image(im, b), name + ("" if b is None else f"  @{b}")))
cols = 2 if both else 3
rows = (len(tiles) + cols - 1) // cols
sheet = Image.new("RGB", (cols * (64 * S + 8), max(1, rows) * (32 * S + 22)), (0, 0, 0))
for i, t in enumerate(tiles):
    sheet.paste(t, ((i % cols) * (64 * S + 8), (i // cols) * (32 * S + 22)))
sheet.save(args[1])
print(len(files), "frames ->", args[1])
