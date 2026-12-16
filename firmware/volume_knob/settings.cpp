// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.h"
#include "config.h"
#include <Preferences.h>
#include <SHA2Builder.h>
#include <PBKDF2_HMACBuilder.h>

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
  S.adminHash  = p.getString("ahash", "");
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
  p.putString("name", S.name);
  p.putString("ssid", S.ssid);
  p.putString("wpw", S.wifiPw);
  p.putString("host", S.host);
  p.putString("user", S.user);
  p.putString("upw", S.userPw);
  p.putString("ahash", S.adminHash);
  p.putString("accent", S.accent);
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

// Same scheme as the soundboard: "<salt hex>$<PBKDF2-HMAC-SHA256 hex>".
static constexpr int PBKDF2_ITER = 2000;

static String kdf(const String &pw, const String &saltHex) {
  SHA256Builder sha;
  PBKDF2_HMACBuilder k(&sha, pw, saltHex, PBKDF2_ITER);
  k.begin();
  k.calculate();
  return k.toString();
}

String hashPassword(const String &pw) {
  uint8_t b[16]; esp_fill_random(b, sizeof(b));
  char salt[33];
  for (int i = 0; i < 16; i++) snprintf(salt + i * 2, 3, "%02x", b[i]);
  return String(salt) + "$" + kdf(pw, salt);
}

bool passwordMatches(const String &pw, const String &hash) {
  const int d = hash.indexOf('$');
  if (pw.isEmpty() || d <= 0) return false;
  const String a = kdf(pw, hash.substring(0, d)), b = hash.substring(d + 1);
  uint8_t diff = a.length() != b.length();
  for (size_t i = 0; i < a.length() && i < b.length(); i++) diff |= a[i] ^ b[i];
  return diff == 0;
}

}  // namespace settings
