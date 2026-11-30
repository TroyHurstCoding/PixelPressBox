// palette.h - colours chosen for the LED panel, and the one place every screen's colour passes through.
//
// The panel is not a monitor. The HUB75 library runs each channel through a CIE 1931 table (8-bit), so a channel
// under ~40/255 lights its LED for under 2% of the time: dark browns, dim greys and deep blues simply vanish, and
// at night brightness (25) the cut-off is higher still. Green is the eye's brightest channel by far, so green
// areas take over a screen. test/sim/ledmodel.py models this; test/sim/led_audit.py flags screens that fall foul.
//
// ledTone() is applied to every colour drawn through render.cpp's c565() (so every screen gets it):
//   - night: a warm shift (less blue, a little less green) while the clock is dimmed for the night
//   - floor: a colour too dark to show is scaled up, keeping its hue, until it is just visible
#pragma once
#include <stdint.h>

namespace pal {
// text, brightest to dimmest (TXT_LO is the dimmest grey that still reads at night brightness)
constexpr uint32_t TXT_HI = 0xFFFFFF, TXT_MID = 0xB4B4B4, TXT_LO = 0x7A7A7A;
constexpr uint32_t DIM = 0x303030;  // unlit segments, empty slots, guide lines
// accents tuned for LEDs: GREEN carries less green than a screen green would, so it doesn't glare
constexpr uint32_t GREEN = 0x38D070, RED = 0xFF3030, AMBER = 0xFFB020, YELLOW = 0xFFD040, ORANGE = 0xFF7A18,
                   BLUE = 0x3C8CFF, CYAN = 0x30D0E0, PURPLE = 0xA060FF, PINK = 0xFF60B0;
// browns read as brown only next to something brighter (flame, sky); darker than BROWN_DK they turn black
constexpr uint32_t BROWN = 0x9A4614, BROWN_DK = 0x6A2C0A;
// large filled areas (sky, grass, pipes) should stay at or under this luma (0-255, CIE weighted)
constexpr int AREA_LUMA = 70;
}  // namespace pal

// 0 = day, 1 = full night. Set from the night schedule (main.cpp) every few seconds.
void paletteSetNight(float level, bool warm);
float paletteNight();
// the colour as it should be sent to the panel (night warmth + visibility floor), 0xRRGGBB in and out
uint32_t ledTone(uint32_t rgb);
// a colour for a large filled area: same hue, but no brighter (CIE-weighted luma) than maxLuma
uint32_t areaSafe(uint32_t rgb, int maxLuma = pal::AREA_LUMA);
// light the LED actually gives for a channel value (the library's CIE table), 0-255
uint8_t ledCie(uint8_t v);
// CIE-weighted luma of what the panel shows for this colour, 0-255
int ledLuma(uint32_t rgb);
// a + (b - a) * t per channel, t 0..1
uint32_t mixRgb(uint32_t a, uint32_t b, float t);
