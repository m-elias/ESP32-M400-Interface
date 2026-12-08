// ESP32-M400-Interface — web server
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace web {
void begin();
bool started();
void loop();      // runs a factory reset requested from the web page
}
