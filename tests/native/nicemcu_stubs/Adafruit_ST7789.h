#pragma once

struct Adafruit_ST7789 {
  void fillScreen(int) {}
  void drawRect(int, int, int, int, int) {}
  void fillRect(int, int, int, int, int) {}
  void drawFastHLine(int, int, int, int) {}
  void drawFastVLine(int, int, int, int) {}
};
