// Volume knob — web server. Built like the soundboard's web.cpp (same access check, sign-in,
// network, firmware and appearance routes), with the knob's own status and settings.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "web.h"
#include "net.h"
#include "eth.h"
#include "board.h"
#include "web_styles.h"
#include "web_page.h"
#include "ota.h"
#include "auth.h"
#include "app_config.h"
#include "settings.h"
#include "soundboard.h"
#include "config.h"
#include <memory>
#include <ESPAsyncWebServer.h>
#include <WiFi.h>

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

namespace web {

using settings::S;

static AsyncWebServer server(80);
static String s_uploadError;
static bool   s_uploadDone = false;
static bool   s_started = false;
static volatile uint32_t s_factoryResetAt = 0;
static constexpr const char *ACCENT_DEFAULT = "#4a8fcc";

bool started() { return s_started; }

void loop() {
  if (s_factoryResetAt && (int32_t)(millis() - s_factoryResetAt) >= 0) settings::factoryReset();
}

// ---- helpers (as in the soundboard's web.cpp) ---------------------------------

static void sendProgmem(AsyncWebServerRequest *req, const char *type, const char *data, bool cache) {
  AsyncWebServerResponse *r = req->beginResponse(200, type, (const uint8_t *)data, strlen_P(data));
  r->addHeader("Cache-Control", cache ? "max-age=86400" : "no-store");
  req->send(r);
}
static String formArg(AsyncWebServerRequest *req, const char *name) {
  return req->hasParam(name, true) ? req->getParam(name, true)->value() : String();
}
static void redirect(AsyncWebServerRequest *r, const String &to) {
  AsyncWebServerResponse *res = r->beginResponse(302, "text/plain", "");
  res->addHeader("Location", to);
  res->addHeader("Cache-Control", "no-store");
  r->send(res);
}
static void sendJson(AsyncWebServerRequest *r, const String &j) {
  AsyncWebServerResponse *res = r->beginResponse(200, "application/json", j);
  res->addHeader("Cache-Control", "no-store");
  r->send(res);
}
static void sendResult(AsyncWebServerRequest *r, const String &err, const String &okJson = String()) {
  if (err.length()) r->send(400, "text/plain", err);
  else if (okJson.length()) sendJson(r, okJson);
  else r->send(200, "text/plain", "ok");
}

static String knobJson() {
  const soundboard::Status st = soundboard::status();
  String j = "{\"conn\":\"" + String(soundboard::connText(st.conn)) + "\",\"up\":" + String(st.conn == soundboard::Conn::Up ? "true" : "false");
  j += ",\"msg\":\"" + net::jsonEscape(st.msg) + "\",\"mixerOk\":" + String(st.mixerOk ? "true" : "false") + ",\"sim\":" + String(st.sim ? "true" : "false");
  j += ",\"level\":" + (st.level == soundboard::LEVEL_UNKNOWN ? String("null") : st.level == soundboard::LEVEL_INF ? String("\"INF\"") : String(st.level));
  j += ",\"muted\":" + String((int)st.muted);
  j += ",\"host\":\"" + net::jsonEscape(S.host) + "\",\"user\":\"" + net::jsonEscape(S.user) + "\",\"upwSet\":" + String(S.userPw.length() ? "true" : "false");
  j += ",\"aux\":" + String(S.aux) + ",\"max\":" + String(S.maxLevel) + ",\"bri\":" + String(S.brightness);
  j += ",\"off\":" + String(S.offWhenMixerOff ? "true" : "false") + ",\"rev\":" + String(S.reverse ? "true" : "false");
  j += ",\"auxNames\":[";   // the M-400's names, "" until the soundboard has sent them
  for (int a = 1; a <= 16; a++) { if (a > 1) j += ','; j += "\"" + net::jsonEscape(soundboard::auxName(a)) + "\""; }
  j += "]}";
  return j;
}

// The soundboard's /api/status, plus the knob's own part.
static String statusJson() {
  const bool wl = net::wifiLinked();
  String j = "{";
  j += "\"fw\":\"" FW_VERSION "\",";
  j += "\"board\":\"" + net::jsonEscape(BOARD_NAME) + "\",";
  j += "\"mode\":\"" + String(net::modeName()) + "\",";
  j += "\"ssid\":\"" + net::jsonEscape(net::savedSsid()) + "\",";
  j += "\"hotspot\":\"" + net::hotspotSsid() + "\",";
  j += "\"host\":\"" + net::hostname() + "\",";
  j += "\"ip\":\"" + net::ip().toString() + "\",";
  j += "\"linked\":" + String(wl ? "true" : "false") + ",";
  j += "\"rssi\":" + String(net::rssi()) + ",";
  if (wl) j += "\"bssid\":\"" + WiFi.BSSIDstr() + "\",\"channel\":" + String(WiFi.channel()) + ",";
  j += "\"eth\":{\"ok\":false},";
  j += "\"closesIn\":" + String(net::hotspotClosesIn()) + ",";
  j += "\"uptime\":" + String(millis() / 1000) + ",";
  j += "\"heap\":" + String(ESP.getFreeHeap()) + ",";
  j += "\"knob\":" + knobJson();
  j += "}";
  return j;
}

// Captive-portal check URLs used by phones and laptops (as on the soundboard).
static const char *const PROBE_PATHS[] = {
  "/generate_204", "/gen_204",
  "/hotspot-detect.html", "/library/test/success.html",
  "/connecttest.txt", "/ncsi.txt", "/redirect",
  "/canonical.html", "/success.txt",
};
static void redirectToPortal(AsyncWebServerRequest *r) {
  AsyncWebServerResponse *res = r->beginResponse(302, "text/html",
      "<html><body><a href='http://192.168.4.1/'>" APP_NAME " setup</a></body></html>");
  res->addHeader("Location", "http://" + net::ip().toString() + "/");
  res->addHeader("Cache-Control", "no-store");
  r->send(res);
}

// ---- access control (as on the soundboard; the knob has only the admin) ----------

enum class Need { Public, Admin };

static Need needFor(const String &url) {
  if (url == "/theme.css") return Need::Public;
  if (url.startsWith("/api/")) {
    if (url == "/api/me" || url == "/api/setup" || url == "/api/logout" ||
        url == "/api/login" || url == "/api/login/names") return Need::Public;
    return Need::Admin;
  }
  if (url == "/" || url == "/network" || url == "/update" || url == "/settings") return Need::Admin;
  return Need::Public;   // /login, /setup, /touch.css, scripts, captive-portal probes
}

static void guard(AsyncWebServerRequest *r, ArMiddlewareNext next) {
  const String url = r->url();
  if (needFor(url) == Need::Public) { next(); return; }
  const bool api = url.startsWith("/api/");
  if (!auth::adminSet()) {                       // first run: set up the admin password
    if (api) r->send(401, "text/plain", "Set up the admin password first.");
    else redirect(r, "/setup");
    return;
  }
  if (auth::roleOf(r) == auth::Role::Admin) { next(); return; }
  if (api) r->send(401, "text/plain", "Please sign in.");
  else redirect(r, "/login?next=" + url);
}

// ---- routes ---------------------------------------------------------------------

static void addAuthRoutes() {
  server.on("/login", HTTP_GET, [](AsyncWebServerRequest *r) {
    if (!auth::adminSet()) redirect(r, "/setup"); else sendProgmem(r, "text/html", LOGIN_PAGE, false);
  });
  server.on("/setup", HTTP_GET, [](AsyncWebServerRequest *r) {
    if (auth::adminSet()) redirect(r, "/login"); else sendProgmem(r, "text/html", SETUP_PAGE, false);
  });
  server.on("/api/login/names", HTTP_GET, [](AsyncWebServerRequest *r) { sendJson(r, "[]"); });   // admin only
  server.on("/api/me", HTTP_GET, [](AsyncWebServerRequest *r) {
    const auth::Role role = auth::roleOf(r);
    String j = String("{\"role\":\"") + auth::roleName(role) + "\"";
    if (role == auth::Role::Admin) j += ",\"sessions\":" + String(auth::sessionCount());
    sendJson(r, j + "}");
  });
  server.on("/api/setup", HTTP_POST, [](AsyncWebServerRequest *r) {
    AsyncWebServerResponse *res = r->beginResponse(200, "text/plain", "ok");
    String e = auth::setupAdmin(formArg(r, "pw"), res);
    if (e.length()) { delete res; r->send(400, "text/plain", e); } else r->send(res);
  });
  server.on("/api/login", HTTP_POST, [](AsyncWebServerRequest *r) {
    auth::Role role = auth::Role::None;
    AsyncWebServerResponse *res = r->beginResponse(200, "text/plain", "ok");
    String e = auth::login(formArg(r, "name"), formArg(r, "pw"), res, role);
    if (e.length()) { delete res; r->send(400, "text/plain", e); return; }
    res->addHeader("X-Role", auth::roleName(role));
    r->send(res);
  });
  server.on("/api/logout", HTTP_POST, [](AsyncWebServerRequest *r) {
    AsyncWebServerResponse *res = r->beginResponse(200, "text/plain", "ok");
    auth::logout(r, res);
    r->send(res);
  });
  server.on("/api/users/admin", HTTP_POST, [](AsyncWebServerRequest *r) {
    sendResult(r, auth::changeAdminPassword(formArg(r, "current"), formArg(r, "next")));
  });
  server.on("/api/users/factoryreset", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (formArg(r, "confirm") != "RESET") { r->send(400, "text/plain", "Type RESET to confirm."); return; }
    r->send(200, "text/plain", "ok");
    s_factoryResetAt = millis() + 1500;   // after the reply has gone out
  });
  server.on("/api/users/signoutall", HTTP_POST, [](AsyncWebServerRequest *r) {
    auth::signOutAll();
    r->send(200, "text/plain", "ok");
  });
}

