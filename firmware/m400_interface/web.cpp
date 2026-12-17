// ESP32-M400-Interface — the soundboard's own web pages and APIs.
// The shared parts (network, sign-in, firmware updates, styles, Network and Update
// pages) come from esp-webui-core in src/webui.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "web.h"
#include "board.h"
#include "web_pages.h"
#include "app_config.h"
#include "settings.h"
#include "mixer.h"
#include "users.h"
#include "icons.h"
#include "schedule.h"
#include "src/webui/webui.h"
#include "src/webui/net.h"
#include <Preferences.h>
#include <LittleFS.h>
#include <qrcode.h>
#include <mutex>
#include <memory>

namespace web {

using webui::sendProgmem;
using webui::sendJson;
using webui::sendResult;
using webui::formArg;
using webui::intArg;


static Preferences uiPrefs;   // "ui": icon version, admin's home-screen banner (the accent is the library's)
static uint32_t s_iconVer = 1;

static void wsLoop();

void loop() { wsLoop(); }

// ---- live updates (websocket) -------------------------------------------------
// The page tells the device what it shows; the device pushes what changed.
//   from the page:  "w:<aux>"            show this aux (0 = none)
//                   "s:<in>,<aux>,<lvl>" set a send (tenths of a dB, or INF)
//                   "m:<aux>,<lvl>"      set an aux master
//                   "l:<on>,<polls>"     traffic log on/off, with polls or not
//                   "r:<command>"        raw command for the test console
//                   "n"                  read every name again
//   to the page:    {"t":"names",...} {"t":"aux",...} {"t":"link",...} {"t":"log","e":[...]}
//                   {"t":"me"}  the musician's account changed: fetch /api/me again
// Musicians may only watch and change their allowed auxes; "l", "r" and "n"
// are admin only. A musician's page is closed when they're signed out.

static AsyncWebSocket ws("/ws");

struct Client {
  uint32_t id; uint8_t aux; bool log, polls; uint32_t auxVer, namesVer, logSeq, linkAt;
  int8_t user; uint16_t gen; uint32_t usersVer;   // user -1 = admin
};
// lwIP in this core allows 16 TCP connections in all, so about 12 open mix
// pages at once (phones drop theirs when the screen locks) plus a few for
// page loads.
static constexpr int MAX_PAGES = 12;
static Client     s_cl[MAX_PAGES];
static std::mutex s_clMtx;
// Sign-outs also close the live connections they cover (done in wsLoop): a page
// or the dial that was already connected must sign in again too.
static volatile bool     s_dropAll = false;
static volatile uint32_t s_dropUsers = 0;        // bit per musician slot
static_assert(users::MAX <= 32, "s_dropUsers has a bit per musician");
static void dropUser(int id) { if (id >= 0 && id < users::MAX) s_dropUsers |= 1UL << id; }

static Client *clientFor(uint32_t id, bool create) {   // s_clMtx held
  for (auto &c : s_cl) if (c.id == id) return &c;
  if (!create) return nullptr;
  for (auto &c : s_cl) if (!c.id) { c = Client{id, 0, false, false, 0, 0, 0, 0, -1, 0, 0}; return &c; }
  return nullptr;
}

static void wsEvent(AsyncWebSocket *, AsyncWebSocketClient *c, AwsEventType type, void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    const auth::Who who = auth::whoIs((AsyncWebServerRequest *)arg);
    std::lock_guard<std::mutex> lk(s_clMtx);
    Client *cl = clientFor(c->id(), true);
    if (!cl || who.role == auth::Role::None) {          // too many pages open / signed out
      if (!cl) c->text("{\"t\":\"full\"}");
      c->close(); return;
    }
    cl->user = who.role == auth::Role::User ? who.user : -1;
    cl->gen = who.gen;
    cl->usersVer = users::version();
    return;
  }
  if (type == WS_EVT_DISCONNECT) {
    std::lock_guard<std::mutex> lk(s_clMtx);
    if (Client *cl = clientFor(c->id(), false)) cl->id = 0;
    mixer::unwatch(c->id());
    return;
  }
  if (type != WS_EVT_DATA) return;
  AwsFrameInfo *fi = (AwsFrameInfo *)arg;
  if (!fi->final || fi->index != 0 || fi->len != len || fi->opcode != WS_TEXT || len > 80) return;
  char buf[81]; memcpy(buf, data, len); buf[len] = 0;
  const char k = buf[0];
  const char *v = len > 2 ? buf + 2 : "";
  int user = -1;
  { std::lock_guard<std::mutex> lk(s_clMtx);
    Client *cl = clientFor(c->id(), false);
    if (!cl) return;
    user = cl->user; }
  if (user >= 0) {                                       // a musician: only their auxes
    if (k == 'l' || k == 'r' || k == 'n') return;
    int aux = k == 's' ? 0 : atoi(v);
    if (k == 's') { int in = 0; sscanf(v, "%d,%d", &in, &aux); }
    if (!(k == 'w' && aux == 0) && !users::allowed(user, aux)) {
      c->text("{\"t\":\"err\",\"msg\":\"That mix isn't one of yours.\"}");
      return;
    }
  }
  if (k == 'w') {
    const int aux = constrain(atoi(v), 0, mixer::AUXES);
    { std::lock_guard<std::mutex> lk(s_clMtx);
      if (Client *cl = clientFor(c->id(), false)) { cl->aux = aux; cl->auxVer = 0; } }
    mixer::watch(c->id(), aux);
  } else if (k == 's') {
    int in = 0, aux = 0; char lv[12] = "";
    if (sscanf(v, "%d,%d,%11s", &in, &aux, lv) == 3) {
      int16_t l = !strcmp(lv, "INF") ? mixer::LEVEL_INF : (int16_t)atoi(lv);
      mixer::setSend(in, aux, l);
    }
  } else if (k == 'm') {
    int aux = 0; char lv[12] = "";
    if (sscanf(v, "%d,%11s", &aux, lv) == 2)
      mixer::setAuxMaster(aux, !strcmp(lv, "INF") ? mixer::LEVEL_INF : (int16_t)atoi(lv));
  } else if (k == 'u') {                                 // "u:aux,0|1" mute the aux master
    int aux = 0, m = 0;
    if (sscanf(v, "%d,%d", &aux, &m) == 2) mixer::setAuxMute(aux, m != 0);
  } else if (k == 'l') {
    std::lock_guard<std::mutex> lk(s_clMtx);
    if (Client *cl = clientFor(c->id(), false)) {
      const bool was = cl->log;
      cl->log = v[0] == '1'; cl->polls = len > 4 && v[2] == '1';
      if (cl->log && !was) cl->logSeq = mixer::logSeq() > 60 ? mixer::logSeq() - 60 : 0;   // recent history
    }
  } else if (k == 'r') {
    String e = mixer::sendRaw(v);
    if (e.length()) c->text("{\"t\":\"err\",\"msg\":\"" + net::jsonEscape(e) + "\"}");
  } else if (k == 'n') {
    mixer::refreshNames();
  }
}

