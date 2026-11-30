// sim_yule.cpp - the Yule Log card as the clock colours it (firetone.cpp), on frames of the real GIF.
// Input: out/yule_frames.rgb (64x32 RGB888 frames, written by yule_frames.py from src/tronbyt_assets.h).
// Output: out/45y_yule_<n>.ppm (day) and out/45y_yule_<n>_night.ppm (night palette).
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>
#include "firetone.h"
#include "palette.h"

static void dump(const std::string &name, const std::vector<uint16_t> &px) {
  FILE *f = fopen(("out/" + name + ".ppm").c_str(), "wb");
  fprintf(f, "P6 64 32 255\n");
  for (uint16_t c : px) {
    unsigned char b[3] = {(unsigned char)(((c >> 11) & 31) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63),
                          (unsigned char)((c & 31) * 255 / 31)};
    fwrite(b, 1, 3, f);
  }
  fclose(f);
}

int main() {
  FILE *f = fopen("out/yule_frames.rgb", "rb");
  if (!f) { printf("no out/yule_frames.rgb (run yule_frames.py)\n"); return 1; }
  std::vector<unsigned char> all;
  unsigned char buf[4096];
  size_t n;
  while ((n = fread(buf, 1, sizeof buf, f)) > 0) all.insert(all.end(), buf, buf + n);
  fclose(f);
  int frames = all.size() / (64 * 32 * 3);
  const int pick[] = {0, 40, 80, 120};
  for (int night = 0; night < 2; night++) {
    paletteSetNight(night ? 1.0f : 0.0f, true);
    fireToneInit();
    for (int k : pick) {
      if (k >= frames) continue;
      std::vector<uint16_t> px(64 * 32);
      for (int i = 0; i < 64 * 32; i++) {
        const unsigned char *p = &all[(k * 64 * 32 + i) * 3];
        uint16_t c565 = ((p[0] & 0xF8) << 8) | ((p[1] & 0xFC) << 3) | (p[2] >> 3);  // as AnimatedGIF hands it over
        px[i] = fireTone565(c565);
      }
      dump("45y_yule_" + std::to_string(k) + (night ? "_night" : ""), px);
    }
  }
  printf("yule: %d frames, 8 dumped\n", frames);
  return 0;
}
