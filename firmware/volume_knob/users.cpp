// Volume knob: no musician accounts, only the admin. The copied sign-in code (auth.cpp) asks
// about musicians; every answer is "there are none".
// SPDX-License-Identifier: GPL-3.0-or-later
#include "users.h"

namespace users {

int find(const String &) { return -1; }
String check(const String &, const String &, int &slotOut) { slotOut = -1; return "Wrong password."; }
bool valid(int, uint16_t) { return false; }
uint16_t generation(int) { return 0; }

}  // namespace users
