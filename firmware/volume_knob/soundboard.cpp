// SPDX-License-Identifier: GPL-3.0-or-later
#include "soundboard.h"
#include "src/webui/net.h"
#include "settings.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <mutex>

namespace soundboard {

using settings::S;

static std::mutex mtx;
static Status s_st = {Conn::NoWifi, false, false, LEVEL_UNKNOWN, -1, 0, ""};
static volatile bool s_restart = false;
// The link settings this session uses: a copy (the web server may change S meanwhile).
static String L_host, L_user, L_pw;
static volatile bool s_signedIn = false;    // the sign-in worked (shown on the Settings page)
static volatile bool s_wantMixes = false;   // the Settings page opened: read the account's mixes again
static volatile uint32_t s_mixesVer = 0;    // counts readings of them, so the page knows a fresh one came

// Changes from the knob, sent by the task (latest wins).
static bool s_wantLevel = false, s_wantMute = false;
static int16_t s_outLevel = 0;
static bool s_outMute = false;
static uint32_t s_localAt = 0;              // last change made on the knob

static constexpr uint32_t ECHO_HOLD_MS = 900;   // ignore the soundboard's level for this long after a turn
static constexpr uint32_t QUIET_MS = 5000;      // no message for this long: connection is dead

const char *connText(Conn c) {
  switch (c) {
    case Conn::NoWifi:     return "No Wi-Fi";
    case Conn::Finding:    return "Connecting";
    case Conn::Up:         return "Connected";
    case Conn::CantFind:   return "Can't reach the soundboard";
    case Conn::BadLogin:   return "Sign-in refused";
    case Conn::MustChange: return "Couldn't set the password";
    case Conn::NotAllowed: return "Mix not allowed";
    case Conn::Busy:       return "Soundboard busy";
  }
  return "";
}

Status status() { std::lock_guard<std::mutex> lk(mtx); return s_st; }

void setLevel(int16_t t) {
  std::lock_guard<std::mutex> lk(mtx);
  s_st.level = t; s_outLevel = t; s_wantLevel = true; s_localAt = millis();
}
void setMute(bool m) {
  std::lock_guard<std::mutex> lk(mtx);
  s_st.muted = m; s_outMute = m; s_wantMute = true; s_localAt = millis();
}
void restart() { s_restart = true; s_signedIn = false; }
bool signedIn() { return s_signedIn; }
void refreshMixes() { s_wantMixes = true; }
uint32_t mixesVersion() { return s_mixesVer; }

static void setConn(Conn c, const char *msg = "") {
  std::lock_guard<std::mutex> lk(mtx);
  if (s_st.conn != c) Serial.printf("link: %s %s\r\n", connText(c), msg);
  s_st.conn = c;
  strlcpy(s_st.msg, msg, sizeof(s_st.msg));
  if (c == Conn::NoWifi || c == Conn::CantFind || c == Conn::BadLogin || c == Conn::MustChange) s_signedIn = false;
  if (c != Conn::Up) { s_st.mixerOk = false; }
}

// ---------------------------------------------------------------- HTTP (sign-in) ----

static IPAddress s_ip;
static String s_cookie;

static IPAddress s_lastIp;   // last address that answered: used if a later look-up fails

// Finds the soundboard's address. Names ending .local are looked up with mDNS twice over
// (the network library's resolver, then a direct mDNS query, a few tries), since one
// missed multicast reply is common on Wi-Fi.
static bool resolve(String &why) {
  String h = L_host; h.trim();
  if (h.startsWith("http://")) h = h.substring(7);
  int slash = h.indexOf('/'); if (slash >= 0) h = h.substring(0, slash);
  if (s_ip.fromString(h)) return true;
  IPAddress a;
  if (WiFi.hostByName(h.c_str(), a) == 1 && a != IPAddress()) { s_ip = a; Serial.printf("link: %s is %s\r\n", h.c_str(), a.toString().c_str()); return true; }
  if (h.endsWith(".local")) {
    for (int i = 0; i < 3 && !s_restart; i++) {
      a = MDNS.queryHost(h.substring(0, h.length() - 6), 1500);
      if (a != IPAddress()) { s_ip = a; Serial.printf("link: %s is %s (mDNS)\r\n", h.c_str(), a.toString().c_str()); return true; }
    }
  }
  if (s_lastIp != IPAddress()) {
    s_ip = s_lastIp;
    Serial.printf("link: %s not found, trying its last address %s\r\n", h.c_str(), s_ip.toString().c_str());
    return true;
  }
  why = h + " wasn't found. Try its IP address instead.";
  return false;
}

static String urlEnc(const String &s) {
  String o; char b[4];
  for (char c : s) {
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') o += c;
    else { snprintf(b, sizeof(b), "%%%02X", (uint8_t)c); o += b; }
  }
  return o;
}

// One request; returns the status code (0 = no answer), the body, and any session cookie.
static int http(const char *method, const char *path, const String &body, String &out) {
  WiFiClient c;
  c.setTimeout(4000);   // milliseconds (Stream), not seconds
  if (!c.connect(s_ip, 80, 3000)) return 0;
  String req = String(method) + " " + path + " HTTP/1.1\r\nHost: " + L_host + "\r\nConnection: close\r\n";
  if (s_cookie.length()) req += "Cookie: " + s_cookie + "\r\n";
  if (body.length()) req += "Content-Type: application/x-www-form-urlencoded\r\nContent-Length: " + String(body.length()) + "\r\n";
  req += "\r\n" + body;
  c.print(req);
  String line = c.readStringUntil('\n');
  int code = line.length() > 12 ? line.substring(9, 12).toInt() : 0;
  while (c.connected() || c.available()) {
    line = c.readStringUntil('\n');
    line.trim();
    if (!line.length()) break;
    if (line.startsWith("Set-Cookie:") || line.startsWith("set-cookie:")) {
      String v = line.substring(11); v.trim();
      int semi = v.indexOf(';');
      if (semi > 0) v = v.substring(0, semi);
      if (v.indexOf('=') > 0 && !v.endsWith("=")) s_cookie = v;
    }
  }
  out = "";
  uint32_t t0 = millis();
  while ((c.connected() || c.available()) && out.length() < 2048 && millis() - t0 < 3000) {
    while (c.available() && out.length() < 2048) out += (char)c.read();
    delay(1);
  }
  c.stop();
  return code;
}

// ---------------------------------------------------------------- websocket ----

static WiFiClient ws;
static String s_rx;                  // message being received
static uint8_t s_rxOp = 0;

static bool wsSend(const String &text) {
  const size_t n = text.length();
  if (n > 125) return false;          // our messages are short
  uint8_t h[6] = {0x81, (uint8_t)(0x80 | n)};
  uint32_t key = esp_random();
  memcpy(h + 2, &key, 4);
  uint8_t buf[6 + 125];
  memcpy(buf, h, 6);
  for (size_t i = 0; i < n; i++) buf[6 + i] = text[i] ^ h[2 + (i & 3)];
  return ws.write(buf, 6 + n) == 6 + n;
}
static void wsControl(uint8_t op, const uint8_t *p, size_t n) {   // pong / close reply
  uint8_t buf[6 + 125]; uint32_t key = esp_random();
  if (n > 125) n = 125;
  buf[0] = 0x80 | op; buf[1] = 0x80 | n; memcpy(buf + 2, &key, 4);
  for (size_t i = 0; i < n; i++) buf[6 + i] = p[i] ^ buf[2 + (i & 3)];
  ws.write(buf, 6 + n);
}

static bool readExact(uint8_t *d, size_t n, uint32_t ms = 1500) {
  uint32_t t0 = millis();
  size_t got = 0;
  while (got < n) {
    int a = ws.available();
    if (a > 0) got += ws.read(d + got, n - got);
    else if (!ws.connected() || millis() - t0 > ms) return false;
    else delay(1);
  }
  return true;
}

static String s_wsReply;   // first line of a refused live-connection reply

static bool wsOpen() {
  s_wsReply = "";
  ws.stop();
  ws.setTimeout(4000);  // milliseconds (Stream), not seconds
  if (!ws.connect(s_ip, 80, 3000)) return false;
  ws.setNoDelay(true);
  uint8_t k[16]; esp_fill_random(k, sizeof(k));
  static const char *b64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  String key;
  for (int i = 0; i < 15; i += 3) {
    uint32_t v = (k[i] << 16) | (k[i + 1] << 8) | k[i + 2];
    for (int j = 18; j >= 0; j -= 6) key += b64[(v >> j) & 63];
  }
  key += b64[k[15] >> 2]; key += b64[(k[15] & 3) << 4]; key += "==";
  ws.print("GET /ws HTTP/1.1\r\nHost: " + L_host + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
           "Sec-WebSocket-Key: " + key + "\r\nSec-WebSocket-Version: 13\r\nCookie: " + s_cookie + "\r\n\r\n");
  String line = ws.readStringUntil('\n');
  if (line.indexOf(" 101") < 0) { line.trim(); s_wsReply = line; ws.stop(); return false; }
  while (ws.connected()) { line = ws.readStringUntil('\n'); line.trim(); if (!line.length()) break; }
  s_rx = ""; s_rxOp = 0;
  return true;
}

// Reads one complete message if one is waiting. Returns false when the connection broke.
static bool wsPoll(String &msg, bool &got) {
  got = false;
  while (ws.available() >= 2) {
    uint8_t h[2];
    if (!readExact(h, 2)) return false;
    const bool fin = h[0] & 0x80;
    const uint8_t op = h[0] & 0x0f;
    uint64_t len = h[1] & 0x7f;
    if (len == 126) { uint8_t e[2]; if (!readExact(e, 2)) return false; len = (e[0] << 8) | e[1]; }
    else if (len == 127) { uint8_t e[8]; if (!readExact(e, 8)) return false; len = 0; for (int i = 0; i < 8; i++) len = (len << 8) | e[i]; }
    uint8_t mask[4] = {0, 0, 0, 0};
    const bool masked = h[1] & 0x80;
    if (masked && !readExact(mask, 4)) return false;
    // Payload: keep up to 6 KB of a message; skip the rest of anything larger.
    String part;
    uint8_t buf[256];
    uint64_t left = len, pos = 0;
    const bool keep = (op == 1 || op == 0) && s_rx.length() + len <= 6144;
    while (left) {
      size_t n = left > sizeof(buf) ? sizeof(buf) : (size_t)left;
      if (!readExact(buf, n, 3000)) return false;
      if (masked) for (size_t i = 0; i < n; i++) buf[i] ^= mask[(pos + i) & 3];
      if (keep || op >= 8) part.concat((const char *)buf, n);
      left -= n; pos += n;
    }
    if (op == 9) { wsControl(0xA, (const uint8_t *)part.c_str(), part.length()); continue; }   // ping
    if (op == 0xA) continue;                                                                   // pong
    if (op == 8) { wsControl(0x8, (const uint8_t *)part.c_str(), min<size_t>(part.length(), 2)); return false; }
    if (op == 1) { s_rx = ""; s_rxOp = 1; }
    if (!keep) { s_rxOp = 0; s_rx = ""; continue; }
    s_rx += part;
    if (fin && s_rxOp == 1) { msg = s_rx; s_rx = ""; s_rxOp = 0; got = true; return true; }
  }
  return ws.connected();
}

// ---------------------------------------------------------------- messages ----

static bool jsonField(const String &m, const char *key, String &out) {   // value as text, quotes removed
  String k = String("\"") + key + "\":";
  int i = m.indexOf(k);
  if (i < 0) return false;
  i += k.length();
  if (m[i] == '"') { int e = m.indexOf('"', i + 1); if (e < 0) return false; out = m.substring(i + 1, e); return true; }
  int e = i;
  while (e < (int)m.length() && m[e] != ',' && m[e] != '}' && m[e] != ']') e++;
  out = m.substring(i, e);
  return true;
}

static uint32_t s_lastMsg = 0;

// The M-400's aux names, from the soundboard's "names" message (kept between connections).
static String s_auxNames[16];

String auxName(int aux) {
  if (aux == 17) return "Main";
  if (aux < 1 || aux > 16) return String();
  std::lock_guard<std::mutex> lk(mtx);
  return s_auxNames[aux - 1];
}

// {"t":"names",...,"aux":["IEM1 L",...],...}
static void readAuxNames(const String &m) {
  int i = m.indexOf("\"aux\":[");
  if (i < 0) return;
  i += 7;
  String names[16];
  int n = 0;
  while (i < (int)m.length() && m[i] != ']' && n < 16) {
    if (m[i] != '"') { i++; continue; }
    String s;
    for (i++; i < (int)m.length() && m[i] != '"'; i++) {
      if (m[i] == '\\' && i + 1 < (int)m.length()) i++;
      s += m[i];
    }
    i++;
    s.trim();
    names[n++] = s;
  }
  std::lock_guard<std::mutex> lk(mtx);
  for (int a = 0; a < n; a++) s_auxNames[a] = names[a];
}

static void handle(const String &m) {
  s_lastMsg = millis();
  String t, v;
  if (!jsonField(m, "t", t)) return;
  if (t == "aux") {
    if (!jsonField(m, "a", v) || v.toInt() != S.aux) return;
    std::lock_guard<std::mutex> lk(mtx);
    const bool hold = millis() - s_localAt < ECHO_HOLD_MS || s_wantLevel || s_wantMute;
    if (!hold) {
      if (jsonField(m, "m", v)) s_st.level = v == "INF" ? LEVEL_INF : v == "null" ? LEVEL_UNKNOWN : (int16_t)v.toInt();
      if (jsonField(m, "mu", v)) s_st.muted = (int8_t)v.toInt();
    }
  } else if (t == "names") {
    readAuxNames(m);
  } else if (t == "link") {
    std::lock_guard<std::mutex> lk(mtx);
    if (jsonField(m, "state", v)) s_st.mixerOk = v == "ok";
    if (jsonField(m, "sim", v)) s_st.sim = v == "true";
  } else if (t == "err") {
    jsonField(m, "msg", v);
    setConn(Conn::NotAllowed, v.c_str());
  } else if (t == "full") {
    setConn(Conn::Busy);
  }
}

// ---------------------------------------------------------------- task ----

static void wait(uint32_t ms) {   // ends early for a restart, or (refused its mix) for a fresh look at the mixes
  uint32_t t0 = millis();
  while (millis() - t0 < ms && !s_restart && !(s_wantMixes && s_st.conn == Conn::NotAllowed)) delay(50);
}

// The mixes the account may use, from its /api/me answer: kept for the Settings page's
// Mix list. An admin account may use every mix. 17 is the soundboard's main (FOH) mix.
// Returns false when the dial's own mix isn't one of them (then it says so).
static bool takeMixes(const String &body) {
  uint32_t allowed = 0;
  const int ai = body.indexOf("\"auxes\":[");
  if (ai >= 0) {
    for (int i = ai + 9; i < (int)body.length() && body[i] != ']';) {
      const int a = atoi(body.c_str() + i);
      if (a >= 1 && a <= 17) allowed |= 1UL << (a - 1);
      while (i < (int)body.length() && body[i] != ',' && body[i] != ']') i++;
      if (body[i] == ',') i++;
    }
  } else if (body.indexOf("\"role\":\"admin\"") >= 0) allowed = 0x1FFFF;
  s_signedIn = true;
  if (!S.allowedKnown || S.allowed != allowed) { S.allowed = allowed; settings::saveAllowed(); }
  s_mixesVer++;
  if (allowed >> (S.aux - 1) & 1) return true;
  const String m = (S.aux == 17 ? String("Main") : "AUX " + String(S.aux)) + " not allowed for " + L_user;
  setConn(Conn::NotAllowed, m.c_str());
  return false;
}

static void session() {
  setConn(Conn::Finding);
  String why;
  if (!resolve(why)) { setConn(Conn::CantFind, why.c_str()); wait(5000); return; }
  const String noAnswer = s_ip.toString() + " didn't answer the sign-in.";

  // Sign in (keep the cookie between connections; sign in again only when it's refused).
  String body;
  int code = s_cookie.length() ? http("GET", "/api/me", "", body) : 0;
  if (code != 200 || body.indexOf("\"role\":\"user\"") < 0 && body.indexOf("\"role\":\"admin\"") < 0) {
    s_cookie = "";
    code = http("POST", "/api/login", "name=" + urlEnc(L_user) + "&pw=" + urlEnc(L_pw), body);
    if (code == 0) { s_lastIp = IPAddress(); setConn(Conn::CantFind, noAnswer.c_str()); wait(5000); return; }
    if (code != 200 || !s_cookie.length()) {
      // A new or reset account's password is its name until it's changed: try that,
      // then set the knob's own password on it (below).
      String first;
      s_cookie = "";
      code = http("POST", "/api/login", "name=" + urlEnc(L_user) + "&pw=" + urlEnc(L_user), first);
      if (code != 200 || !s_cookie.length()) {
        body.trim();
        setConn(Conn::BadLogin, body.substring(0, 60).c_str());
        wait(60000);                  // slowly: the soundboard pauses a name after wrong passwords
        return;
      }
    }
    code = http("GET", "/api/me", "", body);
  }
  if (body.indexOf("\"mustChange\":true") >= 0) {
    // The account still has its first (or a reset) password: change it to the one in the knob's settings.
    String res;
    code = http("POST", "/api/me/password", "current=" + urlEnc(L_user) + "&next=" + urlEnc(L_pw), res);
    if (code != 200) {
      res.trim();
      setConn(Conn::MustChange, res.substring(0, 60).c_str());
      wait(30000);
      return;
    }
    Serial.println("link: set the account's password from the knob's settings");
    code = http("GET", "/api/me", "", body);
  }

  s_wantMixes = false;
  if (!takeMixes(body)) {
    // Not this account's mix (any more): look again now and then (it may get ticked),
    // or straight away when the Settings page opens.
    wait(20000);
    return;
  }

  if (!wsOpen()) {
    // Keep the sign-in unless it was refused: signing in again every few seconds
    // would fill the soundboard's sign-in list.
    if (s_wsReply.indexOf(" 401") >= 0 || s_wsReply.indexOf(" 403") >= 0) s_cookie = "";
    const String m = s_wsReply.length() ? "Live connection refused: " + s_wsReply
                                        : s_ip.toString() + " signed in, but no live connection.";
    Serial.printf("link: live connection failed: %s\r\n", m.c_str());
    setConn(Conn::CantFind, m.c_str());
    wait(5000);
    return;
  }
  s_lastIp = s_ip;
  wsSend("w:" + String(S.aux) + ",m");     // master and mute only: 2 polls, not 26
  { std::lock_guard<std::mutex> lk(mtx); s_st.upSince = millis(); s_st.level = LEVEL_UNKNOWN; s_st.muted = -1; }
  setConn(Conn::Up);
  s_lastMsg = millis();
  uint32_t lastSend = 0;

  while (!s_restart && net::wifiLinked()) {
    String msg; bool got;
    if (!wsPoll(msg, got)) break;
    if (got) { handle(msg); if (status().conn != Conn::Up) { wait(10000); break; } continue; }
    if (millis() - s_lastMsg > QUIET_MS) { Serial.println("link: soundboard went quiet"); break; }
    if (s_wantMixes) {   // the Settings page opened: its Mix list from the soundboard, fresh
      s_wantMixes = false;
      String b;
      if (http("GET", "/api/me", "", b) == 200 && !takeMixes(b)) break;   // no longer allowed: stop
    }
    if (millis() - lastSend >= 40) {
      bool sendL = false, sendM = false; int16_t l = 0; bool mu = false;
      { std::lock_guard<std::mutex> lk(mtx);
        sendL = s_wantLevel; sendM = s_wantMute; l = s_outLevel; mu = s_outMute;
        s_wantLevel = s_wantMute = false; }
      if (sendL) wsSend("m:" + String(S.aux) + "," + (l == LEVEL_INF ? String("INF") : String(l)));
      if (sendM) wsSend("u:" + String(S.aux) + "," + (mu ? "1" : "0"));
      if (sendL || sendM) { lastSend = millis(); std::lock_guard<std::mutex> lk(mtx); s_localAt = millis(); }
    }
    delay(5);
  }
  ws.stop();
}

static void task(void *) {
  for (;;) {
    if (s_restart) { s_restart = false; s_cookie = ""; ws.stop(); }
    if (!net::wifiLinked()) { setConn(Conn::NoWifi); delay(500); continue; }
    settings::linkCopy(L_host, L_user, L_pw);
    if (!L_pw.length()) { setConn(Conn::BadLogin, "No password set for the knob's account"); wait(2000); continue; }
    session();
    if (status().conn == Conn::Up) setConn(Conn::Finding);
    wait(1000);
  }
}

void begin() {
  xTaskCreatePinnedToCore(task, "link", 8192, nullptr, 1, nullptr, 0);
}

}  // namespace soundboard