static void wsLoop() {
  static uint32_t lastRun = 0, lastCleanup = 0;
  const uint32_t now = millis();
  if (now - lastCleanup > 1000) { lastCleanup = now; ws.cleanupClients(MAX_PAGES); }
  if (now - lastRun < 50) return;
  lastRun = now;
  // Sign-outs since the last pass (taken even with nothing open, so they never hit a later connection).
  const bool dropAll = s_dropAll;
  const uint32_t dropUsers = s_dropUsers;
  s_dropAll = false; s_dropUsers = 0;
  if (!ws.count()) return;
  const uint32_t nv = mixer::namesVersion();
  std::lock_guard<std::mutex> lk(s_clMtx);
  bool polls = false;
  for (auto &cl : s_cl) if (cl.id && cl.log && cl.polls) polls = true;
  mixer::setLogPolls(polls);
  for (auto &cl : s_cl) {
    if (!cl.id) continue;
    AsyncWebSocketClient *c = ws.client(cl.id);
    if (!c) { mixer::unwatch(cl.id); cl.id = 0; continue; }
    if (dropAll || (cl.user >= 0 && (dropUsers >> cl.user) & 1)) { mixer::unwatch(cl.id); c->close(); cl.id = 0; continue; }
    if (cl.user >= 0 && cl.usersVer != users::version()) {   // their account changed
      cl.usersVer = users::version();
      if (!users::valid(cl.user, cl.gen)) { mixer::unwatch(cl.id); c->close(); cl.id = 0; continue; }
      if (cl.aux && !users::allowed(cl.user, cl.aux)) { cl.aux = 0; mixer::watch(cl.id, 0); }
      c->text("{\"t\":\"me\"}");
    }
    if (!c->canSend()) continue;                            // slow phone: catch up next time
    if (cl.namesVer != nv) { cl.namesVer = nv; c->text("{\"t\":\"names\"," + mixer::namesJson().substring(1)); }
    if (cl.aux) {
      const uint32_t av = mixer::auxVersion(cl.aux);
      if (av != cl.auxVer) { cl.auxVer = av; c->text("{\"t\":\"aux\"," + mixer::auxJson(cl.aux).substring(1)); }
    }
    if (now - cl.linkAt >= 1000) { cl.linkAt = now; c->text("{\"t\":\"link\"," + mixer::statusJson().substring(1)); }
    if (cl.log && mixer::logSeq() != cl.logSeq) {
      uint32_t last = 0;
      String e = mixer::logJson(cl.logSeq, cl.polls, last);
      cl.logSeq = last;
      if (e.length() > 2) c->text("{\"t\":\"log\",\"e\":" + e + "}");
    }
  }
}

