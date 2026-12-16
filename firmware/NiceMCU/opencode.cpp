#include "opencode.h"

#include <Arduino.h>
#include <Preferences.h>
#include <algorithm>
#include <cmath>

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
    const int phase = frame.quiet ? 240 : std::min<uint32_t>(frame.age, 240);
    const int drift = frame.quiet ? 0 : int(3 * sinf((frame.elapsedMs % 4800) * 0.001309f));
    const bool busy = state == BuddyState::Thinking || state == BuddyState::Working;
    const int step = frame.quiet ? 1 : frame.activityStep;
    const int glance = busy ? (step - 1) * 5 : 0;
    const int height = previous.height + (pose.height - previous.height) * phase / 240;
    const int h = height - (height - 6) * frame.lid / 255;
    const int tilt = previous.tilt + (pose.tilt - previous.tilt) * phase / 240;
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
    for (int i = 0; i < 3; ++i) {
      const int x = 76 + 12 * i;
      if (state == BuddyState::Thinking) fillCircle(x, 81, i == step ? 4 : 2, Accent);
      else if (busy || state == BuddyState::Generating || state == BuddyState::Compacting)
        fillRoundRect(x - 4, 79, 8, 4, 2, i == step ? Shine : Accent);
    }
    if (state == BuddyState::PermissionRequired || state == BuddyState::UserInputRequired)
      drawCircle(88, 81, 5, Accent);
    if (state == BuddyState::Idle || state == BuddyState::Success || state == BuddyState::Error) {
      const int bend = state == BuddyState::Error ? -5 : 5;
      drawLine(75, 80, 88, 80 + bend, Accent);
      drawLine(88, 80 + bend, 101, 80, Accent);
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

void buddyBegin(bool) {
  tft.fillScreen(FOND);
  headerButton(AppsButton, "APPS");
  headerButton(DiagButton, "DIAG >");
  texteAjuste("OpenCode Buddy", 66, 6, 188, 23, BLANC, FOND, TextSize::Small, TextAlign::Center);
  tft.drawFastHLine(12, 35, 296, FILET);
  tft.fillRoundRect(47, 44, 226, 112, 24, CARTE);
  tft.drawRoundRect(47, 44, 226, 112, 24, FILET);
  repaint = true;
  buddyUpdate(nullptr);
}

void buddyUpdate(const TouchPoint*) {
  const uint32_t now = millis();
  const auto& model = bridgeLink.state();
  const auto state = bridgeLink.connected() ? model.state() : BuddyState::Offline;
  animation.tick(now, state, bridgeLink.quiet());
  const bool changed = animation.takeStateChanged();
  if (!repaint && !changed && !animation.due(now, animation.intervalMs(state))) return;
  const auto& pose = expressions[unsigned(state)];
  visor.render(state, animation.frame());
  static char lastStatus[48]{};
#if BUDDY_MEMORY_DIAG
  const char* status = "USB / DIAGNOSTIC";
#else
  char status[sizeof(lastStatus)];
  if (!bridgeLink.connected()) strlcpy(status, "USB / EN ATTENTE DU BRIDGE", sizeof(status));
  else if (model.mockSource()) strlcpy(status, "USB / SIMULATION", sizeof(status));
  else if (model.opencode() == buddy::OpenCodeState::Offline)
    strlcpy(status, "USB / OPENCODE HORS LIGNE", sizeof(status));
  else if (model.versions().opencodeKnown)
    snprintf(status, sizeof(status), "USB / OPENCODE %s", model.versions().opencode);
  else strlcpy(status, "USB / BRIDGE CONNECTE", sizeof(status));
#endif
  if (repaint || changed || strcmp(status, lastStatus)) {
    texteAjuste(pose.label, 12, 167, 296, 30, pose.color, FOND, TextSize::Medium, TextAlign::Center);
    texteAjuste(status, 12, 206, 296, 20, GRIS, FOND, TextSize::Default, TextAlign::Center);
    strlcpy(lastStatus, status, sizeof(lastStatus));
  }
  repaint = false;
  animation.markPushed(now);
}
