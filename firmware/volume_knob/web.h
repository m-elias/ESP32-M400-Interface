// The knob's own web page: settings, status, and firmware updates.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

namespace web {

void begin();
void loop();          // restarts after an update, confirms new firmware

}  // namespace web
