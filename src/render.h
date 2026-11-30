// render.h - drawing on the 64x32 HUB75 panel.
#pragma once
#include <climits>
#include "playlist.h"
#include "model.h"

bool displayBegin();
void displaySetRotation(int r);   // 0 landscape, 1/3 portrait (32 wide x 64 tall), 2 upside down
int displayRotation();
void displaySetBrightness(uint8_t b);
void drawMessage(const String &l1, const String &l2 = "", uint32_t color = 0xFFFFFF);
void drawTapMenu(int sel, const char *const *items, int n);   // up to 4 rows, the chosen one in yellow
// one entry of a long list: title on top, the entry (drawn at x, for scrolling long names) in the middle, < 3/12 >
void drawPickMenu(const String &title, const String &label, int idx, int n, int x);
void drawGame(const Game &g, time_t now, bool altPhase);
void drawClock(time_t now, const String &sub, uint32_t subColor);
void drawYahoo(const Card &c, bool alt = false);  // alt: win probability instead of projection
void drawCelebrateFrame(const String &abbr, const String &text, uint32_t bg, uint32_t fg);
// fantasy scroller: draw one frame with text offset x
void drawScrollFrame(const String &title, uint32_t titleColor, const String &text, int x);

// ---- the panel's last frame (RGB565, w x h upright, w*h <= 2048) for the phone page's mirror; no = frame counter
bool displayFrame(uint16_t *out, int &w, int &h, uint32_t &no);
// blend the next frame in from the current one: 1 fade, 2 push from the right, 3 roll rows y0..y1 up
void displayTransitionNext(int kind, int y0 = 0, int y1 = 32);

// desk clock screens
// left = "" shows the date; otherwise e.g. "MTG 12M" in leftColor (desk.h clockLines picks it). busy = red frame.
// quiet (the night hours): the time alone, lower and centred.
void drawClockFace(time_t now, const Weather &w, const String &left, uint32_t leftColor, bool busy,
                   uint32_t dateColor = 0x7A7A7A, bool quiet = false);  // date tinted on holidays
void drawMeeting(const Card &c, int x, bool busy);       // x = subject scroll offset
void drawTodo(const Card &c, int item, int x);
void drawCountdown(const Card &c);
void drawMusic(const NowPlaying &np, uint32_t progressMs, int x);
void drawFocus(long remain, long total, bool onBreak, time_t now);
int textWidth(const String &s);
void displayTestPattern();
void drawFootball(const Game &g, time_t now, bool altPhase, int playX = INT32_MIN);  // NFL scoreboard; playX scrolls the last play
void drawBaseball(const Game &g, time_t now);                    // TV-style MLB scoreboard
void drawHoliday(const Card &c, int frame);                      // frame animates fireworks
void drawSunMoon(time_t now);
void drawProgress(time_t now);
void drawWeatherDetail(const Weather &w);
void drawUfc(const Card &c, time_t now, int x);                  // x = event name scroll offset
void drawStandings(const Card &c, bool showTitle);               // title flash, then up to 4 rows
void drawTextCard(const String &title, uint32_t titleColor, const String &right, uint32_t rightColor,
                  const std::vector<String> &lines, int offset);  // wrapped text scrolling up under a title
bool drawTetrisClock(time_t now, bool restart);                  // true while blocks are falling
void drawDigitalRain(int frame);                         // CFG.rainWord shows as negative space
void drawFireplace(int frame);
void displayBlit565(const uint16_t *px);                  // show a 64x32 RGB565 picture
void drawBouncer(int frame);
void drawSnake(int frame);
void drawBreakout(int frame);
void drawNixieClock(time_t now, int frame);
void drawBigClock(time_t now);
void drawWordClock(time_t now);                               // red, green, blue, 0.6 s each                          // pixels at size 1

uint32_t teamColor(const Team &t);
uint32_t teamAlt(const Team &t);
int luminance(uint32_t c);
String statusText(const Game &g, time_t now);
String fmtStart(time_t start, time_t now);
