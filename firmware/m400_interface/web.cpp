// ESP32-M400-Interface — the soundboard's own web pages and APIs.
// The shared parts (network, sign-in, firmware updates, styles, Network and Update
// pages) come from esp-webui-core in src/webui.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "web.h"
#include <vector>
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
#include <qrcode.h>
#include <mutex>
#include <memory>

namespace web {

// Gzipped pages (scripts/build.sh makes pages_gz.h from this build's pages, as listed
// in gz_pages.txt). Without it, or if a copy doesn't match its page, the plain page goes out.
#if __has_include("pages_gz.h")
#include "pages_gz.h"
#define SEND_PAGE(r, NAME)       webui::sendGzip(r, "text/html", NAME, NAME##_GZ, false)
#define SEND_FILE(r, type, NAME) webui::sendGzip(r, type, NAME, NAME##_GZ, true)
#else
#define SEND_PAGE(r, NAME)       webui::sendPage(r, NAME)
#define SEND_FILE(r, type, NAME) webui::sendProgmem(r, type, NAME, true)
#endif
using webui::sendProgmem;
using webui::sendJson;
using webui::sendResult;
using webui::formArg;
using webui::intArg;


static Preferences uiPrefs;   // "ui": the admin's home-screen banner (accent and icon are the library's)

static void wsLoop();

void loop() { wsLoop(); }

// ---- live updates (websocket) -------------------------------------------------
// The page tells the device what it shows; the device pushes what changed.
//   from the page:  "w:<aux>"            show this aux (0 = none)
//                   "s:<in>,<aux>,<lvl>" set a send (tenths of a dB, or INF)
//                   "m:<aux>,<lvl>"      set an aux master
//                   "u:<aux>,0|1"        mute an aux master
//                   "k:<in>,17,0|1"      mute a channel (main mix only)
//                   <aux> 17 is the main mix: "sends" are the channel faders, the master MAIN L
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
  uint32_t backedUpSince;                          // its send queue stopped emptying (0 = fine)
};
// Memory: each message waiting for a page is a copy, and this board has only about
// 60 KB free. A page that stops reading (laptop asleep, tab in the background, phone
// out of range) used to collect up to 32 messages, enough to run the board out of
// memory and restart it. So: at most a few waiting per page, nothing new sent while
// memory is short, and a page that hasn't read anything for 20 s is closed (it
// reconnects by itself when it wakes).
static constexpr size_t   PAGE_QUEUE_MAX   = 3;
static constexpr uint32_t PAGE_STUCK_MS    = 20000;
static constexpr uint32_t LOW_MEMORY_BYTES = 20000;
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
  for (auto &c : s_cl) if (!c.id) { c = Client{id, 0, false, false, 0, 0, 0, 0, -1, 0, 0, 0}; return &c; }
  return nullptr;
}

