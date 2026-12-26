// ESP32-M400-Interface — link to the Roland M-400 over RS-232C
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One command at a time: send, wait for "ack" / the reply / "ERR", then the
// next. User changes go first (only the newest value per fader is kept while
// the line is busy); otherwise the device polls the AUX mixes someone has
// open, because the M-400 sends nothing when its own controls are moved.
//
// Levels are kept in tenths of a dB (-800 .. 100); LEVEL_INF is -inf.
// Channels and auxes are numbered from 1.
#pragma once
#include <Arduino.h>

namespace mixer {

constexpr int     INPUTS    = 48;
constexpr int     AUXES     = 16;
constexpr int     MAIN      = AUXES + 1; // the main (FOH) mix: channel faders, channel mutes, MAIN L master
constexpr int     MAX_SHOWN = 24;        // input faders on a mix page
constexpr int16_t LEVEL_INF = -32768;
constexpr int16_t LEVEL_MIN = -800;
constexpr int16_t LEVEL_MAX = 100;

void begin();
void loop();                             // call often (non-blocking)

// ---- settings (saved) ------------------------------------------------------
struct Settings {
  bool     simulated;    // built-in pretend M-400 instead of the serial port
  uint32_t baud;         // must match the M-400 (it starts at 115200)
  uint16_t timeoutMs;    // wait for a reply this long, then retry once
  uint16_t pollGapMs;    // pause between poll commands (0 = back to back)
  uint8_t  shown[MAX_SHOWN];   // input channels on the mix pages, in order
  uint8_t  shownCount;
  // simulator
  uint16_t simLatencyMs; // reply delay on top of the serial time
  uint8_t  simDropPct;   // % of commands it never answers
  uint8_t  simBusyPct;   // % of commands answered ERR:2 (busy)
  uint16_t simActivityS; // "someone at the console" moves a fader every N s (0 = off)
};
Settings settings();
// Each returns "" or an error message.
String setLink(bool simulated, uint32_t baud, uint16_t timeoutMs, uint16_t pollGapMs);
String setShown(const String &list);     // "1-8,11-18" or "1,2,3"
String setSim(uint16_t latencyMs, uint8_t dropPct, uint8_t busyPct, uint16_t activityS);
String shownText();                      // the list in short form, e.g. "1-8,11-18"

// ---- the mixer's state, as last read ---------------------------------------
// "aux" here and below is a mix number: 1-16 an aux, MAIN the main mix (where a "send"
// is the channel's own fader and the master is MAIN L, stereo-linked with R).
int16_t send(int in, int aux);           // LEVEL_INF, a level, or LEVEL_UNKNOWN
int16_t auxMaster(int aux);
constexpr int16_t LEVEL_UNKNOWN = -32767; // not read yet
String  inputName(int in);               // trimmed; "" if not read yet
String  auxName(int aux);
int     queueRoom();                     // changes that still fit in the queue
int     channelMute(int in);             // -1 not read, 0 on, 1 muted (the channel itself: main mix)
uint32_t auxVersion(int aux);            // changes whenever that aux's levels change
uint32_t namesVersion();

// ---- changes from the web pages --------------------------------------------
void setSend(int in, int aux, int16_t level);
void setAuxMaster(int aux, int16_t level);
void setAuxMute(int aux, bool muted);     // the aux master's mute (MUC)
void setChannelMute(int in, bool muted);  // a channel's own mute (main mix page)
bool answering();                         // the M-400 (or the simulator) is answering now
int scene();                              // scene recalled: -2 not read yet, -1 none since power-up
void note(const char *text, bool serial = true);   // a line in the Diagnostics log (and serial)
// A page showing an aux: polled while at least one viewer has it open.
void watch(int viewer, int aux, bool sends = true);   // aux 0 = none; sends false = master and mute only
void unwatch(int viewer);
void refreshNames();                     // read every name again

// ---- testing ---------------------------------------------------------------
// Queue a raw command body without STX/';', e.g. "AXQ:I1,AX3". Returns "" or an error.
String sendRaw(const String &body);
String pingStart(int count);             // VRQ round-trip test
String pingJson();
String sweepStart(int aux);              // time a full read of one aux
void   clearStats();
void   clearLog();
void   setLogPolls(bool on);                // keep routine polls in the log (a page shows them)

String statusJson();                     // link state, counters, timing
String stateJson();                       // just sim and state (pages of musicians, the dial)
String settingsJson();
String namesJson();                      // {"in":[...],"aux":[...],"shown":[...]}
String auxJson(int aux);                 // {"a":n,"m":lvl,"mu":-1|0|1,"s":[lvl per shown input]}
                                         // main mix also "cm":[-1|0|1 per shown input]
// Traffic log entries after `since` (sequence number), oldest first.
String logJson(uint32_t since, bool withPolls, uint32_t &lastOut);
uint32_t logSeq();
bool logLine(uint32_t &seq, char *out, size_t cap);   // next log line after seq (download)
String logText();                         // whole log as one text (tests)

// "-6.5", "10.0", "INF" (as the M-400 writes it) and back.
String  levelText(int16_t level);
bool    parseLevel(const char *s, int16_t &out);

}  // namespace mixer
