// ESP32-M400-Interface — monitor (AUX) mixing for a Roland M-400 from a phone
// Copyright (C) 2026 Matt Elias
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Stage 1: Ethernet + Wi-Fi fallback, firmware updates over the network,
// admin sign-in, the mixer link (or a built-in simulated M-400), and test pages.
//
// Stage 1 test plan (no mixer needed: Settings > Mixer link > Simulated):
//  1. Flash the -usb.bin over the downloader. With an Ethernet cable in, the
//     serial log shows "eth: got IP" and the page answers at that address and
//     http://soundboard.local/ . Every page leads to "Create the admin password".
//  2. No cable: after ~6 s the open hotspot "M400-Mix-XXXX" appears; join it,
//     set the admin password, then Network > join Wi-Fi. Plug the cable in:
//     the device switches to Ethernet (the Wi-Fi station stops).
//  3. Pull the cable while on a saved Wi-Fi network: it joins Wi-Fi within ~10 s.
//  4. Settings > Mixer link > Simulated mixer. Mix tab: pick an aux, move
//     faders; the Diagnostics log shows AXC/ack. Names fill in within ~1 s.
//  5. Diagnostics: send VRQ, AXQ:I1,AX1, a bad command (ERR:0); ping 50
//     (round-trip shown); read one aux (time for a full read).
//  6. Simulator: drop 20 % / busy 20 %: retries and timeouts count up, faders
//     still settle. "Console activity" every 5 s: faders move on their own.
//  7. Firmware tab: upload an -ota.bin: restart, "confirming…", "Confirmed".
//  8. LilyGO only: hold BOOT 10 s and let go: admin password cleared.
//
// Serial port to the mixer: LilyGO TX GPIO32 / RX GPIO35; WT32-ETH01 TX GPIO17 / RX GPIO5.

#include <Arduino.h>
#include "board.h"
#include "app_config.h"
#include "web.h"
#include "settings.h"
#include "users.h"
#include "mixer.h"
#include "schedule.h"
#include "src/webui/webui.h"   // shared network, sign-in, updates and pages (esp-webui-core)
#include "src/webui/net.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

void setup() {
  Serial.begin(115200);
  Serial.print("\r\n========================================\r\n");
  Serial.printf(" " APP_BANNER "  |  " BOARD_NAME "\r\n Firmware: %s\r\n", FW_VERSION);
  Serial.print("========================================\r\n");

  settings::begin();
  users::begin();
  mixer::begin();
  schedule::begin();
  webui::begin();      // firmware-update checks, sign-in, network
  web::begin();        // the soundboard's own pages and APIs
  webui::start();      // the shared pages and APIs, then the server
}

void loop() {
  webui::loop();
  mixer::loop();
  schedule::loop();
  web::loop();

#ifdef OTA_TEST_CRASH
  // Rollback test build: crash 10 s after boot, before the 30 s confirmation.
  if (millis() > 10000) {
    Serial.print("\r\n*** OTA_TEST_CRASH: crashing on purpose to test rollback ***\r\n");
    Serial.flush();
    abort();
  }
#endif

  static uint32_t lastBeat = 0;
  if (millis() - lastBeat >= 30000) {
    lastBeat = millis();
    Serial.printf("[%7.1fs] status: %s, %s, heap %lu KB\r\n", millis() / 1000.0,
                  net::modeName(), net::ip().toString().c_str(),
                  (unsigned long)(ESP.getFreeHeap() / 1024));
  }
  delay(1);
}
