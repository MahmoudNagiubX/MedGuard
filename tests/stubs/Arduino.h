// Minimal stand-in for the ESP32 Arduino core, so the sketch can run on a computer.
#pragma once
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

typedef uint8_t byte;
constexpr int LOW = 0, HIGH = 1, INPUT = 0, OUTPUT = 1;

inline uint32_t fakeMillis = 0;
inline int pinLevel[64] = {};
inline uint32_t buzzerHz = 0;

inline uint32_t millis() { return fakeMillis; }
inline void delay(uint32_t ms) { fakeMillis += ms; }
inline void pinMode(int, int) {}
inline int digitalRead(int pin) { return pinLevel[pin]; }
inline void digitalWrite(int pin, int level) { pinLevel[pin] = level; }
inline bool ledcAttach(int, uint32_t, int) { return true; }
inline void ledcWriteTone(int, uint32_t hz) { buzzerHz = hz; }

struct FakeSerial {
  void begin(long) {}
  template <class T> void print(T) {}
  template <class T> void println(T) {}
  void println() {}
  void printf(const char*, ...) {}
};
inline FakeSerial Serial;
