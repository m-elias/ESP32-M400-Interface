// ESP32-M400-Interface — link to the Roland M-400 over RS-232C
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Protocol (M-400 RS-232C Reference v1.1):
//   every command is STX (0x02) + 3 letters [+ ':' params ','-separated] + ';'
//   "...C" commands (control) are answered with ack (0x06) or STX "ERR:n;"
//   "...Q" commands (request) are answered with the matching "...S" command
//          or "ERR:n"; we then send ack (optional, but tidy)
//   Xon (0x11) / Xoff (0x13): the mixer asks us to resume / pause sending
//   ERR codes: 0 syntax, 2 busy, 5 out of range, 6 other
//   The mixer never sends anything on its own when its controls move.
#include "mixer.h"
#include "board.h"
#include "sim.h"
#include <Preferences.h>
#include <mutex>
#include <esp_random.h>

namespace mixer {

static constexpr int      IN = INPUTS, AX = AUXES;
static constexpr int      QUEUE = 64;      // two musicians' Recalls at once (25 changes each) fit
static constexpr int      LOG_N = 80;          // 76 bytes a line, held all the time
static constexpr int      VIEWERS = 12;
static constexpr uint32_t SCENE_CHECK_MS = 3000;   // look for scene recalls this often
static constexpr uint32_t KEEPALIVE_MS   = 5000;   // nobody watching: a VRQ this often
static constexpr uint32_t AFTER_TIMEOUT_MS = 40;   // let a late reply arrive and be dropped
static constexpr int      NO_REPLY_AFTER = 3;      // timeouts in a row = "no reply"
static uint32_t s_stoppedAt = 0;                   // when it stopped answering (for the log)

static const uint8_t STX = 0x02, ACK = 0x06, XON = 0x11, XOFF = 0x13;

// ---- state ---------------------------------------------------------------
static std::mutex  mtx;
static Preferences prefs;
static Settings    S;

// Mixes 1..AX are the auxes, index AX (mix MAIN) the main mix: its "sends" are the
// channel faders and its master MAIN L.
static constexpr int MX = AX + 1;
static int16_t  s_send[IN][MX], s_master[MX];
static int8_t   s_mute[MX];                            // master mute: -1 not read, 0 on, 1 muted
static int8_t   s_chMute[IN];                          // channel mute (main mix)
static uint32_t s_wrSend[IN][MX], s_wrMaster[MX], s_wrMute[MX], s_wrChMute[IN];   // when the device last changed it (millis, 0 = never)
static char     s_inName[IN][7], s_auxName[AX][7];
static uint32_t s_auxVer[MX + 1], s_namesVer = 1;
static int      s_scene = -2;                         // -2 not read, -1 none recalled
static String   s_sceneName, s_mixerVersion;
static uint64_t s_namesDue = 0;                       // bits 0-47 inputs, 48-63 auxes

struct Viewer { uint32_t id; uint8_t aux; bool sends; };   // sends false: master and mute only (the dial)
static Viewer s_view[VIEWERS];

enum Src : uint8_t { SrcPoll, SrcUser, SrcRaw, SrcPing, SrcNames, SrcKeep, SrcSweep, SrcScene };
struct Cmd { char body[64]; uint8_t src; uint8_t tries; };
static Cmd s_q[QUEUE];
static int s_qHead = 0, s_qCount = 0;

// In flight
static bool     s_busy = false;
static Cmd      s_cur;
static uint32_t s_sentAt = 0;
static uint32_t s_quietUntil = 0;
static bool     s_xoff = false;
static uint32_t s_xoffAt = 0;
static constexpr uint32_t XOFF_MAX_MS = 2000;      // a stray 0x13 must not stop the link for good
static uint32_t s_lastSend = 0, s_lastPoll = 0, s_lastSceneCheck = 0, s_lastVerCheck = 0;

// Polling: which aux and which of its items (shown inputs, then the master) is next
static int s_pollAuxIdx = 0, s_pollItem = 0;

// Receive
static char   s_rx[96];
static size_t s_rxLen = 0;
static bool   s_inFrame = false, s_rxQuote = false;

// Stats
struct Stats {
  uint32_t tx, acks, replies, err[7], timeouts, retries, unexpected, failed;
  uint32_t rttLast, rttMax, rttSum, rttN;
  uint32_t lastOkMs;
  int      timeoutsInRow;
};
static Stats    s_st;
static uint32_t s_rateCount = 0, s_rateAt = 0;
static float    s_rate = 0;

// Tests
static int      s_pingLeft = 0, s_pingTotal = 0, s_pingOk = 0, s_pingFail = 0;
static uint32_t s_pingMin = 0, s_pingMax = 0, s_pingSum = 0, s_pingStart = 0, s_pingEnd = 0;
static int      s_sweepAux = 0, s_sweepNext = 0, s_sweepLeft = 0, s_sweepFail = 0;
static uint32_t s_sweepStart = 0, s_sweepMs = 0;

// Traffic log
struct LogE { uint32_t seq, ms; uint8_t dir, poll; uint16_t rtt; char text[62]; };
static LogE     s_log[LOG_N];
static uint32_t s_logSeq = 0;
static bool     s_logPolls = false;                   // a page wants to see polls

static void logf(const char *fmt, ...) {
  char buf[160];
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
  Serial.printf("[%7.1fs] mixer: %s\r\n", millis() / 1000.0, buf);
}

// dir: 0 sent, 1 received, 2 note, 3 problem. Call with mtx held.
// Routine polls are only kept while a page asks for them, so they don't push
// the interesting lines out of the log (LOG_N lines).
static void logAdd(uint8_t dir, bool poll, uint16_t rtt, const char *text) {
  if (poll && !s_logPolls) return;
  LogE &e = s_log[s_logSeq % LOG_N];
  e.seq = ++s_logSeq; e.ms = millis(); e.dir = dir; e.poll = poll; e.rtt = rtt;
  strlcpy(e.text, text, sizeof(e.text));
}

// ---- levels ---------------------------------------------------------------

String levelText(int16_t v) {
  if (v == LEVEL_INF) return "INF";
  if (v == LEVEL_UNKNOWN) return "?";
  char b[12];
  const int a = abs((int)v);
  snprintf(b, sizeof(b), "%s%d.%d", v < 0 ? "-" : "", a / 10, a % 10);
  return b;
}

bool parseLevel(const char *s, int16_t &out) {
  while (*s == ' ') s++;
  if (!strcasecmp(s, "INF") || !strcasecmp(s, "-INF")) { out = LEVEL_INF; return true; }
  char *end = nullptr;
  float f = strtof(s, &end);
  if (end == s || (*end && *end != ' ')) return false;
  long t = lroundf(f * 10);
  if (t < LEVEL_MIN || t > LEVEL_MAX) return false;
  out = (int16_t)t;
  return true;
}

// ---- settings --------------------------------------------------------------

static void defaultShown() {
  S.shownCount = MAX_SHOWN;
  for (int i = 0; i < MAX_SHOWN; i++) S.shown[i] = i + 1;
}

static void loadSettings() {
  prefs.begin("mixer", false);
  S.simulated   = prefs.getBool("sim", false);
  S.baud        = prefs.getUInt("baud", 115200);
  S.timeoutMs   = prefs.getUShort("tmo", 300);
  S.pollGapMs   = prefs.getUShort("gap", 20);
  S.simLatencyMs = prefs.getUShort("slat", 3);
  S.simDropPct  = prefs.getUChar("sdrop", 0);
  S.simBusyPct  = prefs.getUChar("sbusy", 0);
  S.simActivityS = prefs.getUShort("sact", 0);
  uint8_t buf[MAX_SHOWN];
  size_t n = prefs.getBytes("shown", buf, sizeof(buf));
  if (n == 0 || n > MAX_SHOWN) defaultShown();
  else { S.shownCount = n; memcpy(S.shown, buf, n); }
}

Settings settings() { std::lock_guard<std::mutex> lk(mtx); return S; }

static const uint32_t BAUDS[] = { 4800, 9600, 14400, 31250, 38400, 57600, 115200 };

static void startPort() {
  Serial2.end();
  if (!S.simulated) {
    Serial2.setRxBufferSize(1024);
    Serial2.begin(S.baud, SERIAL_8N1, MIXER_RX_PIN, MIXER_TX_PIN);
  }
}

static void resetLink() {               // after a mode / speed change; call with mtx held
  s_busy = false; s_xoff = false; s_inFrame = false; s_rxLen = 0;
  s_st.timeoutsInRow = 0; s_st.lastOkMs = 0;
  s_scene = -2; s_mixerVersion = "";
  s_namesDue = ~0ULL;                   // read every name again
  s_lastSceneCheck = s_lastVerCheck = millis() - SCENE_CHECK_MS - 1;   // version and scene right after the names
  sim::reset();
}

String setLink(bool simulated, uint32_t baud, uint16_t timeoutMs, uint16_t pollGapMs) {
  bool okBaud = false;
  for (uint32_t b : BAUDS) if (b == baud) okBaud = true;
  if (!okBaud) return "The M-400 supports 4800, 9600, 14400, 31250, 38400, 57600 or 115200 bps.";
  if (timeoutMs < 50 || timeoutMs > 5000) return "Reply wait must be 50-5000 ms.";
  if (pollGapMs > 2000) return "Poll pause must be 0-2000 ms.";
  std::lock_guard<std::mutex> lk(mtx);
  const bool restart = simulated != S.simulated || baud != S.baud;
  S.simulated = simulated; S.baud = baud; S.timeoutMs = timeoutMs; S.pollGapMs = pollGapMs;
  prefs.putBool("sim", simulated); prefs.putUInt("baud", baud);
  prefs.putUShort("tmo", timeoutMs); prefs.putUShort("gap", pollGapMs);
  if (restart) {
    startPort(); resetLink();
    logAdd(2, false, 0, simulated ? "switched to the simulated mixer" : "switched to the serial port");
    logf("link: %s, %lu bps", simulated ? "SIMULATED mixer" : "serial port", (unsigned long)baud);
  }
  return String();
}

String setSim(uint16_t latencyMs, uint8_t dropPct, uint8_t busyPct, uint16_t activityS) {
  if (latencyMs > 2000 || dropPct > 100 || busyPct > 100 || activityS > 3600) return "Value out of range.";
  std::lock_guard<std::mutex> lk(mtx);
  S.simLatencyMs = latencyMs; S.simDropPct = dropPct; S.simBusyPct = busyPct; S.simActivityS = activityS;
  prefs.putUShort("slat", latencyMs); prefs.putUChar("sdrop", dropPct);
  prefs.putUChar("sbusy", busyPct); prefs.putUShort("sact", activityS);
  return String();
}

String setShown(const String &listIn) {
  uint8_t out[MAX_SHOWN]; int n = 0;
  String list = listIn; list.replace(" ", "");
  int from = 0;
  while (from < (int)list.length()) {
    int c = list.indexOf(',', from); if (c < 0) c = list.length();
    String part = list.substring(from, c); from = c + 1;
    if (part.isEmpty()) continue;
    int dash = part.indexOf('-');
    int a = part.substring(0, dash < 0 ? part.length() : dash).toInt();
    int b = dash < 0 ? a : part.substring(dash + 1).toInt();
    if (a < 1 || b < 1 || a > IN || b > IN) return "Channels are 1-" + String(IN) + ".";
    for (int ch = a; a <= b ? ch <= b : ch >= b; ch += a <= b ? 1 : -1) {
      for (int k = 0; k < n; k++) if (out[k] == ch) return "Channel " + String(ch) + " is listed twice.";
      if (n >= MAX_SHOWN) return "At most " + String(MAX_SHOWN) + " channels.";
      out[n++] = ch;
    }
  }
  if (!n) return "List at least one channel.";
  std::lock_guard<std::mutex> lk(mtx);
  memcpy(S.shown, out, n); S.shownCount = n;
  prefs.putBytes("shown", out, n);
  s_namesVer++;
  for (auto &v : s_auxVer) v++;
  s_pollItem = 0;
  return String();
}

String shownText() {
  Settings s = settings();
  String o;
  for (int i = 0; i < s.shownCount; ) {
    int j = i;
    while (j + 1 < s.shownCount && s.shown[j + 1] == s.shown[j] + 1) j++;
    if (o.length()) o += ',';
    o += String(s.shown[i]);
    if (j > i + 1) o += "-" + String(s.shown[j]);
    else if (j == i + 1) o += "," + String(s.shown[j]);
    i = j + 1;
  }
  return o;
}

// ---- queue (call with mtx held) ---------------------------------------------

static bool qPush(const char *body, uint8_t src, bool front = false) {
  if (s_qCount >= QUEUE) return false;
  int at;
  if (front) { s_qHead = (s_qHead + QUEUE - 1) % QUEUE; at = s_qHead; }
  else at = (s_qHead + s_qCount) % QUEUE;
  strlcpy(s_q[at].body, body, sizeof(s_q[at].body));
  s_q[at].src = src; s_q[at].tries = 0;
  s_qCount++;
  return true;
}

// A user change: replace a queued, not-yet-sent change to the same fader.
// keyLen: how much of the body names the fader ("AXC:I5,AX3", "FDC:AX3").
static bool qPushWrite(const char *body, size_t keyLen) {
  for (int k = 0; k < s_qCount; k++) {
    Cmd &c = s_q[(s_qHead + k) % QUEUE];
    if (c.src == SrcUser && !strncmp(c.body, body, keyLen) && c.body[keyLen] == ',') {
      strlcpy(c.body, body, sizeof(c.body));
      return true;
    }
  }
  return qPush(body, SrcUser);
}

static bool qPop(Cmd &out) {
  if (!s_qCount) return false;
  out = s_q[s_qHead];
  s_qHead = (s_qHead + 1) % QUEUE; s_qCount--;
  return true;
}

// ---- port --------------------------------------------------------------------

static void portWrite(const uint8_t *d, size_t n) {
  if (S.simulated) sim::write(d, n);
  else Serial2.write(d, n);
}
static int portRead() { return S.simulated ? sim::read() : Serial2.read(); }
static int portAvailable() { return S.simulated ? sim::available() : Serial2.available(); }

// ---- sending -----------------------------------------------------------------

static bool isRequest(const char *body) { return strlen(body) >= 3 && body[2] == 'Q'; }

static void sendNow(const Cmd &c) {         // mtx held
  s_cur = c; s_busy = true;
  s_sentAt = s_lastSend = millis();
  uint8_t buf[70]; size_t n = 0;
  buf[n++] = STX;
  for (const char *p = c.body; *p && n < sizeof(buf) - 1; p++) buf[n++] = (uint8_t)*p;
  buf[n++] = ';';
  portWrite(buf, n);
  s_st.tx++; s_rateCount++;
  const bool quietSrc = c.src == SrcPoll || c.src == SrcScene || c.src == SrcKeep || c.src == SrcNames;
  char t[62]; snprintf(t, sizeof(t), "%s%s", c.tries ? "(retry) " : "", c.body);
  logAdd(0, quietSrc, 0, t);
}

// Next command when the line is free: user/raw/test first, then names, then
// the scene check, then polls, then a keep-alive.
static bool nextCommand(Cmd &c, uint32_t now) {
  if (qPop(c)) return true;
  c.tries = 0;
  if (s_pingLeft > 0) {
    s_pingLeft--; strcpy(c.body, "VRQ"); c.src = SrcPing; return true;
  }
  if (s_sweepLeft > 0 && s_sweepNext <= S.shownCount) {
    if (s_sweepNext < S.shownCount) snprintf(c.body, sizeof(c.body), "AXQ:I%d,AX%d", S.shown[s_sweepNext], s_sweepAux);
    else snprintf(c.body, sizeof(c.body), "FDQ:AX%d", s_sweepAux);
    s_sweepNext++; c.src = SrcSweep; return true;
  }
  if (s_namesDue) {
    int b = __builtin_ctzll(s_namesDue);
    s_namesDue &= ~(1ULL << b);
    if (b < IN) snprintf(c.body, sizeof(c.body), "CNQ:I%d", b + 1);
    else snprintf(c.body, sizeof(c.body), "CNQ:AX%d", b - IN + 1);
    c.src = SrcNames; return true;
  }
  if (s_mixerVersion.isEmpty() && now - s_lastVerCheck > SCENE_CHECK_MS) {
    s_lastVerCheck = now; strcpy(c.body, "VRQ"); c.src = SrcKeep; return true;
  }
  if (now - s_lastSceneCheck > SCENE_CHECK_MS) {
    s_lastSceneCheck = now; strcpy(c.body, "SCQ"); c.src = SrcScene; return true;
  }
  // Polls: the auxes someone has open, in turn
  // (an aux only watched for its master and mute, like the dial's, skips the sends)
  uint8_t auxes[MX]; bool sends[MX]; int na = 0;
  for (auto &v : s_view) {
    if (!v.id || !v.aux) continue;
    int k = 0;
    while (k < na && auxes[k] != v.aux) k++;
    if (k == na) { auxes[na] = v.aux; sends[na] = v.sends; na++; }
    else if (v.sends) sends[k] = true;
  }
  if (na && now - s_lastPoll >= S.pollGapMs) {
    if (s_pollAuxIdx >= na) { s_pollAuxIdx = 0; s_pollItem = 0; }
    const int aux = auxes[s_pollAuxIdx], n = S.shownCount;
    if (aux == MAIN) {
      // main mix: each shown channel's fader, then its mute, then MAIN L and its mute
      // (only those two for a viewer without the channels, e.g. a wall knob)
      if (!sends[s_pollAuxIdx] && s_pollItem < 2 * n) s_pollItem = 2 * n;
      if (s_pollItem < n) snprintf(c.body, sizeof(c.body), "FDQ:I%d", S.shown[s_pollItem]);
      else if (s_pollItem < 2 * n) snprintf(c.body, sizeof(c.body), "MUQ:I%d", S.shown[s_pollItem - n]);
      else if (s_pollItem == 2 * n) strcpy(c.body, "FDQ:MAL");
      else strcpy(c.body, "MUQ:MAL");
      if (++s_pollItem > 2 * n + 1) { s_pollItem = 0; s_pollAuxIdx++; }
    } else {
      if (!sends[s_pollAuxIdx] && s_pollItem < n) s_pollItem = n;
      if (s_pollItem < n) snprintf(c.body, sizeof(c.body), "AXQ:I%d,AX%d", S.shown[s_pollItem], aux);
      else if (s_pollItem == n) snprintf(c.body, sizeof(c.body), "FDQ:AX%d", aux);
      else snprintf(c.body, sizeof(c.body), "MUQ:AX%d", aux);
      if (++s_pollItem > n + 1) { s_pollItem = 0; s_pollAuxIdx++; }
    }
    s_lastPoll = now;
    c.src = SrcPoll; return true;
  }
  if (!na && now - s_lastSend > KEEPALIVE_MS) { strcpy(c.body, "VRQ"); c.src = SrcKeep; return true; }
  return false;
}

// ---- replies -------------------------------------------------------------------

// Split "AXS:I1,AX3,-6.5,C" into params (quotes kept out). Returns count.
static int splitParams(const char *frame, String *p, int max) {
  const char *s = strchr(frame, ':');
  if (!s) return 0;
  s++;
  int n = 0; String cur; bool q = false;
  for (; *s; s++) {
    if (*s == '"') { q = !q; continue; }
    if (*s == ',' && !q) { if (n < max) p[n++] = cur; cur = ""; continue; }
    cur += *s;
  }
  if (n < max) p[n++] = cur;
  return n;
}
static int chNum(const String &p) {
  if (p.length() >= 2 && p[0] == 'I') { int n = p.substring(1).toInt(); return n >= 1 && n <= IN ? n : 0; }
  return 0;
}
static int auxNum(const String &p) {
  if (p.startsWith("AX")) { int n = p.substring(2).toInt(); return n >= 1 && n <= AX ? n : 0; }
  return 0;
}

static void setName(char *dst, const String &v) {
  String t = v; t.trim();
  if (strcmp(dst, t.c_str())) { strlcpy(dst, t.c_str(), 7); s_namesVer++; }
}

// Apply a reply to what we know of the mixer. mtx held.
static void applyReply(const char *f) {
  String p[6];
  const int n = splitParams(f, p, 6);
  if (!strncmp(f, "AXS", 3) && n >= 3) {
    const int ch = chNum(p[0]), a = auxNum(p[1]);
    int16_t lv;
    if (!ch || !a || !parseLevel(p[2].c_str(), lv)) return;
    if ((int32_t)(s_wrSend[ch - 1][a - 1] - s_sentAt) > 0) return;  // changed here since we asked
    if (s_send[ch - 1][a - 1] != lv) { s_send[ch - 1][a - 1] = lv; s_auxVer[a]++; }
  } else if (!strncmp(f, "FDS", 3) && n >= 2) {
    const int ch = chNum(p[0]);
    const int a = p[0] == "MAL" ? MAIN : auxNum(p[0]);
    int16_t lv;
    if ((!a && !ch) || !parseLevel(p[1].c_str(), lv)) return;
    if (ch) {                                              // a channel fader: the main mix
      if ((int32_t)(s_wrSend[ch - 1][AX] - s_sentAt) > 0) return;
      if (s_send[ch - 1][AX] != lv) { s_send[ch - 1][AX] = lv; s_auxVer[MAIN]++; }
      return;
    }
    if ((int32_t)(s_wrMaster[a - 1] - s_sentAt) > 0) return;
    if (s_master[a - 1] != lv) { s_master[a - 1] = lv; s_auxVer[a]++; }
  } else if (!strncmp(f, "MUS", 3) && n >= 2) {
    const int ch = chNum(p[0]);
    const int a = p[0] == "MAL" ? MAIN : auxNum(p[0]);
    const int8_t m = p[1].toInt() ? 1 : 0;
    if (ch) {                                              // a channel's own mute: the main mix
      if ((int32_t)(s_wrChMute[ch - 1] - s_sentAt) > 0) return;
      if (s_chMute[ch - 1] != m) { s_chMute[ch - 1] = m; s_auxVer[MAIN]++; }
      return;
    }
    if (!a) return;
    if ((int32_t)(s_wrMute[a - 1] - s_sentAt) > 0) return;
    if (s_mute[a - 1] != m) { s_mute[a - 1] = m; s_auxVer[a]++; }
  } else if (!strncmp(f, "CNS", 3) && n >= 2) {
    const int ch = chNum(p[0]), a = auxNum(p[0]);
    if (ch) setName(s_inName[ch - 1], p[1]);
    else if (a) setName(s_auxName[a - 1], p[1]);
  } else if (!strncmp(f, "SCS", 3) && n >= 1) {
    const int sc = p[0].toInt();
    String nm = n >= 2 ? p[1] : String(); nm.trim();
    if (s_scene >= -1 && sc != s_scene) {
      char t[62]; snprintf(t, sizeof(t), "scene %03d \"%s\" recalled: reading again", sc, nm.c_str());
      logAdd(2, false, 0, t);
      logf("%s", t);
      s_namesDue = ~0ULL;
      s_pollItem = 0; s_pollAuxIdx = 0;
    }
    if (sc != s_scene || nm != s_sceneName) s_namesVer++;
    s_scene = sc; s_sceneName = nm;
  } else if (!strncmp(f, "VRS", 3)) {
    String v = String(f + 4);
    if (v != s_mixerVersion) { s_mixerVersion = v; s_namesVer++; logf("M-400 answers: version %s", v.c_str()); }
  }
}

static void finish(bool ok) {                 // mtx held: command done
  const uint32_t rtt = millis() - s_sentAt;
  if (ok) {
    s_st.rttLast = rtt; s_st.rttSum += rtt; s_st.rttN++;
    if (rtt > s_st.rttMax) s_st.rttMax = rtt;
    if (s_st.timeoutsInRow >= NO_REPLY_AFTER) {  // answering again (e.g. just switched on): the scene
      s_lastSceneCheck = millis() - SCENE_CHECK_MS - 1;   // straight away, and every name again
      s_namesDue = ~0ULL;                                 // (those asked while it was off got no answer)
      const uint32_t off = (millis() - s_stoppedAt) / 1000;
      char t[62];
      if (off >= 3600) snprintf(t, sizeof(t), "the M-400 is answering again after %lu h %lu min", (unsigned long)(off / 3600), (unsigned long)(off % 3600 / 60));
      else if (off >= 60) snprintf(t, sizeof(t), "the M-400 is answering again after %lu min %lu s", (unsigned long)(off / 60), (unsigned long)(off % 60));
      else snprintf(t, sizeof(t), "the M-400 is answering again after %lu s", (unsigned long)off);
      logAdd(2, false, 0, t);
    }
    s_st.lastOkMs = millis(); s_st.timeoutsInRow = 0;
  } else s_st.failed++;
  if (s_cur.src == SrcPing) {
    if (ok) {
      s_pingOk++; s_pingSum += rtt;
      if (!s_pingMin || rtt < s_pingMin) s_pingMin = rtt;
      if (rtt > s_pingMax) s_pingMax = rtt;
    } else s_pingFail++;
    if (s_pingOk + s_pingFail >= s_pingTotal) s_pingEnd = millis();
  }
  if (s_cur.src == SrcSweep) {
    if (!ok) s_sweepFail++;
    if (--s_sweepLeft <= 0) s_sweepMs = millis() - s_sweepStart;
  }
  // A change the mixer refused or never confirmed: read the real value back.
  if (!ok && s_cur.src == SrcUser) {
    char q[64];
    if (!strncmp(s_cur.body, "AXC:", 4)) {
      const char *c2 = strchr(s_cur.body + 4, ',');
      const char *c3 = c2 ? strchr(c2 + 1, ',') : nullptr;
      if (c3) { snprintf(q, sizeof(q), "AXQ:%.*s", (int)(c3 - s_cur.body - 4), s_cur.body + 4); qPush(q, SrcPoll, true); }
    } else if (!strncmp(s_cur.body, "FDC:", 4)) {
      const char *c2 = strchr(s_cur.body + 4, ',');
      if (c2) { snprintf(q, sizeof(q), "FDQ:%.*s", (int)(c2 - s_cur.body - 4), s_cur.body + 4); qPush(q, SrcPoll, true); }
    } else if (!strncmp(s_cur.body, "MUC:", 4)) {
      const char *c2 = strchr(s_cur.body + 4, ',');
      if (c2) { snprintf(q, sizeof(q), "MUQ:%.*s", (int)(c2 - s_cur.body - 4), s_cur.body + 4); qPush(q, SrcPoll, true); }
    }
  }
  s_busy = false;
}

static bool quiet(uint8_t src) { return src == SrcPoll || src == SrcScene || src == SrcKeep || src == SrcNames; }

static void onFrame(const char *f) {          // mtx held
  const uint16_t rtt = (uint16_t)min<uint32_t>(millis() - s_sentAt, 65535);
  const bool q = s_busy && quiet(s_cur.src);
  if (!strncmp(f, "ERR", 3)) {
    const int code = strlen(f) > 4 ? atoi(f + 4) : 6;
    s_st.err[code >= 0 && code <= 6 ? code : 6]++;
    char t[62]; snprintf(t, sizeof(t), "%s%s", f,
        code == 0 ? " (syntax)" : code == 2 ? " (busy)" : code == 5 ? " (out of range)" : " (other)");
    logAdd(3, s_busy && code == 5 && !strcmp(s_cur.body, "SCQ"), rtt, t);
    if (!s_busy) return;
    if (code == 5 && !strcmp(s_cur.body, "SCQ")) {   // no scene recalled since power-up: an answer, not a fault
      s_st.err[5]--;
      if (s_scene != -1) { s_scene = -1; s_sceneName = ""; s_namesVer++; }
      finish(true);
      return;
    }
    if (code == 2 && s_cur.tries < (s_cur.src == SrcUser ? 6 : 3)) {   // busy: try again shortly
      s_cur.tries++; s_st.retries++;
      if (qPush(s_cur.body, s_cur.src, true)) {
        s_q[s_qHead].tries = s_cur.tries;
        s_busy = false; s_quietUntil = millis() + 30;
      } else {                                  // queue full: the retry can't be queued
        logAdd(3, false, 0, "queue full: retry dropped");
        finish(false);
      }
      return;
    }
    finish(false);
    return;
  }
  if (s_busy && isRequest(s_cur.body) && f[0] == s_cur.body[0] && f[1] == s_cur.body[1] && f[2] == 'S') {
    s_st.replies++;
    logAdd(1, q, rtt, f);
    applyReply(f);
    const uint8_t a = ACK; portWrite(&a, 1);
    finish(true);
    return;
  }
  s_st.unexpected++;
  char t[62]; snprintf(t, sizeof(t), "unexpected: %s", f);
  logAdd(3, false, rtt, t);
  applyReply(f);
}

static void readPort() {                      // mtx held
  int guard = 512;
  while (guard-- > 0 && portAvailable() > 0) {
    const int c = portRead();
    if (c < 0) break;
    const uint8_t b = (uint8_t)c;
    if (!s_inFrame) {
      if (b == STX) { s_inFrame = true; s_rxQuote = false; s_rxLen = 0; continue; }
      if (b == XOFF) { s_xoff = true; s_xoffAt = millis(); logAdd(2, false, 0, "Xoff: mixer asks us to pause"); continue; }
      if (b == XON)  { s_xoff = false; logAdd(2, false, 0, "Xon: mixer ready again"); continue; }
      if (b == ACK) {
        const uint16_t rtt = (uint16_t)min<uint32_t>(millis() - s_sentAt, 65535);
        if (s_busy && !isRequest(s_cur.body)) {
          s_st.acks++; logAdd(1, quiet(s_cur.src), rtt, "ack"); finish(true);
        } else { s_st.unexpected++; logAdd(3, false, rtt, "unexpected ack"); }
        continue;
      }
      char t[24]; snprintf(t, sizeof(t), "stray byte 0x%02X", b);
      s_st.unexpected++; logAdd(3, false, 0, t);
      continue;
    }
    if (b == STX) { s_rxLen = 0; s_rxQuote = false; continue; }
    if (b == '"') s_rxQuote = !s_rxQuote;
    if (b == ';' && !s_rxQuote) {
      s_rx[s_rxLen] = 0; s_inFrame = false;
      onFrame(s_rx);
      continue;
    }
    if (s_rxLen < sizeof(s_rx) - 1) s_rx[s_rxLen++] = (char)b;
    else { s_inFrame = false; s_st.unexpected++; logAdd(3, false, 0, "reply too long: dropped"); }
  }
}

// ---- public: lifecycle --------------------------------------------------------

void begin() {
  for (int i = 0; i < IN; i++) { for (int a = 0; a < MX; a++) s_send[i][a] = LEVEL_UNKNOWN; s_chMute[i] = -1; }
  for (int a = 0; a < MX; a++) { s_master[a] = LEVEL_UNKNOWN; s_mute[a] = -1; }
  memset(s_inName, 0, sizeof(s_inName)); memset(s_auxName, 0, sizeof(s_auxName));
  memset(s_view, 0, sizeof(s_view)); memset(&s_st, 0, sizeof(s_st));
  loadSettings();
  sim::begin(esp_random());
  startPort();
  resetLink();
  logf("%s, %lu bps (TX GPIO%d, RX GPIO%d); %d channels on the mix pages",
       S.simulated ? "SIMULATED mixer" : "serial port", (unsigned long)S.baud, MIXER_TX_PIN, MIXER_RX_PIN, S.shownCount);
}

void loop() {
  std::lock_guard<std::mutex> lk(mtx);
  const uint32_t now = millis();
  if (S.simulated) {
    uint32_t open = 0;                                   // mixes some page has open (bit 16: main)
    for (auto &v : s_view) if (v.id && v.aux) open |= 1 << (v.aux - 1);
    sim::loop(S.baud, S.simLatencyMs, S.simDropPct, S.simBusyPct, S.simActivityS, open, S.shown, S.shownCount);
  }
  readPort();

  if (s_xoff && now - s_xoffAt > XOFF_MAX_MS) {
    s_xoff = false;
    logAdd(3, false, 0, "Xoff for over 2 s: carrying on");
  }
  if (s_busy && s_xoff) s_sentAt = now;          // the mixer asked for a pause: don't count it as no reply

  if (s_busy && now - s_sentAt > S.timeoutMs) {
    s_st.timeouts++; s_st.timeoutsInRow++;
    // Once it has stopped answering (switched off), the log stays quiet until it answers
    // again: a line every few seconds would push everything else out of the 80 lines.
    // Changes from a page that get no answer are still shown.
    if (s_st.timeoutsInRow <= NO_REPLY_AFTER || s_cur.src == SrcUser) {
      char t[62]; snprintf(t, sizeof(t), "no reply to %s after %u ms", s_cur.body, S.timeoutMs);
      logAdd(3, false, S.timeoutMs, t);
    }
    if (s_st.timeoutsInRow == NO_REPLY_AFTER) {
      logf("the mixer has stopped answering");
      logAdd(3, false, 0, "the M-400 stopped answering: quiet until it answers again");
      s_stoppedAt = now;
      s_scene = -2;                             // read it again when it answers (power-up check)
    }
    s_quietUntil = now + AFTER_TIMEOUT_MS;
    // Retry once while the link looks alive; a change from a page up to six times
    const bool retry = s_cur.src == SrcUser ? s_cur.tries < 6 : s_cur.tries < 1 && s_st.timeoutsInRow < NO_REPLY_AFTER;
    if (retry) {
      s_cur.tries++; s_st.retries++;
      if (qPush(s_cur.body, s_cur.src, true)) {
        s_q[s_qHead].tries = s_cur.tries;
        s_busy = false;
      } else {                                  // queue full: the retry can't be queued
        logAdd(3, false, 0, "queue full: retry dropped");
        finish(false);
      }
    } else finish(false);
  }

  if (now - s_rateAt >= 1000) {
    s_rate = s_rateCount * 1000.0f / (now - s_rateAt);
    s_rateCount = 0; s_rateAt = now;
  }

  if (s_busy || s_xoff || (int32_t)(now - s_quietUntil) < 0) return;
  Cmd c;
  if (nextCommand(c, now)) sendNow(c);
}

// ---- public: state -------------------------------------------------------------

int16_t send(int in, int aux) {
  if (in < 1 || in > IN || aux < 1 || aux > MAIN) return LEVEL_UNKNOWN;
  std::lock_guard<std::mutex> lk(mtx); return s_send[in - 1][aux - 1];
}
int16_t auxMaster(int aux) {
  if (aux < 1 || aux > MAIN) return LEVEL_UNKNOWN;
  std::lock_guard<std::mutex> lk(mtx); return s_master[aux - 1];
}
int queueRoom() { std::lock_guard<std::mutex> lk(mtx); return QUEUE - s_qCount; }
int channelMute(int in) {
  if (in < 1 || in > IN) return -1;
  std::lock_guard<std::mutex> lk(mtx); return s_chMute[in - 1];
}
String inputName(int in) { if (in < 1 || in > IN) return String(); std::lock_guard<std::mutex> lk(mtx); return s_inName[in - 1]; }
String auxName(int aux)  { if (aux < 1 || aux > AX) return String(); std::lock_guard<std::mutex> lk(mtx); return s_auxName[aux - 1]; }
uint32_t auxVersion(int aux) { std::lock_guard<std::mutex> lk(mtx); return aux >= 1 && aux <= MAIN ? s_auxVer[aux] : 0; }
uint32_t namesVersion() { std::lock_guard<std::mutex> lk(mtx); return s_namesVer; }

void setSend(int in, int aux, int16_t level) {
  if (in < 1 || in > IN || aux < 1 || aux > MAIN) return;
  if (level != LEVEL_INF) level = constrain(level, LEVEL_MIN, LEVEL_MAX);
  std::lock_guard<std::mutex> lk(mtx);
  s_send[in - 1][aux - 1] = level; s_wrSend[in - 1][aux - 1] = millis() | 1; s_auxVer[aux]++;
  char b[64]; int key;
  if (aux == MAIN) {                                     // the channel's own fader
    key = snprintf(b, sizeof(b), "FDC:I%d", in);
    snprintf(b + key, sizeof(b) - key, ",%s", levelText(level).c_str());
  } else {
    key = snprintf(b, sizeof(b), "AXC:I%d,AX%d", in, aux);
    snprintf(b + key, sizeof(b) - key, ",%s,C", levelText(level).c_str());
  }
  if (!qPushWrite(b, key)) logAdd(3, false, 0, "queue full: change dropped");
}

void setAuxMaster(int aux, int16_t level) {
  if (aux < 1 || aux > MAIN) return;
  if (level != LEVEL_INF) level = constrain(level, LEVEL_MIN, LEVEL_MAX);
  std::lock_guard<std::mutex> lk(mtx);
  s_master[aux - 1] = level; s_wrMaster[aux - 1] = millis() | 1; s_auxVer[aux]++;
  char b[64]; int key = aux == MAIN ? snprintf(b, sizeof(b), "FDC:MAL") : snprintf(b, sizeof(b), "FDC:AX%d", aux);
  snprintf(b + key, sizeof(b) - key, ",%s", levelText(level).c_str());
  if (!qPushWrite(b, key)) logAdd(3, false, 0, "queue full: change dropped");
}

void setAuxMute(int aux, bool muted) {
  if (aux < 1 || aux > MAIN) return;
  std::lock_guard<std::mutex> lk(mtx);
  s_mute[aux - 1] = muted; s_wrMute[aux - 1] = millis() | 1; s_auxVer[aux]++;
  char b[24]; int key = aux == MAIN ? snprintf(b, sizeof(b), "MUC:MAL") : snprintf(b, sizeof(b), "MUC:AX%d", aux);
  snprintf(b + key, sizeof(b) - key, ",%d", muted ? 1 : 0);
  if (!qPushWrite(b, key)) logAdd(3, false, 0, "queue full: change dropped");
}

void setChannelMute(int in, bool muted) {
  if (in < 1 || in > IN) return;
  std::lock_guard<std::mutex> lk(mtx);
  s_chMute[in - 1] = muted; s_wrChMute[in - 1] = millis() | 1; s_auxVer[MAIN]++;
  char b[24]; int key = snprintf(b, sizeof(b), "MUC:I%d", in);
  snprintf(b + key, sizeof(b) - key, ",%d", muted ? 1 : 0);
  if (!qPushWrite(b, key)) logAdd(3, false, 0, "queue full: change dropped");
}

void watch(int viewer, int aux, bool sends) {
  if (aux < 0 || aux > MAIN) return;
  std::lock_guard<std::mutex> lk(mtx);
  Viewer *free = nullptr;
  for (auto &v : s_view) {
    if (v.id == (uint32_t)viewer) { if (v.aux != aux || v.sends != sends) { v.aux = aux; v.sends = sends; s_pollItem = 0; } return; }
    if (!v.id && !free) free = &v;
  }
  if (free) { free->id = viewer; free->aux = aux; free->sends = sends; s_pollItem = 0; }
}
void unwatch(int viewer) {
  std::lock_guard<std::mutex> lk(mtx);
  for (auto &v : s_view) if (v.id == (uint32_t)viewer) v = Viewer{0, 0, false};
}
void refreshNames() { std::lock_guard<std::mutex> lk(mtx); s_namesDue = ~0ULL; }

// ---- public: testing ---------------------------------------------------------

String sendRaw(const String &bodyIn) {
  String body = bodyIn; body.trim();
  if (body.startsWith("\x02")) body.remove(0, 1);
  if (body.endsWith(";")) body.remove(body.length() - 1);
  if (body.length() < 3 || body.length() > 60) return "Commands are 3-60 characters, e.g. AXQ:I1,AX3";
  for (char c : body) if (c < 0x20 || c > 0x7e) return "Use plain ASCII (no control characters).";
  std::lock_guard<std::mutex> lk(mtx);
  if (!qPush(body.c_str(), SrcRaw)) return "The queue is full; try again.";
  return String();
}

String pingStart(int count) {
  if (count < 1 || count > 1000) return "Count 1-1000.";
  std::lock_guard<std::mutex> lk(mtx);
  s_pingLeft = s_pingTotal = count; s_pingOk = s_pingFail = 0;
  s_pingMin = s_pingMax = s_pingSum = 0; s_pingStart = millis(); s_pingEnd = 0;
  return String();
}

String pingJson() {
  std::lock_guard<std::mutex> lk(mtx);
  const uint32_t el = (s_pingEnd ? s_pingEnd : millis()) - s_pingStart;
  return "{\"total\":" + String(s_pingTotal) + ",\"ok\":" + String(s_pingOk) + ",\"fail\":" + String(s_pingFail) +
         ",\"min\":" + String(s_pingMin) + ",\"max\":" + String(s_pingMax) +
         ",\"avg\":" + String(s_pingOk ? (float)s_pingSum / s_pingOk : 0.0f, 1) +
         ",\"done\":" + (s_pingTotal && s_pingOk + s_pingFail >= s_pingTotal ? "true" : "false") +
         ",\"ms\":" + String(s_pingTotal ? el : 0) +
         ",\"sweep\":{\"aux\":" + String(s_sweepAux) + ",\"left\":" + String(max(0, s_sweepLeft)) +
         ",\"fail\":" + String(s_sweepFail) + ",\"ms\":" + String(s_sweepMs) + "}}";
}

String sweepStart(int aux) {
  if (aux < 1 || aux > AX) return "AUX 1-16.";
  std::lock_guard<std::mutex> lk(mtx);
  s_sweepAux = aux; s_sweepNext = 0; s_sweepLeft = S.shownCount + 1; s_sweepFail = 0;
  s_sweepStart = millis(); s_sweepMs = 0;
  return String();
}

void clearStats() {
  std::lock_guard<std::mutex> lk(mtx);
  const uint32_t ok = s_st.lastOkMs; const int row = s_st.timeoutsInRow;
  memset(&s_st, 0, sizeof(s_st));
  s_st.lastOkMs = ok; s_st.timeoutsInRow = row;
}
void setLogPolls(bool on) { std::lock_guard<std::mutex> lk(mtx); s_logPolls = on; }

bool answering() {
  std::lock_guard<std::mutex> lk(mtx);
  return s_st.lastOkMs && s_st.timeoutsInRow < NO_REPLY_AFTER;
}

int scene() { std::lock_guard<std::mutex> lk(mtx); return s_scene; }

void note(const char *text, bool serial) {
  if (serial) Serial.printf("[%7.1fs] %s\r\n", millis() / 1000.0, text);
  std::lock_guard<std::mutex> lk(mtx);
  // A log line holds 61 characters: a longer note goes on more lines, split at spaces.
  constexpr size_t W = sizeof(LogE::text) - 1;
  const char *p = text;
  for (int lines = 0; lines < 4; lines++) {
    size_t n = strlen(p);
    if (n > W) { n = W; for (size_t k = W; k > W / 2; k--) if (p[k] == ' ') { n = k; break; } }
    char t[sizeof(LogE::text)]; memcpy(t, p, n); t[n] = 0;
    logAdd(2, false, 0, t);
    p += n; while (*p == ' ') p++;
    if (!*p) break;
  }
}

void clearLog() { std::lock_guard<std::mutex> lk(mtx); for (auto &e : s_log) e.seq = 0; }

// ---- public: JSON ----------------------------------------------------------------

static String esc(const char *s) {
  String o;
  for (; *s; s++) {
    const char c = *s;
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); o += b; }
    else o += c;
  }
  return o;
}
static String lvJson(int16_t v) {
  if (v == LEVEL_UNKNOWN) return "null";
  if (v == LEVEL_INF) return "\"INF\"";
  return String(v);
}

