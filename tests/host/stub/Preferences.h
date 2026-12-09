#pragma once
#include <map>
#include <string>
#include "Arduino.h"
// Settings kept in memory for the test run.
class Preferences {
  std::map<std::string, std::string> m;
  template <class T> T get(const char *k, T d) { auto i = m.find(k); if (i == m.end()) return d; T v; memcpy(&v, i->second.data(), sizeof(T)); return v; }
  template <class T> void put(const char *k, T v) { m[k] = std::string((const char *)&v, sizeof(T)); }
 public:
  bool begin(const char *, bool = false) { return true; }
  void end() {}
  bool getBool(const char *k, bool d = false) { return get<bool>(k, d); }
  uint32_t getUInt(const char *k, uint32_t d = 0) { return get<uint32_t>(k, d); }
  uint16_t getUShort(const char *k, uint16_t d = 0) { return get<uint16_t>(k, d); }
  uint8_t getUChar(const char *k, uint8_t d = 0) { return get<uint8_t>(k, d); }
  void putBool(const char *k, bool v) { put(k, v); }
  void putUInt(const char *k, uint32_t v) { put(k, v); }
  void putUShort(const char *k, uint16_t v) { put(k, v); }
  void putUChar(const char *k, uint8_t v) { put(k, v); }
  size_t getBytes(const char *k, void *buf, size_t len) { auto i = m.find(k); if (i == m.end()) return 0; size_t n = std::min(len, i->second.size()); memcpy(buf, i->second.data(), n); return n; }
  void putBytes(const char *k, const void *b, size_t n) { m[k] = std::string((const char *)b, n); }
  bool remove(const char *k) { return m.erase(k) > 0; }
};
