#pragma once

#include <Adafruit_GFX.h>
#include "buddy/AnimationEngine.h"

namespace buddy {

// One shared 4-bit canvas. All coordinates are local to the character.
class Companion : public Adafruit_GFX {
 public:
  static constexpr int W = 120, H = 70;
  Companion() : Adafruit_GFX(W, H) {}
  static uint16_t accent(uint8_t id);
  void render(uint8_t id, BuddyState state, const MotionFrame& frame,
              int x, int y, int w, int h, int look = 0, int bounce = 0,
              uint32_t* lastImage = nullptr);

 private:
  enum Ink { Space, Shadow, Rim, Shell, Light, Glass, Black, Glint,
             White, Rose, Berry, Gold, Ice, Orange, Iris, Plum };
  uint8_t pixels[H][W/2]{};
  void drawPixel(int16_t x, int16_t y, uint16_t ink) override;
  void star(int x, int y, int r, Ink color);
  void curve(int x, int y, int r, int bend, Ink color);
  void paint(uint8_t id, BuddyState state, const MotionFrame& frame, int look, int bounce);
};
}  // namespace buddy
