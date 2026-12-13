// Wi-Fi: joins the saved network; opens a hotspot for setup when there's none or it can't join.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

namespace net {

void begin();
void loop();
void reconnect();            // after the Wi-Fi settings change

bool online();               // joined the Wi-Fi network
bool hotspotOn();
String hotspotName();
String ip();                 // address on the Wi-Fi network ("" if none)

}  // namespace net
