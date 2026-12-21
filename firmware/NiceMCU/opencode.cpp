#include "opencode.h"

#include <Arduino.h>
#include <Preferences.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "buddy/AnimationEngine.h"
#include "buddy/BridgeLink.h"
#include "dashboard_draw.h"
#include "display.h"
#include "multi_buddy.h"
#include "navigation.h"

namespace {

using buddy::BuddyState;
using buddy::MultiAlert;
buddy::BridgeLink bridgeLink;
buddy::AnimationEngine animation;
buddy::MultiBuddyManager multi;
bool repaint = true;
bool forceFullRedraw = true;

enum class BuddyViewMode : uint8_t { FullScreen, MultiGrid, Expanded };
BuddyViewMode viewMode = BuddyViewMode::FullScreen;
uint8_t drawnVisibleCount = 0;
uint8_t drawnGridAdditional = 0;
buddy::SmartMode drawnGridMode = buddy::SmartMode::Auto;

struct Expression {
  const char* label;
  uint16_t color;
  int height, tilt, gazeX, gazeY;
};

// Poses adapted from OpenCode Buddy's BuddyFace for the landscape visor.
constexpr Expression expressions[] = {
  {"Hors ligne", GRIS, 7, 0, 0, 0},
  {"Disponible", CYAN, 42, 0, 0, 1},
  {"Reflexion", BLEU_ETH, 50, -3, -5, -4},
  {"Redaction", CYAN, 36, -2, 4, 0},
  {"En action", CYAN, 27, 0, 1, 2},
  {"Autorisation requise", AMBRE, 57, 0, 0, -2},
  {"Reponse attendue", PINK, 43, -9, 4, -3},
  {"Termine", VERT, 20, 0, 0, 0},
  {"Erreur", ROUGE, 35, 4, -2, 4},
  {"Compactage", BLEU_ETH, 22, 0, 0, 0},
  {"Nouvel essai", AMBRE, 33, 3, 6, -1},
  {"Interrompu", PINK, 21, 0, 0, 0}
};
static_assert(sizeof(expressions) / sizeof(Expression) == unsigned(BuddyState::Count));

// Session identity palette: S01 cyan, S02 violet, S03 teal, S04 electric blue.
// Orange, red and green stay reserved for alerts.
constexpr uint16_t multiAccents[buddy::kMultiBuddyMax] = {CYAN, 0xB15F, 0x06F2, 0x2B7F};

const char* stateLabel(BuddyState state) {
  return expressions[unsigned(state)].label;
}

const char* compactStateLabel(BuddyState state) {
  switch (state) {
    case BuddyState::PermissionRequired: return "Autorisation";
    case BuddyState::UserInputRequired: return "Reponse";
    default: return stateLabel(state);
  }
}

void formatModeBadge(char* out, size_t capacity, uint8_t additional) {
  const buddy::SmartMode mode = buddySmartController().mode();
  const char* label = buddy::smartModeLabel(mode);
  if (mode == buddy::SmartMode::BuddyOnly) label = "ONLY";
  if (additional > 0) {
    snprintf(out, capacity, "BUDDY/%s +%u", label, static_cast<unsigned>(additional));
  } else {
    snprintf(out, capacity, "BUDDY // %s", label);
  }
}

uint16_t alertColor(MultiAlert alert, uint16_t normal) {
  switch (alert) {
    case MultiAlert::Intervention: return AMBRE;
    case MultiAlert::Error: return ROUGE;
    case MultiAlert::Success: return VERT;
    case MultiAlert::None: break;
  }
  return normal;
}

uint16_t slotAccent(const buddy::MultiBuddyView& view) {
  return multiAccents[view.colorIndex % buddy::kMultiBuddyMax];
}

// Four indexed colors, 4 224 bytes. Only one buffer exists; full-screen and
// multi-cell faces are rendered sequentially and blitted to their region.
class Visor : public Adafruit_GFX {
 public:
  static constexpr int Width = 176, Height = 96;
  enum Ink { Surface, Dark, Accent, Shine };
  Visor() : Adafruit_GFX(Width, Height) {}

  void drawPixel(int16_t x, int16_t y, uint16_t ink) override {
    if (x < 0 || y < 0 || x >= Width || y >= Height) return;
    auto& pixel = pixels[y][x / 4];
    const int shift = (x % 4) * 2;
    pixel = (pixel & ~(3 << shift)) | (ink << shift);
  }