static void addMixerRoutes() {
  ws.onEvent(wsEvent);
  ws.handleHandshake([](AsyncWebServerRequest *r) { return auth::roleOf(r) != auth::Role::None; });
  webui::server().addHandler(&ws);
  webui::server().on("/strips.js", HTTP_GET, [](AsyncWebServerRequest *r) { sendProgmem(r, "text/javascript", STRIPS_JS, true); });
  webui::server().on("/diag", HTTP_GET, [](AsyncWebServerRequest *r) { sendProgmem(r, "text/html", DIAG_PAGE, false); });
  webui::server().on("/settings", HTTP_GET, [](AsyncWebServerRequest *r) { sendProgmem(r, "text/html", SETTINGS_PAGE, false); });

  webui::server().on("/api/mixer/settings", HTTP_GET, [](AsyncWebServerRequest *r) { sendJson(r, mixer::settingsJson()); });
  webui::server().on("/api/mixer/settings", HTTP_POST, [](AsyncWebServerRequest *r) {
    mixer::Settings s = mixer::settings();
    String e;
    if (r->hasParam("baud", true) || r->hasParam("sim", true))
      e = mixer::setLink(r->hasParam("sim", true) ? formArg(r, "sim") == "1" : s.simulated,
                         intArg(r, "baud", s.baud), intArg(r, "timeout", s.timeoutMs), intArg(r, "gap", s.pollGapMs));
    if (e.isEmpty() && r->hasParam("shown", true)) e = mixer::setShown(formArg(r, "shown"));
    if (e.isEmpty() && r->hasParam("simLatency", true))
      e = mixer::setSim(intArg(r, "simLatency", s.simLatencyMs), intArg(r, "simDrop", s.simDropPct),
                        intArg(r, "simBusy", s.simBusyPct), intArg(r, "simActivity", s.simActivityS));
    sendResult(r, e, mixer::settingsJson());
  });
  webui::server().on("/api/mixer/raw", HTTP_POST, [](AsyncWebServerRequest *r) { sendResult(r, mixer::sendRaw(formArg(r, "cmd"))); });
  webui::server().on("/api/mixer/ping", HTTP_POST, [](AsyncWebServerRequest *r) { sendResult(r, mixer::pingStart(intArg(r, "n", 20))); });
  webui::server().on("/api/mixer/sweep", HTTP_POST, [](AsyncWebServerRequest *r) { sendResult(r, mixer::sweepStart(intArg(r, "aux", 1))); });
  webui::server().on("/api/mixer/test", HTTP_GET, [](AsyncWebServerRequest *r) { sendJson(r, mixer::pingJson()); });
  webui::server().on("/api/mixer/names", HTTP_GET, [](AsyncWebServerRequest *r) { sendJson(r, mixer::namesJson()); });
  webui::server().on("/api/mixer/names", HTTP_POST, [](AsyncWebServerRequest *r) { mixer::refreshNames(); r->send(200, "text/plain", "ok"); });
  webui::server().on("/api/mixer/clear", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (formArg(r, "what") == "log") mixer::clearLog(); else mixer::clearStats();
    r->send(200, "text/plain", "ok");
  });
  webui::server().on("/api/mixer/log.txt", HTTP_GET, [](AsyncWebServerRequest *r) {
    AsyncWebServerResponse *res = r->beginResponse(200, "text/plain", mixer::logText());
    res->addHeader("Content-Disposition", "attachment; filename=\"" + net::hostname() + "-mixer-log.txt\"");
    res->addHeader("Cache-Control", "no-store");
    r->send(res);
  });
  // After the /api/mixer/... routes: a plain "/api/mixer" handler also matches "/api/mixer/...".
  webui::server().on("/api/mixer", HTTP_GET, [](AsyncWebServerRequest *r) { sendJson(r, mixer::statusJson()); });
}

