// Stand-in for the password hashing in auth.cpp (no mbedTLS on the host).
#include "auth.h"
namespace auth {
String makeHash(const String &pw) { return String("00000000000000000000000000000000$") + pw; }
bool hashMatches(const String &pw, const String &stored) { return pw.length() && stored == makeHash(pw); }
bool validHash(const String &h) { return h.startsWith("00000000000000000000000000000000$"); }
}
