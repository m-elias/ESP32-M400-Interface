// What the round screen shows. The main loop fills a View; ui::draw() repaints only when it changed.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

namespace ui {

enum class Screen : uint8_t {
  Level,        // the normal display: level and arc (or MUTED)
  Message,      // a title and up to two lines (no connection, sign-in refused, sound system off...)
  Setup,        // first setup: join the hotspot
  Brightness,   // long-press setting
  Info,         // swipe: network and connection details
  Updating,     // firmware upload running: plain screen (it holds best while flash is written)
};

struct View {
  Screen screen;
  // Level
  int16_t level;        // tenths of a dB, or soundboard::LEVEL_INF / LEVEL_UNKNOWN
  int16_t maxLevel;     // tick on the arc (100 = +10, no tick)
  int8_t muted;
  bool sim;
  char label[20];       // the mix: its M-400 name (e.g. "FOYER"), or "AUX 13" / "MAIN" when it has none
  char tag[12];         // small line above it when it has a name: "AUX 13" / "MAIN" (else empty)
  // Message / Setup / Brightness
  char title[32];
  char line1[48];
  char line2[48];
  uint8_t brightness;
  // Info: label / value rows
  char rows[6][2][24];
};

void begin();
void draw(const View &v);         // repaints if v differs from the last one

float levelToFraction(int16_t tenths);   // fader-style position, 0..1

}  // namespace ui