// ---- home-screen icon, app manifest, QR codes, sign-in card --------------------
// The default icons are built in; Settings > Appearance can replace them with
// one picture (the browser makes a 512 px JPEG and a 180 px PNG), kept in LittleFS. The
// icons are also offered as "maskable": phones cut them to their own shape
// (circle, squircle...), so the picture should keep its subject in the middle
// 80% (the Settings preview shows the shapes). Only
// small sizes: the file system is 128 kB, and a 512 px PNG from a browser
// canvas can nearly fill it.

static bool s_fs = false;
static String s_iconErr;
static File s_iconFile;

// A custom icon is two files: icon-512.jpg (JPEG keeps it small enough for the
// 128 kB file system; Android wants a large icon for home-screen shortcuts)
// and icon-180.png (iPhones, and the small icon links).
static bool customIcon() { return s_fs && LittleFS.exists("/icon-512.jpg") && LittleFS.exists("/icon-180.png"); }
static AsyncWebServerRequest *s_iconReq = nullptr;   // the upload in progress
// s_iconVer (declared at the top) goes on the icon addresses in the manifest
// and the pages, so a phone adding the page to its home screen fetches the new
// picture instead of one it kept from before.
static void bumpIconVer() { s_iconVer++; uiPrefs.putUInt("iconv", s_iconVer); webui::setIconVersion(s_iconVer); }

static void sendIcon(AsyncWebServerRequest *r, const char *file, const uint8_t *def, size_t len) {
  const bool jpg = String(file).endsWith(".jpg");
  AsyncWebServerResponse *res = s_fs && customIcon()
      ? r->beginResponse(LittleFS, file, jpg ? "image/jpeg" : "image/png")
      : r->beginResponse(200, "image/png", def, len);
  res->addHeader("Cache-Control", "no-cache");
  r->send(res);
}