String statusJson() {
  std::lock_guard<std::mutex> lk(mtx);
  const uint32_t now = millis();
  const char *state = !s_st.tx ? "starting" : s_st.timeoutsInRow >= NO_REPLY_AFTER ? "noreply"
                    : s_st.lastOkMs ? "ok" : "waiting";
  String j = "{\"sim\":" + String(S.simulated ? "true" : "false");
  j += ",\"state\":\"" + String(state) + "\"";
  j += ",\"version\":\"" + esc(s_mixerVersion.c_str()) + "\"";
  j += ",\"lastOk\":" + String(s_st.lastOkMs ? (long)(now - s_st.lastOkMs) : -1L);
  j += ",\"baud\":" + String(S.baud) + ",\"tx\":" + String(MIXER_TX_PIN) + ",\"rx\":" + String(MIXER_RX_PIN);
  j += ",\"xoff\":" + String(s_xoff ? "true" : "false");
  j += ",\"scene\":" + String(s_scene) + ",\"sceneName\":\"" + esc(s_sceneName.c_str()) + "\"";
  j += ",\"queue\":" + String(s_qCount) + ",\"rate\":" + String(s_rate, 1);
  j += ",\"names\":" + String(64 - __builtin_popcountll(s_namesDue));
  j += ",\"c\":{\"tx\":" + String(s_st.tx) + ",\"ack\":" + String(s_st.acks) + ",\"rep\":" + String(s_st.replies);
  j += ",\"err0\":" + String(s_st.err[0]) + ",\"err2\":" + String(s_st.err[2]) + ",\"err5\":" + String(s_st.err[5]);
  j += ",\"err6\":" + String(s_st.err[1] + s_st.err[3] + s_st.err[4] + s_st.err[6]);
  j += ",\"tmo\":" + String(s_st.timeouts) + ",\"retry\":" + String(s_st.retries);
  j += ",\"fail\":" + String(s_st.failed) + ",\"unexp\":" + String(s_st.unexpected) + "}";
  j += ",\"rtt\":{\"last\":" + String(s_st.rttLast) + ",\"avg\":" + String(s_st.rttN ? (float)s_st.rttSum / s_st.rttN : 0.0f, 1) +
       ",\"max\":" + String(s_st.rttMax) + "}";
  j += ",\"watch\":[";
  bool first = true;
  for (auto &v : s_view) if (v.id && v.aux) { if (!first) j += ','; first = false; j += String(v.aux); }
  return j + "]}";
}

