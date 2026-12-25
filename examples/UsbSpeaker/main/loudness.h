// Makes speech as loud as 16 bit PCM allows without audible clipping: high-pass (a small
// speaker cannot play the lows, they only cost headroom), compressor, soft clipper,
// look-ahead limiter.
// 24 kHz mono in and out, delayed by LOOKAHEAD samples.
#pragma once
#include <cstddef>
#include <cstdint>

class Loudness {
public:
  static constexpr int LOOKAHEAD = 72;     // 3 ms
  void reset();
  void process(const int16_t *in, int16_t *out, size_t n);
private:
  float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  float level = 0;                         // RMS follower (power)
  float line[LOOKAHEAD] = {}, need[LOOKAHEAD] = {};
  int pos = 0;
  float smooth = 1, box[LOOKAHEAD] = {}, sum = LOOKAHEAD;
  bool fresh = true;
};
