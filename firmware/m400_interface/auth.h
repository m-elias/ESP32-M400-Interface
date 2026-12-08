// ESP32-M400-Interface — web sign-in
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Roles:
//   Admin — password always required. Network, firmware, mixer link, users.
//   User  — a musician (next stage): their own page only.
//   None  — sign-in page only.
//
// Sessions are random tokens in a cookie, kept across restarts, and expire
// after 30 days unused (once the clock is set from the internet).
//
// Recovery button (LilyGO: BOOT; none on the WT32-ETH01):
//   hold 10-30 s and let go  clear the admin password, sign everyone out
//   hold 30 s                erase every setting (factory reset)
#pragma once
#include <Arduino.h>

class AsyncWebServerRequest;
class AsyncWebServerResponse;

namespace auth {

enum class Role : uint8_t { None = 0, User = 1, Admin = 2 };
const char *roleName(Role r);

void begin();
void loop();                       // recovery button, saving sign-ins

bool adminSet();                   // false until first-run setup is done

// Role of the browser that sent this request (from its session cookie).
Role roleOf(AsyncWebServerRequest *r);

// Each returns "" on success or a message for the user. On success the
// response gets the session cookie.
String setupAdmin(const String &pw, AsyncWebServerResponse *res);
String loginPassword(const String &pw, AsyncWebServerResponse *res, Role &roleOut);

// Forgot the admin password: clear it and sign everyone out (network and
// other settings stay). Physical access only (recovery button).
void   clearPasswords(const char *where);
// Recovery button hold: 0 not held, 1 held (<10 s), 2 held 10-30 s.
int    buttonStage();
bool   hasButton();

void logout(AsyncWebServerRequest *r, AsyncWebServerResponse *res);
void signOutAll();                 // every device, including this one
int  sessionCount();

String changeAdminPassword(const String &current, const String &next);

// Backup / restore: the stored password hash ("salt$hash", never the
// password itself). Import returns "" or an error.
String adminHash();
String importAdminHash(const String &admin);
// First run only (no admin password yet): take the password from a backup
// and sign this browser in as admin, so the rest of the restore can follow.
String setupFromBackup(const String &admin, AsyncWebServerResponse *res);

}  // namespace auth
