#pragma once
#include <string>
#define U8G2_R0 0
#define U8X8_PIN_NONE 255
inline const char u8g2_font_7x13B_tf[] = "", u8g2_font_6x10_tf[] = "", u8g2_font_9x18B_tf[] = "", u8g2_font_5x8_tf[] = "";
// Keeps the text of the last screen, so tests can read what the user would see.
struct U8G2_SH1106_128X64_NONAME_F_HW_I2C {
  std::string draft, screen;
  U8G2_SH1106_128X64_NONAME_F_HW_I2C(int, int, int, int) {}
  void setI2CAddress(int) {}
  void begin() {}
  void setPowerSave(int) {}
  void setContrast(int) {}
  void clearBuffer() { draft.clear(); }
  void drawFrame(int, int, int, int) {}
  void drawHLine(int, int, int) {}
  void setFont(const char*) {}
  void drawStr(int, int, const char* s) { draft += s; draft += '\n'; }
  void sendBuffer() { screen = draft; }
};