static String manifestJson() {
  if (customIcon())
    return String("{\"name\":\"" APP_NAME "\",\"short_name\":\"Monitor Mix\",\"start_url\":\"/\",\"display\":\"standalone\","
                  "\"background_color\":\"#111827\",\"theme_color\":\"#111827\",\"icons\":["
                  "{\"src\":\"/icon-512.jpg?v=" + String(s_iconVer) + "\",\"sizes\":\"512x512\",\"type\":\"image/jpeg\",\"purpose\":\"any\"},"
                  "{\"src\":\"/icon-512.jpg?v=" + String(s_iconVer) + "\",\"sizes\":\"512x512\",\"type\":\"image/jpeg\",\"purpose\":\"maskable\"}]}");
  return String("{\"name\":\"" APP_NAME "\",\"short_name\":\"Monitor Mix\",\"start_url\":\"/\",\"display\":\"standalone\","
                "\"background_color\":\"#111827\",\"theme_color\":\"#111827\",\"icons\":["
                "{\"src\":\"/icon-192.png?v=" + String(s_iconVer) + "\",\"sizes\":\"192x192\",\"type\":\"image/png\"},"
                "{\"src\":\"/icon-512.png?v=" + String(s_iconVer) + "\",\"sizes\":\"512x512\",\"type\":\"image/png\"},"
                "{\"src\":\"/icon-512.png?v=" + String(s_iconVer) + "\",\"sizes\":\"512x512\",\"type\":\"image/png\",\"purpose\":\"maskable\"}]}");
}

// QR code as SVG. One code at a time (the encoder reports through a callback).
static std::mutex s_qrMtx;
static String *s_qrOut = nullptr;
static void qrToSvg(esp_qrcode_handle_t q) {
  const int n = esp_qrcode_get_size(q), b = 4;          // 4-module quiet zone
  String &o = *s_qrOut;
  const String px = String((n + 2 * b) * 8);           // a size as well as a viewBox: some browsers assume 300x150 otherwise
  o = "<svg xmlns='http://www.w3.org/2000/svg' width='" + px + "' height='" + px + "' viewBox='0 0 " + String(n + 2 * b) + " " + String(n + 2 * b) +
      "' shape-rendering='crispEdges'><rect width='100%' height='100%' fill='#fff'/><path fill='#000' d='";
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++) {
      if (!esp_qrcode_get_module(q, x, y)) continue;
      int run = 1;
      while (x + run < n && esp_qrcode_get_module(q, x + run, y)) run++;
      o += "M" + String(x + b) + " " + String(y + b) + "h" + String(run) + "v1h-" + String(run) + "z";
      x += run - 1;
    }
  o += "'/></svg>";
}
static String qrSvg(const String &text) {
  std::lock_guard<std::mutex> lk(s_qrMtx);
  String out;
  s_qrOut = &out;
  esp_qrcode_config_t cfg = {};
  cfg.display_func = qrToSvg;
  cfg.max_qrcode_version = 10;
  cfg.qrcode_ecc_level = ESP_QRCODE_ECC_MED;
  const esp_err_t e = esp_qrcode_generate(&cfg, text.c_str());
  s_qrOut = nullptr;
  return e == ESP_OK ? out : String();
}

