// Volume knob — its own web pages and APIs. The shared parts (network, sign-in, firmware
// updates, Network and Update pages, styles) come from esp-webui-core (src/webui).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "web.h"
#include "web_page.h"
#include "settings.h"
#include "soundboard.h"
#include "config.h"
#include "icons.h"
#include "src/webui/webui.h"
#include "src/webui/net.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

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

namespace web {

using settings::S;

String knobJson() {
  const soundboard::Status st = soundboard::status();
  String j = "{\"conn\":\"" + String(soundboard::connText(st.conn)) + "\",\"up\":" + String(st.conn == soundboard::Conn::Up ? "true" : "false");
  j += ",\"msg\":\"" + net::jsonEscape(st.msg) + "\",\"mixerOk\":" + String(st.mixerOk ? "true" : "false") + ",\"sim\":" + String(st.sim ? "true" : "false");
  j += ",\"level\":" + (st.level == soundboard::LEVEL_UNKNOWN ? String("null") : st.level == soundboard::LEVEL_INF ? String("\"INF\"") : String(st.level));
  j += ",\"muted\":" + String((int)st.muted);
  j += ",\"host\":\"" + net::jsonEscape(S.host) + "\",\"user\":\"" + net::jsonEscape(S.user) + "\",\"upwSet\":" + String(S.userPw.length() ? "true" : "false");
  j += ",\"aux\":" + String(S.aux) + ",\"max\":" + String(S.maxLevel) + ",\"bri\":" + String(S.brightness);
  j += ",\"off\":" + String(S.offWhenMixerOff ? "true" : "false") + ",\"rev\":" + String(S.reverse ? "true" : "false");
  j += ",\"signedIn\":" + String(soundboard::signedIn() ? "true" : "false");
  j += ",\"mixesV\":" + String(soundboard::mixesVersion());
  j += ",\"allowed\":";        // the account's mixes, as last heard (null: never signed in)
  if (!S.allowedKnown) j += "null";
  else { j += '['; bool first = true; for (int a = 1; a <= 17; a++) if (S.allowed >> (a - 1) & 1) { if (!first) j += ','; j += String(a); first = false; } j += ']'; }
  j += ",\"auxNames\":[";   // the M-400's names, "" until the soundboard has sent them
  for (int a = 1; a <= 16; a++) { if (a > 1) j += ','; j += "\"" + net::jsonEscape(soundboard::auxName(a)) + "\""; }
  j += "]}";
  return j;
}

static void addKnobRoutes() {
  webui::server().on("/", HTTP_GET, [](AsyncWebServerRequest *r) { SEND_PAGE(r, STATUS_PAGE); });
  webui::server().on("/settings", HTTP_GET, [](AsyncWebServerRequest *r) { SEND_PAGE(r, SETTINGS_PAGE); });
  // Before "/api/knob" (it would also match this). The Settings page opened: read the
  // account's mixes from the soundboard again; the page watches mixesV for the answer.
  webui::server().on("/api/knob/mixes", HTTP_POST, [](AsyncWebServerRequest *r) {
    soundboard::refreshMixes();
    r->send(200, "application/json", "{\"mixesV\":" + String(soundboard::mixesVersion()) + "}");
  });
  // Every field is checked first; only then are they all applied together (under the
  // settings lock, as the link task copies them), saved, and the link restarted if it changed.
  webui::server().on("/api/knob", HTTP_POST, [](AsyncWebServerRequest *r) {
    const bool link = r->hasParam("host", true), mix = r->hasParam("aux", true), knob = r->hasParam("max", true);
    String host, user, upw;
    int aux = 0, bri = 0; float maxDb = 0;
    if (link) {
      host = webui::formArg(r, "host"); host.trim();
      // just the name or address: "http://soundboard.local/" becomes "soundboard.local"
      if (host.startsWith("http://")) host.remove(0, 7); else if (host.startsWith("https://")) host.remove(0, 8);
      if (host.indexOf('/') >= 0) host = host.substring(0, host.indexOf('/'));
      user = webui::formArg(r, "user"); user.trim();
      upw = webui::formArg(r, "upw");
      if (!host.length()) { r->send(400, "text/plain", "Enter the soundboard's address."); return; }
      if (!user.length() || user.length() > 16) { r->send(400, "text/plain", "Account name: 1 to 16 characters."); return; }
      if (upw.length()) {
        if (upw.length() < 4 || upw.length() > 32) { r->send(400, "text/plain", "Account password: 4 to 32 letters and numbers."); return; }
        for (char c : upw) if (!isalnum((unsigned char)c)) { r->send(400, "text/plain", "Account password: letters and numbers only."); return; }
        if (upw.equalsIgnoreCase(user)) { r->send(400, "text/plain", "Account password: pick something other than the account name."); return; }
      }
    }
    if (mix) {   // the mix: only one the account may use (when that's known)
      aux = webui::formArg(r, "aux").toInt();
      if (aux < 1 || aux > 17) { r->send(400, "text/plain", "Mix: AUX 1 to 16, or 17 for the main mix."); return; }
      if (S.allowedKnown && !(S.allowed >> (aux - 1) & 1) && aux != S.aux) {
        r->send(400, "text/plain", "That account isn't allowed that mix."); return;
      }
    }
    if (knob) {
      maxDb = webui::formArg(r, "max").toFloat();
      bri = webui::formArg(r, "bri").toInt();
      if (maxDb < -80 || maxDb > 10) { r->send(400, "text/plain", "Max level: -80 to +10 dB."); return; }
      if (bri < 5 || bri > 100) { r->send(400, "text/plain", "Brightness: 5 to 100 %."); return; }
    }
    bool relink = false;
    {
      std::lock_guard<std::recursive_mutex> lk(settings::lock());
      if (link) {
        const bool other = host != S.host || !user.equalsIgnoreCase(S.user);
        relink = other || user != S.user || (upw.length() && upw != S.userPw);
        if (other) settings::clearAllowed();   // another account's mixes
        S.host = host; S.user = user;
        if (upw.length()) S.userPw = upw;
      }
      if (mix && aux != S.aux) { S.aux = aux; relink = true; }
      if (knob) {
        S.maxLevel = (int16_t)lroundf(maxDb * 10);
        S.brightness = bri;
        S.offWhenMixerOff = webui::formArg(r, "off") == "1";
        S.reverse = webui::formArg(r, "rev") == "1";
      }
      settings::save();
    }
    if (relink) soundboard::restart();
    webui::sendJson(r, knobJson());
  });
}

void begin() { addKnobRoutes(); }

}  // namespace web

