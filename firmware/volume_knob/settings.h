// Saved settings (NVS namespace "knob").
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

namespace settings {

struct Settings {
  String name;          // this knob's network name (name.local)
  String ssid, wifiPw;  // Wi-Fi network to join
  String host;          // the soundboard, e.g. soundboard.local or an IP address
  String user, userPw;  // musician account on the soundboard
  String adminPw;       // protects this knob's web page ("" = not set yet)
  uint8_t aux;          // 1..16
  int16_t maxLevel;     // tenths of a dB, -800..100
  uint8_t brightness;   // 5..100 %
  bool offWhenMixerOff; // screen off while the M-400 isn't answering
  bool reverse;         // knob direction
};

extern Settings S;

void begin();
void save();
void factoryReset();

}  // namespace settings
