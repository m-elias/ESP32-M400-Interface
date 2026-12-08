// itoa/utoa: in newlib on the ESP32, not in a PC's C library.
#include <cstdio>
#include <cstring>
#include <algorithm>
static char *conv(unsigned long v, bool neg, char *s, int radix) {
  char *p = s; if (neg) *p++ = '-';
  char *q = p;
  do { int d = v % radix; *q++ = d < 10 ? '0' + d : 'a' + d - 10; v /= radix; } while (v);
  *q = 0; std::reverse(p, q); return s;
}
extern "C" char *itoa(int v, char *s, int r) { return conv(v < 0 ? -(long)v : v, v < 0 && r == 10, s, r); }
extern "C" char *utoa(unsigned v, char *s, int r) { return conv(v, false, s, r); }
