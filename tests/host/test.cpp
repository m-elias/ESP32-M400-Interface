// Host tests for the mixer link (mixer.cpp), the simulated M-400 (sim.cpp)
// and the musician accounts (users.cpp).
#include "Arduino.h"
#include "mixer.h"
#include "users.h"
#include <string>

uint32_t g_now = 1000;
FakeSerial Serial;
FakeUart Serial2;

static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s  ", __FILE__, __LINE__, #c); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void run(uint32_t ms) { for (uint32_t i = 0; i < ms; i++) { g_now++; mixer::loop(); } }
static bool has(const String &s, const char *t) { return s.indexOf(t) >= 0; }

int main() {
  // ---- levels ----
  int16_t l;
  CHECK(mixer::parseLevel("INF", l) && l == mixer::LEVEL_INF, "INF");
  CHECK(mixer::parseLevel("-6.5", l) && l == -65, "-6.5 -> %d", l);
  CHECK(mixer::parseLevel("10.0", l) && l == 100, "10.0");
  CHECK(!mixer::parseLevel("10.1", l), "10.1 out of range");
  CHECK(!mixer::parseLevel("-80.1", l), "-80.1 out of range");
  CHECK(mixer::levelText(-5) == "-0.5", "-0.5: %s", mixer::levelText(-5).c_str());
  CHECK(mixer::levelText(0) == "0.0", "0.0");
  CHECK(mixer::levelText(-800) == "-80.0", "-80.0");

  mixer::begin();
  // ---- settings ----
  CHECK(mixer::setShown("1-8,11-18").isEmpty(), "shown");
  CHECK(mixer::shownText() == "1-8,11-18", "shownText %s", mixer::shownText().c_str());
  CHECK(!mixer::setShown("1-30").isEmpty(), "too many");
  CHECK(!mixer::setShown("3,3").isEmpty(), "dup");
  CHECK(mixer::setShown("1-24").isEmpty(), "back to 1-24");
  CHECK(!mixer::setLink(false, 12345, 300, 20).isEmpty(), "bad baud");

  // ---- simulated mixer: names and version arrive by themselves ----
  CHECK(mixer::setLink(true, 115200, 300, 20).isEmpty(), "sim on");
  run(3000);
  String st = mixer::statusJson();
  CHECK(has(st, "\"state\":\"ok\""), "state ok: %s", st.c_str());
  CHECK(has(st, "\"names\":64"), "all names: %s", st.c_str());
  CHECK(has(st, "1.700"), "version");
  CHECK(mixer::inputName(1) == "KICK", "name 1 '%s'", mixer::inputName(1).c_str());
  CHECK(mixer::auxName(1) == "IEM1 L", "aux 1 '%s'", mixer::auxName(1).c_str());

  // ---- polling a watched aux fills in every level ----
  CHECK(mixer::send(1, 3) == mixer::LEVEL_UNKNOWN, "unknown before watching");
  mixer::watch(7, 3);
  run(2000);
  int known = 0;
  for (int i = 1; i <= 24; i++) known += mixer::send(i, 3) != mixer::LEVEL_UNKNOWN;
  CHECK(known == 24, "known %d of 24", known);
  CHECK(mixer::auxMaster(3) == 0, "master 0 dB: %d", mixer::auxMaster(3));

  // ---- a change reaches the mixer and survives the next polls ----
  mixer::setSend(5, 3, -123);
  run(1500);
  CHECK(mixer::send(5, 3) == -123, "send stays -12.3: %d", mixer::send(5, 3));
  mixer::setAuxMaster(3, -45);
  run(1500);
  CHECK(mixer::auxMaster(3) == -45, "master -4.5: %d", mixer::auxMaster(3));
  CHECK(has(mixer::auxJson(3), "\"mu\":0"), "mute read: %s", mixer::auxJson(3).c_str());
  mixer::setAuxMute(3, true);
  run(3000);   // MUC sent, then later polls read it back from the mixer
  CHECK(has(mixer::auxJson(3), "\"mu\":1") && has(mixer::logText(), "MUC:AX3,1"), "mute stays on");
  mixer::setAuxMute(3, false);
  run(3000);
  CHECK(has(mixer::auxJson(3), "\"mu\":0"), "unmuted");

  // ---- the main mix: channel faders, channel mutes and MAIN L ----
  mixer::watch(8, mixer::MAIN);
  run(4000);
  known = 0;
  for (int i = 1; i <= 24; i++) known += mixer::send(i, mixer::MAIN) != mixer::LEVEL_UNKNOWN;
  CHECK(known == 24, "main: %d of 24 channel faders known", known);
  CHECK(mixer::auxMaster(mixer::MAIN) == 0 && mixer::channelMute(5) == 0, "main: MAIN L 0 dB, CH5 on");
  CHECK(has(mixer::auxJson(mixer::MAIN), "\"cm\":[0,"), "main json has channel mutes: %s", mixer::auxJson(mixer::MAIN).c_str());
  CHECK(!has(mixer::auxJson(3), "\"cm\""), "aux json has no channel mutes");
  mixer::setSend(5, mixer::MAIN, -88);
  mixer::setChannelMute(6, true);
  mixer::setAuxMaster(mixer::MAIN, -20);
  run(4000);
  CHECK(has(mixer::logText(), "FDC:I5,-8.8") && has(mixer::logText(), "MUC:I6,1") && has(mixer::logText(), "FDC:MAL,-2.0"),
        "main: FDC / MUC / MAL sent");
  CHECK(mixer::send(5, mixer::MAIN) == -88 && mixer::channelMute(6) == 1 && mixer::auxMaster(mixer::MAIN) == -20,
        "main: values stay after polls (%d, %d, %d)", mixer::send(5, mixer::MAIN), mixer::channelMute(6), mixer::auxMaster(mixer::MAIN));
  CHECK(mixer::send(5, 3) != -88, "main: aux sends untouched");
  mixer::setChannelMute(6, false);
  run(2000);
  mixer::unwatch(8);
  // a wall knob on the main mix: MAIN L and its mute only
  mixer::watch(9, mixer::MAIN, false);
  mixer::setAuxMute(mixer::MAIN, true);
  run(3000);
  CHECK(has(mixer::logText(), "MUC:MAL,1") && has(mixer::auxJson(mixer::MAIN), "\"mu\":1"), "main: MAIN L muted");
  mixer::setAuxMute(mixer::MAIN, false);
  run(3000);
  mixer::unwatch(9);

  // ---- a fast fader drag: only the newest value matters, queue never overflows ----
  for (int k = 0; k < 300; k++) { mixer::setSend(2, 3, -400 + k); g_now++; if (k % 3 == 0) mixer::loop(); }
  run(1500);
  CHECK(mixer::send(2, 3) == -101, "final drag value: %d", mixer::send(2, 3));
  CHECK(!has(mixer::logText(), "queue full"), "no queue overflow");

  // ---- unreliable link: drops and busy replies, values still settle ----
  mixer::clearStats();
  CHECK(mixer::setSim(3, 20, 20, 0).isEmpty(), "sim errors on");
  for (int k = 0; k < 24; k++) { mixer::setSend(k + 1, 3, -10 * k); run(37); }
  run(8000);
  mixer::setSim(3, 0, 0, 0);
  run(4000);
  int good = 0;
  for (int k = 0; k < 24; k++) good += mixer::send(k + 1, 3) == -10 * k;
  st = mixer::statusJson();
  CHECK(good == 24, "after errors, %d of 24 correct; %s", good, st.c_str());
  CHECK(!has(st, "\"tmo\":0,"), "timeouts counted");
  CHECK(!has(st, "\"err2\":0,"), "busy counted");

  // ---- console activity: a change made at the mixer shows up ----
  for (int a = 1; a <= 8; a++) mixer::watch(100 + a, a);   // the auxes the pretend console touches
  run(4000);
  int16_t before[8][24];
  for (int a = 0; a < 8; a++) for (int i = 0; i < 24; i++) before[a][i] = mixer::send(i + 1, a + 1);
  mixer::setSim(3, 0, 0, 1);   // a move every second
  run(10000);
  mixer::setSim(3, 0, 0, 0);
  run(4000);
  int moved = 0;
  for (int a = 0; a < 8; a++) for (int i = 0; i < 24; i++) moved += mixer::send(i + 1, a + 1) != before[a][i];
  CHECK(moved >= 5, "console moves seen: %d", moved);
  for (int a = 1; a <= 8; a++) mixer::unwatch(100 + a);
  mixer::watch(7, 1);

  // ---- scene recall: noticed, and the levels are read again ----
  CHECK(mixer::sendRaw("SCC:002").isEmpty(), "raw SCC");
  run(5000);
  st = mixer::statusJson();
  CHECK(has(st, "\"scene\":2"), "scene 2: %s", st.c_str());
  CHECK(mixer::send(1, 1) == mixer::LEVEL_INF, "scene 2 has the band off: %d", mixer::send(1, 1));
  CHECK(has(mixer::logText(), "recalled"), "logged");

  // ---- tests ----
  CHECK(mixer::pingStart(50).isEmpty(), "ping");
  run(3000);
  String pj = mixer::pingJson();
  CHECK(has(pj, "\"ok\":50") && has(pj, "\"done\":true"), "ping: %s", pj.c_str());
  CHECK(mixer::sweepStart(4).isEmpty(), "sweep");
  run(2000);
  pj = mixer::pingJson();
  CHECK(has(pj, "\"left\":0") && has(pj, "\"aux\":4"), "sweep: %s", pj.c_str());
  CHECK(!mixer::sendRaw("A").isEmpty(), "too short");
  CHECK(mixer::sendRaw("XYZ").isEmpty(), "raw bad command queued");
  run(500);
  CHECK(has(mixer::logText(), "ERR:0"), "ERR:0 for XYZ");

  // ---- M-400 switched off: a few "no reply" lines, then quiet until it answers ----
  CHECK(mixer::setSim(3, 100, 0, 0).isEmpty(), "sim drops everything");
  run(30000);
  {
    const String lt = mixer::logText();
    int n = 0; for (int i = lt.indexOf("no reply"); i >= 0; i = lt.indexOf("no reply", i + 1)) n++;
    CHECK(has(lt, "stopped answering: quiet") && n <= 3, "quiet while off: %d no-reply lines", n);
  }
  mixer::setSim(3, 0, 0, 0);
  run(3000);
  CHECK(has(mixer::logText(), "answering again after 2"), "answering again noted: %s", mixer::logText().c_str() + (mixer::logText().length() > 400 ? mixer::logText().length() - 400 : 0));

  // ---- musicians ----
  CHECK(mixer::setSim(0, 0, 0, 0).isEmpty(), "quiet simulator");
  users::begin();
  int sam = -1, ann = -1, x = -1;
  CHECK(users::add("Sam", 1 << 2, sam).isEmpty() && sam == 0, "add Sam");
  CHECK(users::add(" ann ", (1 << 2) | (1 << 3), ann).isEmpty() && ann == 1, "add Ann (trimmed)");
  CHECK(!users::add("SAM", 0, x).isEmpty(), "duplicate name, any case");
  CHECK(!users::add("admin", 0, x).isEmpty(), "admin is reserved");
  CHECK(!users::add("a/b", 0, x).isEmpty(), "bad character");
  CHECK(!users::add("", 0, x).isEmpty(), "empty name");
  CHECK(users::namesJson() == "[\"ann\",\"Sam\"]", "sorted names %s", users::namesJson().c_str());
  int who = -1;
  CHECK(users::check("sam", "Sam", who).isEmpty() && who == sam, "default password = name");
  CHECK(!users::check("sam", "wrong", who).isEmpty(), "wrong password");
  CHECK(!users::check("nobody", "x", who).isEmpty(), "unknown name");
  CHECK(users::mustChange(sam), "must change at first sign-in");
  CHECK(!users::allowed(sam, 3), "no mixing until the password is changed");
  CHECK(!users::changePassword(sam, "", "abc").isEmpty(), "too short");
  CHECK(!users::changePassword(sam, "", "ab cd").isEmpty(), "letters and numbers only");
  CHECK(!users::changePassword(sam, "", "SAM").isEmpty(), "not the name");
  CHECK(users::changePassword(sam, "", "drum5").isEmpty(), "first change needs no current password");
  CHECK(!users::mustChange(sam) && users::allowed(sam, 3) && !users::allowed(sam, 4), "AUX 3 only");
  CHECK(!users::allowed(sam, mixer::MAIN), "no main mix without the tick");
  CHECK(users::update(sam, "Sam", true, (1 << 2) | (1UL << (mixer::MAIN - 1))).isEmpty() && users::allowed(sam, mixer::MAIN) &&
        users::allowed(sam, 3), "main ticked");
  CHECK(has(users::meJson(sam), "\"auxes\":[3,17]"), "main in their mixes: %s", users::meJson(sam).c_str());
  CHECK(!users::saveMix(sam, mixer::MAIN).isEmpty() && !users::recallMix(sam, mixer::MAIN).isEmpty(), "no save / recall on main");
  CHECK(users::update(sam, "Sam", true, 1 << 2).isEmpty() && !users::allowed(sam, mixer::MAIN), "main taken away");
  CHECK(!users::changePassword(sam, "nope", "drum6").isEmpty(), "later changes need the current one");
  CHECK(users::check("Sam", "drum5", who).isEmpty(), "new password works");

  // Save from AUX 3 (watched, so every level is known), recall onto AUX 4.
  mixer::setSend(2, 3, -77);
  run(500);
  CHECK(!users::saveMix(sam, 4).isEmpty(), "can't save someone else's aux");
  CHECK(users::saveMix(sam, 3).isEmpty(), "save");
  CHECK(has(users::meJson(sam), "\"aux\":3") && has(users::meJson(sam), "[2,\"-7.7\"]"), "saved: %s", users::meJson(sam).c_str());
  CHECK(has(users::meJson(sam), "\"tipOff\":false"), "tip shown at first: %s", users::meJson(sam).c_str());
  users::hideTip(sam);
  CHECK(has(users::meJson(sam), "\"tipOff\":true") && has(users::meJson(sam), "\"aux\":3"), "tip hidden, mix kept: %s", users::meJson(sam).c_str());
  CHECK(users::update(sam, "Sam", true, (1 << 2) | (1 << 3)).isEmpty(), "allow AUX 4 too");
  CHECK(users::recallMix(sam, 4).isEmpty(), "recall onto AUX 4");
  run(1500);
  CHECK(mixer::send(2, 4) == -77, "recalled level on AUX 4: %d", mixer::send(2, 4));
  CHECK(mixer::auxMaster(4) == mixer::auxMaster(3), "recalled master");
  // a full queue: Recall says busy instead of dropping part of the mix
  for (int a = 5; a <= 7; a++) for (int i = 1; i <= 24; i++) mixer::setSend(i, a, -100);   // 72 changes, more than fit
  CHECK(mixer::queueRoom() < 25 && has(users::recallMix(sam, 4), "busy"), "recall refused while the queue is full (room %d)", mixer::queueRoom());
  run(8000);
  CHECK(mixer::queueRoom() >= 60 && users::recallMix(sam, 4).isEmpty(), "recall fine once it has drained (room %d)", mixer::queueRoom());
  run(1500);

  // Admin changes end sign-ins: generation bumps.
  uint16_t g = users::generation(sam);
  CHECK(users::update(sam, "Sam", true, 1 << 2).isEmpty() && users::generation(sam) == g, "aux change keeps the sign-in");
  CHECK(!users::allowed(sam, 4), "AUX 4 taken away");
  CHECK(users::update(sam, "Sammy", true, 1 << 2).isEmpty() && users::generation(sam) != g, "rename signs out");
  g = users::generation(sam);
  CHECK(users::update(sam, "Sammy", false, 1 << 2).isEmpty() && !users::valid(sam, g), "turned off");
  CHECK(!users::check("Sammy", "drum5", who).isEmpty(), "turned-off musician can't sign in");
  CHECK(users::update(sam, "Sammy", true, 1 << 2).isEmpty(), "back on");
  CHECK(users::resetPassword(sam).isEmpty() && users::mustChange(sam) && users::check("Sammy", "Sammy", who).isEmpty(), "reset");

  // Backup and restore.
  String list = users::listJson(true);
  CHECK(has(list, "\"hash\":") && has(list, "\"name\":\"Sammy\""), "list with hashes: %s", list.c_str());
  CHECK(!has(users::listJson(), "\"hash\""), "no hashes without secrets");
  users::removeAll();
  CHECK(users::namesJson() == "[]", "all gone");
  CHECK(users::import("Sam", true, 1 << 2, false, "00000000000000000000000000000000$drum5",
                      "1700000000;3;-3.0;1:INF,2:-7.7").isEmpty(), "import");
  int s2 = users::find("sam");
  CHECK(s2 >= 0 && !users::mustChange(s2) && users::check("Sam", "drum5", who).isEmpty(), "imported password");
  CHECK(has(users::meJson(s2), "[1,\"INF\"]") && has(users::meJson(s2), "\"m\":\"-3.0\""), "imported mix: %s", users::meJson(s2).c_str());
  CHECK(users::import("Kim", true, 0, false, "", "").isEmpty() && users::mustChange(users::find("kim")), "no hash: back to the name");
  CHECK(!users::import("Lee", true, 0, false, "", "garbage").isEmpty(), "damaged mix refused");
  CHECK(users::remove(s2).isEmpty() && users::find("sam") < 0, "delete");

  // ---- serial port: exact bytes, ack handling, Xoff, no reply ----
  mixer::unwatch(7);
  CHECK(mixer::setLink(false, 115200, 300, 20).isEmpty(), "serial");
  run(5);
  Serial2.out.clear();
  // A stand-in mixer on the wire: answers each command after 3 ms
  static std::string nameOnMixer = "TEST  ";
  auto answer = [](uint32_t ms) {
    for (uint32_t k = 0; k < ms; k++) {
      run(1);
      size_t s = Serial2.out.find('\x02'), e = Serial2.out.find(';');
      if (s == std::string::npos || e == std::string::npos) continue;
      std::string body = Serial2.out.substr(s + 1, e - s - 1);
      Serial2.out.erase(0, e + 1);
      run(3);
      if (body.rfind("CNQ:", 0) == 0) Serial2.feed("\x02" "CNS:" + body.substr(4) + ",\"" + nameOnMixer + "\";");
      else if (body == "VRQ") Serial2.feed("\x02VRS:1.000,1.000,1.000;");
      else if (body == "SCQ") Serial2.feed("\x02" "ERR:5;");
      else if (body.size() > 2 && body[2] == 'Q') Serial2.feed("\x02" "ERR:5;");
      else Serial2.feed("\x06");
    }
  };
  mixer::sendRaw("AXC:I1,AX2,-6.5,C");
  answer(4000);
  CHECK(has(mixer::logText(), "-> AXC:I1,AX2,-6.5,C"), "sent AXC");
  st = mixer::statusJson();
  CHECK(has(st, "\"scene\":-1"), "no scene recalled: %s", st.c_str());
  CHECK(has(st, "\"names\":64") && mixer::inputName(5) == "TEST", "names over serial: %s", st.c_str());
  CHECK(has(st, "\"err5\":0"), "no-scene answer not counted as an error");
  answer(50);                           // let anything in flight finish
  Serial2.feed("\x13");                 // Xoff
  run(5);
  Serial2.out.clear();
  mixer::sendRaw("VRQ");
  run(200);
  CHECK(Serial2.out.empty(), "nothing sent during Xoff (%d bytes)", (int)Serial2.out.size());
  Serial2.feed("\x11");                 // Xon
  run(400);
  CHECK(Serial2.out.find("VRQ") != std::string::npos, "sent after Xon");
  mixer::clearStats();
  run(3000);                            // never answered
  st = mixer::statusJson();
  CHECK(has(st, "\"state\":\"noreply\""), "no reply: %s", st.c_str());
  // switched on again (e.g. the soundboard started while the M-400 was off): every name read again
  nameOnMixer = "LATER ";
  answer(5000);
  CHECK(mixer::inputName(5) == "LATER" && mixer::auxName(13) == "LATER", "names read again when it answers: %s", mixer::inputName(5).c_str());

  printf("%d checks, %d failed\n", checks, fails);
  return fails ? 1 : 0;
}
