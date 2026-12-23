// Volume knob: a wall knob for one aux master on a Roland M-400, through the
// ESP32-M400-Interface ("soundboard") on the same network.
// Copyright (C) 2026 Matt Elias
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Board: Elecrow CrowPanel 2.1" ESP32 rotary display (ESP32-S3R8, 480x480 round screen, knob + push).
//
//   Held at start  10 s clears the admin password of the knob's web pages.
//
//   Turn        the aux master level (1 dB per click near the top, bigger steps lower down,
//               further when turned quickly); never above the Max level setting.
//   Push        mute / unmute (on release). While muted, any turn also unmutes (level unchanged).
//   Hold 2 s    brightness: turn to change, push to save (closes itself after 15 s).
//   Swipe       the network details (Wi-Fi, signal, address, soundboard); any swipe, tap, turn or
//               push goes back (or after 20 s). While the screen is off, a swipe only wakes it.
//   Screen      off while the M-400 (or the soundboard) isn't answering; a touch lights it briefly.
//
// First start: the screen shows the hotspot VolumeKnob-XXXX; join it and open 192.168.4.1: create
// the admin password, join the Wi-Fi network (Network tab), then set the soundboard's address and
// the musician account (Settings tab; e.g. "Foyer", allowed only the foyer's aux). Afterwards the
// pages are at http://volume-knob.local/ .

#include <Arduino.h>
#include "config.h"
#include "board.h"
#include "settings.h"
#include "hw.h"
#include "ui.h"
#include "src/webui/webui.h"   // shared network, sign-in, updates and pages (esp-webui-core)
#include "src/webui/net.h"
#include "soundboard.h"
#include "web.h"
#include "src/webui/auth.h"
#include "src/webui/ota.h"
#include "steps.h"

using settings::S;

enum class Mode : uint8_t { Normal, Brightness, Info };
static Mode s_mode = Mode::Normal;
static uint8_t s_editBri = 80;
static uint32_t s_modeAt = 0;

static bool s_wasDown = false, s_longDone = false;
static uint32_t s_lastDetentAt = 0;
static uint32_t s_badSince = 0;      // mixer or connection not right since (0 = fine)
static uint32_t s_wakeUntil = 0;     // screen lit by a touch while "off"
static uint8_t s_shownBri = 255;

// A firmware upload is running (set from the web server's task; the loop shows it).
static volatile bool s_updating = false;
namespace webui { void appUpdating(bool on) { s_updating = on; } }
namespace webui { void appBeforeRestart() { hw::stopScreen(); } }

static void setBacklight(uint8_t pct) {
  if (pct != s_shownBri) { hw::backlight(pct); s_shownBri = pct; }
}

// A value for the Info screen, cut to fit beside its label.
static void fit(char *out, const String &s) {
  constexpr size_t MAX = 16;
  if (s.length() <= MAX) { strlcpy(out, s.c_str(), 24); return; }
  strlcpy(out, s.substring(0, MAX - 2).c_str(), 24);
  strlcat(out, "..", 24);
}

static void infoRows(ui::View &v, const soundboard::Status &st) {
  auto row = [&](int i, const char *label, const String &value) {
    strlcpy(v.rows[i][0], label, sizeof(v.rows[i][0]));
    fit(v.rows[i][1], value);
  };
  const int r = net::rssi();
  if (net::wifiLinked()) row(0, "Wi-Fi", net::activeSsid() + (net::onBackup() ? " (b)" : ""));
  else if (net::mode() == net::Mode::Hotspot) row(0, "Hotspot", net::hotspotSsid());
  else row(0, "Wi-Fi", net::savedSsid().length() ? "joining" : "not set up");
  row(1, "Signal", net::wifiLinked() ? String(r) + " dBm " + (r >= -55 ? "great" : r >= -67 ? "good" : r >= -75 ? "weak" : "poor") : String("-"));
  row(2, "Address", net::ip().toString());
  row(3, "Name", net::hostname() + ".local");
  row(4, "Soundboard", st.conn == soundboard::Conn::Up ? String(st.mixerOk ? "connected" : "mixer off")
                       : String(soundboard::connText(st.conn)));
  row(5, "Firmware", FW_VERSION);
}

// The mix's label for the screen: the M-400's name for it under its number, or just
// the number when it has no name (or the name is only the number again, "AUX13").
static void mixLabel(ui::View &v) {
  const String num = S.aux == 17 ? String("MAIN") : "AUX " + String(S.aux);
  String name = soundboard::auxName(S.aux); name.trim();
  String plain = name; plain.replace(" ", ""); plain.toUpperCase();
  String plainNum = num; plainNum.replace(" ", "");
  if (S.aux == 17 || !name.length() || plain == plainNum) { strlcpy(v.label, num.c_str(), sizeof(v.label)); v.tag[0] = 0; }
  else { strlcpy(v.label, name.c_str(), sizeof(v.label)); strlcpy(v.tag, num.c_str(), sizeof(v.tag)); }
}

