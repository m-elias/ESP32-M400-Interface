// SPDX-License-Identifier: GPL-3.0-or-later
#include "web.h"
#include "web_styles.h"
#include "web_page.h"
#include "settings.h"
#include "net.h"
#include "soundboard.h"
#include "config.h"
#include "ota.h"
#include <ESPAsyncWebServer.h>
#include <WiFi.h>

// v0.1.x checked uploads for this older marker: keep it in the image so they accept this firmware.
extern "C" const char KNOB_OLD_FW_MARKER[] __attribute__((used)) = "M400VOLUMEKNOB=" FW_VERSION;

namespace web {

using settings::S;

static AsyncWebServer server(80);
static constexpr const char *ACCENT_DEFAULT = "#4a8fcc";

// ---------------------------------------------------------------- helpers ----

static String esc(const String &s) {
  String o;
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o;
}
static String arg(AsyncWebServerRequest *r, const char *n) {
  return r->hasParam(n, true) ? r->getParam(n, true)->value() : String();
}
static void sendText(AsyncWebServerRequest *r, int code, const String &t) { r->send(code, "text/plain", t); }
static void sendJson(AsyncWebServerRequest *r, const String &j) {
  AsyncWebServerResponse *res = r->beginResponse(200, "application/json", j);
  res->addHeader("Cache-Control", "no-store");
  r->send(res);
}
// "" → 200 "OK", anything else → 400 with that text
static void sendResult(AsyncWebServerRequest *r, const String &err, const String &ok = "OK") {
  if (err.length()) sendText(r, 400, err); else sendText(r, 200, ok);
}

// ---------------------------------------------------------------- sign-in ----
// Like the soundboard: one admin password (stored hashed), then a session cookie.
// Sessions live in RAM, so a restart signs everyone out.

static constexpr int MAX_SESSIONS = 8;
static String s_sessions[MAX_SESSIONS];
static int s_nextSession = 0;
static uint8_t s_fails = 0;
static uint32_t s_lockUntil = 0;

static bool adminSet() { return S.adminHash.length() > 0; }

static String cookieToken(AsyncWebServerRequest *r) {
  if (!r->hasHeader("Cookie")) return String();
  const String c = r->getHeader("Cookie")->value();
  int i = c.indexOf("knob=");
  if (i < 0) return String();
  int e = c.indexOf(';', i);
  return c.substring(i + 5, e < 0 ? c.length() : e);
}
static bool signedIn(AsyncWebServerRequest *r) {
  const String t = cookieToken(r);
  if (t.length() != 32) return false;
  for (auto &s : s_sessions) if (s == t) return true;
  return false;
}
static String newSession() {
  uint8_t b[16]; esp_fill_random(b, sizeof(b));
  char t[33];
  for (int i = 0; i < 16; i++) snprintf(t + i * 2, 3, "%02x", b[i]);
  s_sessions[s_nextSession] = t;
  s_nextSession = (s_nextSession + 1) % MAX_SESSIONS;
  return t;
}
static void signOutAll() { for (auto &s : s_sessions) s = ""; }
static void withSession(AsyncWebServerResponse *res) {
  res->addHeader("Set-Cookie", "knob=" + newSession() + "; Path=/; HttpOnly; SameSite=Strict; Max-Age=2592000");
}

// No admin password yet: everything leads to the setup page. Otherwise: signed in, or the
// sign-in page (pages) / 401 (the API; the pages' script then goes to the sign-in page).
static bool allowed(AsyncWebServerRequest *r) {
  if (!adminSet()) {
    if (r->url().startsWith("/api/")) sendText(r, 403, "Create the admin password first.");
    else r->redirect("/setup");
    return false;
  }
  if (signedIn(r)) return true;
  if (r->url().startsWith("/api/")) sendText(r, 401, "Sign in first.");
  else r->redirect("/login?next=" + r->url());
  return false;
}

static String checkAdminPw(const String &pw) {
  if (pw.length() < 8) return "Use at least 8 characters.";
  if (pw.length() > 64) return "Use 64 characters or fewer.";
  return "";
}

// ---------------------------------------------------------------- JSON ----

static String knobJson() {
  const soundboard::Status st = soundboard::status();
  String j = "{\"conn\":\"" + String(soundboard::connText(st.conn)) + "\",\"up\":" + String(st.conn == soundboard::Conn::Up ? "true" : "false");
  j += ",\"msg\":\"" + esc(st.msg) + "\",\"mixerOk\":" + String(st.mixerOk ? "true" : "false") + ",\"sim\":" + String(st.sim ? "true" : "false");
  j += ",\"level\":" + (st.level == soundboard::LEVEL_UNKNOWN ? String("null") : st.level == soundboard::LEVEL_INF ? String("\"INF\"") : String(st.level));
  j += ",\"muted\":" + String((int)st.muted);
  j += ",\"host\":\"" + esc(S.host) + "\",\"user\":\"" + esc(S.user) + "\",\"upwSet\":" + String(S.userPw.length() ? "true" : "false");
  j += ",\"aux\":" + String(S.aux) + ",\"max\":" + String(S.maxLevel) + ",\"bri\":" + String(S.brightness);
  j += ",\"off\":" + String(S.offWhenMixerOff ? "true" : "false") + ",\"rev\":" + String(S.reverse ? "true" : "false") + "}";
  return j;
}
static String statusJson() {
  return "{\"fw\":\"" FW_VERSION "\"," + net::statusFields() + ",\"knob\":" + knobJson() + "}";
}

// Small reader for our own backup files: "key":"text" or "key":number/true/false.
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

static String backupJson(bool secrets) {
  String j = "{\"kind\":\"volume-knob-backup\",\"v\":1,\"fw\":\"" FW_VERSION "\"";
  j += ",\"name\":\"" + esc(S.name) + "\",\"ssid\":\"" + esc(S.ssid) + "\",\"host\":\"" + esc(S.host) + "\",\"user\":\"" + esc(S.user) + "\"";
  j += ",\"aux\":" + String(S.aux) + ",\"max\":" + String(S.maxLevel) + ",\"bri\":" + String(S.brightness);
  j += ",\"off\":" + String(S.offWhenMixerOff ? "true" : "false") + ",\"rev\":" + String(S.reverse ? "true" : "false");
  j += ",\"accent\":\"" + esc(S.accent) + "\"";
  if (secrets) j += ",\"wpw\":\"" + esc(S.wifiPw) + "\",\"upw\":\"" + esc(S.userPw) + "\",\"ahash\":\"" + esc(S.adminHash) + "\"";
  return j + "}";
}

static String restore(const String &j) {
  String v;
  if (!jget(j, "kind", v) || v != "volume-knob-backup") return "That file isn't a volume knob backup.";
  const String oldSsid = S.ssid, oldWpw = S.wifiPw, oldName = S.name;
  if (jget(j, "name", v) && v.length()) S.name = v;
  if (jget(j, "ssid", v)) S.ssid = v;
  if (jget(j, "wpw", v)) S.wifiPw = v;
  if (jget(j, "host", v) && v.length()) S.host = v;
  if (jget(j, "user", v) && v.length()) S.user = v;
  if (jget(j, "upw", v)) S.userPw = v;
  if (jget(j, "aux", v)) S.aux = constrain(v.toInt(), 1, 16);
  if (jget(j, "max", v)) S.maxLevel = constrain(v.toInt(), -800, 100);
  if (jget(j, "bri", v)) S.brightness = constrain(v.toInt(), 5, 100);
  if (jget(j, "off", v)) S.offWhenMixerOff = v == "true";
  if (jget(j, "rev", v)) S.reverse = v == "true";
  if (jget(j, "accent", v)) S.accent = v;
  if (jget(j, "ahash", v) && v.indexOf('$') > 0) S.adminHash = v;
  settings::save();
  soundboard::restart();
  if (S.ssid != oldSsid || S.wifiPw != oldWpw || S.name != oldName) ota::scheduleRestart(1500);
  return "";
}

// ---------------------------------------------------------------- routes ----

static void page(const char *url, const char *html) {
  server.on(url, HTTP_GET, [html](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    AsyncWebServerResponse *res = r->beginResponse(200, "text/html", (const uint8_t *)html, strlen(html));
    res->addHeader("Cache-Control", "no-store");
    r->send(res);
  });
}

void begin() {
  ota::begin();

  // ---- shared files (no sign-in needed) ----
  server.on("/touch.css", HTTP_GET, [](AsyncWebServerRequest *r) {
    AsyncWebServerResponse *res = r->beginResponse(200, "text/css", (const uint8_t *)TOUCH_CSS, strlen(TOUCH_CSS));
    res->addHeader("Cache-Control", "max-age=86400");
    r->send(res);
  });
  server.on("/nav.js", HTTP_GET, [](AsyncWebServerRequest *r) {
    AsyncWebServerResponse *res = r->beginResponse(200, "application/javascript", (const uint8_t *)NAV_JS, strlen(NAV_JS));
    res->addHeader("Cache-Control", "max-age=86400");
    r->send(res);
  });
  server.on("/theme.css", HTTP_GET, [](AsyncWebServerRequest *r) {
    AsyncWebServerResponse *res = r->beginResponse(200, "text/css", S.accent.length() ? ":root{--accent:" + S.accent + "}" : String(""));
    res->addHeader("Cache-Control", "no-cache");
    r->send(res);
  });

  // ---- pages ----
  page("/", STATUS_PAGE);
  page("/settings", SETTINGS_PAGE);
  page("/network", NETWORK_PAGE);
  page("/update", FIRMWARE_PAGE);
  server.on("/login", HTTP_GET, [](AsyncWebServerRequest *r) {
    if (!adminSet()) { r->redirect("/setup"); return; }
    if (signedIn(r)) { r->redirect("/"); return; }
    r->send(200, "text/html", (const uint8_t *)LOGIN_PAGE, strlen(LOGIN_PAGE));
  });
  server.on("/setup", HTTP_GET, [](AsyncWebServerRequest *r) {
    if (adminSet()) { r->redirect("/"); return; }
    r->send(200, "text/html", (const uint8_t *)SETUP_PAGE, strlen(SETUP_PAGE));
  });

  // ---- sign-in ----
  server.on("/api/me", HTTP_GET, [](AsyncWebServerRequest *r) {
    sendJson(r, String("{\"role\":\"") + (adminSet() && signedIn(r) ? "admin" : "none") + "\"}");
  });
  server.on("/api/setup", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (adminSet()) { sendText(r, 403, "The admin password is already set."); return; }
    const String pw = arg(r, "pw"), e = checkAdminPw(pw);
    if (e.length()) { sendText(r, 400, e); return; }
    S.adminHash = settings::hashPassword(pw);
    settings::save();
    AsyncWebServerResponse *res = r->beginResponse(200, "text/plain", "OK");
    withSession(res);
    r->send(res);
  });
  server.on("/api/login", HTTP_POST, [](AsyncWebServerRequest *r) {
    const uint32_t now = millis();
    if ((int32_t)(s_lockUntil - now) > 0) {
      sendText(r, 429, "Too many wrong passwords. Try again in " + String((s_lockUntil - now) / 1000 + 1) + " s.");
      return;
    }
    if (!adminSet() || !settings::passwordMatches(arg(r, "pw"), S.adminHash)) {
      if (++s_fails >= 5) { s_fails = 0; s_lockUntil = now + 30000; }
      sendText(r, 400, "Wrong password.");
      return;
    }
    s_fails = 0;
    AsyncWebServerResponse *res = r->beginResponse(200, "text/plain", "Signed in.");
    withSession(res);
    r->send(res);
  });
  server.on("/api/logout", HTTP_POST, [](AsyncWebServerRequest *r) {
    const String t = cookieToken(r);
    for (auto &s : s_sessions) if (t.length() && s == t) s = "";
    AsyncWebServerResponse *res = r->beginResponse(200, "text/plain", "Signed out.");
    res->addHeader("Set-Cookie", "knob=; Path=/; Max-Age=0");
    r->send(res);
  });
  server.on("/api/admin", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    if (!settings::passwordMatches(arg(r, "current"), S.adminHash)) { sendText(r, 400, "The current admin password is wrong."); return; }
    const String next = arg(r, "next"), e = checkAdminPw(next);
    if (e.length()) { sendText(r, 400, e); return; }
    S.adminHash = settings::hashPassword(next);
    settings::save();
    signOutAll();                                   // everyone else signs in again; this browser stays in
    AsyncWebServerResponse *res = r->beginResponse(200, "text/plain", "OK");
    withSession(res);
    r->send(res);
  });

  // ---- status and knob settings ----
  server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest *r) { if (allowed(r)) sendJson(r, statusJson()); });
  server.on("/api/knob", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    const String oldLink = S.host + "|" + S.user + "|" + S.userPw + "|" + String(S.aux);
    if (r->hasParam("host", true)) {
      String host = arg(r, "host"); host.trim();
      String user = arg(r, "user"); user.trim();
      const String upw = arg(r, "upw");
      const int aux = arg(r, "aux").toInt();
      if (!host.length()) { sendText(r, 400, "Enter the soundboard's address."); return; }
      if (!user.length() || user.length() > 16) { sendText(r, 400, "Account name: 1 to 16 characters."); return; }
      if (aux < 1 || aux > 16) { sendText(r, 400, "Mix: AUX 1 to 16."); return; }
      if (upw.length()) {
        if (upw.length() < 4 || upw.length() > 32) { sendText(r, 400, "Account password: 4 to 32 letters and numbers."); return; }
        for (char c : upw) if (!isalnum((unsigned char)c)) { sendText(r, 400, "Account password: letters and numbers only."); return; }
        if (upw.equalsIgnoreCase(user)) { sendText(r, 400, "Account password: pick something other than the account name."); return; }
        S.userPw = upw;
      }
      S.host = host; S.user = user; S.aux = aux;
    }
    if (r->hasParam("max", true)) {
      const float maxDb = arg(r, "max").toFloat();
      const int bri = arg(r, "bri").toInt();
      if (maxDb < -80 || maxDb > 10) { sendText(r, 400, "Max level: -80 to +10 dB."); return; }
      if (bri < 5 || bri > 100) { sendText(r, 400, "Brightness: 5 to 100 %."); return; }
      S.maxLevel = (int16_t)lroundf(maxDb * 10);
      S.brightness = bri;
      S.offWhenMixerOff = arg(r, "off") == "1";
      S.reverse = arg(r, "rev") == "1";
    }
    settings::save();
    if (oldLink != S.host + "|" + S.user + "|" + S.userPw + "|" + String(S.aux)) soundboard::restart();
    sendJson(r, knobJson());
  });
  server.on("/api/settings/ui", HTTP_GET, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    sendJson(r, "{\"accent\":\"" + (S.accent.length() ? S.accent : String(ACCENT_DEFAULT)) + "\",\"default\":\"" + ACCENT_DEFAULT + "\"}");
  });
  server.on("/api/settings/ui", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    String a = arg(r, "accent"); a.toLowerCase();
    if (a.length() != 7 || a[0] != '#') { sendText(r, 400, "Use a colour like #4a8fcc."); return; }
    for (int i = 1; i < 7; i++) if (!isxdigit((unsigned char)a[i])) { sendText(r, 400, "Use a colour like #4a8fcc."); return; }
    S.accent = a == ACCENT_DEFAULT ? String() : a;
    settings::save();
    sendText(r, 200, "OK");
  });

  // ---- network ----
  server.on("/api/scan", HTTP_GET, [](AsyncWebServerRequest *r) { if (allowed(r)) sendJson(r, net::scanJson()); });
  server.on("/api/wifi", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    String ssid = arg(r, "ssid"); ssid.trim();
    sendResult(r, net::join(ssid, arg(r, "pass")));
  });
  server.on("/api/hostname", HTTP_POST, [](AsyncWebServerRequest *r) { if (allowed(r)) sendResult(r, net::rename(arg(r, "name"))); });
  server.on("/api/forget", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    net::forget();
    sendText(r, 200, "OK");
  });

  // ---- device ----
  server.on("/api/restart", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    ota::scheduleRestart(800);
    sendText(r, 200, "Restarting.");
  });
  server.on("/api/factory", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    if (arg(r, "confirm") != "RESET") { sendText(r, 400, "Type RESET to confirm."); return; }
    settings::factoryReset();
    ota::scheduleRestart(800);
    sendText(r, 200, "Settings erased. Restarting with the setup hotspot.");
  });

  // ---- firmware (same as the soundboard: two slots, confirm after 30 s, switch back) ----
  server.on("/api/fw", HTTP_GET, [](AsyncWebServerRequest *r) { if (allowed(r)) sendJson(r, ota::infoJson()); });
  server.on("/api/fw/rollback", HTTP_POST, [](AsyncWebServerRequest *r) { if (allowed(r)) sendResult(r, ota::rollBackNow()); });
  static String s_updErr;
  server.on("/api/fw/upload", HTTP_POST,
    [](AsyncWebServerRequest *r) {
      if (!allowed(r)) return;
      if (s_updErr.length()) { sendText(r, 400, s_updErr); return; }
      ota::scheduleRestart(1500);
      sendText(r, 200, "Installed. Restarting.");
    },
    [](AsyncWebServerRequest *r, const String &fn, size_t index, uint8_t *data, size_t len, bool final) {
      if (!index) {
        s_updErr = signedIn(r) ? ota::uploadStart(fn, r->contentLength()) : String("Sign in first.");
      }
      if (s_updErr.length()) return;
      s_updErr = ota::uploadChunk(data, len, index);
      if (s_updErr.length()) return;
      if (final) s_updErr = ota::uploadFinish();
    });

  // ---- backup / restore ----
  server.on("/api/backup", HTTP_GET, [](AsyncWebServerRequest *r) {
    if (!allowed(r)) return;
    const bool secrets = r->hasParam("secrets") && r->getParam("secrets")->value() == "1";
    AsyncWebServerResponse *res = r->beginResponse(200, "application/json", backupJson(secrets));
    res->addHeader("Content-Disposition", "attachment; filename=\"" + S.name + "-backup.json\"");
    r->send(res);
  });
  static String s_body;
  server.on("/api/restore", HTTP_POST,
    [](AsyncWebServerRequest *r) {
      if (!allowed(r)) { s_body = ""; return; }
      const String e = restore(s_body);
      s_body = "";
      sendResult(r, e, "Restored. Settings that need it take effect after a restart (it restarts by itself if the network changed).");
    },
    nullptr,
    [](AsyncWebServerRequest *r, uint8_t *data, size_t len, size_t index, size_t total) {
      if (!index) s_body = "";
      if (total > 4096) return;
      s_body.concat((const char *)data, len);
    });

  server.onNotFound([](AsyncWebServerRequest *r) {
    if (net::hotspotOn() && !r->url().startsWith("/api/")) r->redirect("http://" + WiFi.softAPIP().toString() + "/");
    else sendText(r, 404, "Not found");
  });
  server.begin();
}

void loop() {
  ota::loop(true);
  if (millis() < 5) Serial.print(KNOB_OLD_FW_MARKER);   // never runs; keeps the marker in the image
}

void clearAdminPassword() {
  S.adminHash = "";
  settings::save();
  signOutAll();
}

}  // namespace web
