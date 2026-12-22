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
  if (k.isKey("accent")) {               // the accent colour is the shared web UI's now ("ui")
    Preferences u; u.begin("ui", false);
    const String a = k.getString("accent", "");
    if (a.length() && !u.isKey("accent")) u.putString("accent", a);
    u.end();
    k.remove("accent");
  }
  k.end();
}

void begin() {
  moveOldKeys();
  p.begin("knob", true);
  S.host       = p.getString("host", KNOB_DEFAULT_HOST);
  if (S.host.startsWith("http://")) S.host.remove(0, 7); else if (S.host.startsWith("https://")) S.host.remove(0, 8);
  if (S.host.indexOf('/') >= 0) S.host = S.host.substring(0, S.host.indexOf('/'));
  S.user       = p.getString("user", KNOB_DEFAULT_USER);
  S.userPw     = p.getString("upw", "");
  S.aux        = constrain(p.getUChar("aux", KNOB_DEFAULT_AUX), 1, 17);
  S.maxLevel   = constrain(p.getShort("max", 100), -800, 100);
  S.brightness = constrain(p.getUChar("bri", 80), 5, 100);
  S.offWhenMixerOff = p.getBool("off", true);
  // "rev" (v0.2.3 and older) meant the opposite: its "Normal" turned the wrong way.
  S.reverse    = p.isKey("dir") ? p.getBool("dir", false) : p.isKey("rev") ? !p.getBool("rev", false) : false;
  S.allowedKnown = p.isKey("mixes");
  S.allowed    = p.getULong("mixes", 0);
  p.end();
}

void save() {
  p.begin("knob", false);
  p.putString("host", S.host);
  p.putString("user", S.user);
  p.putString("upw", S.userPw);
  p.putUChar("aux", S.aux);
  p.putShort("max", S.maxLevel);
  p.putUChar("bri", S.brightness);
  p.putBool("off", S.offWhenMixerOff);
  p.putBool("dir", S.reverse);
  p.remove("rev");
  p.end();
}

void saveAllowed() {
  p.begin("knob", false);
  p.putULong("mixes", S.allowed);
  p.remove("allowed");   // v0.2.9-4's 16-bit list
  p.end();
  S.allowedKnown = true;
}

void clearAllowed() {
  p.begin("knob", false);
  p.remove("mixes"); p.remove("allowed");
  p.end();
  S.allowed = 0; S.allowedKnown = false;
}

}  // namespace settings