String stateJson() {                          // the short form for musicians' pages and the dial
  std::lock_guard<std::mutex> lk(mtx);
  const char *state = !s_st.tx ? "starting" : s_st.timeoutsInRow >= NO_REPLY_AFTER ? "noreply"
                    : s_st.lastOkMs ? "ok" : "waiting";
  return "{\"sim\":" + String(S.simulated ? "true" : "false") + ",\"state\":\"" + state + "\"}";
}

String settingsJson() {
  Settings s = settings();
  return "{\"sim\":" + String(s.simulated ? "true" : "false") + ",\"baud\":" + String(s.baud) +
         ",\"timeout\":" + String(s.timeoutMs) + ",\"gap\":" + String(s.pollGapMs) +
         ",\"shown\":\"" + shownText() + "\",\"simLatency\":" + String(s.simLatencyMs) +
         ",\"simDrop\":" + String(s.simDropPct) + ",\"simBusy\":" + String(s.simBusyPct) +
         ",\"simActivity\":" + String(s.simActivityS) + ",\"tx\":" + String(MIXER_TX_PIN) +
         ",\"rx\":" + String(MIXER_RX_PIN) + "}";
}

String namesJson() {
  std::lock_guard<std::mutex> lk(mtx);
  String j = "{\"v\":" + String(s_namesVer) + ",\"in\":[";
  for (int i = 0; i < IN; i++) { if (i) j += ','; j += "\"" + esc(s_inName[i]) + "\""; }
  j += "],\"aux\":[";
  for (int a = 0; a < AX; a++) { if (a) j += ','; j += "\"" + esc(s_auxName[a]) + "\""; }
  j += "],\"shown\":[";
  for (int i = 0; i < S.shownCount; i++) { if (i) j += ','; j += String(S.shown[i]); }
  j += "],\"scene\":" + String(s_scene) + ",\"sceneName\":\"" + esc(s_sceneName.c_str()) + "\"}";
  return j;
}

