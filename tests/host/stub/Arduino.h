// Minimal Arduino stand-ins so the mixer link and simulator run on a PC.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <string>
#include "WString.h"
using std::min; using std::max;
extern uint32_t g_now;
inline uint32_t millis() { return g_now; }
inline void delay(uint32_t) {}
#define constrain(x, lo, hi) ((x) < (lo) ? (lo) : (x) > (hi) ? (hi) : (x))
#define SERIAL_8N1 0
struct FakeSerial {
  bool quiet = true;
  void begin(unsigned long) {}
  void printf(const char *fmt, ...) { if (quiet) return; va_list ap; va_start(ap, fmt); vprintf(fmt, ap); va_end(ap); }
  void print(const char *s) { if (!quiet) fputs(s, stdout); }
  void flush() {}
};
extern FakeSerial Serial;
// Serial2: bytes written go to the test's "wire"; the test feeds replies back.
struct FakeUart {
  uint8_t in[4096]; int head = 0, count = 0;
  std::string out;
  void setRxBufferSize(size_t) {}
  void begin(unsigned long, int, int, int) {}
  void end() {}
  size_t write(const uint8_t *d, size_t n) { out.append((const char *)d, n); return n; }
  int available() { return count; }
  int read() { if (!count) return -1; uint8_t b = in[head]; head = (head + 1) % 4096; count--; return b; }
  void feed(const std::string &s) { for (char c : s) { in[(head + count) % 4096] = (uint8_t)c; count++; } }
};
extern FakeUart Serial2;