static void wsEvent(AsyncWebSocket *, AsyncWebSocketClient *c, AwsEventType type, void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    const auth::Who who = auth::whoIs((AsyncWebServerRequest *)arg);
    bool full = false, refuse = false;
    { std::lock_guard<std::mutex> lk(s_clMtx);
      Client *cl = clientFor(c->id(), true);
      if (!cl) full = refuse = true;                     // too many pages open
      else if (who.role == auth::Role::None) { cl->id = 0; refuse = true; }   // signed out
      else {
        cl->user = who.role == auth::Role::User ? who.user : -1;
        cl->gen = who.gen;
        cl->usersVer = users::version();
      } }
    if (full) c->text("{\"t\":\"full\"}");
    if (refuse) c->close();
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
    int aux = k == 's' || k == 'k' ? 0 : atoi(v);
    if (k == 's' || k == 'k') { int in = 0; sscanf(v, "%d,%d", &in, &aux); }
    if (!(k == 'w' && aux == 0) && !users::allowed(user, aux)) {
      c->text("{\"t\":\"err\",\"msg\":\"That mix isn't one of yours.\"}");
      return;
    }
  }
  if (k == 'w') {
    const int aux = constrain(atoi(v), 0, mixer::MAIN);
    const bool sends = !strstr(v, ",m");                 // "w:13,m": master and mute only (the dial)
    { std::lock_guard<std::mutex> lk(s_clMtx);
      if (Client *cl = clientFor(c->id(), false)) { cl->aux = aux; cl->auxVer = 0; } }
    mixer::watch(c->id(), aux, sends);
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
    if (sscanf(v, "%d,%d", &aux, &m) == 2) mixer::setAuxMute(aux, m != 0);   // main too (a wall knob; the Mix page has no button for it)
  } else if (k == 'k') {                                 // "k:in,<MAIN>,0|1" mute a channel (main mix page)
    int in = 0, aux = 0, m = 0;
    if (sscanf(v, "%d,%d,%d", &in, &aux, &m) == 3 && aux == mixer::MAIN) mixer::setChannelMute(in, m != 0);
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
  // A memory line in the Diagnostics log every 10 minutes, and whenever the lowest drops 16 KB.
  static uint32_t lastMemNote = 0, lowestNoted = 0xFFFFFFFF;
  const uint32_t freeNow = webui::memFree(), lowest = webui::memLowest();
  if (now - lastMemNote > 600000 || lowest + 16384 < lowestNoted) {
    lastMemNote = now; lowestNoted = lowest;
    char b[140]; snprintf(b, sizeof(b), "memory: %u KB free, lowest %u KB, biggest block %u KB, %u live pages, web task stack %u bytes spare",
                         (unsigned)(freeNow / 1024), (unsigned)(lowest / 1024),
                         (unsigned)(webui::memBlock() / 1024), (unsigned)ws.count(), (unsigned)webui::webStackSpare());
    mixer::note(b);
  }
  if (!ws.count()) return;
  const bool memoryShort = freeNow < LOW_MEMORY_BYTES;
  const uint32_t nv = mixer::namesVersion();
  // Lock order: the web server calls wsEvent() while holding its own client-list lock,
  // and wsEvent() then takes s_clMtx. So here s_clMtx is never held while calling the
  // web socket (ws.client, ->text, ->close take that same list lock): holding both in
  // the other order hung the web server (task watchdog) on "sign out all devices".
  // 1. which pages, and how their send queues are doing (web socket only)
  struct Peek { uint32_t id; bool gone, backedUp; IPAddress ip; };
  Peek pk[MAX_PAGES]; int n = 0;
  { std::lock_guard<std::mutex> lk(s_clMtx);
    for (auto &cl : s_cl) if (cl.id && n < MAX_PAGES) pk[n++].id = cl.id; }
  for (int i = 0; i < n; i++) {
    AsyncWebSocketClient *c = ws.client(pk[i].id);
    pk[i].gone = !c;
    pk[i].backedUp = c && (c->queueLen() >= PAGE_QUEUE_MAX || !c->canSend());
    if (c) pk[i].ip = c->remoteIP();
  }
  // 2. decide what each page gets (s_clMtx only)
  struct Out { uint32_t id; bool close; String msg; };
  std::vector<Out> out;
  String linkFull, linkShort, namesMsg;                       // built once per pass, when needed
  String auxMsg[mixer::MAIN + 1];
  std::vector<String> notes;
  {
    std::lock_guard<std::mutex> lk(s_clMtx);
    bool polls = false;
    for (auto &cl : s_cl) if (cl.id && cl.log && cl.polls) polls = true;
    mixer::setLogPolls(polls);
    for (int i = 0; i < n; i++) {
      Client *clp = clientFor(pk[i].id, false);
      if (!clp) continue;
      Client &cl = *clp;
      const uint32_t id = cl.id;
      auto drop = [&]() { mixer::unwatch(id); out.push_back({id, true, String()}); cl.id = 0; };
      if (pk[i].gone) { mixer::unwatch(id); cl.id = 0; continue; }
      if (dropAll || (cl.user >= 0 && (dropUsers >> cl.user) & 1)) { drop(); continue; }
      if (cl.user >= 0 && cl.usersVer != users::version()) {   // their account changed
        cl.usersVer = users::version();
        if (!users::valid(cl.user, cl.gen)) { drop(); continue; }
        if (cl.aux && !users::allowed(cl.user, cl.aux)) { cl.aux = 0; mixer::watch(id, 0); }
        out.push_back({id, false, "{\"t\":\"me\"}"});
      }
      if (pk[i].backedUp) {                                    // not reading: catch up later
        if (!cl.backedUpSince) cl.backedUpSince = now | 1;
        else if (now - cl.backedUpSince > PAGE_STUCK_MS) {
          notes.push_back("closed a live page that stopped reading (" + pk[i].ip.toString() + ")");
          drop();
        }
        continue;
      }
      cl.backedUpSince = 0;
      if (memoryShort) continue;                               // catch up when memory is back
      if (cl.namesVer != nv) {
        cl.namesVer = nv;
        if (namesMsg.isEmpty()) namesMsg = "{\"t\":\"names\"," + mixer::namesJson().substring(1);
        out.push_back({id, false, namesMsg});
      }
      if (cl.aux) {
        const uint32_t av = mixer::auxVersion(cl.aux);
        if (av != cl.auxVer) {           // built once per pass per aux, shared by every page on it
          cl.auxVer = av;
          String &a = auxMsg[cl.aux];
          if (a.isEmpty()) a = "{\"t\":\"aux\"," + mixer::auxJson(cl.aux).substring(1);
          out.push_back({id, false, a});
        }
      }
      if (now - cl.linkAt >= 1000) {   // link status: the full one only for admin pages (Diagnostics needs it)
        cl.linkAt = now;
        String &l = cl.user < 0 ? linkFull : linkShort;
        if (l.isEmpty()) l = "{\"t\":\"link\"," + (cl.user < 0 ? mixer::statusJson() : mixer::stateJson()).substring(1);
        out.push_back({id, false, l});
      }
      if (cl.log && mixer::logSeq() != cl.logSeq) {
        uint32_t last = 0;
        String e = mixer::logJson(cl.logSeq, cl.polls, last);
        cl.logSeq = last;
        if (e.length() > 2) out.push_back({id, false, "{\"t\":\"log\",\"e\":" + e + "}"});
      }
    }
  }
  // 3. send and close by id (web socket only; a page that went meanwhile is skipped)
  for (auto &o : out) {
    if (o.close) ws.close(o.id);
    else ws.text(o.id, o.msg);
  }
  for (auto &t : notes) mixer::note(t.c_str());
}

