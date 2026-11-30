#!/usr/bin/env python3
"""What a sim frame looks like on the real panel (shared by make_preview.py, sheet.py and led_audit.py).

The sim writes the colours the firmware asked for. The panel shows something else:
  1. RGB565: red and blue keep 5 bits, green 6 (the sim already stores this).
  2. The HUB75 library's CIE 1931 table (8-bit, lumConvTab_8bit) turns each channel into LED on-time.
     Anything under ~40/255 comes out under 5/255: very faint.
  3. Brightness = the share of each row's clock window the LEDs are switched on: (56 * b) // 255 of 56 clocks
     (64 px row minus 2 x 4 latch-blanking clocks at the default 8 MHz). At night brightness 25 that is 5/56 (9%).
The result is linear light. For a preview on a normal (sRGB) screen it is encoded back with the sRGB curve, with
full brightness 255 = screen white.
"""
from PIL import Image

DAY, NIGHT = 160, 25  # the clock's default brightness and night brightness

# lumConvTab_8bit from the library's src/cie_luts.h (input 0-255 -> output 0-255)
CIE = [
    0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 4,
    4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 7, 7, 7, 7, 8, 8, 8, 8, 9, 9, 9, 10, 10, 10, 10, 11, 11,
    11, 12, 12, 12, 13, 13, 13, 14, 14, 15, 15, 15, 16, 16, 17, 17, 17, 18, 18, 19, 19, 20, 20, 21, 21, 22, 22, 23,
    23, 24, 24, 25, 25, 26, 26, 27, 28, 28, 29, 29, 30, 31, 31, 32, 32, 33, 34, 34, 35, 36, 37, 37, 38, 39, 39, 40,
    41, 42, 43, 43, 44, 45, 46, 47, 47, 48, 49, 50, 51, 52, 53, 54, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65,
    66, 67, 68, 70, 71, 72, 73, 74, 75, 76, 77, 79, 80, 81, 82, 83, 85, 86, 87, 88, 90, 91, 92, 94, 95, 96, 98, 99,
    100, 102, 103, 105, 106, 108, 109, 110, 112, 113, 115, 116, 118, 120, 121, 123, 124, 126, 128, 129, 131, 132,
    134, 136, 138, 139, 141, 143, 145, 146, 148, 150, 152, 154, 155, 157, 159, 161, 163, 165, 167, 169, 171, 173,
    175, 177, 179, 181, 183, 185, 187, 189, 191, 193, 196, 198, 200, 202, 204, 207, 209, 211, 214, 216, 218, 220,
    223, 225, 228, 230, 232, 235, 237, 240, 242, 245, 247, 250, 252, 255,
]
assert len(CIE) == 256

ROW_CLOCKS = 56


def duty(brightness):
    a = ROW_CLOCKS * brightness // 255
    if brightness > 0 and a == 0:
        a = 1
    return a / ROW_CLOCKS


def q565(c):
    r, g, b = c
    r5, g6, b5 = r >> 3, g >> 2, b >> 3
    return (r5 << 3 | r5 >> 2, g6 << 2 | g6 >> 4, b5 << 3 | b5 >> 2)


def light(c, brightness):
    """linear light per channel, 0..1 (1 = LED fully on all the time)"""
    d = duty(brightness)
    return tuple(CIE[v] / 255 * d for v in q565(c))


def srgb(x):
    x = max(0.0, min(1.0, x))
    return 12.92 * x if x <= 0.0031308 else 1.055 * x ** (1 / 2.4) - 0.055


def lightness(c, brightness):
    """CIE L* (0..100) of what the eye gets from this LED; green counts most, blue least"""
    r, g, b = light(c, brightness)
    y = 0.2126 * r + 0.7152 * g + 0.0722 * b
    return 903.3 * y if y <= 0.008856 else 116 * y ** (1 / 3) - 16


def panel_color(c, brightness):
    """sRGB colour to show on a monitor for this LED"""
    return tuple(int(round(srgb(v) * 255)) for v in light(c, brightness))


def panel_image(im, brightness):
    """a whole frame as the panel would show it"""
    im = im.convert("RGB")
    lut = {}
    out = Image.new("RGB", im.size)
    src, dst = im.load(), out.load()
    for y in range(im.size[1]):
        for x in range(im.size[0]):
            c = src[x, y]
            if c not in lut:
                lut[c] = panel_color(c, brightness)
            dst[x, y] = lut[c]
    return out
