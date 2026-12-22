// ESP32-M400-Interface — a pretend M-400 for testing without the mixer
// SPDX-License-Identifier: GPL-3.0-or-later
#include "sim.h"
#include "mixer.h"
#include <esp_random.h>

namespace sim {

static constexpr int IN = mixer::INPUTS, AX = mixer::AUXES;
static constexpr int SCENES = 3;

static const char *const IN_NAMES[] = {
  "KICK", "SNARE", "HI-HAT", "TOM 1", "TOM 2", "OH L", "OH R", "BASS",
  "E.GTR", "AC.GTR", "KEYS L", "KEYS R", "PIANO", "VOX 1", "VOX 2", "VOX 3",
  "VOX 4", "VOX 5", "VOX 6", "CHOIR", "PULPIT", "LECTRN", "HH MIC1", "HH MIC2" };
static const char *const AUX_NAMES[] = {
  "IEM1 L", "IEM1 R", "IEM2 L", "IEM2 R", "IEM3 L", "IEM3 R", "IEM4 L", "IEM4 R",
  "WEDGE1", "WEDGE2", "WEDGE3", "SIDEFL", "", "", "REC L", "REC R" };
static const char *const SCENE_NAMES[] = { "SERVICE", "REHEARSAL", "SPEAKER ONLY" };

static char     s_in[IN][7], s_aux[AX][7];
static int16_t  s_send[SCENES][IN][AX], s_master[SCENES][AX];
static int16_t  s_fader[SCENES][IN], s_mainL[SCENES];   // channel faders and MAIN L (the main mix)
static bool     s_mute[AX], s_chMute[IN], s_mainMute;
static int      s_scene = 0;
static bool     s_recalled = false;   // like the M-400: no scene recalled since (pretend) power-up
static uint32_t s_rand = 1;

// Frames from the device being assembled
static char   s_rx[96];
static size_t s_rxLen = 0;
static bool   s_inFrame = false, s_quote = false;

// Replies waiting for their time (a few at a time is plenty: one command at a time)
struct Chunk { uint32_t at; uint8_t len; uint8_t data[80]; };
static Chunk  s_out[8];
static int    s_outHead = 0, s_outCount = 0;
static uint8_t s_ready[256];
static int    s_readyHead = 0, s_readyCount = 0;
static uint32_t s_lastMove = 0;

// Settings given by loop()
static uint32_t s_baud = 115200;
static uint16_t s_latency = 3;
static uint8_t  s_drop = 0, s_busy = 0;

static uint32_t rnd() { s_rand ^= s_rand << 13; s_rand ^= s_rand >> 17; s_rand ^= s_rand << 5; return s_rand; }

static void pad6(char *dst, const char *src) {
  snprintf(dst, 7, "%-6.6s", src);
}

void begin(uint32_t seed) {
  s_rand = seed ? seed : 0x12345678;
  for (int i = 0; i < IN; i++) {
    char tmp[8];
    if (i < (int)(sizeof(IN_NAMES) / sizeof(*IN_NAMES))) pad6(s_in[i], IN_NAMES[i]);
    else { snprintf(tmp, sizeof(tmp), "CH %d", i + 1); pad6(s_in[i], tmp); }
  }
  for (int a = 0; a < AX; a++) pad6(s_aux[a], AUX_NAMES[a]);
  for (int sc = 0; sc < SCENES; sc++) {
    for (int a = 0; a < AX; a++) {
      s_master[sc][a] = sc == 2 ? -100 : 0;
      for (int i = 0; i < IN; i++) {
        // Mostly off; the band's own channels around -20..0 dB
        uint32_t r = rnd() % 100;
        int16_t v = mixer::LEVEL_INF;
        if (i < 24 && r < 60) v = -200 + (int16_t)(rnd() % 200);
        if (sc == 2 && i < 20) v = mixer::LEVEL_INF;   // "speaker only": band muted in the monitors
        s_send[sc][i][a] = v;
      }
    }
    s_mainL[sc] = 0;
    for (int i = 0; i < IN; i++) s_fader[sc][i] = i < 24 ? (int16_t)(-150 + (int16_t)(rnd() % 150)) : mixer::LEVEL_INF;
  }
  memset(s_mute, 0, sizeof(s_mute)); memset(s_chMute, 0, sizeof(s_chMute)); s_mainMute = false;
  reset();
}

void reset() {
  s_recalled = false;                      // switching to the simulator = a fresh power-up
  s_rxLen = 0; s_inFrame = false; s_quote = false;
  s_outHead = s_outCount = 0; s_readyHead = s_readyCount = 0;
}

// ---- replies ---------------------------------------------------------------

static void queueBytes(const uint8_t *d, size_t n) {
  if (s_outCount >= 8 || n > sizeof(s_out[0].data)) return;     // overflow: drop (like a lost reply)
  // Serial time at the current baud (10 bits a byte), plus the mixer's thinking time
  const uint32_t wire = (uint32_t)((n * 10000UL) / (s_baud / 100) / 1000) + 1;
  Chunk &c = s_out[(s_outHead + s_outCount) % 8];
  c.at = millis() + s_latency + wire;
  c.len = n; memcpy(c.data, d, n);
  s_outCount++;
}
static void reply(const String &body) {
  String f = String((char)0x02) + body + ";";
  queueBytes((const uint8_t *)f.c_str(), f.length());
}
static void ack() { const uint8_t a = 0x06; queueBytes(&a, 1); }
static void err(int n) { reply("ERR:" + String(n)); }

static int parseCh(const String &p) {           // "I12" -> 12, else 0
  if (p.length() < 2 || p[0] != 'I') return 0;
  int n = p.substring(1).toInt();
  return n >= 1 && n <= IN ? n : 0;
}
static int parseAux(const String &p) {          // "AX3" -> 3, else 0
  if (!p.startsWith("AX")) return 0;
  int n = p.substring(2).toInt();
  return n >= 1 && n <= AX ? n : 0;
}

static void handle(const char *frame) {
  String f(frame);
  if (s_drop && (int)(rnd() % 100) < s_drop) return;           // never answered
  if (f.length() < 3) { err(0); return; }
  if (s_busy && (int)(rnd() % 100) < s_busy) { err(2); return; }
  const String cmd = f.substring(0, 3);
  String params[6]; int np = 0;
  int colon = f.indexOf(':');
  if (colon == 3) {
    String rest = f.substring(4);
    bool q = false; String cur;
    for (size_t i = 0; i < rest.length(); i++) {
      char c = rest[i];
      if (c == '"') q = !q;
      if (c == ',' && !q) { if (np < 6) params[np++] = cur; cur = ""; } else cur += c;
    }
    if (np < 6) params[np++] = cur;
  } else if (f.length() != 3) { err(0); return; }

  const int sc = s_scene;
  if (cmd == "VRQ") { reply("VRS:1.700,1.700,1.700"); return; }
  if (cmd == "SCQ" && !s_recalled) { err(5); return; }   // "no scene recalled yet"
  if (cmd == "SCQ") { reply("SCS:" + String(s_scene < 10 ? "00" : "0") + String(s_scene) + ",\"" + SCENE_NAMES[s_scene] + "\""); return; }
  if (cmd == "SCC") {
    int n = params[0].toInt();
    if (np != 1 || n < 0 || n >= SCENES) { err(5); return; }
    s_scene = n; s_recalled = true; ack(); return;
  }
  if (cmd == "CNQ") {
    if (np != 1) { err(0); return; }
    int ch = parseCh(params[0]), a = parseAux(params[0]);
    if (ch) { reply("CNS:" + params[0] + ",\"" + String(s_in[ch - 1]) + "\""); return; }
    if (a)  { reply("CNS:" + params[0] + ",\"" + String(s_aux[a - 1]) + "\""); return; }
    err(5); return;
  }
  if (cmd == "AXQ") {
    if (np != 2) { err(0); return; }
    int ch = parseCh(params[0]), a = parseAux(params[1]);
    if (!ch || !a) { err(5); return; }
    reply("AXS:" + params[0] + "," + params[1] + "," + mixer::levelText(s_send[sc][ch - 1][a - 1]) + ",0");
    return;
  }
  if (cmd == "AXC") {
    if (np != 4) { err(0); return; }
    int ch = parseCh(params[0]), a = parseAux(params[1]);
    int16_t lv;
    if (!ch || !a || !mixer::parseLevel(params[2].c_str(), lv)) { err(5); return; }
    s_send[sc][ch - 1][a - 1] = lv; ack(); return;
  }
  if (cmd == "FDQ") {
    if (np != 1) { err(0); return; }
    int a = parseAux(params[0]), ch = parseCh(params[0]);
    if (a) { reply("FDS:" + params[0] + "," + mixer::levelText(s_master[sc][a - 1])); return; }
    if (ch) { reply("FDS:" + params[0] + "," + mixer::levelText(s_fader[sc][ch - 1])); return; }
    if (params[0] == "MAL" || params[0] == "MAR") { reply("FDS:" + params[0] + "," + mixer::levelText(s_mainL[sc])); return; }
    reply("FDS:" + params[0] + ",0.0"); return;                  // other faders: not simulated, read as 0 dB
  }
  if (cmd == "FDC") {
    if (np != 2) { err(0); return; }
    int a = parseAux(params[0]), ch = parseCh(params[0]); int16_t lv;
    if (!mixer::parseLevel(params[1].c_str(), lv)) { err(5); return; }
    if (a) s_master[sc][a - 1] = lv;
    else if (ch) s_fader[sc][ch - 1] = lv;
    else if (params[0] == "MAL" || params[0] == "MAR") s_mainL[sc] = lv;
    ack(); return;
  }
  if (cmd == "MUQ") {
    if (np != 1) { err(0); return; }
    int a = parseAux(params[0]), ch = parseCh(params[0]);
    const bool m = a ? s_mute[a - 1] : ch ? s_chMute[ch - 1] : (params[0] == "MAL" || params[0] == "MAR") && s_mainMute;
    reply("MUS:" + params[0] + "," + String(m ? 1 : 0)); return;
  }
  if (cmd == "MUC") {
    if (np != 2) { err(0); return; }
    int a = parseAux(params[0]), ch = parseCh(params[0]);
    const bool m = params[1] == "1";
    if (a) s_mute[a - 1] = m;
    else if (ch) s_chMute[ch - 1] = m;
    else if (params[0] == "MAL" || params[0] == "MAR") s_mainMute = m;
    ack(); return;
  }
  if (cmd == "PNQ") { if (np != 1) { err(0); return; } reply("PNS:" + params[0] + ",C"); return; }
  // Any other command of the right shape: accept controls, refuse unknown requests
  if (cmd[2] == 'C') { ack(); return; }
  err(0);
}

void write(const uint8_t *data, size_t len) {
  for (size_t i = 0; i < len; i++) {
    const uint8_t b = data[i];
    if (!s_inFrame) {
      if (b == 0x02) { s_inFrame = true; s_quote = false; s_rxLen = 0; }
      // 0x06 (ack from the device), 0x11 / 0x13 (Xon / Xoff) need nothing
      continue;
    }
    if (b == 0x02) { s_rxLen = 0; s_quote = false; continue; }  // a new frame restarts
    if (b == '"') s_quote = !s_quote;
    if (b == ';' && !s_quote) {
      s_rx[s_rxLen] = 0; s_inFrame = false;
      handle(s_rx);
      continue;
    }
    if (s_rxLen < sizeof(s_rx) - 1) s_rx[s_rxLen++] = (char)b;
    else { s_inFrame = false; err(0); }                       // too long: syntax error
  }
}

int available() { return s_readyCount; }
int read() {
  if (!s_readyCount) return -1;
  uint8_t b = s_ready[s_readyHead];
  s_readyHead = (s_readyHead + 1) % sizeof(s_ready); s_readyCount--;
  return b;
}

void loop(uint32_t baud, uint16_t latencyMs, uint8_t dropPct, uint8_t busyPct, uint16_t activityS,
          uint32_t openAuxes, const uint8_t *shown, int shownCount) {
  s_baud = baud >= 1200 ? baud : 115200;
  s_latency = latencyMs; s_drop = dropPct; s_busy = busyPct;
  const uint32_t now = millis();
  while (s_outCount && (int32_t)(now - s_out[s_outHead].at) >= 0) {
    Chunk &c = s_out[s_outHead];
    for (int i = 0; i < c.len && s_readyCount < (int)sizeof(s_ready); i++) {
      s_ready[(s_readyHead + s_readyCount) % sizeof(s_ready)] = c.data[i];
      s_readyCount++;
    }
    s_outHead = (s_outHead + 1) % 8; s_outCount--;
  }
  // Someone at the console
  if (activityS && now - s_lastMove > activityS * 1000UL) {
    s_lastMove = now;
    // On a mix someone is looking at, so the move shows up on a page.
    int auxes[17], na = 0;
    for (int k = 0; k < 17; k++) if (openAuxes >> k & 1) auxes[na++] = k;
    const int a = na ? auxes[rnd() % na] : (int)(rnd() % 8);   // 16 = the main mix
    const int i = shownCount > 0 ? shown[rnd() % shownCount] - 1 : (int)(rnd() % 24);
    int16_t &v = a == AX ? s_fader[s_scene][i] : s_send[s_scene][i][a];
    int16_t base = v == mixer::LEVEL_INF ? -300 : v;
    int16_t step = (int16_t)(30 + rnd() % 91);           // 3-12 dB, up or down
    if (rnd() & 1) step = -step;
    if (base + step > mixer::LEVEL_MAX || base + step < -600) step = -step;   // bounce off the ends
    v = (int16_t)constrain(base + step, (int)mixer::LEVEL_MIN, (int)mixer::LEVEL_MAX);
    if (a == AX) Serial.printf("[%7.1fs] sim: console moved the CH%d fader to %s dB\r\n", now / 1000.0, i + 1,
                               mixer::levelText(v).c_str());
    else Serial.printf("[%7.1fs] sim: console moved CH%d -> AUX%d to %s dB\r\n", now / 1000.0, i + 1, a + 1,
                       mixer::levelText(v).c_str());
  }
}

}  // namespace sim
