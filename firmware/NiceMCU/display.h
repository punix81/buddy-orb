#pragma once
#include <Adafruit_ST7789.h>

extern Adafruit_ST7789 tft;

bool displayBegin();
void displaySetBacklight(bool on);