String auxJson(int aux) {
  if (aux < 1 || aux > MAIN) return "null";
  std::lock_guard<std::mutex> lk(mtx);
  String j = "{\"a\":" + String(aux) + ",\"v\":" + String(s_auxVer[aux]) + ",\"m\":" + lvJson(s_master[aux - 1]) +
             ",\"mu\":" + String((int)s_mute[aux - 1]) + ",\"s\":[";
  for (int i = 0; i < S.shownCount; i++) { if (i) j += ','; j += lvJson(s_send[S.shown[i] - 1][aux - 1]); }
  j += ']';
  if (aux == MAIN) {
    j += ",\"cm\":[";
    for (int i = 0; i < S.shownCount; i++) { if (i) j += ','; j += String((int)s_chMute[S.shown[i] - 1]); }
    j += ']';
  }
  return j + "}";
}

uint32_t logSeq() { std::lock_guard<std::mutex> lk(mtx); return s_logSeq; }

String logJson(uint32_t since, bool withPolls, uint32_t &lastOut) {
  std::lock_guard<std::mutex> lk(mtx);
  lastOut = since;
  uint32_t from = since + 1;
  if (s_logSeq >= LOG_N && from < s_logSeq - LOG_N + 1) from = s_logSeq - LOG_N + 1;
  // At most 30 lines a message (a page that just opened gets the rest over the next
  // passes), so catching up never needs one big block of memory.
  String j = "[";
  j.reserve(30 * 90);
  bool first = true;
  int n = 0;
  for (uint32_t q = from; q <= s_logSeq && n < 30; q++) {
    lastOut = q;                              // read up to here (sent, polls left out, or cleared)
    const LogE &e = s_log[(q - 1) % LOG_N];
    if (e.seq != q) continue;                 // cleared
    if (e.poll && !withPolls) continue;
    if (!first) j += ',';
    first = false; n++;
    j += "[" + String(e.seq) + "," + String(e.ms) + "," + String(e.dir) + "," + String(e.poll) + "," +
         String(e.rtt) + ",\"" + esc(e.text) + "\"]";
  }
  return j + "]";
}