namespace webui {

// /api/status gets the knob's part (the Status page and the knob's own screen use it).
void appStatus(String &j) { j += ",\"knob\":" + web::knobJson(); }

// The dial's own browser-tab icons (icons.h).
const AppIcons *appIcons() {
  static const AppIcons icons = { { TAB_32, TAB_32_LEN }, { TAB_48, TAB_48_LEN }, {}, {}, {} };
  return &icons;
}

// The knob's part of the backup (the account password only with the passwords ticked).
void appBackup(String &j, bool secrets) {
  using settings::S;
  j += ",\"knob\":{\"host\":\"" + net::jsonEscape(S.host) + "\",\"user\":\"" + net::jsonEscape(S.user) + "\"";
  j += ",\"aux\":" + String(S.aux) + ",\"max\":" + String(S.maxLevel) + ",\"bri\":" + String(S.brightness);
  j += ",\"off\":" + String(S.offWhenMixerOff ? "true" : "false") + ",\"rev\":" + String(S.reverse ? "true" : "false");
  if (secrets) j += ",\"upw\":\"" + net::jsonEscape(S.userPw) + "\"";
  j += "}";
}

}  // namespace webui

// v0.1.x checked uploads for this older marker: keep it in the image so they accept this firmware.
extern "C" const char KNOB_OLD_FW_MARKER[] __attribute__((used)) = "M400VOLUMEKNOB=" FW_VERSION;
