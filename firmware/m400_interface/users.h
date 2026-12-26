// ESP32-M400-Interface — musician accounts
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Up to MAX musicians. Each has:
//   name          shown on the sign-in list, 1-16 letters/digits/spaces/.-
//   password      stored hashed; starts as the name itself and must be
//                 changed at the first sign-in (and after an admin reset)
//   allowed mixes the only auxes (and the main mix, if ticked) they can open or change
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
#include "src/webui/accounts.h"   // MAX, find, check, valid, generation, namesJson: what sign-in needs

namespace users {

constexpr int MIX_CH = 24;              // = mixer::MAX_SHOWN

void begin();
uint32_t version();                      // changes whenever any musician changes
// One musician's entry of listJson(), with the ',' before it unless it's the first:
// for sending the list in pieces. False (out untouched) if the slot is empty.
bool     listEntry(int slot, bool withHashes, String &out);

// ---- for sign-in: in src/webui/accounts.h (find, check, valid, generation, namesJson) ----

// ---- for the musician's own page --------------------------------------------
String   name(int slot);
bool     mustChange(int slot);
uint32_t auxMask(int slot);              // bit 0 = AUX 1, bit 16 = the main mix (mixer::MAIN)
bool     allowed(int slot, int aux);     // also false if must change password
// Change their own password. `current` is not needed while mustChange is set
// (they've just signed in with the default).
String   changePassword(int slot, const String &current, const String &next);
void     hideTip(int slot);          // home-screen banner dismissed (kept with the musician)
String   saveMix(int slot, int aux);     // from the mixer's current levels
String   recallMix(int slot, int aux);   // writes the saved levels to `aux`
String   meJson(int slot);               // {"name","mustChange","auxes":[..],"saved":{..}|null}

// ---- admin ---------------------------------------------------------------------
String   add(const String &name, uint32_t auxes, int &slotOut);
String   update(int slot, const String &name, bool enabled, uint32_t auxes);
String   resetPassword(int slot);        // back to the name; must change at next sign-in
String   remove(int slot);
void     removeAll();
String   listJson(bool withHashes = false);   // admin list (and backup)
// Restore one musician from a backup. hash "" = default password (must change).
// mix: "at;aux;master;ch:lvl,ch:lvl,..." (levels in dB as the M-400 writes them, e.g. -6.5 or INF) or "".
String   import(const String &name, bool enabled, uint32_t auxes, bool mustChange,
                const String &hash, const String &mix);

// Rules, shared with the pages' messages.
String   checkName(const String &name);
String   checkPassword(const String &pw, const String &name);

}  // namespace users
