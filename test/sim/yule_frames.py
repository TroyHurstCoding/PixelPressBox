#!/usr/bin/env python3
"""Pull the Yule Log GIF out of src/tronbyt_assets.h and write its frames as raw RGB for sim_yule.cpp."""
import io, os, re
from PIL import Image
here = os.path.dirname(os.path.abspath(__file__))
s = open(os.path.join(here, "..", "..", "src", "tronbyt_assets.h")).read()
i = s.index("YULE_GIF[")
body = s[s.index("{", i) + 1 : s.index("};", i)]
gif = bytes(int(x, 0) for x in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", body))
im = Image.open(io.BytesIO(gif))
os.makedirs(os.path.join(here, "out"), exist_ok=True)
with open(os.path.join(here, "out", "yule_frames.rgb"), "wb") as f:
    for k in range(im.n_frames):
        im.seek(k)
        f.write(im.convert("RGB").tobytes())
print("yule_frames:", im.n_frames, "frames")
