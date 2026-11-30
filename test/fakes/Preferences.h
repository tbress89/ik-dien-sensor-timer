#pragma once
// Fake flash settings: nothing is stored, reads give the default.
#include <cstdint>
class Preferences {
 public:
  bool begin(const char*, bool) { return true; }
  void end() {}
  uint8_t getUChar(const char*, uint8_t d) { return d; }
  bool getBool(const char*, bool d) { return d; }
  uint32_t getUInt(const char*, uint32_t d) { return d; }
  void putUChar(const char*, uint8_t) {}
  void putBool(const char*, bool) {}
  void putUInt(const char*, uint32_t) {}
};
