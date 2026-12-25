// 24 kHz mono to any rate, windowed sinc.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

class Resampler {
  static constexpr int TAPS = 24, PHASES = 160;      // 160: exact for 48 kHz and 44.1 kHz (147/80)
  float table[PHASES][TAPS];
  float hist[TAPS * 2] = {};
  int at = 0;
  uint32_t phase = 0, step = 0, wrap = 1;
public:
  void begin(uint32_t rate) {
    step = 24000; wrap = rate;
    float cut = rate < 24000 ? rate / 24000.f : 1.f;
    for (int p = 0; p < PHASES; p++) {
      float sum = 0;
      for (int k = 0; k < TAPS; k++) {
        float t = k - (TAPS / 2 - 1) - float(p) / PHASES, x = float(M_PI) * t * cut * .97f;
        float w = .42f + .5f * cosf(float(M_PI) * t / (TAPS / 2)) + .08f * cosf(2 * float(M_PI) * t / (TAPS / 2));
        if (fabsf(t) >= TAPS / 2) w = 0;
        sum += table[p][k] = (fabsf(x) < 1e-6f ? 1 : sinf(x) / x) * w;
      }
      for (float &v : table[p]) v /= sum;
    }
    memset(hist, 0, sizeof hist);
    at = 0; phase = 0;
  }
  // pull() gives the next input sample.
  template <class Pull> int16_t next(Pull &&pull) {
    while (phase >= wrap) {
      phase -= wrap;
      hist[at] = hist[at + TAPS] = pull();
      if (++at == TAPS) at = 0;
    }
    const float *h = table[uint64_t(phase) * PHASES / wrap], *x = hist + at;
    phase += step;
    float s = 0;
    for (int k = 0; k < TAPS; k++) s += h[k] * x[k];
    return s > 32767 ? 32767 : s < -32768 ? -32768 : int16_t(lrintf(s));
  }
};
