// ESP32-M400-Interface — aux mute at M-400 power-up, and unmute times.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Chosen aux masters are muted every time the M-400 powers up, and unmuted at set
// times (days of the week and a time of day). The clock comes from the internet
// (NTP), in the time zone set on the Settings page.
#pragma once
#include <Arduino.h>

namespace schedule {

constexpr int MAX_TIMES = 8;

struct Unmute {
  uint8_t  days;     // bit 0 = Sunday ... bit 6 = Saturday; 0 = entry not used
  uint16_t minute;   // of the day, 0..1439
  uint16_t auxes;    // bit 0 = AUX 1 ... bit 15 = AUX 16
};

void begin();
void loop();

String json();                                           // settings + clock, for the Settings page
String setPowerUpMutes(uint16_t auxes);
// Seconds without an answer that count as a power cycle (5 s to 6 h, default 30).
String setPowerCycleSecs(long secs);
String setTimes(const String &list);   // "days,minute,auxes;..." (numbers), up to MAX_TIMES
String setZone(const String &posixTz);

}  // namespace schedule