static void addMixerRoutes() {
  ws.onEvent(wsEvent);
  ws.handleHandshake([](AsyncWebServerRequest *r) { return auth::roleOf(r) != auth::Role::None; });
  webui::server().addHandler(&ws);
  webui::server().on("/strips.js", HTTP_GET, [](AsyncWebServerRequest *r) { SEND_FILE(r, "text/javascript", STRIPS_JS); });
  webui::server().on("/diag", HTTP_GET, [](AsyncWebServerRequest *r) { SEND_PAGE(r, DIAG_PAGE); });
  webui::server().on("/settings", HTTP_GET, [](AsyncWebServerRequest *r) { SEND_PAGE(r, SETTINGS_PAGE); });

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
  // ?v=<version the page has>: just {"same":1} when no name, channel list or scene changed.
  webui::server().on("/api/mixer/names", HTTP_GET, [](AsyncWebServerRequest *r) {
    if (r->hasParam("v") && (uint32_t)r->getParam("v")->value().toInt() == mixer::namesVersion()) { sendJson(r, "{\"same\":1}"); return; }
    sendJson(r, mixer::namesJson());
  });
  webui::server().on("/api/mixer/names", HTTP_POST, [](AsyncWebServerRequest *r) { mixer::refreshNames(); r->send(200, "text/plain", "ok"); });
  webui::server().on("/api/mixer/clear", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (formArg(r, "what") == "log") mixer::clearLog(); else mixer::clearStats();
    r->send(200, "text/plain", "ok");
  });
  webui::server().on("/api/mixer/log.txt", HTTP_GET, [](AsyncWebServerRequest *r) {
    // written a line at a time (no copy of the whole log in memory)
    auto seq = std::make_shared<uint32_t>(0);
    auto pend = std::make_shared<String>();
    AsyncWebServerResponse *res = r->beginChunkedResponse("text/plain", [seq, pend](uint8_t *buf, size_t max, size_t) -> size_t {
      size_t n = 0;
      char line[128];
      while (true) {
        if (pend->length()) {
          const size_t k = std::min(max - n, (size_t)pend->length());
          memcpy(buf + n, pend->c_str(), k); n += k; pend->remove(0, k);
          if (pend->length()) return n;                 // buffer full
        }
        if (n >= max || !mixer::logLine(*seq, line, sizeof line)) return n;
        *pend = line;
      }
    });
    res->addHeader("Content-Disposition", "attachment; filename=\"" + net::hostname() + "-mixer-log.txt\"");
    res->addHeader("Cache-Control", "no-store");
    r->send(res);
  });
  // After the /api/mixer/... routes: a plain "/api/mixer" handler also matches "/api/mixer/...".
  webui::server().on("/api/mixer", HTTP_GET, [](AsyncWebServerRequest *r) { sendJson(r, mixer::statusJson()); });
}

// ---- QR codes, sign-in card (icons: esp-webui-core, appIcons() below) ----------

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
  webui::server().on("/api/qr.svg", HTTP_GET, [](AsyncWebServerRequest *r) {
    String t = r->hasParam("t") ? r->getParam("t")->value() : String();
    if (t.isEmpty() || t.length() > 200) { r->send(400, "text/plain", "Text missing or too long."); return; }
    String svg = qrSvg(t);
    if (svg.isEmpty()) { r->send(400, "text/plain", "Too long for a QR code."); return; }
    r->send(200, "image/svg+xml", svg);
  });
  webui::server().on("/card", HTTP_GET, [](AsyncWebServerRequest *r) { SEND_PAGE(r, CARD_PAGE); });
}