  void prepare(BuddyState state, const buddy::MotionFrame& frame) {
    memset(pixels, 0, sizeof(pixels));
    const auto& pose = expressions[unsigned(state)];
    accent_ = pose.color;
    const auto& previous = expressions[unsigned(frame.previous)];
    // Cubic ease-out on the pose transition, computed from the monotonic age.
    const int progress = frame.quiet ? 256 : int(std::min<uint32_t>(frame.age, 240) * 256 / 240);
    const int eased = progress * progress * (768 - 2 * progress) / 65536;
    const int drift = frame.quiet ? 0 : int(3 * sinf((frame.elapsedMs % 4800) * 0.001309f));
    const bool busy = state == BuddyState::Thinking || state == BuddyState::Working;
    const int step = frame.quiet ? 1 : frame.activityStep;
    const int glance = busy ? (step - 1) * 5 : 0;
    const int height = previous.height + (pose.height - previous.height) * eased / 256;
    const int h = std::max(6, height - (height - 6) * frame.lid / 255);
    const int tilt = previous.tilt + (pose.tilt - previous.tilt) * eased / 256;
    for (int side : {-1, 1}) {
      const int x = 88 + side * 40;
      const int y = 40 + side * tilt + drift / 2;
      const int top = y - h / 2;
      fillRoundRect(x - 31, top, 62, h, std::min(21, h / 2), Accent);
      if (state == BuddyState::Success) {
        fillCircle(x, y + 24, 26, Surface);
      } else if (h >= 12) {
        const int ph = std::min(32, h - 8);
        const int py = std::clamp(y + pose.gazeY - ph / 2, top + 3, top + h - ph - 2);
        const int px = x + pose.gazeX + drift + glance;
        fillRoundRect(px - 14, py, 28, ph, std::min(12, ph / 2), Dark);
        if (ph >= 10) {
          fillRoundRect(px - 9, py + 3, 9, 5, 2, Shine);
          fillCircle(px + 7, py + ph - 4, 2, Accent);
        }
        if (state == BuddyState::Working || state == BuddyState::Error) {
          const int slope = state == BuddyState::Error ? side : -side;
          fillTriangle(x - 31, top, x + 31, top, x + slope * 31, top + 10, Surface);
        }
      }
    }

    // Mouth and activity indicators keep each protocol state readable by shape,
    // not colour alone, and derive from monotonic time so snapshots never
    // restart a long task's animation. Quiet mode pins this phase to zero.
    const uint32_t motionMs = frame.quiet ? 0 : frame.elapsedMs;
    if (state == BuddyState::Thinking) {
      for (int i = 0; i < 3; ++i) {
        fillCircle(76 + 12 * i, 81, i == step ? 4 : 2, Accent);
      }
    } else if (state == BuddyState::Working || state == BuddyState::Compacting) {
      const int lit = state == BuddyState::Working ? step : int((motionMs / 350) % 3);
      for (int i = 0; i < 3; ++i) {
        fillRoundRect(72 + 12 * i, 79, 8, 4, 2, i == lit ? Shine : Accent);
      }
    } else if (state == BuddyState::Generating) {
      for (int i = 0; i < 7; ++i) {
        const int wave = 3 + std::abs(int((motionMs / 90 + i * 3) % 14) - 7);
        fillRoundRect(69 + 6 * i, 81 - wave / 2, 3, wave, 1, i == 3 ? Shine : Accent);
      }
    } else if (state == BuddyState::Retrying) {
      const int lit = int((motionMs / 250) % 3);
      for (int i = 0; i < 3; ++i) {
        fillCircle(76 + 12 * i, 81, i == lit ? 3 : 2, i == lit ? Shine : Accent);
      }
    } else if (state == BuddyState::PermissionRequired) {
      fillRoundRect(85, 72, 6, 12, 2, Accent);
      fillCircle(88, 89, 2, Accent);
    } else if (state == BuddyState::UserInputRequired) {
      drawCircle(88, 74, 5, Accent);
      fillRect(87, 78, 2, 5, Accent);
      fillCircle(88, 87, 2, Accent);
    } else if (state == BuddyState::Idle || state == BuddyState::Success ||
               state == BuddyState::Error) {
      const int bend = state == BuddyState::Error ? -5 : 5;
      drawLine(75, 80, 88, 80 + bend, Accent);
      drawLine(88, 80 + bend, 101, 80, Accent);
    } else if (state == BuddyState::Interrupted) {
      fillRoundRect(81, 74, 4, 12, 1, Accent);
      fillRoundRect(91, 74, 4, 12, 1, Accent);
    } else if (state == BuddyState::Offline) {
      drawFastHLine(78, 81, 20, Accent);
    }
    if (state == BuddyState::Success && !frame.quiet && frame.age < 1700) {
      const int y = 68 - int(frame.age / 220);
      drawFastHLine(34, y, 5, Shine);
      drawFastVLine(36, y - 2, 5, Shine);
      drawFastHLine(138, y + 4, 4, Shine);
      drawFastVLine(140, y + 2, 4, Shine);
    }
  }

