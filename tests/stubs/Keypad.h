#pragma once
#include "Arduino.h"
#define makeKeymap(x) ((char*)x)
inline char pressedKey = 0;
struct Keypad {
  Keypad(char*, byte*, byte*, byte, byte) {}
  char getKey() { char k = pressedKey; pressedKey = 0; return k; }
};
