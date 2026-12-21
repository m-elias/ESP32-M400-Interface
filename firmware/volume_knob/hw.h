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
void resyncScreen();               // restart the panel's refresh (after flash writes upset it)
void stopScreen();                 // before a restart: backlight off, panel refresh stopped

int  takeTurns();                  // detents turned since the last call (+ clockwise)
bool buttonDown();                 // debounced
uint32_t buttonHeldMs();           // how long it has been held (0 if up)

// Touch screen (CST816-type controller at 0x15, polled). One gesture per finger lift.
enum class Gesture : uint8_t { None, Tap, SwipeLeft, SwipeRight, SwipeUp, SwipeDown };
Gesture takeGesture();             // the last finished gesture, once
bool touching();                   // a finger is on the screen now

}  // namespace hw