static void addPhoneRoutes() {
  s_fs = LittleFS.begin(true);
  uiPrefs.begin("ui", false);
  s_iconVer = uiPrefs.getUInt("iconv", 1);
  webui::setIconVersion(s_iconVer);
  if (!s_fs) Serial.println("LittleFS not available: custom icon off");
  webui::server().on("/icon-180.png", HTTP_GET, [](AsyncWebServerRequest *r) { sendIcon(r, "/icon-180.png", ICON_180, ICON_180_LEN); });
  webui::server().on("/icon-192.png", HTTP_GET, [](AsyncWebServerRequest *r) { sendIcon(r, "/icon-180.png", ICON_192, ICON_192_LEN); });
  webui::server().on("/icon-512.png", HTTP_GET, [](AsyncWebServerRequest *r) { sendIcon(r, "/icon-512.jpg", ICON_512, ICON_512_LEN); });
  webui::server().on("/icon-512.jpg", HTTP_GET, [](AsyncWebServerRequest *r) {
    if (customIcon()) sendIcon(r, "/icon-512.jpg", nullptr, 0); else r->redirect("/icon-512.png");
  });
  // Browser tabs: the small built-in note (a custom icon is for home screens).
  auto tab = [](AsyncWebServerRequest *r, const uint8_t *d, size_t n) {
    AsyncWebServerResponse *res = r->beginResponse(200, "image/png", d, n);
    res->addHeader("Cache-Control", "max-age=86400");
    r->send(res);
  };
  webui::server().on("/tab-32.png", HTTP_GET, [tab](AsyncWebServerRequest *r) { tab(r, TAB_32, TAB_32_LEN); });
  webui::server().on("/tab-48.png", HTTP_GET, [tab](AsyncWebServerRequest *r) { tab(r, TAB_48, TAB_48_LEN); });
  webui::server().on("/favicon.ico", HTTP_GET, [tab](AsyncWebServerRequest *r) { tab(r, TAB_32, TAB_32_LEN); });
  webui::server().on("/manifest.json", HTTP_GET, [](AsyncWebServerRequest *r) {
    AsyncWebServerResponse *res = r->beginResponse(200, "application/manifest+json", manifestJson());
    res->addHeader("Cache-Control", "no-cache");
    r->send(res);
  });
  webui::server().on("/api/qr.svg", HTTP_GET, [](AsyncWebServerRequest *r) {
    String t = r->hasParam("t") ? r->getParam("t")->value() : String();
    if (t.isEmpty() || t.length() > 200) { r->send(400, "text/plain", "Text missing or too long."); return; }
    String svg = qrSvg(t);
    if (svg.isEmpty()) { r->send(400, "text/plain", "Too long for a QR code."); return; }
    r->send(200, "image/svg+xml", svg);
  });
  webui::server().on("/card", HTTP_GET, [](AsyncWebServerRequest *r) { sendProgmem(r, "text/html", CARD_PAGE, false); });
  webui::server().on("/api/settings/icon", HTTP_GET, [](AsyncWebServerRequest *r) {
    sendJson(r, String("{\"custom\":") + (customIcon() ? "true" : "false") + ",\"fs\":" + (s_fs ? "true" : "false") +
                ",\"total\":" + String(s_fs ? LittleFS.totalBytes() : 0) + ",\"used\":" + String(s_fs ? LittleFS.usedBytes() : 0) + "}");
  });
  webui::server().on("/api/settings/icon/default", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (s_fs) for (const char *f : {"/icon-192.png", "/icon-180.png", "/icon-512.png", "/icon-512.jpg"}) LittleFS.remove(f);
    bumpIconVer();
    r->send(200, "text/plain", "ok");
  });
  // Upload: two files, icon-512.jpg and icon-180.png, in one form. The old
  // icon is removed first, so a failed upload leaves the built-in one.
  webui::server().on("/api/settings/icon", HTTP_POST,
    [](AsyncWebServerRequest *r) {
      s_iconReq = nullptr;
      if (s_iconFile) s_iconFile.close();
      if (s_iconErr.length()) {
        if (s_fs) { LittleFS.remove("/icon-512.jpg"); LittleFS.remove("/icon-180.png"); }
        r->send(400, "text/plain", s_iconErr);
      }
      else if (!customIcon()) r->send(400, "text/plain", "Both icon sizes are needed.");
      else { bumpIconVer(); r->send(200, "text/plain", "ok"); }
    },
    [](AsyncWebServerRequest *r, const String &filename, size_t index, uint8_t *data, size_t len, bool final) {
      if (r != s_iconReq) {                          // first file of a new upload
        s_iconReq = r;
        s_iconErr = "";
        if (auth::roleOf(r) != auth::Role::Admin) s_iconErr = "Admin sign-in needed.";
        else if (!s_fs) s_iconErr = "No room for files on this device.";
        else for (const char *f : {"/icon-192.png", "/icon-180.png", "/icon-512.png", "/icon-512.jpg"}) LittleFS.remove(f);
      }
      if (s_iconErr.length()) return;                // the rest of a failed upload is ignored
      if (index == 0) {
        if (s_iconFile) s_iconFile.close();
        if (filename != "icon-512.jpg" && filename != "icon-180.png") s_iconErr = "Unexpected file " + filename;
        else if (!(s_iconFile = LittleFS.open("/" + filename, "w"))) s_iconErr = "Couldn't save " + filename;
        if (s_iconErr.length()) return;
      }
      if (index + len > 72 * 1024) { s_iconErr = "That picture makes too big a file. Try a simpler picture."; s_iconFile.close(); LittleFS.remove("/" + filename); return; }
      if (len && s_iconFile.write(data, len) != len) { s_iconErr = "Ran out of room saving " + filename; s_iconFile.close(); LittleFS.remove("/" + filename); return; }
      if (final) s_iconFile.close();
    });
}

