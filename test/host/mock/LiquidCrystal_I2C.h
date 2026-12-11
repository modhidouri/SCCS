// Host mock of the LCD: stores the visible text and counts write operations.
#pragma once
#include <Arduino.h>
extern char g_lcd[2][17];
extern int  g_lcdWrites, g_lcdClears;
class LiquidCrystal_I2C : public Print {
 public:
  LiquidCrystal_I2C(uint8_t, uint8_t, uint8_t) {}
  void init() {}
  void backlight() {}
  void clear() { g_lcdClears++; memset(g_lcd, ' ', sizeof(g_lcd)); g_lcd[0][16]=g_lcd[1][16]=0; }
  void setCursor(uint8_t c, uint8_t r) { _c = c; _r = r; g_lcdWrites++; }
  size_t write(uint8_t ch) override { if (_c < 16) g_lcd[_r][_c++] = (char)ch; return 1; }
  using Print::write;
  using Print::print;
 private:
  uint8_t _c = 0, _r = 0;
};