static void addFirmwareRoutes() {
  server.on("/update", HTTP_GET, [](AsyncWebServerRequest *r) { sendProgmem(r, "text/html", FIRMWARE_PAGE, false); });
  server.on("/api/fw", HTTP_GET, [](AsyncWebServerRequest *r) { sendJson(r, ota::infoJson()); });
  server.on("/api/fw/rollback", HTTP_POST, [](AsyncWebServerRequest *r) {
    String e = ota::rollBackNow();
    if (e.isEmpty()) r->send(200, "text/plain", "ok");
    else r->send(400, "text/plain", e);
  });
  server.on("/api/fw/upload", HTTP_POST,
    [](AsyncWebServerRequest *r) {
      if (s_uploadError.length()) {
        r->send(400, "text/plain", s_uploadError);
      } else if (!s_uploadDone) {
        r->send(400, "text/plain", "No firmware file received.");
      } else {
        r->send(200, "text/plain", "ok");
        ota::scheduleRestart();
      }
    },
    [](AsyncWebServerRequest *r, const String &filename, size_t index, uint8_t *data, size_t len, bool final) {
      if (index == 0) {
        s_uploadDone = false;
        s_uploadError = auth::roleOf(r) == auth::Role::Admin
            ? ota::uploadStart(filename, r->contentLength())
            : String("Admin sign-in needed.");
      }
      if (s_uploadError.length()) return;
      if (len) s_uploadError = ota::uploadChunk(data, len, index);
      if (s_uploadError.isEmpty() && final) {
        s_uploadError = ota::uploadFinish();
        s_uploadDone = s_uploadError.isEmpty();
      }
      if (s_uploadError.length()) ota::uploadAbort();
    });
}

