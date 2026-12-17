// ESP32-M400-Interface — musician accounts
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Up to MAX musicians. Each has:
//   name          shown on the sign-in list, 1-16 letters/digits/spaces/.-
//   password      stored hashed; starts as the name itself and must be
//                 changed at the first sign-in (and after an admin reset)
//   allowed auxes the only mixes they can open or change
//   one saved mix the send levels of every channel on the mix page plus the
//                 mix level, saved from one aux and recallable onto any of
//                 their allowed auxes
//   enabled       a disabled musician can't sign in
//
// Slots are fixed: a musician keeps their slot number until deleted. Every
// change that should end their sign-ins (reset, disable, delete, rename)
// bumps the slot's generation; sessions and open pages compare it.
#pragma once
#include <Arduino.h>

namespace users {

constexpr int MAX = 24;
constexpr int MIX_CH = 24;              // = mixer::MAX_SHOWN

void begin();
uint32_t version();                      // changes whenever any musician changes

// ---- for sign-in -----------------------------------------------------------
int      find(const String &name);       // slot or -1 (case-insensitive)
// "" on success (slotOut set). Checks the password; disabled musicians fail.
String   check(const String &name, const String &pw, int &slotOut);
bool     valid(int slot, uint16_t gen);  // slot in use, enabled, same generation
uint16_t generation(int slot);

// ---- for the musician's own page --------------------------------------------
String   name(int slot);
bool     mustChange(int slot);
uint16_t auxMask(int slot);              // bit 0 = AUX 1
bool     allowed(int slot, int aux);     // also false if must change password
// Change their own password. `current` is not needed while mustChange is set
// (they've just signed in with the default).
String   changePassword(int slot, const String &current, const String &next);
void     hideTip(int slot);          // home-screen banner dismissed (kept with the musician)
String   saveMix(int slot, int aux);     // from the mixer's current levels
String   recallMix(int slot, int aux);   // writes the saved levels to `aux`
String   meJson(int slot);               // {"name","mustChange","auxes":[..],"saved":{..}|null}

// ---- admin ---------------------------------------------------------------------
String   add(const String &name, uint16_t auxes, int &slotOut);
String   update(int slot, const String &name, bool enabled, uint16_t auxes);
String   resetPassword(int slot);        // back to the name; must change at next sign-in
String   remove(int slot);
void     removeAll();
String   listJson(bool withHashes = false);   // admin list (and backup)
String   namesJson();                    // sign-in list: enabled names only
// Restore one musician from a backup. hash "" = default password (must change).
// mix: "at;aux;master;ch:lvl,ch:lvl,..." (levels in dB as the M-400 writes them, e.g. -6.5 or INF) or "".
String   import(const String &name, bool enabled, uint16_t auxes, bool mustChange,
                const String &hash, const String &mix);

// Rules, shared with the pages' messages.
String   checkName(const String &name);
String   checkPassword(const String &pw, const String &name);

}  // namespace users
