// firetone.h - recolouring for the Yule Log video (images.cpp), kept apart so the desktop sim can run it.
//
// The footage is dark: the back wall is RGB ~15-35 red, the logs grey-brown ~50/40/35, only the flames are bright.
// On the LEDs (palette.h) all of that is below what shows, so the old brightness-only fire palette left a few
// flames floating in black. Each pixel is now sorted by brightness and saturation:
//   flame  (bright)                   -> fire ramp: ember orange > orange > yellow > pale core
//   log    (dull, low saturation)     -> brown ramp (dark brown > brown > tan), lit edges blend toward flame
//   glow   (dark, saturated red)      -> deep ember red, kept above the panel's floor so the hearth glows
#pragma once
#include <stdint.h>

void fireToneInit();                    // builds the 128 KB lookup in PSRAM (again only if the night level changed)
uint16_t fireTone565(uint16_t rgb565);  // one pixel of the GIF (RGB565) -> the colour to show (RGB565)
uint32_t fireToneRgb(uint32_t rgb);     // the same on 0xRRGGBB, for tests
