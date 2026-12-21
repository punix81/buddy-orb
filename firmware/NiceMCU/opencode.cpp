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
#include "navigation.h"

namespace {

using buddy::BuddyState;
buddy::BridgeLink bridgeLink;
buddy::AnimationEngine animation;
bool repaint = true;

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

// Four indexed colors, 4 224 bytes. Only the animated area crosses SPI each frame.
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

  void render(BuddyState state, const buddy::MotionFrame& frame) {
    memset(pixels, 0, sizeof(pixels));
    const auto& pose = expressions[unsigned(state)];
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

    const uint16_t palette[] = {CARTE, FOND, pose.color, BLANC};
    uint16_t line[Width];
    tft.startWrite();
    tft.setAddrWindow(72, 52, Width, Height);
    for (const auto& row : pixels) {
      for (int x = 0; x < Width; ++x) line[x] = palette[(row[x / 4] >> (2 * (x % 4))) & 3];
      tft.writePixels(line, Width);
    }
    tft.endWrite();
  }

 private:
  uint8_t pixels[Height][Width / 4]{};
};

Visor visor;

void headerButton(const Rect& r, const char* text) {
  tft.drawRect(r.x + 3, 5, r.w - 6, 26, FILET);
  texteAjuste(text, r.x + 4, 8, r.w - 8, 20, CYAN, FOND, TextSize::Default, TextAlign::Center);
}

void drawModeBadge() {
  tft.drawRect(BuddyModeButton.x + 3, 5, BuddyModeButton.w - 6, 26, FILET);
  char label[24];
  snprintf(label, sizeof(label), "BUDDY // %s",
           buddy::smartModeLabel(buddySmartController().mode()));
  texteAjuste(label, BuddyModeButton.x + 6, 8, BuddyModeButton.w - 12, 20,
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

void buddyBegin(bool) {
  tft.fillScreen(FOND);
  headerButton(AppsButton, "APPS");
  headerButton(DiagButton, "DIAG >");
  drawModeBadge();
  tft.drawFastHLine(12, 35, 296, FILET);
  tft.fillRoundRect(47, 44, 226, 112, 24, CARTE);
  tft.drawRoundRect(47, 44, 226, 112, 24, FILET);
  drawMetricsStatic();
  repaint = true;
  buddyUpdate(nullptr);
}

void buddyUpdate(const TouchPoint*) {
  const uint32_t now = millis();
  const auto& model = bridgeLink.state();
  const bool connected = bridgeLink.connected();
  const auto state = connected ? model.state() : BuddyState::Offline;
  animation.tick(now, state, bridgeLink.quiet());
  const bool changed = animation.takeStateChanged();
  const bool due = animation.due(now, animation.intervalMs(state));

  buddy::SmartMetricsText metrics;
  buddy::formatSmartMetrics(model.metrics(), model.sessions(), metrics);
  char status[48];
  formatStatus(model, connected, status, sizeof(status));
  char modeLine[24];
  snprintf(modeLine, sizeof(modeLine), "BUDDY // %s",
           buddy::smartModeLabel(buddySmartController().mode()));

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
    visor.render(state, animation.frame());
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
