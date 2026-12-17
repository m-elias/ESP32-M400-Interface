// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.h"
#include "config.h"
#include <Preferences.h>

namespace settings {

Settings S;
static Preferences p;

// v0.2.1 and older kept Wi-Fi, the device name and the admin password in "knob". Move them
// to where the soundboard's code keeps them ("net", "auth") so an update keeps them.
static void moveOldKeys() {
  Preferences k;
  if (!k.begin("knob", false)) return;
  if (k.isKey("ssid") || k.isKey("name") || k.isKey("ahash")) {
    Preferences n; n.begin("net", false);
    if (k.isKey("ssid") && !n.isKey("ssid")) { n.putString("ssid", k.getString("ssid", "")); n.putString("pass", k.getString("wpw", "")); }
    if (k.isKey("name") && !n.isKey("host")) n.putString("host", k.getString("name", ""));
    n.end();
    Preferences a; a.begin("auth", false);
    if (k.isKey("ahash") && !a.isKey("admin") && k.getString("ahash", "").length()) a.putString("admin", k.getString("ahash", ""));
    a.end();
    k.remove("ssid"); k.remove("wpw"); k.remove("name"); k.remove("ahash");
    Serial.println("settings: moved Wi-Fi, name and admin password from the old layout");
  }
  k.end();
}

void begin() {
  moveOldKeys();
  p.begin("knob", true);
  S.host       = p.getString("host", KNOB_DEFAULT_HOST);
  S.user       = p.getString("user", KNOB_DEFAULT_USER);
  S.userPw     = p.getString("upw", "");
  S.accent     = p.getString("accent", "");
  S.aux        = constrain(p.getUChar("aux", KNOB_DEFAULT_AUX), 1, 16);
  S.maxLevel   = constrain(p.getShort("max", 100), -800, 100);
  S.brightness = constrain(p.getUChar("bri", 80), 5, 100);
  S.offWhenMixerOff = p.getBool("off", true);
  // "rev" (v0.2.3 and older) meant the opposite: its "Normal" turned the wrong way.
  S.reverse    = p.isKey("dir") ? p.getBool("dir", false) : p.isKey("rev") ? !p.getBool("rev", false) : false;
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
  p.putBool("dir", S.reverse);
  p.remove("rev");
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