// Forgotten admin password: hold the push while the knob starts and keep holding 10 s.
static void clearPasswordIfHeld() {
  uint32_t t0 = millis();
  while (millis() - t0 < 300) { hw::loop(); delay(10); }      // let the button reading settle
  if (!hw::buttonDown()) return;
  ui::View v;
  t0 = millis();
  while (hw::buttonDown()) {
    hw::loop();
    const uint32_t held = millis() - t0;
    memset(&v, 0, sizeof(v));
    v.screen = ui::Screen::Message;
    if (held >= 10000) {
      strlcpy(v.title, "Password cleared", sizeof(v.title));
      strlcpy(v.line1, "Let go. Open the knob's page", sizeof(v.line1));
      strlcpy(v.line2, "to set a new admin password.", sizeof(v.line2));
    } else {
      strlcpy(v.title, "Keep holding", sizeof(v.title));
      snprintf(v.line1, sizeof(v.line1), "%lu s to clear the admin password", (unsigned long)((10000 - held) / 1000 + 1));
      strlcpy(v.line2, "Let go to cancel", sizeof(v.line2));
    }
    ui::draw(v);
    hw::backlight(80);
    if (held >= 10000 && auth::adminSet()) auth::clearPasswords("with the knob's push");
    delay(20);
  }
}

void setup() {
  Serial.begin(115200);
  Serial.print("\r\n========================================\r\n");
  Serial.printf(" " APP_BANNER "  |  " BOARD_NAME "\r\n Firmware: %s\r\n", FW_VERSION);
  Serial.print("========================================\r\n");
  settings::begin();
  hw::begin();
  ui::begin();
  webui::begin();          // firmware-update checks, sign-in, network
  clearPasswordIfHeld();
  soundboard::begin();
  web::begin();            // the knob's own pages and APIs
  webui::start();          // the shared pages and APIs, then the server
}

