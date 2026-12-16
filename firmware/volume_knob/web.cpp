// SPDX-License-Identifier: GPL-3.0-or-later
#include "web.h"
#include "web_styles.h"
#include "web_page.h"
#include "settings.h"
#include "net.h"
#include "soundboard.h"
#include "config.h"
#include <ESPAsyncWebServer.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <WiFi.h>

extern "C" bool verifyRollbackLater() { return true; }   // new firmware must prove itself (web::loop)
extern "C" const char KNOB_FW_MARKER_STR[] __attribute__((used)) = KNOB_FW_MARKER "=" FW_VERSION;

namespace web {

using settings::S;

static AsyncWebServer server(80);
static uint32_t s_restartAt = 0;
static bool s_pendingVerify = false;

// ---- sign-in: HTTP Basic, user "admin", once an admin password is set ----
static bool allowed(AsyncWebServerRequest *r) {
  if (!S.adminPw.length()) return true;
  if (r->authenticate("admin", S.adminPw.c_str())) return true;
  r->requestAuthentication("Volume knob");
  return false;
}

static String esc(const String &s) {
  String o;
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o;
}

static String statusJson() {
  const soundboard::Status st = soundboard::status();
  String j = "{\"fw\":\"" FW_VERSION "\",\"name\":\"" + esc(S.name) + "\",\"ip\":\"" + net::ip() + "\"";
  j += ",\"hotspot\":" + String(net::hotspotOn() ? "\"" + net::hotspotName() + "\"" : "null");
  j += ",\"rssi\":" + String(net::online() ? WiFi.RSSI() : 0);
  j += ",\"conn\":\"" + String(soundboard::connText(st.conn)) + "\",\"up\":" + String(st.conn == soundboard::Conn::Up ? "true" : "false");
  j += ",\"msg\":\"" + esc(st.msg) + "\",\"mixerOk\":" + String(st.mixerOk ? "true" : "false");
  j += ",\"sim\":" + String(st.sim ? "true" : "false");
  j += ",\"level\":" + (st.level == soundboard::LEVEL_UNKNOWN ? String("null") : st.level == soundboard::LEVEL_INF ? String("\"INF\"") : String(st.level));
  j += ",\"muted\":" + String((int)st.muted);
  j += ",\"s\":{\"ssid\":\"" + esc(S.ssid) + "\",\"host\":\"" + esc(S.host) + "\",\"user\":\"" + esc(S.user) + "\"";
  j += ",\"aux\":" + String(S.aux) + ",\"max\":" + String(S.maxLevel) + ",\"bri\":" + String(S.brightness);
  j += ",\"off\":" + String(S.offWhenMixerOff ? "true" : "false") + ",\"rev\":" + String(S.reverse ? "true" : "false");
  j += ",\"wpwSet\":" + String(S.wifiPw.length() ? "true" : "false") + ",\"upwSet\":" + String(S.userPw.length() ? "true" : "false");
  j += ",\"apwSet\":" + String(S.adminPw.length() ? "true" : "false") + "}}";
  return j;
}

static String arg(AsyncWebServerRequest *r, const char *n) {
  return r->hasParam(n, true) ? r->getParam(n, true)->value() : String();
}

static void saveSettings(AsyncWebServerRequest *r) {
  if (!allowed(r)) return;
  String name = arg(r, "name"); name.trim(); name.toLowerCase();
  if (name.length()) {
    for (char c : name) if (!isalnum((unsigned char)c) && c != '-') { r->send(400, "text/plain", "Knob name: letters, numbers and - only."); return; }
    if (name.length() > 24) { r->send(400, "text/plain", "Knob name: 24 characters at most."); return; }
  }
  const int aux = arg(r, "aux").toInt();
  if (aux < 1 || aux > 16) { r->send(400, "text/plain", "Mix: 1 to 16."); return; }
  const float maxDb = arg(r, "max").toFloat();
  if (maxDb < -80 || maxDb > 10) { r->send(400, "text/plain", "Max level: -80 to +10 dB."); return; }
  const int bri = arg(r, "bri").toInt();
  if (bri < 5 || bri > 100) { r->send(400, "text/plain", "Brightness: 5 to 100 %."); return; }
  {
    const String upw = arg(r, "upw");
    String who = arg(r, "user"); who.trim(); if (!who.length()) who = S.user;
    if (upw.length()) {
      if (upw.length() < 4 || upw.length() > 32) { r->send(400, "text/plain", "Account password: 4 to 32 letters and numbers."); return; }
      for (char c : upw) if (!isalnum((unsigned char)c)) { r->send(400, "text/plain", "Account password: letters and numbers only."); return; }
      if (upw.equalsIgnoreCase(who)) { r->send(400, "text/plain", "Account password: pick something other than the account name."); return; }
    }
  }
  String apw = arg(r, "apw");
  if (apw.length() && apw.length() < 4) { r->send(400, "text/plain", "Admin password: at least 4 characters."); return; }

  const String oldSsid = S.ssid, oldWpw = S.wifiPw, oldName = S.name;
  const String oldLink = S.host + "|" + S.user + "|" + S.userPw + "|" + String(S.aux);
  String v = arg(r, "ssid"); v.trim(); S.ssid = v;
  if (arg(r, "wpw").length() || !S.ssid.length()) S.wifiPw = arg(r, "wpw");
  v = arg(r, "host"); v.trim(); if (v.length()) S.host = v;
  v = arg(r, "user"); v.trim(); if (v.length()) S.user = v;
  if (arg(r, "upw").length()) S.userPw = arg(r, "upw");
  if (apw.length()) S.adminPw = apw;
  if (name.length()) S.name = name;
  S.aux = aux;
  S.maxLevel = (int16_t)lroundf(maxDb * 10);
  S.brightness = bri;
  S.offWhenMixerOff = arg(r, "off") == "1";
  S.reverse = arg(r, "rev") == "1";
  settings::save();

  if (S.name != oldName) s_restartAt = millis() + 1500;              // new network name: restart
  else if (S.ssid != oldSsid || S.wifiPw != oldWpw) net::reconnect();
  if (oldLink != S.host + "|" + S.user + "|" + S.userPw + "|" + String(S.aux)) soundboard::restart();
  r->send(200, "text/plain", S.name != oldName ? "Saved. Restarting as " + S.name + ".local" : "Saved.");
}

// ---- firmware update ----
static String s_updErr;
static size_t s_markPos = 0;
static bool s_markFound = false;

static void scanMarker(const uint8_t *d, size_t n) {
  static const char M[] = KNOB_FW_MARKER "=";
  for (size_t i = 0; i < n && !s_markFound; i++) {
    s_markPos = d[i] == (uint8_t)M[s_markPos] ? s_markPos + 1 : (d[i] == (uint8_t)M[0] ? 1 : 0);
    if (s_markPos == sizeof(M) - 1) s_markFound = true;
  }
}

static void onUpload(AsyncWebServerRequest *r, const String &fn, size_t index, uint8_t *data, size_t len, bool final) {
  if (!index) {
    s_updErr = ""; s_markPos = 0; s_markFound = false;
    if (S.adminPw.length() && !r->authenticate("admin", S.adminPw.c_str())) { s_updErr = "Not signed in."; return; }
    String l = fn; l.toLowerCase();
    if (l.endsWith("-usb.bin") || l.endsWith(".merged.bin")) { s_updErr = "That's the USB image. Choose the -ota.bin file."; return; }
    if (!l.endsWith(".bin")) { s_updErr = "Choose a firmware .bin file."; return; }
    if (Update.isRunning()) Update.abort();
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) { s_updErr = "Couldn't start the update."; return; }
  }
  if (s_updErr.length()) return;
  scanMarker(data, len);
  if (Update.write(data, len) != len) { s_updErr = "Writing failed."; Update.abort(); return; }
  if (final) {
    if (!s_markFound) { s_updErr = "That isn't volume knob firmware (wrong file?)."; Update.abort(); return; }
    if (!Update.end(true)) { s_updErr = "The file didn't check out."; return; }
  }
}

