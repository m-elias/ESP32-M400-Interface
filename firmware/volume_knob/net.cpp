// SPDX-License-Identifier: GPL-3.0-or-later
#include "net.h"
#include "settings.h"
#include "config.h"
#include <WiFi.h>
#include <ESPmDNS.h>

namespace net {

using settings::S;

static constexpr uint32_t HOTSPOT_AFTER_MS = 90000;   // can't join for this long: open the hotspot too
static bool s_ap = false, s_mdns = false;
static uint32_t s_lostAt = 0;
static String s_apName;

String hotspotName() { return s_apName; }
bool hotspotOn() { return s_ap; }
bool online() { return WiFi.status() == WL_CONNECTED; }
String ip() { return online() ? WiFi.localIP().toString() : String(); }

static void startAp() {
  if (s_ap) return;
  WiFi.mode(S.ssid.length() ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(s_apName.c_str());               // open: only up while there's no working Wi-Fi
  s_ap = true;
  Serial.printf("net: hotspot %s at %s\r\n", s_apName.c_str(), WiFi.softAPIP().toString().c_str());
}
static void stopAp() {
  if (!s_ap) return;
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  s_ap = false;
  Serial.println("net: hotspot off");
}

void reconnect() {
  WiFi.disconnect();
  if (S.ssid.length()) {
    WiFi.mode(s_ap ? WIFI_AP_STA : WIFI_STA);
    WiFi.begin(S.ssid.c_str(), S.wifiPw.c_str());
  }
  s_lostAt = millis();
}

void begin() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char n[32];
  snprintf(n, sizeof(n), KNOB_HOTSPOT_PREFIX "%02X%02X", mac[4], mac[5]);
  s_apName = n;
  WiFi.persistent(false);
  WiFi.setHostname(S.name.c_str());
  WiFi.setAutoReconnect(true);
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);        // with several access points, join the strongest
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  if (S.ssid.length()) {
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);                          // quicker replies to the knob's messages
    WiFi.begin(S.ssid.c_str(), S.wifiPw.c_str());
  } else {
    startAp();
  }
  s_lostAt = millis();
}

void loop() {
  const uint32_t now = millis();
  if (online()) {
    s_lostAt = now;
    if (!s_mdns) { s_mdns = MDNS.begin(S.name.c_str()); if (s_mdns) MDNS.addService("http", "tcp", 80); }
    if (s_ap) stopAp();
  } else {
    if (s_mdns) { MDNS.end(); s_mdns = false; }
    if (!s_ap && now - s_lostAt > HOTSPOT_AFTER_MS) startAp();
  }
}

}  // namespace net
