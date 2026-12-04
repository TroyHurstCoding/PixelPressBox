// sound.cpp - plays short .wav / .mp3 clips from the SD card through the ES8311 codec.
//
// A small player instead of ESP32-audioI2S: that library carried AAC, FLAC, Opus, Vorbis and web-radio
// decoders (about 1 MB of flash) for clips that are only ever WAV or MP3. Output is always 48 kHz
// 16-bit stereo, which is what the codec is clocked for (see es8311.cpp), so any source rate is
// resampled here with linear interpolation.
#include "sound.h"
#include <ESP_I2S.h>
#include <SD.h>
#include <Wire.h>
#include <algorithm>
#include <cmath>
#include "es8311.h"
#include "model.h"
#include "board.h"

#define MINIMP3_ONLY_MP3
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

static const uint32_t OUT_RATE = 48000;
static const int IN_FRAMES = MINIMP3_MAX_SAMPLES_PER_FRAME / 2;  // 1152 stereo frames per block
static const int OUT_FRAMES = IN_FRAMES * OUT_RATE / 8000 + 4;   // enough for an 8 kHz source
static const size_t MP3_BUF = 16 * 1024;

static I2SClass i2s;
static ES8311 codec;
static bool ready = false;
static QueueHandle_t requests = nullptr;     // one pending path; a new request replaces the clip playing
static volatile bool playing = false;
static volatile int32_t gain = 0;            // Q15, from the 0-21 volume

static int16_t *inBuf = nullptr;             // decoded source, interleaved stereo
static int16_t *outBuf = nullptr;            // resampled 48 kHz stereo
static uint8_t *mp3Buf = nullptr;
static mp3dec_t *mp3 = nullptr;

struct Path { char s[96]; };

static bool interrupted() { return uxQueueMessagesWaiting(requests) > 0; }

// ---- resampler: streams stereo blocks at any rate out to the I2S port at 48 kHz
// Each clip fades in over its first 2 ms and out over 2 ms after its last sample (or when a new clip cuts it
// off): a clip that starts or stops mid-wave otherwise clicks.
static const int FADE = 96;  // frames at 48 kHz = 2 ms
struct Resampler {
  uint32_t step = 1 << 16, pos = 0;
  int16_t prevL = 0, prevR = 0;
  int32_t lastL = 0, lastR = 0;  // last samples sent, for the fade-out
  int fadeIn = 0;
  void reset(uint32_t rate) {
    step = (uint32_t)(((uint64_t)rate << 16) / OUT_RATE);
    pos = 0;
    prevL = prevR = 0;
  }
  void start(uint32_t rate) {  // a new clip (reset() alone is also used when an MP3 changes rate mid-stream)
    reset(rate);
    fadeIn = 0;
  }
  void tail() {  // ramp whatever was last sent down to silence
    for (int i = 0; i < FADE; i++) {
      outBuf[2 * i] = (int16_t)(lastL * (FADE - 1 - i) / FADE);
      outBuf[2 * i + 1] = (int16_t)(lastR * (FADE - 1 - i) / FADE);
    }
    i2s.write((const uint8_t *)outBuf, FADE * 4);
    lastL = lastR = 0;
  }
  // frame index 0 is the last frame of the previous block, 1..n are this block's frames
  void push(const int16_t *in, int n) {
    if (n <= 0) return;
    int32_t g = gain;
    int out = 0;
    while ((pos >> 16) < (uint32_t)n) {
      int i = pos >> 16;
      int32_t f = pos & 0xFFFF;
      int32_t aL = i ? in[2 * (i - 1)] : prevL, aR = i ? in[2 * (i - 1) + 1] : prevR;
      int32_t l = aL + (((in[2 * i] - aL) * f) >> 16);
      int32_t r = aR + (((in[2 * i + 1] - aR) * f) >> 16);
      l = (l * g) >> 15;
      r = (r * g) >> 15;
      if (fadeIn < FADE) {
        l = l * fadeIn / FADE;
        r = r * fadeIn / FADE;
        fadeIn++;
      }
      outBuf[2 * out] = (int16_t)l;
      outBuf[2 * out + 1] = (int16_t)r;
      lastL = l, lastR = r;
      out++;
      pos += step;
    }
    pos -= (uint32_t)n << 16;
    prevL = in[2 * (n - 1)];
    prevR = in[2 * (n - 1) + 1];
    i2s.write((const uint8_t *)outBuf, out * 4);  // blocks on the DMA queue, so the task sleeps here
  }
};
static Resampler rs;

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t le16(const uint8_t *p) { return p[0] | p[1] << 8; }

