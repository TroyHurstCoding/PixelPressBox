// sound.h - speaker via the onboard ES8311 codec + NS4150 amp. Sound files live on the microSD card.
#pragma once
#include <Arduino.h>

bool soundBegin();                 // call after SD card is mounted
void soundLoop();                  // call often (feeds the audio decoder)
bool soundPlay(const String &name, const String &team = "");  // e.g. ("td", "LV")
bool soundBusy();
// a short synthesized game sound (games.h GameSfx). A more important sound playing isn't cut off by a lesser one,
// and the same sound isn't restarted while it plays (the Lander's engine).
bool soundPlaySfx(int sfx);
void soundSetVolume(uint8_t v);    // 0-21

// microphones (ES7210): a spectrum for the visualizer and a double-clap detector, only while asked for
bool micPresent();
void micUse(bool spectrum, bool claps);
int micBands(uint8_t *out, int n);  // 16 bands, low to high, 0-255
bool micTakeDoubleClap();
// sound level + sudden loud sounds (a bang, a shout), only while asked for; the clock's own sounds don't count
void micListen(bool on);
float micLevelDb();   // room level, approximate dB SPL (125 ms average; mic.meter_offset corrects it)
bool micTakeLoud();   // true once per loud sound
