#include "loudness.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float FS = 24000, CEILING = 0.97f;          // -0.26 dBFS leaves room for resampling
constexpr float TARGET = 0.6f;                        // follower level aimed at; about -11 dBFS RMS
constexpr float KNEE = 0.55f;
constexpr float MAX_GAIN = 5.0f;                      // 14 dB; keeps breath noise in place
const float ATTACK = 1 - expf(-1 / (FS * .004f)), RELEASE = 1 - expf(-1 / (FS * .080f));
const float LIMIT_RELEASE = 1 - expf(-1 / (FS * .040f));
// Butterworth high-pass, 150 Hz
struct HighPass {
  float b0, b1, b2, a1, a2;
  HighPass() {
    float w = 2 * float(M_PI) * 150 / FS, c = cosf(w), al = sinf(w) / sqrtf(2.f), a0 = 1 + al;
    b0 = b2 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
  }
};
const HighPass hp;
}

void Loudness::reset() { *this = Loudness(); }

void Loudness::process(const int16_t *in, int16_t *out, size_t n) {
  if (fresh) { std::fill(need, need + LOOKAHEAD, 1.f); std::fill(box, box + LOOKAHEAD, 1.f); fresh = false; }
  for (size_t i = 0; i < n; i++) {
    float x = in[i] / 32768.f;
    float y = hp.b0 * x + hp.b1 * x1 + hp.b2 * x2 - hp.a1 * y1 - hp.a2 * y2;
    x2 = x1; x1 = x; y2 = y1; y1 = y;

    float p = y * y;
    level += (p - level) * (p > level ? ATTACK : RELEASE);
    float gain = std::min(MAX_GAIN, TARGET / sqrtf(level + 1e-9f));
    y *= std::max(1.f, gain);
    // Speech peaks are 10 dB above its RMS: round them off, so that the limiter does not
    // pull everything down for them. Linear up to KNEE.
    float a = fabsf(y);
    if (a > KNEE) y = copysignf(KNEE + (CEILING - KNEE) * tanhf((a - KNEE) / (CEILING - KNEE)), y);

    // The gain each sample needs, held over the window (minimum), then averaged over the
    // window: it has arrived at the minimum by the time the sample leaves the delay line.
    float delayed = line[pos];
    line[pos] = y;
    need[pos] = std::min(1.f, CEILING / std::max(fabsf(y), 1e-6f));
    float lowest = *std::min_element(need, need + LOOKAHEAD);
    smooth = lowest < smooth ? lowest : smooth + (lowest - smooth) * LIMIT_RELEASE;
    sum += smooth - box[pos];
    box[pos] = smooth;
    if (++pos == LOOKAHEAD) { pos = 0; sum = 0; for (float b : box) sum += b; }   // no drift
    float v = delayed * sum / LOOKAHEAD;
    out[i] = int16_t(lrintf(std::clamp(v, -CEILING, CEILING) * 32767));
  }
}
