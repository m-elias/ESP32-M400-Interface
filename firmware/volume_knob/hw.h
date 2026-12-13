// Elecrow CrowPanel 2.1" rotary display: screen, backlight, knob and its push button.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>
#include <Arduino_GFX_Library.h>

namespace hw {

constexpr int W = 480, H = 480;

void begin();
void loop();                       // reads the push button (call often)

Arduino_GFX *gfx();                // draw here (an off-screen canvas)
void show();                       // copy the canvas to the screen

void backlight(uint8_t percent);   // 0 = off

int  takeTurns();                  // detents turned since the last call (+ clockwise)
bool buttonDown();                 // debounced
uint32_t buttonHeldMs();           // how long it has been held (0 if up)

}  // namespace hw
