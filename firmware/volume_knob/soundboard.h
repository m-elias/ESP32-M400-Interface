// Connection to the soundboard (the M-400 interface): signs in as a musician, opens the
// mix page's websocket, follows one aux's master level and mute, and sends changes.
// Runs in its own task so a slow network never stalls the knob.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

namespace soundboard {

constexpr int16_t LEVEL_INF = -32768;      // same values as the soundboard (tenths of a dB)
constexpr int16_t LEVEL_UNKNOWN = -32767;

enum class Conn : uint8_t {
  NoWifi,        // not on the Wi-Fi network
  Finding,       // looking up the soundboard / signing in / opening the connection
  Up,            // connected and following the aux
  CantFind,      // soundboard address didn't answer
  BadLogin,      // name or password refused (message in Status::msg)
  MustChange,    // the account needs a new password and the knob couldn't set it (message in Status::msg)
  NotAllowed,    // signed in, but the account isn't allowed this aux (message in Status::msg)
  Busy,          // too many pages open on the soundboard
};

struct Status {
  Conn conn;
  bool mixerOk;          // the M-400 is answering (soundboard's link state "ok")
  bool sim;              // soundboard is running its simulated mixer
  int16_t level;         // aux master, tenths of a dB (or LEVEL_INF / LEVEL_UNKNOWN)
  int8_t muted;          // -1 not known yet, 0 on, 1 muted
  uint32_t upSince;      // millis() when the connection came up
  char msg[64];          // for BadLogin / MustChange / NotAllowed
};

void begin();
Status status();
void setLevel(int16_t tenths);   // shown at once; sent within ~40 ms
void setMute(bool muted);
void restart();                  // settings changed: sign in again
bool signedIn();                 // the account's sign-in worked (it may still be refused its mix)
void refreshMixes();             // read the account's allowed mixes again (the Settings page opened)
uint32_t mixesVersion();         // goes up each time they are read

const char *connText(Conn c);
String auxName(int aux);         // the M-400's name for an aux (1..16), "" until the soundboard sends it; 17: "Main"

}  // namespace soundboard
