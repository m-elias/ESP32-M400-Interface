// ESP32-M400-Interface — aux mute at M-400 power-up, and unmute times.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "schedule.h"
#include "mixer.h"
#include <Preferences.h>
#include <algorithm>
#include <mutex>
#include <time.h>

namespace schedule {

// Power-up: the M-400 answers again after a silence (see loop()). Shorter than this and
// nothing is looked at: a soundboard restart while the M-400 stays on gets an answer
// within a second or two.
static constexpr uint32_t OFF_FOR_MS = 10000;
// A silence after the M-400 had been answering must be at least this long to count as a
// power cycle (off time plus its start-up); not needed when the soundboard itself just
// started and hasn't heard it yet (both switched on together).
static constexpr int DEFAULT_CYCLE_S = 30;           // silence that counts as a power cycle (setting)
static constexpr int MAX_CYCLE_S = 6 * 3600;        // up to 6 hours (e.g. only after a night off)
static int      s_cycleS = DEFAULT_CYCLE_S;
static constexpr uint32_t MUTE_DELAY_MS = 2000;      // after the first answer, then mute
static constexpr const char *DEFAULT_TZ = "CST6CDT,M3.2.0,M11.1.0";   // Central

static Preferences prefs;                            // "sched"
static uint16_t s_powerUp = 0;                       // auxes muted at power-up
static Unmute   s_times[MAX_TIMES];
static String   s_tz;
static bool     s_wasAnswering = false;
static bool     s_heardIt = false;                   // the M-400 has answered since this soundboard started
static bool     s_quietAfterHeard = false;           // ... and the current silence began after that
static uint32_t s_quietSince = 0;                    // not answering since (millis)
static uint32_t s_silentMs = 0;                      // how long the last silence lasted
// The web server changes the times, zone and power-up list while loop() reads them.
static std::recursive_mutex s_mtx;
static uint32_t s_muteAt = 0;                        // power-up mute due (0 = none)
static String   s_last;                              // the last power-up decision (Settings page)
static int      s_firedKey[MAX_TIMES];               // day number an entry last fired on
static int      s_lastMinute = -1;

static void auxList(uint16_t mask, char *out, size_t n) {
  out[0] = 0;
  for (int a = 1; a <= 16; a++)
    if (mask & (1u << (a - 1))) {
      char b[8]; snprintf(b, sizeof(b), "%s%d", out[0] ? ", " : "", a);
      strlcat(out, b, n);
    }
}

static void muteAll(uint16_t mask, bool muted, const char *why) {
  for (int a = 1; a <= 16; a++) if (mask & (1u << (a - 1))) mixer::setAuxMute(a, muted);
  char list[64]; auxList(mask, list, sizeof(list));
  char line[120]; snprintf(line, sizeof(line), "schedule: %s AUX %s (%s)", muted ? "muted" : "unmuted", list, why);
  mixer::note(line);
}

static bool clockSet(struct tm &t) {
  // Our zone, every time: anything else that starts the clock (configTime) resets it to UTC.
  const char *cur = getenv("TZ");
  if (!cur || s_tz != cur) { setenv("TZ", s_tz.c_str(), 1); tzset(); }
  time_t now = time(nullptr);
  if (now < 1700000000) return false;                // not set from the internet yet
  localtime_r(&now, &t);
  return true;
}

void begin() {
  prefs.begin("sched", false);
  s_powerUp = prefs.getUShort("pu", 0);
  memset(s_times, 0, sizeof(s_times));
  prefs.getBytes("times", s_times, sizeof(s_times));
  s_tz = prefs.getString("tz", DEFAULT_TZ);
  s_last = prefs.getString("last", "");
  s_cycleS = prefs.getInt("pcs", DEFAULT_CYCLE_S);
  if (s_cycleS < 5 || s_cycleS > MAX_CYCLE_S) s_cycleS = DEFAULT_CYCLE_S;
  for (int &k : s_firedKey) k = -1;
  configTzTime(s_tz.c_str(), "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  s_quietSince = millis();
}

void loop() {
  std::lock_guard<std::recursive_mutex> lk(s_mtx);
  const uint32_t now = millis();

  // ---- power-up mute ----
  // The M-400 tells nothing over the cable about having just started: it keeps its scene,
  // faders and names through a power cycle. So the silence decides: answering again after
  // at least 30 s without an answer is a power-up (off time plus its own start-up); a
  // shorter gap is a bumped cable or a busy spell, and nothing is muted mid-service.
  // A silence that began when this soundboard started (it never heard the M-400) only
  // has to be 10 s: both switched on together.
  const bool ans = mixer::answering();
  if (!ans) {
    if (s_wasAnswering) { s_quietSince = now; s_quietAfterHeard = s_heardIt; }
    s_muteAt = 0;
  } else if (!s_wasAnswering && now - s_quietSince >= std::min<uint32_t>(OFF_FOR_MS, s_cycleS * 1000u)) {
    s_muteAt = (now + MUTE_DELAY_MS) | 1;   // a moment for the link to settle
    s_silentMs = now - s_quietSince;
  }
  if (ans) s_heardIt = true;
  s_wasAnswering = ans;
  if (s_muteAt && (int32_t)(now - s_muteAt) >= 0) {
    s_muteAt = 0;
    const bool powerUp = !s_quietAfterHeard || s_silentMs >= s_cycleS * 1000u;
    const unsigned secs = (unsigned)(s_silentMs / 1000);
    char what[96];
    if (!powerUp) snprintf(what, sizeof(what), "answered again after %u s, too short for a power-up: nothing muted", secs);
    else if (!s_powerUp) snprintf(what, sizeof(what), "powered up after %u s off: nothing set to mute", secs);
    else {
      char list[64]; auxList(s_powerUp, list, sizeof(list));
      snprintf(what, sizeof(what), "powered up after %u s off: muted AUX %s", secs, list);
      for (int a = 1; a <= 16; a++) if (s_powerUp & (1u << (a - 1))) mixer::setAuxMute(a, true);
    }
    char line[120]; snprintf(line, sizeof(line), "schedule: the M-400 %s", what);
    mixer::note(line);
    // Kept for the Settings page (through restarts): when, and what was decided.
    struct tm lt; char when[24] = "";
    if (clockSet(lt)) strftime(when, sizeof(when), "%a %b %d %H:%M", &lt);
    s_last = String(when[0] ? when : "") + (when[0] ? ": " : "") + "the M-400 " + what;
    prefs.putString("last", s_last);
  }

  // ---- unmute times (checked once a minute) ----
  struct tm t;
  if (!clockSet(t)) return;
  const int minute = t.tm_hour * 60 + t.tm_min;
  if (minute == s_lastMinute) return;
  s_lastMinute = minute;
  const int dayKey = t.tm_year * 400 + t.tm_yday;
  for (int i = 0; i < MAX_TIMES; i++) {
    const Unmute &u = s_times[i];
    if (!u.days || !u.auxes || !(u.days & (1 << t.tm_wday)) || u.minute != minute) continue;
    if (s_firedKey[i] == dayKey) continue;
    s_firedKey[i] = dayKey;
    if (!ans) { mixer::note("schedule: unmute time, but the M-400 isn't answering"); continue; }
    char why[24]; snprintf(why, sizeof(why), "set time %02d:%02d", minute / 60, minute % 60);
    muteAll(u.auxes, false, why);
  }
}

String json() {
  std::lock_guard<std::recursive_mutex> lk(s_mtx);
  String last = s_last; last.replace("\\", "/"); last.replace("\"", "'");
  String j = "{\"powerUp\":" + String(s_powerUp) + ",\"cycle\":" + String(s_cycleS) + ",\"last\":\"" + last + "\",\"tz\":\"" + s_tz + "\",\"times\":[";
  bool first = true;
  for (const Unmute &u : s_times) {
    if (!u.days) continue;
    if (!first) j += ',';
    first = false;
    j += "{\"days\":" + String(u.days) + ",\"minute\":" + String(u.minute) + ",\"auxes\":" + String(u.auxes) + "}";
  }
  struct tm t;
  if (clockSet(t)) {
    char b[48]; strftime(b, sizeof(b), "%a %Y-%m-%d %H:%M (UTC%z)", &t);
    j += "],\"clock\":\"" + String(b) + "\"}";
  } else {
    j += "],\"clock\":null}";
  }
  return j;
}

String setPowerCycleSecs(long secs) {
  if (secs < 5 || secs > MAX_CYCLE_S) return "Power cycle: 5 seconds to 6 hours (21600 s).";
  std::lock_guard<std::recursive_mutex> lk(s_mtx);
  s_cycleS = (int)secs;
  prefs.putInt("pcs", s_cycleS);
  return "";
}

String setPowerUpMutes(uint16_t auxes) {
  std::lock_guard<std::recursive_mutex> lk(s_mtx);
  s_powerUp = auxes;
  prefs.putUShort("pu", auxes);
  return "";
}

String setTimes(const String &list) {
  Unmute t[MAX_TIMES];
  memset(t, 0, sizeof(t));
  int n = 0, start = 0;
  while (start < (int)list.length()) {
    int end = list.indexOf(';', start);
    if (end < 0) end = list.length();
    const String item = list.substring(start, end);
    start = end + 1;
    if (!item.length()) continue;
    if (n >= MAX_TIMES) return "At most " + String(MAX_TIMES) + " unmute times.";
    int c1 = item.indexOf(','), c2 = item.indexOf(',', c1 + 1);
    if (c1 < 0 || c2 < 0) return "Unmute times: bad format.";
    const long days = item.substring(0, c1).toInt(), minute = item.substring(c1 + 1, c2).toInt(),
               auxes = item.substring(c2 + 1).toInt();
    if (days < 1 || days > 127) return "Each unmute time needs at least one day.";
    if (minute < 0 || minute > 1439) return "Unmute times: the time isn't valid.";
    if (auxes < 1 || auxes > 0xFFFF) return "Each unmute time needs at least one aux.";
    t[n++] = { (uint8_t)days, (uint16_t)minute, (uint16_t)auxes };
  }
  std::lock_guard<std::recursive_mutex> lk(s_mtx);
  // A time that is unchanged keeps "already fired today" (it may have moved in the list),
  // so saving never fires it twice; a new or changed time can still fire this minute.
  int fired[MAX_TIMES];
  for (int i = 0; i < MAX_TIMES; i++) {
    fired[i] = -1;
    for (int j = 0; j < MAX_TIMES; j++)
      if (s_times[j].days && s_times[j].days == t[i].days && s_times[j].minute == t[i].minute &&
          s_times[j].auxes == t[i].auxes) { fired[i] = s_firedKey[j]; break; }
  }
  memcpy(s_times, t, sizeof(s_times));
  memcpy(s_firedKey, fired, sizeof(s_firedKey));
  prefs.putBytes("times", s_times, sizeof(s_times));
  s_lastMinute = -1;            // check this minute again: a time saved for right now still fires
  return "";
}

String setZone(const String &tz) {
  if (!tz.length() || tz.length() > 60) return "Pick a time zone.";
  std::lock_guard<std::recursive_mutex> lk(s_mtx);
  s_tz = tz;
  prefs.putString("tz", tz);
  setenv("TZ", tz.c_str(), 1);
  tzset();
  return "";
}

}  // namespace schedule
