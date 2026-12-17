// The knob's own settings (NVS namespace "knob"). Wi-Fi, the device name and the admin
// password are kept by the code copied from the soundboard (net.cpp, auth.cpp).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

namespace settings {

struct Settings {
  String host;          // the soundboard, e.g. soundboard.local or an IP address
  String user, userPw;  // musician account on the soundboard
  uint8_t aux;          // 1..16
  int16_t maxLevel;     // tenths of a dB, -800..100
  uint8_t brightness;   // 5..100 %
  bool offWhenMixerOff; // screen off while the M-400 isn't answering
  bool reverse;         // knob direction
};

extern Settings S;

void begin();
void save();
// A factory reset (webui::factoryReset) erases these too ("knob" is in WEBUI_APP_NAMESPACES).

}  // namespace settings
