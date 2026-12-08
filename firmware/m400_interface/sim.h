// ESP32-M400-Interface — a pretend M-400 for testing without the mixer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Speaks the RS-232C protocol from the "M-400 RS-232C Reference" with
// made-up channel names and levels, so every page and the test console work
// on the bench. It can be told to answer slowly, drop commands, report busy,
// and move faders now and then as if someone were at the console.
#pragma once
#include <Arduino.h>

namespace sim {

void begin(uint32_t seed);
// Bytes from the device to the "mixer" and back.
void write(const uint8_t *data, size_t len);
int  available();
int  read();
// Releases delayed replies and runs the pretend console. Call often.
void loop(uint32_t baud, uint16_t latencyMs, uint8_t dropPct, uint8_t busyPct, uint16_t activityS);
void reset();          // drop anything in flight

}  // namespace sim
