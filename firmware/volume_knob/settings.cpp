// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.h"
#include "config.h"
#include <Preferences.h>

namespace settings {

Settings S;
static Preferences p;

void begin() {
  p.begin("knob", true);
  S.host       = p.getString("host", KNOB_DEFAULT_HOST);
  S.user       = p.getString("user", KNOB_DEFAULT_USER);
  S.userPw     = p.getString("upw", "");
  S.accent     = p.getString("accent", "");
  S.aux        = constrain(p.getUChar("aux", KNOB_DEFAULT_AUX), 1, 16);
  S.maxLevel   = constrain(p.getShort("max", 100), -800, 100);
  S.brightness = constrain(p.getUChar("bri", 80), 5, 100);
  S.offWhenMixerOff = p.getBool("off", true);
  S.reverse    = p.getBool("rev", false);
  p.end();
}

void save() {
  p.begin("knob", false);
  p.putString("host", S.host);
  p.putString("user", S.user);
  p.putString("upw", S.userPw);
  p.putString("accent", S.accent);
  p.putUChar("aux", S.aux);
  p.putShort("max", S.maxLevel);
  p.putUChar("bri", S.brightness);
  p.putBool("off", S.offWhenMixerOff);
  p.putBool("rev", S.reverse);
  p.end();
}

void factoryReset() {
  // Every settings namespace ("ota" only records which version is in each slot).
  static const char *const NAMESPACES[] = { "knob", "net", "auth", "sys", "ui" };
  for (const char *ns : NAMESPACES) {
    Preferences q;
    if (q.begin(ns, false)) { q.clear(); q.end(); }
  }
  Serial.println("settings: FACTORY RESET: all settings erased, restarting");
  Serial.flush();
  delay(200);
  ESP.restart();
}

}  // namespace settings