  void blit(int16_t destX, int16_t destY, int16_t destW, int16_t destH) {
    if (destW <= 0 || destH <= 0) return;
    if (destW > Width) destW = Width;
    if (destH > Height) destH = Height;
    const uint16_t palette[] = {CARTE, FOND, accent_, BLANC};
    uint16_t line[Width];
    tft.startWrite();
    tft.setAddrWindow(destX, destY, destW, destH);
    for (int y = 0; y < destH; ++y) {
      const int sy = (y * Height) / destH;
      for (int x = 0; x < destW; ++x) {
        const int sx = (x * Width) / destW;
        line[x] = palette[(pixels[sy][sx / 4] >> (2 * (sx % 4))) & 3];
      }
      tft.writePixels(line, destW);
    }
    tft.endWrite();
  }

  void render(BuddyState state, const buddy::MotionFrame& frame,
              int16_t destX, int16_t destY, int16_t destW, int16_t destH) {
    prepare(state, frame);
    blit(destX, destY, destW, destH);
  }

 private:
  uint16_t accent_ = 0;
  uint8_t pixels[Height][Width / 4]{};
};

Visor visor;

void headerButton(const Rect& r, const char* text) {
  tft.drawRect(r.x + 3, 5, r.w - 6, 26, FILET);
  texteAjuste(text, r.x + 4, 8, r.w - 8, 20, CYAN, FOND, TextSize::Default, TextAlign::Center);
}

void drawModeBadge(uint8_t additional = 0) {
  tft.drawRect(BuddyModeButton.x + 3, 5, BuddyModeButton.w - 6, 26, FILET);
  char label[28];
  formatModeBadge(label, sizeof(label), additional);
  texteAjuste(label, BuddyModeButton.x + 6, 8, BuddyModeButton.w - 12, 20,
              CYAN, FOND, TextSize::Small, TextAlign::Center);
}

void drawBackBadge() {
  tft.drawRect(BuddyModeButton.x + 3, 5, BuddyModeButton.w - 6, 26, FILET);
  texteAjuste("< RETOUR GRILLE", BuddyModeButton.x + 6, 8, BuddyModeButton.w - 12, 20,
              CYAN, FOND, TextSize::Small, TextAlign::Center);
}

void drawMetricsStatic() {
  tft.drawFastVLine(82, 186, 26, FILET);
  tft.drawFastVLine(162, 186, 26, FILET);
  tft.drawFastVLine(224, 186, 26, FILET);
  texteAjuste("DUREE", 12, 184, 66, 10, GRIS, FOND, TextSize::Default);
  texteAjuste("TOKENS", 86, 184, 72, 10, GRIS, FOND, TextSize::Default);
  texteAjuste("SESS", 168, 184, 52, 10, GRIS, FOND, TextSize::Default);
  texteAjuste("OUTILS", 230, 184, 76, 10, GRIS, FOND, TextSize::Default);
}

void metricValue(const char* text, int16_t x, int16_t width) {
  texteAjuste(text, x, 196, width, 18, CYAN, FOND, TextSize::Small);
}

void drawStatus(const char* status) {
  texteAjuste(status, 12, 217, 296, 17, GRIS, FOND, TextSize::Default, TextAlign::Center);
}

void formatStatus(const buddy::StateManager& model, bool connected, char* out, size_t capacity) {
#if BUDDY_MEMORY_DIAG
  (void)model;
  (void)connected;
  snprintf(out, capacity, "USB / DIAGNOSTIC");
#else
  if (!connected) {
    snprintf(out, capacity, "USB / EN ATTENTE DU BRIDGE");
  } else if (model.mockSource()) {
    snprintf(out, capacity, "USB / SIMULATION");
  } else if (model.opencode() == buddy::OpenCodeState::Offline) {
    snprintf(out, capacity, "USB / OPENCODE HORS LIGNE");
  } else if (model.versions().opencodeKnown) {
    snprintf(out, capacity, "USB / OPENCODE %s", model.versions().opencode);
  } else {
    snprintf(out, capacity, "USB / BRIDGE CONNECTE");
  }
#endif
}

const char* notificationSubtitle(buddy::SmartNotificationKind kind) {
  switch (kind) {
    case buddy::SmartNotificationKind::Permission: return "Repondre dans OpenCode";
    case buddy::SmartNotificationKind::UserInput: return "Intervention dans OpenCode";
    case buddy::SmartNotificationKind::Error: return "Consulter OpenCode";
    case buddy::SmartNotificationKind::TaskComplete: return "Tache terminee";
    case buddy::SmartNotificationKind::None: break;
  }
  return "";
}

void beginFullScreen() {
  tft.fillScreen(FOND);
  headerButton(AppsButton, "APPS");
  headerButton(DiagButton, "DIAG >");
  drawModeBadge();
  tft.drawFastHLine(12, 35, 296, FILET);
  tft.fillRoundRect(47, 44, 226, 112, 24, CARTE);
  tft.drawRoundRect(47, 44, 226, 112, 24, FILET);
  drawMetricsStatic();
  repaint = true;
}

void updateFullScreen(uint32_t now, const buddy::StateManager& model, bool connected) {
  const auto state = connected ? model.state() : BuddyState::Offline;
  animation.tick(now, state, bridgeLink.quiet());
  const bool changed = animation.takeStateChanged();
  const bool due = animation.due(now, animation.intervalMs(state));

  buddy::SmartMetricsText metrics;
  buddy::formatSmartMetrics(model.metrics(), model.sessions(), metrics);
  char status[48];
  formatStatus(model, connected, status, sizeof(status));
  char modeLine[28];
  formatModeBadge(modeLine, sizeof(modeLine), 0);

  static char lastStatus[48]{};
  static char lastDuration[12]{};
  static char lastTokens[12]{};
  static char lastSessions[8]{};
  static char lastTools[12]{};
  static char lastMode[24]{};
  const bool statusChanged = strcmp(status, lastStatus) != 0;
  const bool durationChanged = strcmp(metrics.duration, lastDuration) != 0;
  const bool tokensChanged = strcmp(metrics.tokens, lastTokens) != 0;
  const bool sessionsChanged = strcmp(metrics.sessions, lastSessions) != 0;
  const bool toolsChanged = strcmp(metrics.tools, lastTools) != 0;
  const bool modeChanged = strcmp(modeLine, lastMode) != 0;
  if (!repaint && !changed && !due && !statusChanged && !durationChanged &&
      !tokensChanged && !sessionsChanged && !toolsChanged && !modeChanged) {
    return;
  }

  const auto& pose = expressions[unsigned(state)];
  if (repaint || changed || due) {
    visor.render(state, animation.frame(), 72, 52, 176, 96);
    animation.markPushed(now);
  }
  if (repaint || changed) {
    texteAjuste(pose.label, 12, 160, 296, 22, pose.color, FOND,
                TextSize::Medium, TextAlign::Center);
  }
  if (repaint || modeChanged) {
    drawModeBadge();
    strlcpy(lastMode, modeLine, sizeof(lastMode));
  }
  if (repaint || durationChanged) {
    metricValue(metrics.duration, 12, 66);
    strlcpy(lastDuration, metrics.duration, sizeof(lastDuration));
  }
  if (repaint || tokensChanged) {
    metricValue(metrics.tokens, 86, 72);
    strlcpy(lastTokens, metrics.tokens, sizeof(lastTokens));
  }
  if (repaint || sessionsChanged) {
    metricValue(metrics.sessions, 168, 50);
    strlcpy(lastSessions, metrics.sessions, sizeof(lastSessions));
  }
  if (repaint || toolsChanged) {
    metricValue(metrics.tools, 230, 76);
    strlcpy(lastTools, metrics.tools, sizeof(lastTools));
  }
  if (repaint || statusChanged) {
    drawStatus(status);
    strlcpy(lastStatus, status, sizeof(lastStatus));
  }
  repaint = false;
}

struct GridCellCache {
  bool valid = false;
  char alias[4]{};
  char model[buddy::kSessionModelMax + 1]{};
  BuddyState state = BuddyState::Offline;
  MultiAlert alert = MultiAlert::None;
  bool focus = false;
  bool inputKnown = false;
  bool outputKnown = false;
  uint32_t input = 0;
  uint32_t output = 0;
  uint8_t colorIndex = 0;
};

GridCellCache gridCache[buddy::kMultiBuddyMax];

void invalidateGridCache() {
  for (auto& cache : gridCache) cache.valid = false;
}

void beginMultiGrid() {
  tft.fillScreen(FOND);
  headerButton(AppsButton, "APPS");
  headerButton(DiagButton, "DIAG >");
  drawModeBadge(multi.additionalSessions());
  tft.drawFastHLine(12, 35, 296, FILET);
  invalidateGridCache();
  drawnGridAdditional = multi.additionalSessions();
  drawnGridMode = buddySmartController().mode();
}

void drawFocusDiamond(int16_t cx, int16_t cy) {
  tft.fillTriangle(cx, cy - 4, cx - 4, cy, cx + 4, cy, BLANC);
  tft.fillTriangle(cx, cy + 4, cx - 4, cy, cx + 4, cy, BLANC);
}

void drawGridTokens(const buddy::MultiBuddyView& view, const buddy::MultiCellRect& cell) {
  char input[12], output[12], tokens[40];
  buddy::formatSmartCount(view.input, view.inputKnown, input, sizeof(input));
  buddy::formatSmartCount(view.output, view.outputKnown, output, sizeof(output));
  snprintf(tokens, sizeof(tokens), "IN %s   OUT %s", input, output);
  texteAjuste(tokens, cell.x + 8, cell.y + 160, cell.w - 16, 16,
              GRIS, FOND, TextSize::Default, TextAlign::Center);
}

void drawGridCellFull(uint8_t index, const buddy::MultiBuddyView& view,
                      const buddy::MultiCellRect& cell, uint8_t visibleCount) {
  const uint16_t accent = slotAccent(view);
  const uint16_t border = alertColor(view.alert, accent);
  tft.fillRect(cell.x, cell.y, cell.w, cell.h, FOND);
  tft.drawRect(cell.x, cell.y, cell.w, cell.h, border);
  if (view.alert != MultiAlert::None) {
    tft.drawRect(cell.x + 1, cell.y + 1, cell.w - 2, cell.h - 2, border);
  }
  const char* modelText = view.model[0] != '\0' ? view.model : "--";
  if (visibleCount == 2) {
    texteAjuste(view.alias, cell.x + 8, cell.y + 10, 46, 18,
                accent, FOND, TextSize::Small);
    texteAjuste(modelText, cell.x + 56, cell.y + 12, 86, 16,
                GRIS, FOND, TextSize::Default);
    visor.render(view.state, multi.frame(index), cell.x + 3, cell.y + 40, 154, 84);
    texteAjuste(compactStateLabel(view.state), cell.x + 8, cell.y + 132, cell.w - 16, 20,
                border, FOND, TextSize::Small, TextAlign::Center);
    drawGridTokens(view, cell);
    if (view.focus) drawFocusDiamond(cell.x + cell.w - 12, cell.y + 18);
  } else {
    texteAjuste(view.alias, cell.x + 6, cell.y + 4, 42, 14,
                accent, FOND, TextSize::Small);
    texteAjuste(modelText, cell.x + 46, cell.y + 5, 96, 14,
                GRIS, FOND, TextSize::Default);
    visor.render(view.state, multi.frame(index), cell.x + 25, cell.y + 20, 110, 60);
    texteAjuste(compactStateLabel(view.state), cell.x + 6, cell.y + 81, cell.w - 12, 17,
                border, FOND, TextSize::Small, TextAlign::Center);
    if (view.focus) drawFocusDiamond(cell.x + cell.w - 11, cell.y + 11);
  }
}

void drawGridFaceOnly(uint8_t index, const buddy::MultiBuddyView& view,
                      const buddy::MultiCellRect& cell, uint8_t visibleCount) {
  if (visibleCount == 2) {
    visor.render(view.state, multi.frame(index), cell.x + 3, cell.y + 40, 154, 84);
  } else {
    visor.render(view.state, multi.frame(index), cell.x + 25, cell.y + 20, 110, 60);
  }
}

bool gridCellChanged(const GridCellCache& cache, const buddy::MultiBuddyView& view) {
  return !cache.valid || strcmp(cache.alias, view.alias) != 0 ||
         strcmp(cache.model, view.model) != 0 || cache.state != view.state ||
         cache.alert != view.alert || cache.focus != view.focus ||
         cache.colorIndex != view.colorIndex;
}

bool gridTokensChanged(const GridCellCache& cache, const buddy::MultiBuddyView& view) {
  return cache.valid &&
         (cache.inputKnown != view.inputKnown || cache.outputKnown != view.outputKnown ||
          cache.input != view.input || cache.output != view.output);
}

void storeGridCache(GridCellCache& cache, const buddy::MultiBuddyView& view) {
  cache.valid = true;
  strlcpy(cache.alias, view.alias, sizeof(cache.alias));
  strlcpy(cache.model, view.model, sizeof(cache.model));
  cache.state = view.state;
  cache.alert = view.alert;
  cache.focus = view.focus;
  cache.inputKnown = view.inputKnown;
  cache.outputKnown = view.outputKnown;
  cache.input = view.input;
  cache.output = view.output;
  cache.colorIndex = view.colorIndex;
}

void updateMultiGrid(uint32_t now) {
  const uint8_t visibleCount = multi.count();
  if (visibleCount < 2) return;
  const buddy::SmartMode mode = buddySmartController().mode();
  if (multi.additionalSessions() != drawnGridAdditional || mode != drawnGridMode) {
    drawModeBadge(multi.additionalSessions());
    drawnGridAdditional = multi.additionalSessions();
    drawnGridMode = buddySmartController().mode();
  }
  for (uint8_t i = 0; i < visibleCount; ++i) {
    const buddy::MultiBuddyView& view = multi.info(i);
    const buddy::MultiCellRect cell = buddy::multiCellRect(visibleCount, i);
    const bool stateChanged = multi.takeStateChanged(i);
    const bool due = multi.due(i, now);
    GridCellCache& cache = gridCache[i];
    if (gridCellChanged(cache, view)) {
      drawGridCellFull(i, view, cell, visibleCount);
      multi.markPushed(i, now);
      storeGridCache(cache, view);
    } else {
      if (visibleCount == 2 && gridTokensChanged(cache, view)) {
        drawGridTokens(view, cell);
        cache.inputKnown = view.inputKnown;
        cache.outputKnown = view.outputKnown;
        cache.input = view.input;
        cache.output = view.output;
      }
      if (stateChanged || due) {
        drawGridFaceOnly(i, view, cell, visibleCount);
        multi.markPushed(i, now);
      }
    }
  }
}

struct ExpandedCache {
  bool valid = false;
  char alias[4]{};
  char model[buddy::kSessionModelMax + 1]{};
  BuddyState state = BuddyState::Offline;
  MultiAlert alert = MultiAlert::None;
  bool inputKnown = false;
  bool outputKnown = false;
  uint32_t input = 0;
  uint32_t output = 0;
  uint8_t colorIndex = 0;
  bool boardKnown = false;
  uint8_t tracked = 0;
  uint8_t active = 0;
  uint8_t clients = 0;
  char status[48]{};
};

ExpandedCache expandedCache;

void drawExpandedTokens(const buddy::MultiBuddyView& view) {
  char input[12], output[12], tokens[48];
  buddy::formatSmartCount(view.input, view.inputKnown, input, sizeof(input));
  buddy::formatSmartCount(view.output, view.outputKnown, output, sizeof(output));
  snprintf(tokens, sizeof(tokens), "TOKENS  IN %s   OUT %s", input, output);
  texteAjuste(tokens, 12, 196, 296, 14, BLANC, FOND, TextSize::Small, TextAlign::Center);
}

void drawExpandedGlobal() {
  char global[56];
  if (multi.boardKnown()) {
    snprintf(global, sizeof(global), "GLOBAL ACT %u  SUIVIES %u  CLIENTS %u",
             static_cast<unsigned>(multi.activeSessions()),
             static_cast<unsigned>(multi.trackedTotal()),
             static_cast<unsigned>(multi.clients()));
  } else {
    snprintf(global, sizeof(global), "GLOBAL --");
  }
  texteAjuste(global, 12, 211, 296, 13, GRIS, FOND, TextSize::Default, TextAlign::Center);
}

void drawExpandedFull(const buddy::MultiBuddyView& view, const buddy::MotionFrame& frame,
                      const char* status) {
  const uint16_t accent = slotAccent(view);
  const uint16_t border = alertColor(view.alert, accent);
  tft.fillScreen(FOND);
  headerButton(AppsButton, "APPS");
  headerButton(DiagButton, "DIAG >");
  drawBackBadge();
  tft.drawFastHLine(12, 35, 296, FILET);
  tft.fillRoundRect(47, 44, 226, 112, 24, CARTE);
  tft.drawRoundRect(47, 44, 226, 112, 24, border);
  texteAjuste(view.alias, 12, 158, 52, 14, accent, FOND, TextSize::Small);
  texteAjuste(view.model[0] != '\0' ? view.model : "--", 68, 159, 240, 13,
              GRIS, FOND, TextSize::Default);
  texteAjuste(stateLabel(view.state), 12, 172, 296, 23, border, FOND,
              TextSize::Medium, TextAlign::Center);
  drawExpandedTokens(view);
  drawExpandedGlobal();
  texteAjuste(status, 12, 226, 296, 13, GRIS, FOND, TextSize::Default, TextAlign::Center);
  visor.render(view.state, frame, 72, 52, 176, 96);
}

void updateExpanded(uint32_t now, const buddy::StateManager& model, bool connected) {
  const int8_t index = multi.selectedIndex();
  if (index < 0) return;
  const buddy::MultiBuddyView& view = multi.info(static_cast<uint8_t>(index));
  const buddy::MotionFrame* frame = multi.selectedFrame();
  if (frame == nullptr) return;
  const bool changed = multi.takeStateChanged(static_cast<uint8_t>(index));
  const bool due = multi.due(static_cast<uint8_t>(index), now);
  char status[48];
  formatStatus(model, connected, status, sizeof(status));

  const bool identityChanged =
      !expandedCache.valid || strcmp(expandedCache.alias, view.alias) != 0 ||
      expandedCache.colorIndex != view.colorIndex;
  if (identityChanged) {
    drawExpandedFull(view, *frame, status);
    multi.markPushed(static_cast<uint8_t>(index), now);
    expandedCache.valid = true;
    strlcpy(expandedCache.alias, view.alias, sizeof(expandedCache.alias));
    strlcpy(expandedCache.model, view.model, sizeof(expandedCache.model));
    expandedCache.state = view.state;
    expandedCache.alert = view.alert;
    expandedCache.inputKnown = view.inputKnown;
    expandedCache.outputKnown = view.outputKnown;
    expandedCache.input = view.input;
    expandedCache.output = view.output;
    expandedCache.colorIndex = view.colorIndex;
    expandedCache.boardKnown = multi.boardKnown();
    expandedCache.tracked = multi.trackedTotal();
    expandedCache.active = multi.activeSessions();
    expandedCache.clients = multi.clients();
    strlcpy(expandedCache.status, status, sizeof(expandedCache.status));
    return;
  }

  const uint16_t accent = slotAccent(view);
  const uint16_t border = alertColor(view.alert, accent);
  if (strcmp(expandedCache.model, view.model) != 0) {
    texteAjuste(view.model[0] != '\0' ? view.model : "--", 68, 159, 240, 13,
                GRIS, FOND, TextSize::Default);
    strlcpy(expandedCache.model, view.model, sizeof(expandedCache.model));
  }
  if (expandedCache.state != view.state || expandedCache.alert != view.alert) {
    tft.drawRoundRect(47, 44, 226, 112, 24, border);
    texteAjuste(stateLabel(view.state), 12, 172, 296, 23, border, FOND,
                TextSize::Medium, TextAlign::Center);
    expandedCache.state = view.state;
    expandedCache.alert = view.alert;
  }
  if (expandedCache.inputKnown != view.inputKnown ||
      expandedCache.outputKnown != view.outputKnown ||
      expandedCache.input != view.input || expandedCache.output != view.output) {
    drawExpandedTokens(view);
    expandedCache.inputKnown = view.inputKnown;
    expandedCache.outputKnown = view.outputKnown;
    expandedCache.input = view.input;
    expandedCache.output = view.output;
  }
  if (expandedCache.boardKnown != multi.boardKnown() ||
      expandedCache.tracked != multi.trackedTotal() ||
      expandedCache.active != multi.activeSessions() ||
      expandedCache.clients != multi.clients()) {
    drawExpandedGlobal();
    expandedCache.boardKnown = multi.boardKnown();
    expandedCache.tracked = multi.trackedTotal();
    expandedCache.active = multi.activeSessions();
    expandedCache.clients = multi.clients();
  }
  if (strcmp(expandedCache.status, status) != 0) {
    texteAjuste(status, 12, 226, 296, 13, GRIS, FOND, TextSize::Default, TextAlign::Center);
    strlcpy(expandedCache.status, status, sizeof(expandedCache.status));
  }
  if (changed || due) {
    visor.render(view.state, *frame, 72, 52, 176, 96);
    multi.markPushed(static_cast<uint8_t>(index), now);
  }
}

BuddyViewMode desiredView() {
  if (multi.count() < 2) return BuddyViewMode::FullScreen;
  return multi.hasSelection() ? BuddyViewMode::Expanded : BuddyViewMode::MultiGrid;
}

}  // namespace

