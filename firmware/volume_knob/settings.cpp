// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.h"
#include "config.h"
#include <Preferences.h>

namespace settings {

Settings S;
static Preferences p;

void begin() {
  p.begin("knob", true);
  S.name       = p.getString("name", KNOB_DEFAULT_NAME);
  S.ssid       = p.getString("ssid", "");
  S.wifiPw     = p.getString("wpw", "");
  S.host       = p.getString("host", KNOB_DEFAULT_HOST);
  S.user       = p.getString("user", KNOB_DEFAULT_USER);
  S.userPw     = p.getString("upw", "");
  S.adminPw    = p.getString("apw", "");
  S.aux        = constrain(p.getUChar("aux", KNOB_DEFAULT_AUX), 1, 16);
  S.maxLevel   = constrain(p.getShort("max", 100), -800, 100);
  S.brightness = constrain(p.getUChar("bri", 80), 5, 100);
  S.offWhenMixerOff = p.getBool("off", true);
  S.reverse    = p.getBool("rev", false);
  p.end();
}

void save() {
  p.begin("knob", false);
  p.putString("name", S.name);
  p.putString("ssid", S.ssid);
  p.putString("wpw", S.wifiPw);
  p.putString("host", S.host);
  p.putString("user", S.user);
  p.putString("upw", S.userPw);
  p.putString("apw", S.adminPw);
  p.putUChar("aux", S.aux);
  p.putShort("max", S.maxLevel);
  p.putUChar("bri", S.brightness);
  p.putBool("off", S.offWhenMixerOff);
  p.putBool("rev", S.reverse);
  p.end();
}

void factoryReset() {
  p.begin("knob", false);
  p.clear();
  p.end();
}

}  // namespace settings
