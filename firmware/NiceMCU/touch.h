#pragma once
#include <stdint.h>

struct TouchPoint {
  bool readOk = false;
  bool pressed = false;
  uint16_t rawX = 0;
  uint16_t rawY = 0;
  int16_t x = 0;
  int16_t y = 0;
};

bool touchBegin();
TouchPoint touchRead();
void touchMap(uint16_t rawX, uint16_t rawY, int16_t& x, int16_t& y);