void buddySerialBegin() {
  animation.begin(millis());
#if !BUDDY_MEMORY_DIAG
  Preferences preferences;
  uint32_t boot = esp_random();
  if (preferences.begin("opencode")) {
    const uint32_t next = preferences.getUInt("boot", 0) + 1;
    if (preferences.putUInt("boot", next)) boot = next;
  }
  bridgeLink.begin(millis(), boot);
#endif
}

void buddySerialPoll() {
#if !BUDDY_MEMORY_DIAG
  bridgeLink.poll(Serial, millis());
#endif
}

const buddy::StateManager& buddyModel() {
  return bridgeLink.state();
}

bool buddyConnected() {
  return bridgeLink.connected();
}

buddy::SmartBuddy& buddySmartController() {
  static buddy::SmartBuddy controller;
  return controller;
}

bool buddyMultiVisible() {
  const buddy::SessionBoard& board = bridgeLink.state().sessions();
  if (!board.known) return false;
  uint8_t connected = 0;
  for (uint8_t i = 0; i < board.count && i < buddy::kMultiBuddyMax; ++i) {
    if (!board.rows[i].disconnected) ++connected;
  }
  return connected >= 2;
}

bool buddyExpandedActive() {
  return viewMode == BuddyViewMode::Expanded && multi.hasSelection();
}

