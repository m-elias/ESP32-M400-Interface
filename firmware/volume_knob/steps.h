// Level steps for the knob (tenths of a dB). Pure functions, also used by the host tests.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

namespace steps {

constexpr int16_t INF = -32768;        // -inf, as on the soundboard
constexpr int16_t MIN = -800;          // -80 dB: one more step down is -inf
constexpr int16_t FROM_INF = -600;     // first step up from -inf

// Step size at a level: 1 dB near the top, 2 dB lower down, 5 dB at the bottom.
inline int16_t size(int16_t t) { return t >= -200 ? 10 : t >= -400 ? 20 : 50; }

// One detent up (dir > 0) or down from t, never above maxLevel (turning down always works).
inline int16_t one(int16_t t, int dir, int16_t maxLevel) {
  if (dir > 0) {
    if (t == INF) return maxLevel < FROM_INF ? maxLevel : FROM_INF;
    if (t >= maxLevel) return t;                       // at (or above) the limit: stay
    const int16_t s = size(t);
    int16_t n = (int16_t)((t >= 0 ? t / s : -((-t + s - 1) / s)) * s + s);   // next multiple of s above t
    if (n <= t) n = t + s;
    return n > maxLevel ? maxLevel : n;
  }
  if (t == INF) return INF;
  const int16_t s = size(t - 1);
  int16_t n = (int16_t)((t > 0 ? (t - 1) / s : -((-t + s) / s)) * s);       // next multiple of s below t
  if (n >= t) n = t - s;
  return n < MIN ? INF : n;
}

// Several detents; fast turning (ms since the previous detent) moves further.
inline int16_t turn(int16_t t, int detents, uint32_t msSinceLast, int16_t maxLevel) {
  const int dir = detents > 0 ? 1 : -1;
  int n = detents > 0 ? detents : -detents;
  if (msSinceLast < 40) n *= 3; else if (msSinceLast < 90) n *= 2;
  for (int i = 0; i < n; i++) t = one(t, dir, maxLevel);
  return t;
}

}  // namespace steps
