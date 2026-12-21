#include "opencode.h"

#include <Arduino.h>
#include <Preferences.h>
#include <algorithm>
#include "companion.h"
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

enum class BuddyViewMode : uint8_t { FullScreen, MultiGrid, Expanded, Waiting };
BuddyViewMode viewMode = BuddyViewMode::FullScreen;
uint8_t drawnVisibleCount = 0;
uint8_t drawnGridAdditional = 0;
buddy::SmartMode drawnGridMode = buddy::SmartMode::Auto;

struct Expression {
  const char* label;
  uint16_t color;
};

constexpr Expression expressions[] = {
  {"Hors ligne", GRIS},
  {"Disponible", CYAN},
  {"Reflexion", BLEU_ETH},
  {"Redaction", CYAN},
  {"En action", CYAN},
  {"Autorisation requise", AMBRE},
  {"Reponse attendue", PINK},
  {"Termine", VERT},
  {"Erreur", ROUGE},
  {"Compactage", BLEU_ETH},
  {"Nouvel essai", AMBRE},
  {"Interrompu", PINK}
};
static_assert(sizeof(expressions) / sizeof(Expression) == unsigned(BuddyState::Count));

const char* stateLabel(BuddyState state) {
  return expressions[unsigned(state)].label;
}

const char* compactStateLabel(BuddyState state) {
  switch (state) {
    case BuddyState::PermissionRequired: return "Accord ?";
    case BuddyState::Retrying: return "Reprise";
    case BuddyState::Compacting: return "Condense";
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
  return buddy::Companion::accent(view.colorIndex);
}

buddy::Companion face;
uint32_t transitionStart;
int transitionId = -1;

int rebound(uint8_t id) {
  const uint32_t age = millis() - transitionStart;
  if (transitionId != id || age >= 320 || bridgeLink.quiet()) return 0;
  return age < 120 ? int(age)/40 : (320-int(age))/66;
}

void headerButton(const Rect& r, const char* text) {
  tft.fillRoundRect(r.x + 3, 5, r.w - 6, 26, 10, CARTE);
  texteAjuste(text, r.x + 7, 8, r.w - 14, 20, CYAN, CARTE, TextSize::Default, TextAlign::Center);
}

void drawModeBadge(uint8_t additional = 0) {
  char label[28];
  formatModeBadge(label, sizeof(label), additional);
  texteAjuste(label, BuddyModeButton.x + 6, 8, BuddyModeButton.w - 12, 20,
              CYAN, FOND, TextSize::Small, TextAlign::Center);
}

void drawBackBadge() {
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
  static char lastMode[28]{};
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
    face.render(multi.info(0).colorIndex, state, animation.frame(), 46, 36, 228, 123);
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
  uint32_t image = 0;
};

GridCellCache gridCache[buddy::kMultiBuddyMax];

void invalidateGridCache() {
  for (auto& cache : gridCache) cache = {};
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
  texteAjuste(tokens, cell.x + 8, cell.y + 181, cell.w - 16, 16,
              GRIS, FOND, TextSize::Default, TextAlign::Center);
}

void drawGridFaceOnly(uint8_t index, const buddy::MultiBuddyView& view,
                      const buddy::MultiCellRect& cell, uint8_t count) {
  // Both neighbours share a brief glance window, keeping their own clocks.
  int look = 0;
  const auto& frame = multi.frame(index);
  if (!frame.quiet && view.state == BuddyState::Idle && (index^1) < count) {
    const uint32_t phase = millis()%11900;
    if (phase >= 8500 && phase < 9800) look = index%2 ? -2 : 2;
  }
  const bool dual = count == 2;
  face.render(view.colorIndex, view.state, frame, cell.x + (dual ? 0 : 8),
              cell.y + (dual ? 26 : 0), dual ? 160 : 144, dual ? 112 : 83,
              look, rebound(view.colorIndex), &gridCache[index].image);
}

void drawGridCellFull(uint8_t index, const buddy::MultiBuddyView& view,
                      const buddy::MultiCellRect& cell, uint8_t count) {
  const uint16_t accent = slotAccent(view);
  const uint16_t color = alertColor(view.alert, BLANC);
  const bool dual = count == 2;
  const int y = cell.y + (dual ? 5 : 83);
  drawGridFaceOnly(index, view, cell, count);
  tft.fillRect(cell.x, y, 14, 19, FOND);
  if (view.focus) drawFocusDiamond(cell.x + 8, y + 9);
  texteAjuste(view.alias, cell.x + 15, y, 38, 19, accent, FOND, TextSize::Small);
  if (dual) {
    static const char* const names[] = {"BYTE", "NOVA", "SPARK", "MINT"};
    texteAjuste(names[view.colorIndex], cell.x + 56, y, 96, 19, accent, FOND,
                TextSize::Small, TextAlign::Center);
    texteAjuste(view.model[0] ? view.model : "--", cell.x + 8, cell.y + 164, 144, 16,
                GRIS, FOND, TextSize::Default, TextAlign::Center);
    drawGridTokens(view, cell);
  }
  texteAjuste(compactStateLabel(view.state), cell.x + (dual ? 5 : 55),
              dual ? cell.y + 140 : y, dual ? 150 : 104, 19, color, FOND,
              TextSize::Small, TextAlign::Center);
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
  texteAjuste(view.alias, 12, 158, 52, 14, accent, FOND, TextSize::Small);
  texteAjuste(view.model[0] != '\0' ? view.model : "--", 68, 159, 240, 13,
              GRIS, FOND, TextSize::Default);
  texteAjuste(stateLabel(view.state), 12, 172, 296, 23, border, FOND,
              TextSize::Medium, TextAlign::Center);
  drawExpandedTokens(view);
  drawExpandedGlobal();
  texteAjuste(status, 12, 226, 296, 13, GRIS, FOND, TextSize::Default, TextAlign::Center);
  face.render(view.colorIndex, view.state, frame, 48, 36, 224, 121, 0, rebound(view.colorIndex));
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
    face.render(view.colorIndex, view.state, *frame, 48, 36, 224, 121, 0, rebound(view.colorIndex));
    multi.markPushed(static_cast<uint8_t>(index), now);
  }
}

