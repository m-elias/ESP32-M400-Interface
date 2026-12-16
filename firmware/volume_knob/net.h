// Wi-Fi: joins the saved network (the strongest access point when there are several);
// opens a setup hotspot when there's none or it can't join.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

namespace net {

void begin();
void loop();

bool online();               // joined the Wi-Fi network
bool hotspotOn();
String hotspotName();
String ip();                 // address on the Wi-Fi network ("" if none)

// For the Network page (same fields as the soundboard's /api/status):
// mode, linked, ssid, rssi, bssid, channel, ip, host, hotspot, closesIn.
String statusFields();
String scanJson();           // {"scanning":true} until done, then {"networks":[...]}

String join(const String &ssid, const String &pass);   // "" or an error; saves and connects
String rename(const String &name);                     // "" or an error
void forget();                                         // forget the network, open the hotspot

}  // namespace net
