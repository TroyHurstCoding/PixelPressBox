#include "firetone.h"

#include <algorithm>
#include <cstdlib>

#include "palette.h"
#ifndef PIXELPRESSBOX_SIM
#include <esp32-hal-psram.h>
#endif

static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// a ramp of (position 0-255, 0xRRGGBB) stops, linearly interpolated
struct Stop {
  int at;
  uint32_t c;
};
static uint32_t ramp(const Stop *s, int n, int v) {
  if (v <= s[0].at) return s[0].c;
  for (int i = 1; i < n; i++)
    if (v <= s[i].at) return mixRgb(s[i - 1].c, s[i].c, (float)(v - s[i - 1].at) / (s[i].at - s[i - 1].at));
  return s[n - 1].c;
}

// hearth glow -> flames. The first stops sit above the LED floor (palette.h) so the dark wall reads as red glow;
// the top stays orange-yellow (a white-hot core everywhere read as pale yellow on the panel).
static const Stop FIRE[] = {{0, 0x000000}, {10, 0x3A0A00}, {45, 0x701800}, {90, 0xB83600}, {135, 0xF05A0C},
                            {175, 0xFF8418}, {210, 0xFFAA2C}, {240, 0xFFCC58}, {255, 0xFFE098}};
// logs: dark brown shadow side -> brown -> lit tan
static const Stop LOG[] = {{0, 0x000000}, {6, 0x40180A}, {30, pal::BROWN_DK}, {55, pal::BROWN}, {100, 0xBC6A30},
                           {150, 0xDC9048}};

uint32_t fireToneRgb(uint32_t c) {
  int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
  int mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b));
  if (mx < 6) return 0;  // true black stays black (letterbox, gaps)
  int lum = (r * 3 + g * 6 + b) / 10;
  // the footage is underexposed: stretch it (lum 6..190 -> 0..255) before choosing a colour
  int v = clampi((lum - 6) * 255 / 184, 0, 255);
  uint32_t fire = ramp(FIRE, sizeof FIRE / sizeof FIRE[0], v);
  // how much of a log this pixel is. Logs are dull (low saturation) or, in shadow, purplish (blue >= green);
  // the back wall and embers are a saturated orange-red (green > blue). Bright pixels are flame either way.
  int sat = (mx - mn) * 255 / mx;
  float dull = clampi((200 - sat) * 255 / 90, 0, 255) / 255.0f;
  float purple = clampi((b - g + 2) * 255 / 6, 0, 255) / 255.0f;
  float logW = std::max(dull, purple) * (clampi((170 - v) * 255 / 70, 0, 255) / 255.0f);
  if (logW <= 0) return fire;
  uint32_t wood = ramp(LOG, sizeof LOG / sizeof LOG[0], v);
  return mixRgb(fire, wood, logW);
}

static uint16_t *lut = nullptr;  // RGB565 in -> RGB565 out
static float lutNight = -1;      // the night level the lookup was built for

void fireToneInit() {
  if (lut && lutNight == paletteNight()) return;
  if (!lut) {
#ifdef PIXELPRESSBOX_SIM
    lut = (uint16_t *)malloc(65536 * 2);
#else
    lut = (uint16_t *)ps_malloc(65536 * 2);
#endif
  }
  if (!lut) return;
  lutNight = paletteNight();
  for (uint32_t i = 0; i < 65536; i++) {
    uint32_t r = (i >> 11) & 31, g = (i >> 5) & 63, b = i & 31;
    uint32_t c = fireToneRgb(((r * 255 / 31) << 16) | ((g * 255 / 63) << 8) | (b * 255 / 31));
    c = ledTone(c);  // same night warmth + floor as every other screen (the lookup is rebuilt when night changes)
    lut[i] = (uint16_t)((((c >> 16) & 0xF8) << 8) | (((c >> 8) & 0xFC) << 3) | ((c & 255) >> 3));
  }
}

uint16_t fireTone565(uint16_t c) {
  if (lut) return lut[c];
  uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  uint32_t o = ledTone(fireToneRgb(((r * 255 / 31) << 16) | ((g * 255 / 63) << 8) | (b * 255 / 31)));
  return (uint16_t)((((o >> 16) & 0xF8) << 8) | (((o >> 8) & 0xFC) << 3) | ((o & 255) >> 3));
}