static void playWav(File &f) {
  uint8_t h[12];
  if (f.read(h, 12) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return;
  uint16_t fmt = 0, ch = 0, bits = 0;
  uint32_t rate = 0, left = 0;
  for (;;) {  // walk the chunks to "fmt " and "data"
    uint8_t c[8];
    if (f.read(c, 8) != 8) return;
    uint32_t len = le32(c + 4);
    if (!memcmp(c, "fmt ", 4)) {
      uint8_t b[16];
      if (len < 16 || f.read(b, 16) != 16) return;
      fmt = le16(b), ch = le16(b + 2), rate = le32(b + 4), bits = le16(b + 14);
      f.seek(f.position() + len - 16 + (len & 1));
    } else if (!memcmp(c, "data", 4)) {
      left = len;
      break;
    } else {
      f.seek(f.position() + len + (len & 1));
    }
  }
  if (fmt != 1 || (ch != 1 && ch != 2) || (bits != 8 && bits != 16) || rate < 8000) {
    Serial.printf("[sound] unsupported wav (fmt %u, %u ch, %u bit)\n", fmt, ch, bits);
    return;
  }
  rs.start(rate);
  const int bytesPerFrame = ch * bits / 8;
  uint8_t *raw = (uint8_t *)outBuf;  // outBuf is free until push(), and bigger than a block of input
  while (left && !interrupted()) {
    int frames = std::min<uint32_t>(IN_FRAMES, left / bytesPerFrame);
    if (!frames) break;
    int got = f.read(raw, frames * bytesPerFrame) / bytesPerFrame;
    if (got <= 0) break;
    left -= got * bytesPerFrame;
    for (int i = 0; i < got; i++) {  // to signed 16-bit stereo
      int16_t l, r;
      if (bits == 16) {
        l = (int16_t)le16(raw + i * bytesPerFrame);
        r = ch == 2 ? (int16_t)le16(raw + i * bytesPerFrame + 2) : l;
      } else {
        l = (int16_t)((raw[i * ch] - 128) << 8);
        r = ch == 2 ? (int16_t)((raw[i * ch + 1] - 128) << 8) : l;
      }
      inBuf[2 * i] = l;
      inBuf[2 * i + 1] = r;
    }
    rs.push(inBuf, got);
  }
}

static void playMp3(File &f) {
  // skip an ID3v2 tag (it can hold cover art far larger than the read buffer)
  uint8_t id3[10];
  if (f.read(id3, 10) == 10 && !memcmp(id3, "ID3", 3))
    f.seek(10 + ((id3[6] & 0x7F) << 21 | (id3[7] & 0x7F) << 14 | (id3[8] & 0x7F) << 7 | (id3[9] & 0x7F)) +
           ((id3[5] & 0x10) ? 10 : 0));
  else
    f.seek(0);
  mp3dec_init(mp3);
  rs.start(OUT_RATE);
  size_t have = 0;
  uint32_t rate = 0;
  bool eof = false;
  while (!interrupted()) {
    if (!eof && have < MP3_BUF) {
      int n = f.read(mp3Buf + have, MP3_BUF - have);
      if (n <= 0) eof = true;
      else have += n;
    }
    if (!have) break;
    mp3dec_frame_info_t info;
    int samples = mp3dec_decode_frame(mp3, mp3Buf, have, inBuf, &info);
    if (!info.frame_bytes) break;  // nothing decodable left
    have -= info.frame_bytes;
    memmove(mp3Buf, mp3Buf + info.frame_bytes, have);
    if (!samples) continue;
    if ((uint32_t)info.hz != rate) rs.reset(rate = info.hz);
    if (info.channels == 1)  // widen mono in place, back to front
      for (int i = samples - 1; i >= 0; i--) inBuf[2 * i] = inBuf[2 * i + 1] = inBuf[i];
    rs.push(inBuf, samples);
  }
}

// ---------------------------------------------------------------- microphones (ES7210, I2C 0x40)
// The ES7210 shares the speaker's I2S clocks, so it is set to plain 16-bit I2S (mics 1 and 2 as left/right)
// instead of the 4-slot TDM of Seengreat's demo. One task reads it and keeps a 16-band spectrum for the
// visualizer, listens for two claps, measures the room's sound level and notices sudden loud sounds.
static const uint8_t ES7210 = 0x40;
static bool micFound = false;
static volatile bool wantSpectrum = false, wantClaps = false, wantLevel = false;
static volatile bool doubleClap = false, loudSound = false;
static volatile float levelDbfs = -100;  // 125 ms ("fast") average, dB below full scale
static uint8_t bandsOut[16];
static uint32_t lastPlayEnd = 0;

static bool esWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(ES7210);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

static bool micInit() {
  Wire.beginTransmission(ES7210);
  if (Wire.endTransmission() != 0) return false;
  bool ok = true;
  ok &= esWrite(0x00, 0xFF);  // reset
  delay(20);
  ok &= esWrite(0x00, 0x32);
  delay(20);
  ok &= esWrite(0x09, 0x30);  // power-up timing
  ok &= esWrite(0x0A, 0x30);
  ok &= esWrite(0x23, 0x2A);  // ADC digital paths + high-pass filter
  ok &= esWrite(0x22, 0x0A);
  ok &= esWrite(0x21, 0x2A);
  ok &= esWrite(0x20, 0x0A);
  ok &= esWrite(0x11, 0x60);  // 16-bit, standard I2S
  ok &= esWrite(0x12, 0x00);  // no TDM
  ok &= esWrite(0x40, 0xC3);  // analog power, VMID
  ok &= esWrite(0x41, 0x70);  // mic bias
  ok &= esWrite(0x42, 0x70);
  for (uint8_t r = 0x43; r <= 0x46; r++) ok &= esWrite(r, CFG.micGain);
  for (uint8_t r = 0x47; r <= 0x4A; r++) ok &= esWrite(r, 0x08);  // PGA on
  ok &= esWrite(0x07, 0x20);  // 48 kHz from MCLK = 256 fs
  ok &= esWrite(0x02, 0xC1);
  ok &= esWrite(0x04, 0x01);
  ok &= esWrite(0x05, 0x00);
  ok &= esWrite(0x06, 0x04);
  ok &= esWrite(0x4B, 0x0F);
  ok &= esWrite(0x4C, 0x0F);
  for (uint8_t r = 0x1B; r <= 0x1E; r++) ok &= esWrite(r, 0xBF);  // 0 dB digital volume
  ok &= esWrite(0x00, 0x71);
  delay(20);
  ok &= esWrite(0x00, 0x41);
  return ok;
}

// in-place radix-2 FFT
static void fft(float *re, float *im, int n) {
  for (int i = 1, j = 0; i < n; i++) {
    int bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(re[i], re[j]), std::swap(im[i], im[j]);
  }
  for (int len = 2; len <= n; len <<= 1) {
    float a = -2 * PI / len, wr = cosf(a), wi = sinf(a);
    for (int i = 0; i < n; i += len) {
      float cr = 1, ci = 0;
      for (int k = 0; k < len / 2; k++) {
        float ur = re[i + k], ui = im[i + k];
        float vr = re[i + k + len / 2] * cr - im[i + k + len / 2] * ci;
        float vi = re[i + k + len / 2] * ci + im[i + k + len / 2] * cr;
        re[i + k] = ur + vr, im[i + k] = ui + vi;
        re[i + k + len / 2] = ur - vr, im[i + k + len / 2] = ui - vi;
        float t = cr * wr - ci * wi;
        ci = cr * wi + ci * wr;
        cr = t;
      }
    }
  }
}

static void micTask(void *) {
  const int N = 512, BLOCK = 480;  // FFT size; 10 ms blocks for the clap detector
  int16_t *raw = (int16_t *)ps_malloc(BLOCK * 2 * sizeof(int16_t));
  float *re = (float *)ps_malloc(N * sizeof(float)), *im = (float *)ps_malloc(N * sizeof(float));
  float *hist = (float *)ps_malloc(N * sizeof(float)), *win = (float *)ps_malloc(N * sizeof(float));
  if (!raw || !re || !im || !hist || !win) vTaskDelete(nullptr);
  for (int i = 0; i < N; i++) win[i] = 0.5f - 0.5f * cosf(2 * PI * i / (N - 1));  // Hann
  memset(hist, 0, N * sizeof(float));
  float floorRms = 200, peakDb = 60, smooth[16] = {0};
  uint32_t onsetAt = 0, firstClap = 0;
  float onsetRms = 0;
  float power = 0, bgDb = -60;  // fast-weighted power; slow background level for the loud-sound detector
  uint32_t lastLoud = 0;
  int edges[17];
  for (int i = 0; i <= 16; i++) edges[i] = std::max(2, (int)lroundf(150 * powf(12000.0f / 150, i / 16.0f) / (48000.0f / N)));
  for (;;) {
    size_t got = i2s.readBytes((char *)raw, BLOCK * 4);
    int frames = got / 4;
    if (frames <= 0) {
      vTaskDelay(10);
      continue;
    }
    if (!wantSpectrum && !wantClaps && !wantLevel) continue;  // keep draining so the input never backs up
    // mono, level
    float sum2 = 0, peak = 0;
    memmove(hist, hist + frames, (N - frames) * sizeof(float));
    for (int i = 0; i < frames; i++) {
      float v = (raw[2 * i] + raw[2 * i + 1]) * 0.5f;
      hist[N - frames + i] = v;
      sum2 += v * v;
      peak = std::max(peak, fabsf(v));
    }
    float rms = sqrtf(sum2 / frames);
    uint32_t now = millis();
    if (wantLevel) {
      const float a = 0.923f;  // exp(-10 ms / 125 ms)
      power = power * a + rms * rms * (1 - a);
      levelDbfs = 10 * log10f(power / (32768.0f * 32768.0f) + 1e-10f);
      float blockDb = 20 * log10f(rms / 32768.0f + 1e-5f);
      bool ours = playing || now - lastPlayEnd < 800;  // our own speaker doesn't count
      // a bang, a shout, a dropped pan: 18 dB over the room's usual level, at least normal-voice loud
      if (!ours && blockDb > bgDb + 18 && blockDb > -45 && now - lastLoud > 2500) loudSound = true, lastLoud = now;
      if (!ours) bgDb += (std::min(blockDb, bgDb + 10) - bgDb) * (blockDb < bgDb ? 0.02f : 0.004f);
    }
    if (wantClaps) {
      bool quiet = !playing && now - lastPlayEnd > 800;  // our own speaker doesn't count
      if (onsetAt && now - onsetAt >= 60) {  // a clap dies away fast; a voice or music doesn't
        if (rms < onsetRms * 0.35f) {
          if (firstClap && onsetAt - firstClap > 150 && onsetAt - firstClap < 700) doubleClap = true, firstClap = 0;
          else firstClap = onsetAt;
        }
        onsetAt = 0;
      } else if (!onsetAt && quiet && peak > 6000 && rms > floorRms * 6) {
        onsetAt = now, onsetRms = rms;
      }
      if (firstClap && now - firstClap > 800) firstClap = 0;
      if (!onsetAt) floorRms = floorRms * 0.98f + std::min(rms, floorRms * 3) * 0.02f;
    }
    if (wantSpectrum) {
      for (int i = 0; i < N; i++) re[i] = hist[i] * win[i], im[i] = 0;
      fft(re, im, N);
      float top = 0, db[16];
      for (int b = 0; b < 16; b++) {
        float m = 0;
        for (int k = edges[b]; k < std::max(edges[b] + 1, edges[b + 1]); k++) m = std::max(m, re[k] * re[k] + im[k] * im[k]);
        db[b] = 10 * log10f(m + 1);
        top = std::max(top, db[b]);
      }
      peakDb = std::max(top, peakDb * 0.997f + top * 0.003f);  // slow automatic gain
      for (int b = 0; b < 16; b++) {
        float v = std::max(0.0f, std::min(1.0f, (db[b] - (peakDb - 42)) / 42));
        smooth[b] = v > smooth[b] ? v : smooth[b] * 0.85f + v * 0.15f;
        bandsOut[b] = (uint8_t)(smooth[b] * 255);
      }
    }
  }
}

bool micPresent() { return micFound; }
void micUse(bool spectrum, bool claps) {
  wantSpectrum = spectrum;
  wantClaps = claps;
}
void micListen(bool on) {
  if (on && !wantLevel) loudSound = false, levelDbfs = -100;
  wantLevel = on;
}
float micLevelDb() {
  // ES7210 full scale is about 131 dB SPL with the PGA at 0 dB (typical -38 dBV/Pa mic); each PGA step is 3 dB
  return levelDbfs + 131 - (CFG.micGain & 0x0F) * 3 + CFG.micCal;
}
bool micTakeLoud() {
  bool l = loudSound;
  loudSound = false;
  return l;
}
int micBands(uint8_t *out, int n) {
  n = std::min(n, 16);
  memcpy(out, bandsOut, n);
  return n;
}
bool micTakeDoubleClap() {
  bool c = doubleClap;
  doubleClap = false;
  return c;
}

// ---- game sounds: a tiny chip-style synth (square / triangle / noise sweeps), rendered at 22.05 kHz
struct Seg {
  uint8_t wave;     // 0 square, 1 triangle, 2 noise
  uint16_t f0, f1;  // start / end frequency (Hz); noise: how often it changes value
  uint16_t ms;
  uint8_t vol;      // 0-100
  bool decay;       // fade out over the segment (a pluck) instead of holding
};
struct Sfx {
  uint8_t prio, n;
  Seg seg[6];
};
static const Sfx SFX[] = {
    /* NONE   */ {0, 0, {}},
    /* TICK   */ {1, 1, {{0, 1800, 1800, 14, 22, true}}},
    /* START  */ {2, 2, {{0, 660, 660, 70, 30, false}, {0, 990, 990, 110, 30, true}}},
    /* POINT  */ {2, 2, {{0, 988, 988, 55, 30, false}, {0, 1319, 1319, 130, 30, true}}},
    /* BIG    */ {4, 4, {{0, 523, 523, 70, 30, false}, {0, 659, 659, 70, 30, false}, {0, 784, 784, 70, 30, false},
                         {0, 1047, 1047, 200, 30, true}}},
    /* BOUNCE */ {2, 1, {{1, 520, 480, 40, 55, true}}},
    /* BRICK  */ {2, 2, {{0, 880, 880, 35, 28, true}, {2, 6000, 3000, 30, 18, true}}},
    /* HIT    */ {3, 1, {{0, 330, 110, 240, 35, false}}},
    /* CRASH  */ {5, 2, {{2, 4000, 300, 420, 45, true}, {0, 110, 55, 260, 25, true}}},
    /* THRUST */ {1, 1, {{2, 700, 500, 150, 30, false}}},
    /* DROP   */ {2, 1, {{0, 220, 70, 80, 35, true}}},
    /* SIMON0 */ {2, 1, {{1, 262, 262, 280, 70, true}}},
    /* SIMON1 */ {2, 1, {{1, 330, 330, 280, 70, true}}},
    /* SIMON2 */ {2, 1, {{1, 392, 392, 280, 70, true}}},
    /* SIMON3 */ {2, 1, {{1, 523, 523, 280, 70, true}}},
    /* WRONG  */ {3, 1, {{0, 110, 100, 350, 35, false}}},
    /* GO     */ {2, 1, {{0, 1047, 1047, 90, 30, true}}},
    /* BEST   */ {5, 6, {{0, 523, 523, 90, 30, false}, {0, 659, 659, 90, 30, false}, {0, 784, 784, 90, 30, false},
                         {0, 1047, 1047, 90, 30, false}, {0, 784, 784, 90, 30, false}, {0, 1047, 1047, 320, 30, true}}},
};
static const int SFX_N = sizeof(SFX) / sizeof(SFX[0]);
static volatile int curSfx = 0, curPrio = 0;  // what's playing (sfx id, priority); 0 = nothing / an SD clip

static void playSynth(int id) {
  const uint32_t SR = 22050;
  rs.start(SR);
  uint32_t lfsr = 0xACE1u, phase = 0;
  int16_t held = 0;
  uint32_t holdAcc = 0;
  const Sfx &x = SFX[id];
  for (int k = 0; k < x.n; k++) {
    const Seg &g = x.seg[k];
    int total = (int)(SR * g.ms / 1000), done = 0;
    while (done < total) {
      if (interrupted()) return;
      int n = std::min(256, total - done);
      for (int i = 0; i < n; i++) {
        int j = done + i;
        float f = g.f0 + (float)(g.f1 - g.f0) * j / total;
        float env = g.decay ? 1.0f - (float)j / total : (j > total - 220 ? (total - j) / 220.0f : 1.0f);
        if (j < 66) env *= j / 66.0f;  // 3 ms attack
        int32_t amp = (int32_t)(g.vol * 327.67f * env);
        int16_t v;
        phase += (uint32_t)(f * 4294967296.0f / SR);
        if (g.wave == 0) v = (phase >> 31) ? amp : -amp;
        else if (g.wave == 1) {
          int32_t tri = (int32_t)(phase >> 16);  // 0..65535
          tri = tri < 32768 ? tri * 2 - 32768 : (65535 - tri) * 2 - 32768;
          v = (int16_t)(tri * amp / 32768);
        } else {
          holdAcc += (uint32_t)(f * 65536.0f / SR);
          if (holdAcc >= 65536) {
            holdAcc &= 0xFFFF;
            lfsr = (lfsr >> 1) ^ (-(int32_t)(lfsr & 1) & 0xB400u);
            held = (lfsr & 1) ? 1 : -1;
          }
          v = held * amp;
        }
        inBuf[2 * i] = inBuf[2 * i + 1] = v;
      }
      rs.push(inBuf, n);
      done += n;
    }
  }
}

// The speaker amp is switched off after 5 s without sound (it draws power and hisses faintly while on) and back on
// just before the next clip. The I2S output is silent by then (every clip ends with a fade to 0), so the switch
// doesn't click.
static bool ampOn = true;
static void setAmp(bool on) {
  if (on == ampOn) return;
  ampOn = on;
  digitalWrite(AMP_EN, on ? HIGH : LOW);
  if (on) {  // let the amp settle on silence before the clip starts
    memset(outBuf, 0, FADE * 4);
    for (int i = 0; i < 4; i++) i2s.write((const uint8_t *)outBuf, FADE * 4);  // ~8 ms
  }
}

static void audioTask(void *) {
  Path p;
  for (;;) {
    // sleeps until there is something to play (waking once after 5 s to switch the amp off)
    if (xQueueReceive(requests, &p, ampOn ? pdMS_TO_TICKS(5000) : portMAX_DELAY) != pdTRUE) {
      setAmp(false);
      continue;
    }
    setAmp(true);
    if (p.s[0] == '#') {  // "#7": a synthesized game sound
      playSynth(atoi(p.s + 1));
      rs.tail();
      lastPlayEnd = millis();
      curSfx = curPrio = 0;
      playing = uxQueueMessagesWaiting(requests) > 0;
      continue;
    }
    File f = SD.open(p.s);
    if (!f) {
      Serial.printf("[sound] couldn't open %s\n", p.s);
      playing = uxQueueMessagesWaiting(requests) > 0;
      continue;
    }
    String s = p.s;
    s.toLowerCase();
    if (s.endsWith(".mp3")) playMp3(f);
    else playWav(f);
    rs.tail();
    f.close();
    lastPlayEnd = millis();
    playing = uxQueueMessagesWaiting(requests) > 0;
  }
}

bool soundBegin() {
  // audio chips' power is switched by the PCA9557 (done in expanderBegin), the amp by AMP_EN
  pinMode(AMP_EN, OUTPUT);
  digitalWrite(AMP_EN, HIGH);
  delay(20);
  if (!codec.begin(I2C_SDA, I2C_SCL, 400000)) {
    Serial.println("[sound] ES8311 codec not found");
    return false;
  }
  // The codec's own volume at 0 dB (register 0x32 = 0xBF; this library maps 75 -> 0xBF). setVolume(100) is 0xFF =
  // +32 dB, which made even volume 3 of 21 near full scale and clipped. The 0-21 setting scales below this.
  codec.setVolume(75);
  codec.setBitsPerSample(16);
  micFound = micInit();  // the codec's begin() started the I2C bus
  Serial.printf("[sound] microphones %s\n", micFound ? "found" : "not found");
  i2s.setPins(I2S_BCLK, I2S_LRCK, I2S_DOUT, micFound ? I2S_DIN : -1, I2S_MCLK);
  if (!i2s.begin(I2S_MODE_STD, OUT_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    Serial.println("[sound] I2S start failed");
    return false;
  }
  inBuf = (int16_t *)ps_malloc(MINIMP3_MAX_SAMPLES_PER_FRAME * 2 * sizeof(int16_t));
  outBuf = (int16_t *)ps_malloc(OUT_FRAMES * 2 * sizeof(int16_t));
  mp3Buf = (uint8_t *)ps_malloc(MP3_BUF);
  mp3 = (mp3dec_t *)ps_malloc(sizeof(mp3dec_t));
  if (!inBuf || !outBuf || !mp3Buf || !mp3) {
    Serial.println("[sound] out of memory");
    return false;
  }
  soundSetVolume(CFG.volume);
  requests = xQueueCreate(1, sizeof(Path));
  // minimp3 keeps a ~16 KB scratch area on the stack while decoding a frame
  xTaskCreatePinnedToCore(audioTask, "audio", 24 * 1024, nullptr, 2, nullptr, 1);
  if (micFound) xTaskCreatePinnedToCore(micTask, "mic", 4096, nullptr, 1, nullptr, 0);
  ready = true;
  Serial.println("[sound] ready");
  return true;
}

void soundLoop() {}  // playback is serviced by audioTask

bool soundBusy() { return ready && playing; }

void soundSetVolume(uint8_t v) {
  if (v > 21) v = 21;
  gain = (int32_t)v * v * 32767 / (21 * 21);  // square curve, like the old library's default
}

static String findFile(const String &base) {
  for (const char *ext : {".mp3", ".wav"}) {
    String p = "/sounds/" + base + ext;
    if (SD.exists(p)) return p;
  }
  return "";
}

bool soundPlaySfx(int id) {
  if (!ready || !CFG.soundOn || !CFG.gameSounds || id <= 0 || id >= SFX_N) return false;
  if (playing && (curSfx == id || curPrio > SFX[id].prio)) return false;
  Path p;
  snprintf(p.s, sizeof p.s, "#%d", id);
  curSfx = id, curPrio = SFX[id].prio;
  playing = true;
  xQueueOverwrite(requests, &p);
  return true;
}

bool soundPlay(const String &name, const String &team) {
  if (!ready || !CFG.soundOn) return false;
  if (playing && (name == "flap" || name == "xp")) return false;  // a click never cuts off a horn or a chime
  // team-specific sound wins: /sounds/LV_td.mp3, then /sounds/td.mp3
  String path = team.length() ? findFile(team + "_" + name) : "";
  if (!path.length()) path = findFile(name);
  if (!path.length() || path.length() >= sizeof(Path::s)) return false;
  Path p;
  strcpy(p.s, path.c_str());
  curSfx = 0, curPrio = 3;  // a clip (horn, chime) outranks game blips
  playing = true;
  xQueueOverwrite(requests, &p);  // the clip playing stops at its next block and this one starts
  return true;
}