void drawWaiting() {
  tft.fillScreen(FOND);
  headerButton(AppsButton, "APPS");
  headerButton(DiagButton, "DIAG >");
  tft.drawFastHLine(12, 35, 296, FILET);
  for (int i = -1; i <= 1; ++i)
    tft.fillCircle(160 + i * 16, 99, 4, i ? BLEU_ETH : CYAN);
  texteAjuste("En attente", 12, 117, 296, 30, BLANC, FOND,
              TextSize::Medium, TextAlign::Center);
  texteAjuste("Ouvrez une session OpenCode", 12, 154, 296, 24, CYAN, FOND,
              TextSize::Small, TextAlign::Center);
}

BuddyViewMode desiredView() {
  if (multi.boardKnown() && !multi.count()) return BuddyViewMode::Waiting;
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
  if (multi.hasSelection()) {
    transitionStart = millis();
    transitionId = multi.selectedInfo()->colorIndex;
  }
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
        if (multi.select(multi.info(i).alias)) {
          transitionId = multi.info(i).colorIndex;
          transitionStart = now;
          forceFullRedraw = true;
        }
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
      case BuddyViewMode::Waiting:
        drawWaiting();
        drawModeBadge();
        drawnGridMode = buddySmartController().mode();
        break;
      case BuddyViewMode::FullScreen: beginFullScreen(); break;
      case BuddyViewMode::MultiGrid: beginMultiGrid(); break;
      case BuddyViewMode::Expanded: expandedCache.valid = false; break;
    }
  }

  switch (viewMode) {
    case BuddyViewMode::Waiting:
      if (drawnGridMode != buddySmartController().mode()) {
        drawModeBadge();
        drawnGridMode = buddySmartController().mode();
      }
      break;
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