void buddyCloseExpanded() {
  multi.clearSelection();
}

void buddyBegin(bool) {
  forceFullRedraw = true;
  buddyUpdate(nullptr);
}

void buddyUpdate(const TouchPoint* tap) {
  const uint32_t now = millis();
  const auto& model = bridgeLink.state();
  const bool connected = bridgeLink.connected();
  const bool quiet = bridgeLink.quiet();
  multi.update(now, model, connected, quiet, bridgeLink.handshakeEpoch());

  if (tap != nullptr && multi.count() >= 2 && !multi.hasSelection()) {
    const uint8_t count = multi.count();
    for (uint8_t i = 0; i < count; ++i) {
      const buddy::MultiCellRect cell = buddy::multiCellRect(count, i);
      if (cell.contains(tap->x, tap->y)) {
        if (multi.select(multi.info(i).alias)) forceFullRedraw = true;
        break;
      }
    }
  }

  const BuddyViewMode desired = desiredView();
  const bool layoutChanged = forceFullRedraw || desired != viewMode ||
                             (desired == BuddyViewMode::MultiGrid &&
                              multi.count() != drawnVisibleCount);
  if (layoutChanged) {
    viewMode = desired;
    drawnVisibleCount = multi.count();
    forceFullRedraw = false;
    switch (viewMode) {
      case BuddyViewMode::FullScreen: beginFullScreen(); break;
      case BuddyViewMode::MultiGrid: beginMultiGrid(); break;
      case BuddyViewMode::Expanded: expandedCache.valid = false; break;
    }
  }

  switch (viewMode) {
    case BuddyViewMode::FullScreen: updateFullScreen(now, model, connected); break;
    case BuddyViewMode::MultiGrid: updateMultiGrid(now); break;
    case BuddyViewMode::Expanded: updateExpanded(now, model, connected); break;
  }
}

