#!/usr/bin/env python3
"""Flag sim frames that will look wrong on the LED panel (see ledmodel.py for the panel model).

  python3 led_audit.py ['out/*.ppm'] [--all]

Per frame, at day brightness (160); night_audit.py checks the night-palette frames at night brightness (25):
  FAINT  lit pixels whose light is below what reads on the panel (L* < 5): details that disappear, like dark
         browns and dim greys
  GREEN  saturated green covers more than 10% of the frame and gives more than 20% of its light: green is the
         LEDs' brightest channel, so green areas take over the screen (green text alone doesn't count)
Screens that are green by design (terminal, digital rain...) are listed in THEMED and not flagged for green.
  GLARE  more than 45% of the frame is bright (L* > 60): large bright areas that drown out the subject
A frame is listed when one of these passes its limit; --all lists every frame with its numbers.
"""
import glob, os, sys
from PIL import Image
from ledmodel import DAY, NIGHT, lightness

FAINT_DAY, FAINT_NIGHT = 5.0, 3.0  # the firmware floor (palette.cpp) lands at ~6-7 by day; 565 rounding costs ~1
FAINT_SHARE = 0.06  # of the lit pixels
# green on purpose: a green-phosphor terminal, Matrix rain, the snake, sound meters (green = safe level), and green
# that means something (stock up, clear roads, winning, land on the map)
THEMED = ("33_digital_rain", "36_rain_hidden_word", "39_snake", "A3_term", "A6_term", "9H_visualizer", "9H2_noise",
          "9E_fantasy_totals", "D4_stock", "D7_drive_clear", "55_iss", "78_game_SIMON")  # Simon: the lit pad flashes


def audit(path):
    im = Image.open(path).convert("RGB")
    px = list(im.get_flattened_data() if hasattr(im, 'get_flattened_data') else im.getdata())
    n = len(px)
    cache = {}

    def L(c, b):
        k = (c, b)
        if k not in cache:
            cache[k] = lightness(c, b)
        return cache[k]

    lit = [c for c in px if c != (0, 0, 0)]
    if not lit:
        return None
    faint_d = sum(1 for c in lit if L(c, DAY) < FAINT_DAY) / len(lit)
    faint_n = sum(1 for c in lit if L(c, NIGHT) < FAINT_NIGHT) / len(lit)
    total = sum(L(c, DAY) for c in px) or 1
    greens = [c for c in px if c[1] - max(c[0], c[2]) > 40 and L(c, DAY) > 25]  # dim greens (a meadow) are fine
    green = sum(L(c, DAY) for c in greens) / total
    green_area = len(greens) / n
    glare = sum(1 for c in px if L(c, DAY) > 60) / n
    flags = []
    if faint_d > FAINT_SHARE:
        flags.append("FAINT")
    if green > 0.20 and green_area > 0.10 and not any(os.path.basename(path).startswith(t) for t in THEMED):
        flags.append("GREEN")
    if glare > 0.45:
        flags.append("GLARE")
    return dict(faint_d=faint_d, faint_n=faint_n, green=green, glare=glare, flags=flags)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    show_all = "--all" in sys.argv
    here = os.path.dirname(os.path.abspath(__file__))
    files = sorted(glob.glob(args[0] if args else os.path.join(here, "out", "*.ppm")))
    flagged = 0
    print(f"{'frame':38} {'faint day':>9} {'night':>6} {'green':>6} {'glare':>6}  flags")
    for f in files:
        r = audit(f)
        if not r or (not r["flags"] and not show_all):
            continue
        flagged += bool(r["flags"])
        print(f"{os.path.basename(f)[:-4]:38} {r['faint_d']:9.0%} {r['faint_n']:6.0%} {r['green']:6.0%} {r['glare']:6.0%}  "
              + " ".join(r["flags"]))
    print(f"{flagged} of {len(files)} frames flagged")


if __name__ == "__main__":
    main()