void begin() {
  esp_ota_img_states_t st;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK)
    s_pendingVerify = st == ESP_OTA_IMG_PENDING_VERIFY;

  auto page = [](const char *html) {
    return [html](AsyncWebServerRequest *r) {
      if (!allowed(r)) return;
      AsyncWebServerResponse *res = r->beginResponse(200, "text/html", (const uint8_t *)html, strlen(html));
      res->addHeader("Cache-Control", "no-store");
      r->send(res);
    };
  };
  server.on("/", HTTP_GET, page(STATUS_PAGE));
  server.on("/settings", HTTP_GET, page(SETTINGS_PAGE));
  server.on("/update", HTTP_GET, page(UPDATE_PAGE));
  server.on("/touch.css", HTTP_GET, [](AsyncWebServerRequest *r) {     // the soundboard's stylesheet
    AsyncWebServerResponse *res = r->beginResponse(200, "text/css", (const uint8_t *)TOUCH_CSS, strlen(TOUCH_CSS));
    res->addHeader("Cache-Control", "max-age=86400");
    r->send(res);
  });
  server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    r->send(200, "application/json", statusJson());
  });
  server.on("/api/settings", HTTP_POST, saveSettings);
  server.on("/api/restart", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    s_restartAt = millis() + 800;
    r->send(200, "text/plain", "Restarting.");
  });
  server.on("/api/factory", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    if (arg(r, "confirm") != "RESET") { r->send(400, "text/plain", "Type RESET to confirm."); return; }
    settings::factoryReset();
    s_restartAt = millis() + 800;
    r->send(200, "text/plain", "Settings erased. Restarting with the setup hotspot.");
  });
  server.on("/api/update", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (s_updErr.length() || Update.hasError()) { r->send(400, "text/plain", s_updErr.length() ? s_updErr : String("Update failed.")); return; }
    s_restartAt = millis() + 1000;
    r->send(200, "text/plain", "Updated. Restarting.");
  }, onUpload);
  server.onNotFound([](AsyncWebServerRequest *r) {
    if (net::hotspotOn()) r->redirect("http://" + WiFi.softAPIP().toString() + "/");   // setup hotspot: anything opens the page
    else r->send(404, "text/plain", "Not found");
  });
  server.begin();
}

void loop() {
  if (s_restartAt && (int32_t)(millis() - s_restartAt) >= 0) { delay(100); ESP.restart(); }
  // New firmware counts as good after 30 s running with the web page up.
  if (s_pendingVerify && millis() > 30000) {
    esp_ota_mark_app_valid_cancel_rollback();
    s_pendingVerify = false;
    Serial.println("ota: new firmware confirmed");
  }
}

}  // namespace web
