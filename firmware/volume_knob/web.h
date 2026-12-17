// Volume knob — its own web pages and APIs (the shared ones are in src/webui).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

namespace web {

void begin();        // the knob's routes (between webui::begin() and webui::start())
String knobJson();   // the knob's part of /api/status

}  // namespace web