void loop() {
  hw::loop();
  webui::loop();
  const uint32_t now = millis();

  // ---- firmware upload: a plain "Updating" screen until it restarts; the panel's refresh
  //      is restarted every 2 s so it can't drift off. Back to normal if it fails or stalls 20 s.
  static bool s_wasUpdating = false;
  static size_t s_upBytes = 0;
  static uint32_t s_upMovedAt = 0, s_resyncAt = 0;
  if (s_updating) {
    if (!s_wasUpdating) {
      s_wasUpdating = true; s_upBytes = 0; s_upMovedAt = s_resyncAt = now;
      ui::View u; memset(&u, 0, sizeof(u)); u.screen = ui::Screen::Updating;
      ui::draw(u);
      setBacklight(S.brightness);
    }
    if (ota::uploadedBytes() != s_upBytes) { s_upBytes = ota::uploadedBytes(); s_upMovedAt = now; }
    if (now - s_upMovedAt > 20000) s_updating = false;
    if (now - s_resyncAt > 2000) { s_resyncAt = now; hw::resyncScreen(); }
    hw::takeTurns(); hw::takeGesture();                  // ignore input meanwhile
    delay(5);
    return;
  }
  if (s_wasUpdating) { s_wasUpdating = false; hw::resyncScreen(); }
  const soundboard::Status st = soundboard::status();
  const bool ready = st.conn == soundboard::Conn::Up && st.mixerOk;
  const bool configured = net::savedSsid().length() > 0;
  const bool hotspot = net::mode() == net::Mode::Hotspot;

  // ---- screen off while the mixer (or the soundboard) isn't answering ----
  if (ready || !configured || hotspot) s_badSince = 0;
  else if (!s_badSince) s_badSince = now ? now : 1;
  const bool offTime = S.offWhenMixerOff && s_badSince && now - s_badSince > KNOB_OFF_AFTER_MS;
  const bool lit = !offTime || (int32_t)(s_wakeUntil - now) > 0;

  // ---- inputs ----
  int turns = hw::takeTurns();
  turns = -turns;                    // this board's encoder counts the other way round
  if (S.reverse) turns = -turns;
  const bool down = hw::buttonDown();
  bool shortPress = false;
  if (down && !s_wasDown) s_longDone = false;
  if (down && !s_longDone && hw::buttonHeldMs() >= KNOB_LONG_PRESS_MS && s_mode == Mode::Normal) {
    s_longDone = true;
    s_mode = Mode::Brightness; s_editBri = S.brightness; s_modeAt = now;
  }
  if (!down && s_wasDown && !s_longDone) shortPress = true;
  s_wasDown = down;

  hw::Gesture gesture = hw::takeGesture();

  if (!lit && (turns || shortPress || down || gesture != hw::Gesture::None || hw::touching())) {
    s_wakeUntil = now + KNOB_WAKE_MS;                  // a touch only wakes the screen
    if (down) s_longDone = true;                       // its release isn't a push either
    turns = 0; shortPress = false; gesture = hw::Gesture::None;
  }
  const bool swiped = gesture != hw::Gesture::None && gesture != hw::Gesture::Tap;

  // ---- swipe: network details; any swipe, tap, turn or push goes back ----
  if (s_mode == Mode::Info) {
    if (swiped || gesture == hw::Gesture::Tap || turns || shortPress || now - s_modeAt > KNOB_INFO_MS) {
      s_mode = Mode::Normal; turns = 0; shortPress = false;   // the turn or push only closes it
    }
  } else if (s_mode == Mode::Normal && swiped) {
    s_mode = Mode::Info; s_modeAt = now;
    s_wakeUntil = now + KNOB_INFO_MS;                  // keep it lit while it's open
  }

  if (s_mode == Mode::Brightness) {
    if (turns) { s_editBri = constrain((int)s_editBri + turns * 5, 5, 100); s_modeAt = now; }
    if (shortPress || now - s_modeAt > KNOB_SETUP_IDLE_MS) {
      S.brightness = s_editBri; settings::save();
      s_mode = Mode::Normal; shortPress = false; turns = 0;
    }
  } else if (ready && lit) {
    if (st.muted == 1 && (turns || shortPress)) {
      soundboard::setMute(false);                            // unmute only; the level stays
    } else if (shortPress) {
      soundboard::setMute(true);
    } else if (turns && st.level != soundboard::LEVEL_UNKNOWN) {
      const int16_t n = steps::turn(st.level, turns, now - s_lastDetentAt, S.maxLevel);
      if (n != st.level) soundboard::setLevel(n);
    }
    if (turns) s_lastDetentAt = now;
  }

  // ---- what to show ----
  ui::View v;
  memset(&v, 0, sizeof(v));
  mixLabel(v);
  const soundboard::Status cur = soundboard::status();             // includes the change just made
  if (s_mode == Mode::Info) {
    v.screen = ui::Screen::Info;
    infoRows(v, cur);
  } else if (s_mode == Mode::Brightness) {
    v.screen = ui::Screen::Brightness;
    v.brightness = s_editBri;
    snprintf(v.line1, sizeof(v.line1), "%s.local  %s", net::hostname().c_str(), net::ip().toString().c_str());
  } else if (!configured || (hotspot && !net::wifiLinked())) {
    v.screen = ui::Screen::Setup;
    strlcpy(v.title, net::hotspotSsid().c_str(), sizeof(v.title));
    strlcpy(v.line1, "192.168.4.1", sizeof(v.line1));
    if (configured) snprintf(v.line2, sizeof(v.line2), "Can't join %s", net::savedSsid().c_str());
  } else if (ready) {
    v.screen = ui::Screen::Level;
    v.level = cur.level; v.muted = cur.muted; v.sim = cur.sim; v.maxLevel = S.maxLevel;
  } else {
    v.screen = ui::Screen::Message;
    if (cur.conn == soundboard::Conn::Up) {
      strlcpy(v.title, "Sound system is off", sizeof(v.title));
      strlcpy(v.line1, "The mixer isn't answering", sizeof(v.line1));
    } else if (cur.conn == soundboard::Conn::NoWifi) {
      strlcpy(v.title, "No Wi-Fi", sizeof(v.title));
      snprintf(v.line1, sizeof(v.line1), "Joining %s", net::savedSsid().c_str());
    } else if (cur.conn == soundboard::Conn::Finding) {
      strlcpy(v.title, "Connecting", sizeof(v.title));
      { String h, u, pw; settings::linkCopy(h, u, pw); snprintf(v.line1, sizeof(v.line1), "to %s", h.c_str()); }
    } else {
      strlcpy(v.title, soundboard::connText(cur.conn), sizeof(v.title));
      { String h, u, pw; settings::linkCopy(h, u, pw); strlcpy(v.line1, cur.msg[0] ? cur.msg : h.c_str(), sizeof(v.line1)); }
      snprintf(v.line2, sizeof(v.line2), "Settings: %s.local", net::hostname().c_str());
    }
  }
  ui::draw(v);
  setBacklight(s_mode == Mode::Brightness ? s_editBri : lit ? S.brightness : 0);
  delay(5);
}