static void addNetworkRoutes() {
  server.on("/network", HTTP_GET, [](AsyncWebServerRequest *r) { sendProgmem(r, "text/html", NETWORK_PAGE, false); });
  server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest *r) { sendJson(r, statusJson()); });
  server.on("/api/scan", HTTP_GET, [](AsyncWebServerRequest *r) { sendJson(r, net::scanJson()); });
  server.on("/api/wifi", HTTP_POST, [](AsyncWebServerRequest *r) {
    String ssid = formArg(r, "ssid"); ssid.trim();
    String pass = formArg(r, "pass");
    if (ssid.isEmpty() || ssid.length() > 32) { r->send(400, "text/plain", "Network name must be 1-32 characters."); return; }
    if (pass.length() && (pass.length() < 8 || pass.length() > 63)) {
      r->send(400, "text/plain", "Wi-Fi passwords are 8-63 characters (or blank for an open network)."); return;
    }
    net::requestConnect(ssid, pass);
    r->send(200, "text/plain", "ok");
  });
  server.on("/api/hostname", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (net::setHostname(formArg(r, "name"))) r->send(200, "text/plain", "ok");
    else r->send(400, "text/plain", "Use 1-32 letters, numbers or dashes (not at the start or end).");
  });
  server.on("/api/forget", HTTP_POST, [](AsyncWebServerRequest *r) {
    net::requestForget();
    r->send(200, "text/plain", "ok");
  });
}

