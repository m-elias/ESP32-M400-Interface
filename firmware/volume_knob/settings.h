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
  String adminHash;     // admin password, salted SHA-256 ("" = not set yet: the pages ask for one)
  String accent;        // web pages' accent colour ("" = default)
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

String hashPassword(const String &pw);            // new salt each time
bool   passwordMatches(const String &pw, const String &hash);

}  // namespace settings
