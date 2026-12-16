// The knob's web pages (same server set-up, sign-in and network pages as the soundboard).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

namespace web {

void begin();
void loop();
bool started();

}  // namespace web
