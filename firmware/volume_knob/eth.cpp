// Volume knob: no Ethernet. The copied network code (net.cpp) asks; the answer is always "none",
// so it goes straight to Wi-Fi.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "eth.h"

namespace eth {

void begin(const char *) {}
bool started() { return false; }
bool linkUp() { return false; }
bool hasIp() { return false; }
IPAddress ip() { return IPAddress(); }
int speedMbps() { return 0; }
bool fullDuplex() { return false; }
String mac() { return String(); }
void setHostname(const char *) {}

}  // namespace eth