static void addUsersPageRoutes() {
  webui::server().on("/users", HTTP_GET, [](AsyncWebServerRequest *r) { sendProgmem(r, "text/html", USERS_PAGE, false); });
  // GET only, so it can't swallow the POST /api/users/... routes.
  webui::server().on("/api/users", HTTP_GET, [](AsyncWebServerRequest *r) {
    sendJson(r, "{\"max\":" + String(users::MAX) + ",\"users\":" + users::listJson() + "}");
  });
}

// ---- musicians ----------------------------------------------------------------

static uint16_t auxMaskArg(AsyncWebServerRequest *r) {   // "1,2,5" -> bits
  String v = formArg(r, "aux");
  uint16_t m = 0;
  int i = 0;
  while (i < (int)v.length()) {
    int c = v.indexOf(',', i); if (c < 0) c = v.length();
    int a = v.substring(i, c).toInt();
    if (a >= 1 && a <= mixer::AUXES) m |= 1 << (a - 1);
    i = c + 1;
  }
  return m;
}

// A musician's own requests. The admin has no account of this kind.
static bool asMusician(AsyncWebServerRequest *r, int &slot) {
  const auth::Who who = auth::whoIs(r);
  if (who.role != auth::Role::User) { r->send(403, "text/plain", "Sign in as a musician for this."); return false; }
  slot = who.user;
  return true;
}

static void addUserRoutes() {
  // Own page
  webui::server().on("/api/me/password", HTTP_POST, [](AsyncWebServerRequest *r) {
    int slot; if (!asMusician(r, slot)) return;
    sendResult(r, users::changePassword(slot, formArg(r, "current"), formArg(r, "next")));
  });
  webui::server().on("/api/me/save", HTTP_POST, [](AsyncWebServerRequest *r) {
    int slot; if (!asMusician(r, slot)) return;
    sendResult(r, users::saveMix(slot, intArg(r, "aux", 0)), users::meJson(slot));
  });
  webui::server().on("/api/me/recall", HTTP_POST, [](AsyncWebServerRequest *r) {
    int slot; if (!asMusician(r, slot)) return;
    sendResult(r, users::recallMix(slot, intArg(r, "aux", 0)));
  });
  webui::server().on("/api/me/hidetip", HTTP_POST, [](AsyncWebServerRequest *r) {   // musician or admin
    const auth::Who who = auth::whoIs(r);
    if (who.role == auth::Role::User) users::hideTip(who.user);
    else if (who.role == auth::Role::Admin) uiPrefs.putBool("tipoff", true);
    r->send(200, "text/plain", "OK");
  });

  // Admin
  webui::server().on("/api/users/add", HTTP_POST, [](AsyncWebServerRequest *r) {
    int slot = -1;
    String e = users::add(formArg(r, "name"), auxMaskArg(r), slot);
    sendResult(r, e, e.isEmpty() ? "{\"id\":" + String(slot) + "}" : String());
  });
  webui::server().on("/api/users/update", HTTP_POST, [](AsyncWebServerRequest *r) {
    const int id = intArg(r, "id", -1);
    const uint16_t g = users::generation(id);
    String e = users::update(id, formArg(r, "name"), formArg(r, "on") != "0", auxMaskArg(r));
    if (e.isEmpty() && users::generation(id) != g) auth::signOutUser(id);   // renamed or turned off
    sendResult(r, e);
  });
  webui::server().on("/api/users/reset", HTTP_POST, [](AsyncWebServerRequest *r) {
    const int id = intArg(r, "id", -1);
    String e = users::resetPassword(id);
    if (e.isEmpty()) auth::signOutUser(id);
    sendResult(r, e);
  });
  webui::server().on("/api/users/delete", HTTP_POST, [](AsyncWebServerRequest *r) {
    const int id = intArg(r, "id", -1);
    String e = users::remove(id);
    if (e.isEmpty()) auth::signOutUser(id);
    sendResult(r, e);
  });
  webui::server().on("/api/users/signout", HTTP_POST, [](AsyncWebServerRequest *r) {
    const int id = intArg(r, "id", -1);
    auth::signOutUser(id);
    dropUser(id);
    r->send(200, "text/plain", "ok");
  });
  // Restore: clear, then import each musician from the backup file.
  webui::server().on("/api/users/clear", HTTP_POST, [](AsyncWebServerRequest *r) {
    for (int i = 0; i < users::MAX; i++) auth::signOutUser(i);
    users::removeAll();
    r->send(200, "text/plain", "ok");
  });
  webui::server().on("/api/users/import", HTTP_POST, [](AsyncWebServerRequest *r) {
    sendResult(r, users::import(formArg(r, "name"), formArg(r, "on") != "0", auxMaskArg(r), formArg(r, "must") == "1",
                                formArg(r, "hash"), formArg(r, "mix")));
  });
}