static void addUsersPageRoutes() {
  webui::server().on("/users", HTTP_GET, [](AsyncWebServerRequest *r) { SEND_PAGE(r, USERS_PAGE); });
  // GET only, so it can't swallow the POST /api/users/... routes.
  // ?v=<version the page has>: just {"same":1} when nothing changed. Otherwise sent a
  // musician at a time, never as one big text.
  webui::server().on("/api/users", HTTP_GET, [](AsyncWebServerRequest *r) {
    const uint32_t v = users::version();
    if (r->hasParam("v") && (uint32_t)r->getParam("v")->value().toInt() == v) { sendJson(r, "{\"same\":1}"); return; }
    webui::sendPieces(r, "application/json", [v](int i, String &out) {
      if (i == 0) { out = "{\"max\":" + String(users::MAX) + ",\"v\":" + String(v) + ",\"users\":["; return true; }
      if (i <= users::MAX) { users::listEntry(i - 1, false, out); return true; }
      if (i == users::MAX + 1) { out = "]}"; return true; }
      return false;
    });
  });
}

// ---- musicians ----------------------------------------------------------------

static uint32_t auxMaskArg(AsyncWebServerRequest *r) {   // "1,2,5,17" -> bits (17 = the main mix)
  String v = formArg(r, "aux");
  uint32_t m = 0;
  int i = 0;
  while (i < (int)v.length()) {
    int c = v.indexOf(',', i); if (c < 0) c = v.length();
    int a = v.substring(i, c).toInt();
    if (a >= 1 && a <= mixer::MAIN) m |= 1UL << (a - 1);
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
  if (url == "/" || url == "/ws" || url.startsWith("/api/me/") || url == "/strips.js") return Need::User;
  return Need::Admin;   // /diag, /settings, /users, /card, /api/mixer/..., /api/qr.svg, ...
}

// The soundboard's own icons (icons.h): a note for browser tabs, the app icon for home screens.
const AppIcons *appIcons() {
  static const AppIcons icons = {
    { TAB_32, TAB_32_LEN }, { TAB_48, TAB_48_LEN },
    { ICON_180, ICON_180_LEN }, { ICON_192, ICON_192_LEN }, { ICON_512, ICON_512_LEN },
  };
  return &icons;
}

void appMe(String &j, const auth::Who &who) {
  if (who.role == auth::Role::Admin) j += ",\"tipOff\":" + String(web::uiPrefs.getBool("tipoff", false) ? "true" : "false");
  if (who.role == auth::Role::User) j += ",\"user\":" + users::meJson(who.user);
}

// The soundboard's part of the backup: the mixer link and channel list, and the
// musicians (with their scrambled passwords only when secrets are included).
// The backup in pieces: mixer settings, the schedule, then the musicians one at a time.
bool appBackupPiece(int i, String &j, bool secrets) {
  if (i == 0) { j = ",\"mixer\":" + mixer::settingsJson(); return true; }
  if (i == 1) { j = ",\"schedule\":" + schedule::json(); return true; }
  if (i == 2) { j = ",\"users\":["; return true; }
  if (i < 3 + users::MAX) { users::listEntry(i - 3, secrets, j); return true; }
  if (i == 3 + users::MAX) { j = "]"; return true; }
  return false;
}

// Signed out everywhere (-1) or one musician: close their open pages too.
void appSignedOut(int user) {
  if (user < 0) web::s_dropAll = true; else web::dropUser(user);
}

// The core's notes (e.g. which request a sudden memory drop came with) go in Diagnostics.
// The shared library's notes (Wi-Fi, updates, restarts, sign-ins, memory): already on serial.
void appNote(const String &line) { mixer::note(line.c_str(), false); }

}  // namespace webui

namespace web {

// Aux mute at power-up and unmute times (Settings page).
static void addScheduleRoutes() {
  webui::server().on("/api/schedule", HTTP_GET, [](AsyncWebServerRequest *r) { sendJson(r, schedule::json()); });
  webui::server().on("/api/schedule", HTTP_POST, [](AsyncWebServerRequest *r) {
    String e;
    if (r->hasParam("tz", true)) e = schedule::setZone(formArg(r, "tz"));
    if (e.isEmpty() && r->hasParam("pcs", true)) e = schedule::setPowerCycleSecs(formArg(r, "pcs").toInt());
    if (e.isEmpty() && r->hasParam("pu", true)) e = schedule::setPowerUpMutes((uint16_t)formArg(r, "pu").toInt());
    if (e.isEmpty() && r->hasParam("times", true)) e = schedule::setTimes(formArg(r, "times"));
    sendResult(r, e, schedule::json());
  });
}

void begin() {
  uiPrefs.begin("ui", false);
  addScheduleRoutes();
  addUserRoutes();     // before the library's /api/me (a plain "/api/me" also matches "/api/me/...")
  addPhoneRoutes();
  addMixerRoutes();
  addUsersPageRoutes();
  webui::server().on("/", HTTP_GET, [](AsyncWebServerRequest *r) { SEND_PAGE(r, MIX_PAGE); });
}

}  // namespace web