// One log line as text (for the download), the entry after "seq"; false when none left.
// Written a line at a time into the response, so the whole log is never in memory twice.
bool logLine(uint32_t &seq, char *out, size_t cap) {
  static const char *const DIR[] = { "->", "<-", "--", "!!" };
  std::lock_guard<std::mutex> lk(mtx);
  uint32_t q = seq + 1;
  if (s_logSeq >= LOG_N && q < s_logSeq - LOG_N + 1) q = s_logSeq - LOG_N + 1;
  for (; q <= s_logSeq; q++) {
    const LogE &e = s_log[(q - 1) % LOG_N];
    if (e.seq != q) continue;
    int n = snprintf(out, cap, "%9.3f %s %s", e.ms / 1000.0, DIR[e.dir & 3], e.text);
    if (e.dir == 1 && e.rtt && n > 0 && (size_t)n < cap) n += snprintf(out + n, cap - n, "  (%u ms)", e.rtt);
    if (n > 0 && (size_t)n + 1 < cap) { out[n] = '\n'; out[n + 1] = 0; }
    seq = q;
    return true;
  }
  seq = s_logSeq;
  return false;
}

// The whole log as one text (tests); the web download goes a line at a time instead.
String logText() {
  String o; char line[128]; uint32_t seq = 0;
  while (logLine(seq, line, sizeof line)) o += line;
  return o;
}

}  // namespace mixer