static void addAppearanceRoutes() {
  server.on("/theme.css", HTTP_GET, [](AsyncWebServerRequest *r) {
    AsyncWebServerResponse *res = r->beginResponse(200, "text/css", S.accent.length() ? ":root{--accent:" + S.accent + "}" : String(""));
    res->addHeader("Cache-Control", "no-cache");
    r->send(res);
  });
  server.on("/api/settings/ui", HTTP_GET, [](AsyncWebServerRequest *r) {
    sendJson(r, "{\"accent\":\"" + (S.accent.length() ? S.accent : String(ACCENT_DEFAULT)) + "\",\"default\":\"" + ACCENT_DEFAULT + "\"}");
  });
  server.on("/api/settings/ui", HTTP_POST, [](AsyncWebServerRequest *r) {
    String a = formArg(r, "accent"); a.toLowerCase();
    bool ok = a.length() == 7 && a[0] == '#';
    for (int i = 1; ok && i < 7; i++) ok = isxdigit((unsigned char)a[i]);
    if (!ok) { r->send(400, "text/plain", "Use a colour like #4a8fcc."); return; }
    S.accent = a == ACCENT_DEFAULT ? String() : a;
    settings::save();
    r->send(200, "text/plain", "ok");
  });
}

// ---- the knob's own: status page, settings, backup -------------------------------

static String backupJson(bool secrets) {
  String j = "{\"kind\":\"volume-knob-backup\",\"v\":2,\"fw\":\"" FW_VERSION "\"";
  j += ",\"host\":\"" + net::jsonEscape(S.host) + "\",\"user\":\"" + net::jsonEscape(S.user) + "\"";
  j += ",\"aux\":" + String(S.aux) + ",\"max\":" + String(S.maxLevel) + ",\"bri\":" + String(S.brightness);
  j += ",\"off\":" + String(S.offWhenMixerOff ? "true" : "false") + ",\"dir\":" + String(S.reverse ? "true" : "false");
  j += ",\"accent\":\"" + net::jsonEscape(S.accent) + "\"";
  if (secrets) {
    j += ",\"name\":\"" + net::jsonEscape(net::hostname()) + "\",\"ssid\":\"" + net::jsonEscape(net::savedSsid()) + "\"";
    j += ",\"wpw\":\"" + net::jsonEscape(net::savedPass()) + "\",\"upw\":\"" + net::jsonEscape(S.userPw) + "\"";
    j += ",\"admin\":\"" + net::jsonEscape(auth::adminHash()) + "\"";
  }
  return j + "}";
}

// Our own backup files: "key":"text" or "key":number/true/false.
static bool jget(const String &j, const char *key, String &out) {
  const String k = String("\"") + key + "\":";
  int i = j.indexOf(k);
  if (i < 0) return false;
  i += k.length();
  while (i < (int)j.length() && j[i] == ' ') i++;
  if (j[i] == '"') {
    out = "";
    for (i++; i < (int)j.length() && j[i] != '"'; i++) {
      if (j[i] == '\\' && i + 1 < (int)j.length()) i++;
      out += j[i];
    }
    return true;
  }
  int e = i;
  while (e < (int)j.length() && j[e] != ',' && j[e] != '}') e++;
  out = j.substring(i, e); out.trim();
  return true;
}

static String restore(const String &j) {
  String v;
  if (!jget(j, "kind", v) || v != "volume-knob-backup") return "That file isn't a volume knob backup.";
  if (jget(j, "host", v) && v.length()) S.host = v;
  if (jget(j, "user", v) && v.length()) S.user = v;
  if (jget(j, "upw", v)) S.userPw = v;
  if (jget(j, "aux", v)) S.aux = constrain(v.toInt(), 1, 16);
  if (jget(j, "max", v)) S.maxLevel = constrain(v.toInt(), -800, 100);
  if (jget(j, "bri", v)) S.brightness = constrain(v.toInt(), 5, 100);
  if (jget(j, "off", v)) S.offWhenMixerOff = v == "true";
  if (jget(j, "dir", v)) S.reverse = v == "true";
  else if (jget(j, "rev", v)) S.reverse = v != "true";   // backups from v0.2.3 and older: opposite meaning
  if (jget(j, "accent", v)) S.accent = v;
  settings::save();
  soundboard::restart();
  if (jget(j, "admin", v) && v.length()) auth::importAdminHash(v);
  if (jget(j, "name", v) && v.length()) net::setHostname(v);
  String ssid, wpw;
  if (jget(j, "ssid", ssid) && ssid.length() && ssid != net::savedSsid()) {
    jget(j, "wpw", wpw);
    net::requestConnect(ssid, wpw);
  }
  return "";
}

