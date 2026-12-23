#pragma once
#include "Arduino.h"
// Values live outside the object, like flash memory that survives a restart.
inline std::map<std::string, uint32_t> flash;
struct Preferences {
  bool begin(const char*, bool) { return true; }
  void putUInt(const char* k, uint32_t v) { flash[k] = v; }
  uint32_t getUInt(const char* k, uint32_t d) { return flash.count(k) ? flash[k] : d; }
};
