// ESP32-M400-Interface — aux mute at M-400 power-up, and unmute times.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "schedule.h"
#include "mixer.h"
#include <Preferences.h>
#include <mutex>
#include <time.h>

namespace schedule {

// The M-400 counts as just powered up when it starts answering after not answering
// (and reports no scene recalled; see loop())
// for this long (counted from the soundboard's own start too). A soundboard restart
// while the M-400 is already on gets an answer within a second or two, so it doesn't
// mute anything; both powering up together does.
static constexpr uint32_t OFF_FOR_MS = 10000;
// With no scene recalled the scene can't tell a power-up from a dropout (a bumped cable),
// so then the M-400 must have been silent at least this long, since it last answered: a
// power cycle is off-time plus its start-up. (Not needed when the soundboard itself just
// started and hasn't heard it yet: both powering up together.)
static constexpr uint32_t NO_SCENE_OFF_MS = 30000;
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
static uint32_t s_muteDeadline = 0;                  // ... decide by then even if the scene isn't read
static constexpr uint32_t SCENE_WAIT_MS = 30000;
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
  for (int &k : s_firedKey) k = -1;
  configTzTime(s_tz.c_str(), "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  s_quietSince = millis();
}

void loop() {
  std::lock_guard<std::recursive_mutex> lk(s_mtx);
  const uint32_t now = millis();

  // ---- power-up mute ----
  const bool ans = mixer::answering();
  if (!ans) {
    if (s_wasAnswering) { s_quietSince = now; s_quietAfterHeard = s_heardIt; }
    s_muteAt = 0;
  } else if (!s_wasAnswering && now - s_quietSince >= OFF_FOR_MS && s_powerUp) {
    s_muteAt = (now + MUTE_DELAY_MS) | 1;
    s_muteDeadline = now + SCENE_WAIT_MS;
    s_silentMs = now - s_quietSince;
  }
  if (ans) s_heardIt = true;
  s_wasAnswering = ans;
  // Answering again after a silence is a power-up when the M-400 has no scene recalled
  // (a power-up clears it; a bumped cable or a long busy spell doesn't) and, as no scene
  // may be the usual state, the silence was long enough for a power cycle. So the in-ear
  // mixes aren't muted in the middle of a service.
  if (s_muteAt && (int32_t)(now - s_muteAt) >= 0) {
    const int sc = mixer::scene();
    const bool longEnough = !s_quietAfterHeard || s_silentMs >= NO_SCENE_OFF_MS;
    char why[100];
    if (sc >= 0) {
      s_muteAt = 0;
      mixer::note("schedule: the M-400 answered again but has a scene recalled, so it didn't power up: nothing muted");
    } else if (sc == -1 || (int32_t)(now - s_muteDeadline) >= 0) {   // no scene, or still not read
      s_muteAt = 0;
      if (longEnough) muteAll(s_powerUp, true, sc == -1 ? "M-400 powered up" : "M-400 answered again (scene not read)");
      else {
        snprintf(why, sizeof(why), "schedule: the M-400 answered again after %u s, too short for a power-up: nothing muted",
                 (unsigned)(s_silentMs / 1000));
        mixer::note(why);
      }
    }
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
  String j = "{\"powerUp\":" + String(s_powerUp) + ",\"tz\":\"" + s_tz + "\",\"times\":[";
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
