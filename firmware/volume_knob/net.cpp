// SPDX-License-Identifier: GPL-3.0-or-later
#include "net.h"
#include "settings.h"
#include "config.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <esp_mac.h>

namespace net {

using settings::S;

static constexpr uint32_t HOTSPOT_AFTER_MS = 90000;   // can't join for this long: open the hotspot too
static constexpr uint32_t HOTSPOT_CLOSE_MS = 60000;   // after joining from the hotspot, keep it this long
static bool s_ap = false, s_mdns = false;
static uint32_t s_lostAt = 0, s_closeAt = 0;
static String s_apName;

String hotspotName() { return s_apName; }
bool hotspotOn() { return s_ap; }
bool online() { return WiFi.status() == WL_CONNECTED; }
String ip() { return online() ? WiFi.localIP().toString() : String(); }

static String jsonEscape(const String &v) {
  String o;
  for (char c : v) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o;
}

static void startAp() {
  if (s_ap) return;
  WiFi.mode(S.ssid.length() ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(s_apName.c_str());               // open: only up while there's no working Wi-Fi
  s_ap = true; s_closeAt = 0;
  Serial.printf("net: hotspot %s at %s\r\n", s_apName.c_str(), WiFi.softAPIP().toString().c_str());
}
static void stopAp() {
  if (!s_ap) return;
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  s_ap = false; s_closeAt = 0;
  Serial.println("net: hotspot off");
}

static void connect() {
  WiFi.disconnect();
  if (S.ssid.length()) {
    WiFi.mode(s_ap ? WIFI_AP_STA : WIFI_STA);
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);      // with several access points, join the strongest
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
    WiFi.begin(S.ssid.c_str(), S.wifiPw.c_str());
  }
  s_lostAt = millis();
}

void begin() {
  // Factory MAC from the chip's eFuse: valid before the radio starts (as on the soundboard).
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  char n[32];
  snprintf(n, sizeof(n), KNOB_HOTSPOT_PREFIX "%02X%02X", mac[4], mac[5]);
  s_apName = n;
  WiFi.persistent(false);
  WiFi.setHostname(S.name.c_str());
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);                              // quicker replies to the knob's messages
  if (S.ssid.length()) connect();
  else startAp();
  s_lostAt = millis();
}

void loop() {
  const uint32_t now = millis();
  if (online()) {
    s_lostAt = now;
    if (!s_mdns) { s_mdns = MDNS.begin(S.name.c_str()); if (s_mdns) MDNS.addService("http", "tcp", 80); }
    // Joined while the hotspot is up: leave it a minute so the phone on it sees the new address.
    if (s_ap && !s_closeAt) s_closeAt = now + HOTSPOT_CLOSE_MS;
    if (s_ap && (int32_t)(now - s_closeAt) >= 0) stopAp();
  } else {
    if (s_mdns) { MDNS.end(); s_mdns = false; }
    s_closeAt = 0;
    if (!s_ap && now - s_lostAt > HOTSPOT_AFTER_MS) startAp();
  }
}

String statusFields() {
  const bool linked = online();
  const char *mode = s_ap ? "hotspot" : linked ? "connected" : "connecting";
  String j = "\"mode\":\"" + String(mode) + "\",\"linked\":" + (linked ? "true" : "false");
  j += ",\"ssid\":\"" + jsonEscape(S.ssid) + "\",\"host\":\"" + jsonEscape(S.name) + "\"";
  j += ",\"ip\":\"" + (linked ? WiFi.localIP().toString() : s_ap ? WiFi.softAPIP().toString() : String()) + "\"";
  j += ",\"rssi\":" + String(linked ? WiFi.RSSI() : 0);
  j += ",\"bssid\":\"" + (linked ? WiFi.BSSIDstr() : String()) + "\",\"channel\":" + String(linked ? WiFi.channel() : 0);
  j += ",\"hotspot\":\"" + (s_ap ? s_apName : String()) + "\"";
  j += ",\"closesIn\":" + String(s_ap && s_closeAt ? (int32_t)(s_closeAt - millis()) / 1000 + 1 : 0);
  return j;
}

String scanJson() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) {                     // not started yet
    if (s_ap && !online()) WiFi.disconnect(false);  // it can't scan while trying to join
    if (!(WiFi.getMode() & WIFI_STA)) WiFi.mode(s_ap ? WIFI_AP_STA : WIFI_STA);
    if (WiFi.scanNetworks(true) == WIFI_SCAN_FAILED)
      return "{\"error\":\"The knob couldn't scan just now. Try again in a few seconds.\"}";
    return "{\"scanning\":true}";
  }
  if (n == WIFI_SCAN_RUNNING) return "{\"scanning\":true}";
  String out = "{\"networks\":[";
  bool first = true;
  for (int i = 0; i < n; i++) {                    // one entry per name: its strongest access point
    const String ssid = WiFi.SSID(i);
    if (ssid.isEmpty()) continue;
    bool dup = false;
    int aps = 0;
    for (int j = 0; j < n; j++) if (WiFi.SSID(j) == ssid) aps++;
    for (int j = 0; j < n; j++)
      if (j != i && WiFi.SSID(j) == ssid && (WiFi.RSSI(j) > WiFi.RSSI(i) || (WiFi.RSSI(j) == WiFi.RSSI(i) && j < i))) { dup = true; break; }
    if (dup) continue;
    if (!first) out += ',';
    first = false;
    out += "{\"ssid\":\"" + jsonEscape(ssid) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + ",\"ch\":" + String(WiFi.channel(i)) +
           ",\"aps\":" + String(aps) + ",\"open\":" + (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "true" : "false") + "}";
  }
  out += "]}";
  WiFi.scanDelete();
  if (s_ap && !online() && S.ssid.length()) WiFi.begin(S.ssid.c_str(), S.wifiPw.c_str());   // carry on trying
  return out;
}

String join(const String &ssid, const String &pass) {
  if (!ssid.length() || ssid.length() > 32) return "Enter a network name (up to 32 characters).";
  if (pass.length() && (pass.length() < 8 || pass.length() > 63)) return "Wi-Fi passwords are 8 to 63 characters.";
  if (pass.length() || ssid != S.ssid) S.wifiPw = pass;     // blank keeps the saved password for the same network
  S.ssid = ssid;
  settings::save();
  connect();
  return "";
}

String rename(const String &raw) {
  String name = raw; name.trim(); name.toLowerCase();
  if (!name.length() || name.length() > 32) return "Use 1 to 32 characters.";
  for (char c : name) if (!isalnum((unsigned char)c) && c != '-') return "Letters, numbers and dashes only.";
  if (name[0] == '-' || name[name.length() - 1] == '-') return "It can't start or end with a dash.";
  S.name = name;
  settings::save();
  WiFi.setHostname(name.c_str());
  if (s_mdns) { MDNS.end(); s_mdns = false; }      // loop() starts it again with the new name
  return "";
}

void forget() {
  S.ssid = ""; S.wifiPw = "";
  settings::save();
  WiFi.disconnect();
  startAp();
}

}  // namespace net
