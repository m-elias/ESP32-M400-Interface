// Knob level steps (firmware/volume_knob/steps.h). Built and run by run.sh.
#include <cstdio>
#include "steps.h"
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
using namespace steps;
int main() {
  const int16_t MAX = 100;
  CHECK(one(-120, 1, MAX) == -110, "-12 up: %d", one(-120, 1, MAX));
  CHECK(one(-120, -1, MAX) == -130, "-12 down: %d", one(-120, -1, MAX));
  CHECK(one(-125, 1, MAX) == -120, "-12.5 up snaps: %d", one(-125, 1, MAX));
  CHECK(one(-125, -1, MAX) == -130, "-12.5 down snaps: %d", one(-125, -1, MAX));
  CHECK(one(0, 1, MAX) == 10 && one(0, -1, MAX) == -10, "around 0");
  CHECK(one(95, 1, MAX) == 100 && one(100, 1, MAX) == 100, "top");
  CHECK(one(-200, -1, MAX) == -220, "-20 down → -22 (2 dB steps): %d", one(-200, -1, MAX));
  CHECK(one(-220, 1, MAX) == -200, "-22 up: %d", one(-220, 1, MAX));
  CHECK(one(-400, -1, MAX) == -450, "-40 down → -45: %d", one(-400, -1, MAX));
  CHECK(one(-800, -1, MAX) == INF, "-80 down → -inf");
  CHECK(one(INF, -1, MAX) == INF && one(INF, 1, MAX) == FROM_INF, "-inf");
  CHECK(one(-60, 1, -40) == -50 && one(-40, 1, -40) == -40 && one(-45, 1, -40) == -40, "max limit");
  CHECK(one(50, 1, -40) == 50 && one(50, -1, -40) == 40, "above max: up stays, down works");
  CHECK(one(INF, 1, -700) == -700, "-inf up under a low max");
  CHECK(turn(-120, 2, 500, MAX) == -100, "2 slow clicks: %d", turn(-120, 2, 500, MAX));
  CHECK(turn(-120, 1, 20, MAX) == -90, "fast click x3: %d", turn(-120, 1, 20, MAX));
  CHECK(turn(-120, -1, 60, MAX) == -140, "medium x2: %d", turn(-120, -1, 60, MAX));
  // Walk the whole range both ways: always moves, never past the ends.
  int16_t t = INF; int n = 0;
  while (t != MAX && n < 200) { int16_t u = one(t, 1, MAX); CHECK(u > t || t == INF, "up stuck at %d", t); t = u; n++; }
  CHECK(t == MAX && n < 80, "-inf to +10 in %d clicks", n);
  n = 0;
  while (t != INF && n < 200) { int16_t u = one(t, -1, MAX); CHECK(u < t, "down stuck at %d", t); t = u; n++; }
  CHECK(n < 80, "+10 to -inf in %d clicks", n);
  printf("knob steps: %d checks, %d failed\n", checks, fails);
  return fails ? 1 : 0;
}
