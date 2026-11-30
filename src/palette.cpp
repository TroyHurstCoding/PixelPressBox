#include "palette.h"

#include <algorithm>

// lumConvTab_8bit from ESP32-HUB75-MatrixPanel-DMA src/cie_luts.h (the table the panel applies to each channel)
static const uint8_t CIE[256] = {
    0,   0,   0,   0,   0,   1,   1,   1,   1,   1,   1,   1,   1,   1,   2,   2,   2,   2,   2,   2,   2,   2,
    2,   3,   3,   3,   3,   3,   3,   3,   3,   4,   4,   4,   4,   4,   4,   5,   5,   5,   5,   5,   6,   6,
    6,   6,   6,   7,   7,   7,   7,   8,   8,   8,   8,   9,   9,   9,   10,  10,  10,  10,  11,  11,  11,  12,
    12,  12,  13,  13,  13,  14,  14,  15,  15,  15,  16,  16,  17,  17,  17,  18,  18,  19,  19,  20,  20,  21,
    21,  22,  22,  23,  23,  24,  24,  25,  25,  26,  26,  27,  28,  28,  29,  29,  30,  31,  31,  32,  32,  33,
    34,  34,  35,  36,  37,  37,  38,  39,  39,  40,  41,  42,  43,  43,  44,  45,  46,  47,  47,  48,  49,  50,
    51,  52,  53,  54,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,  64,  65,  66,  67,  68,  70,  71,  72,
    73,  74,  75,  76,  77,  79,  80,  81,  82,  83,  85,  86,  87,  88,  90,  91,  92,  94,  95,  96,  98,  99,
    100, 102, 103, 105, 106, 108, 109, 110, 112, 113, 115, 116, 118, 120, 121, 123, 124, 126, 128, 129, 131, 132,
    134, 136, 138, 139, 141, 143, 145, 146, 148, 150, 152, 154, 155, 157, 159, 161, 163, 165, 167, 169, 171, 173,
    175, 177, 179, 181, 183, 185, 187, 189, 191, 193, 196, 198, 200, 202, 204, 207, 209, 211, 214, 216, 218, 220,
    223, 225, 228, 230, 232, 235, 237, 240, 242, 245, 247, 250, 252, 255,
};

uint8_t ledCie(uint8_t v) { return CIE[v]; }

static inline int R(uint32_t c) { return (c >> 16) & 255; }
static inline int G(uint32_t c) { return (c >> 8) & 255; }
static inline int B(uint32_t c) { return c & 255; }
static inline uint32_t RGB(int r, int g, int b) {
  return ((uint32_t)std::min(255, std::max(0, r)) << 16) | ((uint32_t)std::min(255, std::max(0, g)) << 8) |
         (uint32_t)std::min(255, std::max(0, b));
}

int ledLuma(uint32_t c) { return (2126 * CIE[R(c)] + 7152 * CIE[G(c)] + 722 * CIE[B(c)] + 5000) / 10000; }
// x10 precision, for the floor test
static int luma10(int r, int g, int b) { return (2126 * CIE[r] + 7152 * CIE[g] + 722 * CIE[b]) / 1000; }

uint32_t mixRgb(uint32_t a, uint32_t b, float t) {
  if (t <= 0) return a;
  if (t >= 1) return b;
  return RGB(R(a) + (int)((R(b) - R(a)) * t), G(a) + (int)((G(b) - G(a)) * t), B(a) + (int)((B(b) - B(a)) * t));
}

static float palNight = 0;
static bool nightWarm = true;
// floor in luma x10 (CIE output scale 0-2550): day ~1.3% of full light (L* ~7 at brightness 160, clear of 565
// rounding), night ~5% (the panel runs at ~9% duty then: L* ~3.5, just readable in a dark room)
static const int FLOOR_DAY = 34, FLOOR_NIGHT = 125;
static int floor10 = FLOOR_DAY;

// small direct-mapped cache: games and animations ask for the same few colours thousands of times a frame
struct Slot {
  uint32_t in, out;
};
static Slot cache[256];
static bool cacheValid[256];

void paletteSetNight(float level, bool warm) {
  level = std::min(1.0f, std::max(0.0f, level));
  if (level == palNight && warm == nightWarm) return;
  palNight = level;
  nightWarm = warm;
  floor10 = FLOOR_DAY + (int)((FLOOR_NIGHT - FLOOR_DAY) * level);
  for (bool &v : cacheValid) v = false;
}
float paletteNight() { return palNight; }

#ifdef PIXELPRESSBOX_SIM
// desktop sims: PPB_NIGHT=1 renders every screen with the night palette (tools/desktop_build.sh night)
#include <cstdlib>
static struct SimNight {
  SimNight() {
    if (getenv("PPB_NIGHT")) paletteSetNight(1.0f, true);
  }
} simNight;
#endif

static uint32_t toneSlow(uint32_t c) {
  int r = R(c), g = G(c), b = B(c);
  if (!(r | g | b)) return 0;
  if (nightWarm && palNight > 0) {  // candle-ish: blue down a lot, green a little
    g = g * (1000 - (int)(180 * palNight)) / 1000;
    b = b * (1000 - (int)(550 * palNight)) / 1000;
  }
  if (luma10(r, g, b) < floor10) {
    // scale up, keeping the hue, until it is just visible (or a channel hits full)
    int m = std::max(r, std::max(g, b));
    if (m == 0) {  // warmth took out the only channel (pure blue at night): keep a dim version of it
      b = std::max(1, B(c) / 3);
      m = b;
    }
    int lo = m, hi = 255;  // binary search on the brightest channel's new value
    while (lo < hi) {
      int mid = (lo + hi) / 2;
      if (luma10(r * mid / m, g * mid / m, b * mid / m) >= floor10) hi = mid;
      else lo = mid + 1;
    }
    r = r * lo / m, g = g * lo / m, b = b * lo / m;
  }
  return RGB(r, g, b);
}

uint32_t ledTone(uint32_t c) {
  c &= 0xFFFFFF;
  uint8_t h = (uint8_t)((c ^ (c >> 8) ^ (c >> 16)) * 31);
  if (cacheValid[h] && cache[h].in == c) return cache[h].out;
  uint32_t out = toneSlow(c);
  cache[h] = {c, out};
  cacheValid[h] = true;
  return out;
}

uint32_t areaSafe(uint32_t c, int maxLuma) {
  int r = R(c), g = G(c), b = B(c);
  if (ledLuma(c) <= maxLuma) return c;
  int lo = 0, hi = 1000;  // scale factor in 1/1000ths: the largest one that stays under maxLuma
  while (lo < hi) {
    int mid = (lo + hi + 1) / 2;
    if (ledLuma(RGB(r * mid / 1000, g * mid / 1000, b * mid / 1000)) <= maxLuma) lo = mid;
    else hi = mid - 1;
  }
  return RGB(r * lo / 1000, g * lo / 1000, b * lo / 1000);
}
