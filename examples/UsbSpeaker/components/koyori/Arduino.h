// The two things Koyori's engine uses from Arduino, for ESP-IDF.
#pragma once
#include <algorithm>
#include "esp_timer.h"
static inline unsigned micros() { return (unsigned)esp_timer_get_time(); }
template <class T> static inline T constrain(T x, T lo, T hi) { return std::max(lo, std::min(x, hi)); }