// ---- hooks for the shared library ------------------------------------------------

}  // namespace web

namespace webui {

// Who may open the soundboard's own URLs.
Need appNeed(const String &url) {
  if (url == "/manifest.json" || url.startsWith("/icon-") || url.startsWith("/tab-") || url == "/favicon.ico")
    return Need::Public;
  if (url == "/" || url == "/ws" || url.startsWith("/api/me/") || url == "/strips.js") return Need::User;
  return Need::Admin;   // /diag, /settings, /users, /card, /api/mixer/..., /api/qr.svg, ...
}

void appMe(String &j, const auth::Who &who) {
  if (who.role == auth::Role::Admin) j += ",\"tipOff\":" + String(web::uiPrefs.getBool("tipoff", false) ? "true" : "false");
  if (who.role == auth::Role::User) j += ",\"user\":" + users::meJson(who.user);
}

// The soundboard's part of the backup: the mixer link and channel list, and the
// musicians (with their scrambled passwords only when secrets are included).
void appBackup(String &j, bool secrets) {
  j += ",\"mixer\":" + mixer::settingsJson();
  j += ",\"users\":" + users::listJson(secrets);
  j += ",\"schedule\":" + schedule::json();
}

// Signed out everywhere (-1) or one musician: close their open pages too.
void appSignedOut(int user) {
  if (user < 0) web::s_dropAll = true; else web::dropUser(user);
}

}  // namespace webui

namespace web {

// Aux mute at power-up and unmute times (Settings page).
static void addScheduleRoutes() {
  webui::server().on("/api/schedule", HTTP_GET, [](AsyncWebServerRequest *r) { sendJson(r, schedule::json()); });
  webui::server().on("/api/schedule", HTTP_POST, [](AsyncWebServerRequest *r) {
    String e;
    if (r->hasParam("tz", true)) e = schedule::setZone(formArg(r, "tz"));
    if (e.isEmpty() && r->hasParam("pu", true)) e = schedule::setPowerUpMutes((uint16_t)formArg(r, "pu").toInt());
    if (e.isEmpty() && r->hasParam("times", true)) e = schedule::setTimes(formArg(r, "times"));
    sendResult(r, e, schedule::json());
  });
}

void begin() {
  addScheduleRoutes();
  addUserRoutes();     // before the library's /api/me (a plain "/api/me" also matches "/api/me/...")
  addPhoneRoutes();
  addMixerRoutes();
  addUsersPageRoutes();
  webui::server().on("/", HTTP_GET, [](AsyncWebServerRequest *r) { webui::sendPage(r, MIX_PAGE); });
}

}  // namespace web
