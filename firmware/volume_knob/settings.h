// The knob's own settings (NVS namespace "knob"). Wi-Fi, the device name and the admin
// password are kept by the code copied from the soundboard (net.cpp, auth.cpp).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>
#include <mutex>

namespace settings {

struct Settings {
  String host;          // the soundboard, e.g. soundboard.local or an IP address
  String user, userPw;  // musician account on the soundboard
  uint8_t aux;          // 1..16 an aux, 17 the soundboard's main (FOH) mix
  int16_t maxLevel;     // tenths of a dB, -800..100
  uint8_t brightness;   // 5..100 %
  bool offWhenMixerOff; // screen off while the M-400 isn't answering
  bool reverse;         // knob direction
  uint32_t allowed;     // the mixes the account may use (bit 0 = AUX 1, bit 16 = main), as the soundboard last said
  bool allowedKnown;    // false until the dial has signed in once
};

extern Settings S;

void begin();
void save();
// Held while the link settings change (web server) or are copied (link task, screen).
std::recursive_mutex &lock();
void linkCopy(String &host, String &user, String &pw);
void saveAllowed();   // just S.allowed (after a sign-in)
void clearAllowed();  // another soundboard or account: not known until it signs in
// A factory reset (webui::factoryReset) erases these too ("knob" is in WEBUI_APP_NAMESPACES).

}  // namespace settings
