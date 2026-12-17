// ESP32-M400-Interface — web server
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace web {
void begin();     // the soundboard's routes (between webui::begin() and webui::start())
void loop();      // live page updates
}
