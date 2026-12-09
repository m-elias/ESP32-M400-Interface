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
// activityS: every so many seconds "someone at the console" moves a send by
// 3-12 dB, on one of the auxes a page has open (openAuxes, bit 0 = AUX 1; any
// of AUX 1-8 if none) and one of the channels on the mix pages.
void loop(uint32_t baud, uint16_t latencyMs, uint8_t dropPct, uint8_t busyPct, uint16_t activityS,
          uint16_t openAuxes, const uint8_t *shown, int shownCount);
void reset();          // drop anything in flight

}  // namespace sim