static void addKnobRoutes() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *r) { sendProgmem(r, "text/html", STATUS_PAGE, false); });
  server.on("/settings", HTTP_GET, [](AsyncWebServerRequest *r) { sendProgmem(r, "text/html", SETTINGS_PAGE, false); });
  server.on("/api/restart", HTTP_POST, [](AsyncWebServerRequest *r) {
    r->send(200, "text/plain", "ok");
    ota::scheduleRestart(800);
  });
  server.on("/api/knob", HTTP_POST, [](AsyncWebServerRequest *r) {
    const String oldLink = S.host + "|" + S.user + "|" + S.userPw + "|" + String(S.aux);
    if (r->hasParam("host", true)) {
      String host = formArg(r, "host"); host.trim();
      String user = formArg(r, "user"); user.trim();
      const String upw = formArg(r, "upw");
      const int aux = formArg(r, "aux").toInt();
      if (!host.length()) { r->send(400, "text/plain", "Enter the soundboard's address."); return; }
      if (!user.length() || user.length() > 16) { r->send(400, "text/plain", "Account name: 1 to 16 characters."); return; }
      if (aux < 1 || aux > 16) { r->send(400, "text/plain", "Mix: AUX 1 to 16."); return; }
      if (upw.length()) {
        if (upw.length() < 4 || upw.length() > 32) { r->send(400, "text/plain", "Account password: 4 to 32 letters and numbers."); return; }
        for (char c : upw) if (!isalnum((unsigned char)c)) { r->send(400, "text/plain", "Account password: letters and numbers only."); return; }
        if (upw.equalsIgnoreCase(user)) { r->send(400, "text/plain", "Account password: pick something other than the account name."); return; }
        S.userPw = upw;
      }
      S.host = host; S.user = user; S.aux = aux;
    }
    if (r->hasParam("max", true)) {
      const float maxDb = formArg(r, "max").toFloat();
      const int bri = formArg(r, "bri").toInt();
      if (maxDb < -80 || maxDb > 10) { r->send(400, "text/plain", "Max level: -80 to +10 dB."); return; }
      if (bri < 5 || bri > 100) { r->send(400, "text/plain", "Brightness: 5 to 100 %."); return; }
      S.maxLevel = (int16_t)lroundf(maxDb * 10);
      S.brightness = bri;
      S.offWhenMixerOff = formArg(r, "off") == "1";
      S.reverse = formArg(r, "rev") == "1";
    }
    settings::save();
    if (oldLink != S.host + "|" + S.user + "|" + S.userPw + "|" + String(S.aux)) soundboard::restart();
    sendJson(r, knobJson());
  });
  server.on("/api/backup", HTTP_GET, [](AsyncWebServerRequest *r) {
    const bool secrets = r->hasParam("secrets") && r->getParam("secrets")->value() == "1";
    AsyncWebServerResponse *res = r->beginResponse(200, "application/json", backupJson(secrets));
    res->addHeader("Content-Disposition", "attachment; filename=\"" + net::hostname() + "-backup.json\"");
    r->send(res);
  });
  static String s_body;
  server.on("/api/restore", HTTP_POST,
    [](AsyncWebServerRequest *r) {
      const String e = restore(s_body);
      s_body = "";
      if (e.length()) r->send(400, "text/plain", e);
      else r->send(200, "text/plain", "Restored.");
    },
    nullptr,
    [](AsyncWebServerRequest *r, uint8_t *data, size_t len, size_t index, size_t total) {
      if (!index) s_body = "";
      if (total > 4096) return;
      s_body.concat((const char *)data, len);
    });
}

void begin() {
  server.addMiddleware(guard);
  server.on("/touch.css", HTTP_GET, [](AsyncWebServerRequest *r) { sendProgmem(r, "text/css", TOUCH_CSS, true); });
  server.on("/nav.js", HTTP_GET, [](AsyncWebServerRequest *r) { sendProgmem(r, "application/javascript", NAV_JS, true); });
  addAuthRoutes();
  addFirmwareRoutes();
  addNetworkRoutes();
  addAppearanceRoutes();
  addKnobRoutes();
  for (const char *p : PROBE_PATHS)
    server.on(p, HTTP_ANY, [](AsyncWebServerRequest *r) {
      if (net::mode() == net::Mode::Hotspot) redirectToPortal(r); else r->send(204);
    });
  server.onNotFound([](AsyncWebServerRequest *r) {
    if (net::mode() == net::Mode::Hotspot && !r->url().startsWith("/api/")) redirectToPortal(r);
    else r->send(404, "text/plain", "Not found");
  });
  server.begin();
  s_started = true;
}

}  // namespace web

// v0.1.x checked uploads for this older marker: keep it in the image so they accept this firmware.
extern "C" const char KNOB_OLD_FW_MARKER[] __attribute__((used)) = "M400VOLUMEKNOB=" FW_VERSION;
