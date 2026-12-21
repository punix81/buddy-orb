#pragma once

#include "rect.h"
#include "touch.h"

constexpr Rect AppsButton = {0, 0, 64, 36};
constexpr Rect DiagButton = {256, 0, 64, 36};
constexpr Rect AppsModeButton = {164, 5, 148, 26};

struct AppView {
  void (*begin)(bool resetHome);
  void (*update)(const TouchPoint* tap);
  bool (*modal)();
  bool (*home)();
};

struct AppEntry {
  const char* name;
  Rect bounds;
  const AppView* view;
};

extern const AppEntry Applications[3];

void drawApplications();
void navigationBegin(bool touchOk, bool bootDashboard);
void navigationUpdate(const TouchPoint& point);
