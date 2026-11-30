#!/usr/bin/env python3
"""led_audit for the night pass: frames in ../simnight/out (night palette) at night brightness.
  python3 night_audit.py      (after: bash tools/desktop_build.sh night)"""
import glob, os
from PIL import Image
from ledmodel import NIGHT, lightness

here = os.path.dirname(os.path.abspath(__file__))
bad = tot = 0
for f in sorted(glob.glob(os.path.join(here, "..", "simnight", "out", "*.ppm"))):
    name = os.path.basename(f)
    if name.startswith("45y_") and "_night" not in name:
        continue  # sim_yule renders its own day + night versions; the day ones aren't night frames
    im = Image.open(f).convert("RGB")
    px = list(im.get_flattened_data() if hasattr(im, "get_flattened_data") else im.getdata())
    lit = [c for c in px if c != (0, 0, 0)]
    if not lit:
        continue
    tot += 1
    cache = {}
    faint = sum(1 for c in lit if cache.setdefault(c, lightness(c, NIGHT)) < 3.0) / len(lit)
    if faint > 0.25:
        bad += 1
        print(f"{os.path.basename(f)[:-4]:38} {faint:6.0%} faint at night")
print(f"{bad} of {tot} night frames flagged")