void buddyDrawNotification(buddy::SmartNotificationKind kind) {
  if (kind == buddy::SmartNotificationKind::None) return;
  uint16_t color = AMBRE;
  switch (kind) {
    case buddy::SmartNotificationKind::Permission: color = AMBRE; break;
    case buddy::SmartNotificationKind::UserInput: color = PINK; break;
    case buddy::SmartNotificationKind::Error: color = ROUGE; break;
    case buddy::SmartNotificationKind::TaskComplete: color = VERT; break;
    case buddy::SmartNotificationKind::None: break;
  }
  tft.fillRoundRect(8, 176, 304, 58, 8, FOND);
  tft.drawRoundRect(8, 176, 304, 58, 8, color);
  tft.fillRect(18, 176, 284, 2, color);
  texteAjuste(buddy::smartNotificationTitle(kind), 18, 182, 214, 20,
              color, FOND, TextSize::Small);
  texteAjuste(notificationSubtitle(kind), 18, 204, 214, 16,
              GRIS, FOND, TextSize::Default);
  tft.fillRoundRect(BuddyNoticeClose.x, BuddyNoticeClose.y,
                    BuddyNoticeClose.w, BuddyNoticeClose.h, 4, CARTE);
  tft.drawRoundRect(BuddyNoticeClose.x, BuddyNoticeClose.y,
                    BuddyNoticeClose.w, BuddyNoticeClose.h, 4, color);
  texteAjuste("FERMER", BuddyNoticeClose.x + 2, BuddyNoticeClose.y + 5,
              BuddyNoticeClose.w - 4, 22, color, CARTE,
              TextSize::Small, TextAlign::Center);
}
