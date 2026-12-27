// ESP32-M400-Interface — musician accounts
// SPDX-License-Identifier: GPL-3.0-or-later
#include "users.h"
#include "src/webui/auth.h"
#include "mixer.h"
#include <Preferences.h>
#include <mutex>
#include <time.h>

namespace users {

static_assert(MIX_CH == mixer::MAX_SHOWN, "saved mix holds one mix page");

enum : uint8_t { F_USED = 1, F_ENABLED = 2, F_MUST_CHANGE = 4, F_TIP_OFF = 8, F_MAIN = 16 };   // TIP_OFF: home-screen banner dismissed; MAIN: may open the main mix
static constexpr uint32_t MAIN_BIT = 1UL << (mixer::MAIN - 1);   // in the mix masks below

struct SavedMix {
  uint32_t at;              // unix time (0 = clock wasn't set)
  int16_t  master;
  uint8_t  aux;             // saved from (0 = nothing saved)
  uint8_t  n;
  uint8_t  ch[MIX_CH];
  int16_t  lvl[MIX_CH];
};

struct User {
  uint8_t  version;         // record layout, for later changes
  uint8_t  flags;
  uint16_t gen;
  uint16_t auxes;
  char     name[17];
  char     hash[98];        // "salt$hash" (32 + 1 + 64 hex)
  SavedMix mix;
};

static constexpr uint8_t RECORD_VERSION = 1;

static Preferences prefs;
static std::mutex  mtx;
static User        s_u[MAX];

static void logf(const char *fmt, ...) {
  char buf[160];
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
  Serial.printf("[%7.1fs] users: %s\r\n", millis() / 1000.0, buf);
}

static volatile uint32_t s_ver = 1;

static String key(int slot) { return "u" + String(slot); }
static void save(int slot) { prefs.putBytes(key(slot).c_str(), &s_u[slot], sizeof(User)); s_ver++; }   // mtx held
uint32_t version() { return s_ver; }
static bool inUse(int slot) { return slot >= 0 && slot < MAX && (s_u[slot].flags & F_USED); }  // mtx held

static String esc(const char *s) {
  String o;
  for (; *s; s++) {
    if (*s == '"' || *s == '\\') { o += '\\'; o += *s; }
    else if ((uint8_t)*s < 0x20) o += ' ';
    else o += *s;
  }
  return o;
}

static uint32_t nowUnix() {
  time_t t = time(nullptr);
  return t > 1700000000 ? (uint32_t)t : 0;
}

static String lower(String s) { s.toLowerCase(); return s; }

static int findLocked(const String &name) {
  String n = lower(name); n.trim();
  for (int i = 0; i < MAX; i++) if (inUse(i) && lower(s_u[i].name) == n) return i;
  return -1;
}

void begin() {
  prefs.begin("users", false);
  int n = 0;
  std::lock_guard<std::mutex> lk(mtx);
  for (int i = 0; i < MAX; i++) {
    if (prefs.getBytes(key(i).c_str(), &s_u[i], sizeof(User)) != sizeof(User) || s_u[i].version != RECORD_VERSION)
      memset(&s_u[i], 0, sizeof(User));
    s_u[i].name[16] = 0; s_u[i].hash[97] = 0;
    if (s_u[i].flags & F_USED) n++;
  }
  logf("%d musician(s)", n);
}

// ---- rules ----------------------------------------------------------------------

String checkName(const String &name) {
  String n = name; n.trim();
  if (n.isEmpty() || n.length() > 16) return "Names are 1-16 characters.";
  for (size_t i = 0; i < n.length(); i++) {
    char c = n[i];
    if (!isalnum((unsigned char)c) && c != ' ' && c != '.' && c != '-')
      return "Names can use letters, numbers, spaces, dots and dashes.";
  }
  if (lower(n) == "admin") return "\"Admin\" is taken by the admin sign-in.";
  return String();
}

String checkPassword(const String &pw, const String &name) {
  if (pw.length() < 4) return "Use at least 4 characters.";
  if (pw.length() > 32) return "Use 32 characters or fewer.";
  for (size_t i = 0; i < pw.length(); i++)
    if (!isalnum((unsigned char)pw[i])) return "Use only letters and numbers.";
  if (lower(pw) == lower(name)) return "Pick something other than your name.";
  return String();
}

// ---- sign-in --------------------------------------------------------------------

int find(const String &name) { std::lock_guard<std::mutex> lk(mtx); return findLocked(name); }

String check(const String &name, const String &pw, int &slotOut) {
  String hash;
  int slot;
  {
    std::lock_guard<std::mutex> lk(mtx);
    slot = findLocked(name);
    if (slot < 0) return "Wrong name or password.";
    if (!(s_u[slot].flags & F_ENABLED)) return "This sign-in is turned off. Ask the sound desk.";
    hash = s_u[slot].hash;
  }
  if (!auth::hashMatches(pw, hash)) return "Wrong name or password.";
  slotOut = slot;
  return String();
}

bool valid(int slot, uint16_t gen) {
  std::lock_guard<std::mutex> lk(mtx);
  return inUse(slot) && (s_u[slot].flags & F_ENABLED) && s_u[slot].gen == gen;
}
uint16_t generation(int slot) { std::lock_guard<std::mutex> lk(mtx); return inUse(slot) ? s_u[slot].gen : 0; }

// ---- own page -------------------------------------------------------------------

String name(int slot)     { std::lock_guard<std::mutex> lk(mtx); return inUse(slot) ? String(s_u[slot].name) : String(); }
bool mustChange(int slot) { std::lock_guard<std::mutex> lk(mtx); return inUse(slot) && (s_u[slot].flags & F_MUST_CHANGE); }
static uint32_t maskOf(const User &u) { return u.auxes | (u.flags & F_MAIN ? MAIN_BIT : 0); }
static void setMask(User &u, uint32_t m) {
  u.auxes = (uint16_t)m;
  if (m & MAIN_BIT) u.flags |= F_MAIN; else u.flags &= ~F_MAIN;
}
uint32_t auxMask(int slot){ std::lock_guard<std::mutex> lk(mtx); return inUse(slot) ? maskOf(s_u[slot]) : 0; }

bool allowed(int slot, int aux) {
  std::lock_guard<std::mutex> lk(mtx);
  return inUse(slot) && aux >= 1 && aux <= mixer::MAIN && (s_u[slot].flags & F_ENABLED) &&
         !(s_u[slot].flags & F_MUST_CHANGE) && (maskOf(s_u[slot]) >> (aux - 1) & 1);
}

String changePassword(int slot, const String &current, const String &next) {
  String nm, hash; bool must;
  {
    std::lock_guard<std::mutex> lk(mtx);
    if (!inUse(slot)) return "Not signed in.";
    nm = s_u[slot].name; hash = s_u[slot].hash; must = s_u[slot].flags & F_MUST_CHANGE;
  }
  if (!must && !auth::hashMatches(current, hash)) return "Your current password is wrong.";
  String e = checkPassword(next, nm);
  if (e.length()) return e;
  String h = auth::makeHash(next);
  std::lock_guard<std::mutex> lk(mtx);
  if (!inUse(slot)) return "Not signed in.";
  strlcpy(s_u[slot].hash, h.c_str(), sizeof(s_u[slot].hash));
  s_u[slot].flags &= ~F_MUST_CHANGE;
  save(slot);
  logf("%s changed their password", s_u[slot].name);
  return String();
}

String saveMix(int slot, int aux) {
  if (aux == mixer::MAIN) return "The main mix isn't saved: Save and Recall are for monitor mixes.";
  if (!allowed(slot, aux)) return "That mix isn't one of yours.";
  const mixer::Settings st = mixer::settings();
  SavedMix m{};
  m.at = nowUnix(); m.aux = aux; m.n = st.shownCount;
  m.master = mixer::auxMaster(aux);
  if (m.master == mixer::LEVEL_UNKNOWN) return "Still reading this mix from the mixer. Try again in a moment.";
  for (int i = 0; i < st.shownCount; i++) {
    m.ch[i] = st.shown[i];
    m.lvl[i] = mixer::send(st.shown[i], aux);
    if (m.lvl[i] == mixer::LEVEL_UNKNOWN) return "Still reading this mix from the mixer. Try again in a moment.";
  }
  std::lock_guard<std::mutex> lk(mtx);
  if (!inUse(slot)) return "Not signed in.";
  s_u[slot].mix = m;
  save(slot);
  logf("%s saved their mix from AUX %d", s_u[slot].name, aux);
  return String();
}

String recallMix(int slot, int aux) {
  if (aux == mixer::MAIN) return "Saved mixes can't be put on the main mix.";
  if (!allowed(slot, aux)) return "That mix isn't one of yours.";
  SavedMix m;
  {
    std::lock_guard<std::mutex> lk(mtx);
    m = s_u[slot].mix;
    if (!m.aux) return "Nothing saved yet. Press Save first.";
    logf("%s recalled their mix onto AUX %d", s_u[slot].name, aux);
  }
  // All of it or nothing: with too little room in the queue some changes would be dropped.
  if (mixer::queueRoom() < m.n + 1) return "The mixer is busy: try Recall again in a moment.";
  for (int i = 0; i < m.n && i < MIX_CH; i++) mixer::setSend(m.ch[i], aux, m.lvl[i]);
  mixer::setAuxMaster(aux, m.master);
  return String();
}

static String auxList(uint32_t mask) {   // main mix last, as mixer::MAIN
  String j = "[";
  for (int a = 1; a <= mixer::MAIN; a++)
    if (mask >> (a - 1) & 1) { if (j.length() > 1) j += ","; j += String(a); }
  return j + "]";
}

static String mixJson(const SavedMix &m) {   // mtx held
  if (!m.aux) return "null";
  String j = "{\"at\":" + String(m.at) + ",\"aux\":" + String(m.aux) + ",\"m\":\"" + mixer::levelText(m.master) + "\",\"s\":[";
  for (int i = 0; i < m.n && i < MIX_CH; i++) {
    if (i) j += ",";
    j += "[" + String(m.ch[i]) + ",\"" + mixer::levelText(m.lvl[i]) + "\"]";
  }
  return j + "]}";
}

void hideTip(int slot) {
  std::lock_guard<std::mutex> lk(mtx);
  if (!inUse(slot) || (s_u[slot].flags & F_TIP_OFF)) return;
  s_u[slot].flags |= F_TIP_OFF; save(slot);
}

String meJson(int slot) {
  std::lock_guard<std::mutex> lk(mtx);
  if (!inUse(slot)) return "{}";
  const User &u = s_u[slot];
  return "{\"name\":\"" + esc(u.name) + "\",\"mustChange\":" + String(u.flags & F_MUST_CHANGE ? "true" : "false") +
         ",\"auxes\":" + auxList(maskOf(u)) + ",\"saved\":" + mixJson(u.mix) +
         ",\"tipOff\":" + String(u.flags & F_TIP_OFF ? "true" : "false") + "}";
}

// ---- admin ----------------------------------------------------------------------

String add(const String &nameIn, uint32_t auxes, int &slotOut) {
  String n = nameIn; n.trim();
  String e = checkName(n);
  if (e.length()) return e;
  String h = auth::makeHash(n);                 // default password = the name
  std::lock_guard<std::mutex> lk(mtx);
  if (findLocked(n) >= 0) return "There's already a musician called " + n + ".";
  int slot = -1;
  for (int i = 0; i < MAX; i++) if (!inUse(i)) { slot = i; break; }
  if (slot < 0) return "All " + String(MAX) + " musician places are used. Delete one first.";
  const uint16_t gen = s_u[slot].gen + 1;       // never reuse an old generation in this slot
  memset(&s_u[slot], 0, sizeof(User));
  s_u[slot].version = RECORD_VERSION;
  s_u[slot].flags = F_USED | F_ENABLED | F_MUST_CHANGE;
  s_u[slot].gen = gen;
  setMask(s_u[slot], auxes);
  strlcpy(s_u[slot].name, n.c_str(), sizeof(s_u[slot].name));
  strlcpy(s_u[slot].hash, h.c_str(), sizeof(s_u[slot].hash));
  save(slot);
  slotOut = slot;
  logf("added %s (slot %d)", s_u[slot].name, slot);
  return String();
}

String update(int slot, const String &nameIn, bool enabled, uint32_t auxes) {
  String n = nameIn; n.trim();
  String e = checkName(n);
  if (e.length()) return e;
  std::lock_guard<std::mutex> lk(mtx);
  if (!inUse(slot)) return "That musician doesn't exist any more.";
  int other = findLocked(n);
  if (other >= 0 && other != slot) return "There's already a musician called " + n + ".";
  User &u = s_u[slot];
  const bool renamed = strcmp(u.name, n.c_str()) != 0, wasOn = u.flags & F_ENABLED;
  strlcpy(u.name, n.c_str(), sizeof(u.name));
  setMask(u, auxes);
  if (enabled) u.flags |= F_ENABLED; else u.flags &= ~F_ENABLED;
  if (renamed || (wasOn && !enabled)) u.gen++;  // signs them out
  save(slot);
  logf("updated %s%s", u.name, enabled ? "" : " (turned off)");
  return String();
}

String resetPassword(int slot) {
  String n = name(slot);
  if (n.isEmpty()) return "That musician doesn't exist any more.";
  String h = auth::makeHash(n);
  std::lock_guard<std::mutex> lk(mtx);
  if (!inUse(slot)) return "That musician doesn't exist any more.";
  strlcpy(s_u[slot].hash, h.c_str(), sizeof(s_u[slot].hash));
  s_u[slot].flags |= F_MUST_CHANGE;
  s_u[slot].gen++;
  save(slot);
  logf("reset %s's password", s_u[slot].name);
  return String();
}

String remove(int slot) {
  std::lock_guard<std::mutex> lk(mtx);
  if (!inUse(slot)) return "That musician doesn't exist any more.";
  logf("deleted %s", s_u[slot].name);
  const uint16_t gen = s_u[slot].gen + 1;
  memset(&s_u[slot], 0, sizeof(User));
  s_u[slot].gen = gen;
  prefs.remove(key(slot).c_str());
  s_ver++;
  return String();
}

void removeAll() {
  std::lock_guard<std::mutex> lk(mtx);
  for (int i = 0; i < MAX; i++) {
    if (!(s_u[i].flags & F_USED)) continue;
    const uint16_t gen = s_u[i].gen + 1;
    memset(&s_u[i], 0, sizeof(User));
    s_u[i].gen = gen;
    prefs.remove(key(i).c_str());
  }
  s_ver++;
  logf("all musicians deleted");
}

static String entryJson(int i, bool withHashes) {   // mtx held
  const User &u = s_u[i];
  String j = "{\"id\":" + String(i) + ",\"name\":\"" + esc(u.name) + "\",\"on\":" + String(u.flags & F_ENABLED ? "true" : "false") +
             ",\"must\":" + String(u.flags & F_MUST_CHANGE ? "true" : "false") + ",\"aux\":" + auxList(maskOf(u)) +
             ",\"mix\":" + mixJson(u.mix);
  if (withHashes) j += ",\"hash\":\"" + String(u.hash) + "\"";
  return j + "}";
}

String listJson(bool withHashes) {
  std::lock_guard<std::mutex> lk(mtx);
  String j = "[";
  for (int i = 0; i < MAX; i++) {
    if (!inUse(i)) continue;
    if (j.length() > 1) j += ",";
    j += entryJson(i, withHashes);
  }
  return j + "]";
}

bool listEntry(int slot, bool withHashes, String &out) {
  std::lock_guard<std::mutex> lk(mtx);
  if (slot < 0 || slot >= MAX || !inUse(slot)) return false;
  bool first = true;
  for (int i = 0; i < slot; i++) if (inUse(i)) { first = false; break; }
  out = (first ? "" : ",") + entryJson(slot, withHashes);
  return true;
}

String namesJson() {
  std::lock_guard<std::mutex> lk(mtx);
  // Sorted by name for the sign-in list.
  int order[MAX], n = 0;
  for (int i = 0; i < MAX; i++) if (inUse(i) && (s_u[i].flags & F_ENABLED)) order[n++] = i;
  for (int a = 1; a < n; a++)
    for (int b = a; b > 0 && strcasecmp(s_u[order[b]].name, s_u[order[b - 1]].name) < 0; b--) std::swap(order[b], order[b - 1]);
  String j = "[";
  for (int k = 0; k < n; k++) { if (k) j += ","; j += "\"" + esc(s_u[order[k]].name) + "\""; }
  return j + "]";
}

static bool parseLvl(const String &t, int16_t &out) {
  if (t.equalsIgnoreCase("INF")) { out = mixer::LEVEL_INF; return true; }
  return mixer::parseLevel(t.c_str(), out);
}

static String parseMix(const String &s, SavedMix &m) {
  memset(&m, 0, sizeof(m));
  if (s.isEmpty()) return String();
  int p1 = s.indexOf(';'), p2 = s.indexOf(';', p1 + 1), p3 = s.indexOf(';', p2 + 1);
  if (p1 < 0 || p2 < 0 || p3 < 0) return "damaged saved mix";
  m.at = (uint32_t)s.substring(0, p1).toInt();
  m.aux = s.substring(p1 + 1, p2).toInt();
  if (m.aux < 1 || m.aux > mixer::AUXES || !parseLvl(s.substring(p2 + 1, p3), m.master)) return "damaged saved mix";
  String rest = s.substring(p3 + 1);
  while (rest.length() && m.n < MIX_CH) {
    int c = rest.indexOf(','); String part = c < 0 ? rest : rest.substring(0, c);
    rest = c < 0 ? String() : rest.substring(c + 1);
    int colon = part.indexOf(':');
    int ch = colon > 0 ? part.substring(0, colon).toInt() : 0;
    int16_t lv;
    if (ch < 1 || ch > mixer::INPUTS || !parseLvl(part.substring(colon + 1), lv)) return "damaged saved mix";
    m.ch[m.n] = ch; m.lvl[m.n] = lv; m.n++;
  }
  return String();
}

String import(const String &nameIn, bool enabled, uint32_t auxes, bool must, const String &hash, const String &mix) {
  String n = nameIn; n.trim();
  String e = checkName(n);
  if (e.length()) return n + ": " + e;
  if (hash.length() && !auth::validHash(hash)) return n + ": damaged password entry";
  SavedMix m;
  e = parseMix(mix, m);
  if (e.length()) return n + ": " + e;
  int slot = -1;
  e = add(n, auxes, slot);
  if (e.length()) return e;
  std::lock_guard<std::mutex> lk(mtx);
  User &u = s_u[slot];
  if (hash.length()) {
    strlcpy(u.hash, hash.c_str(), sizeof(u.hash));
    if (!must) u.flags &= ~F_MUST_CHANGE;
  }
  if (!enabled) u.flags &= ~F_ENABLED;
  u.mix = m;
  save(slot);
  return String();
}

}  // namespace users
