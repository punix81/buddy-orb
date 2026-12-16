#include "crypto_controls.h"

#include <cstdio>
#include <cstring>

#include "crypto_preferences.h"
#include "dashboard_draw.h"
#include "display.h"
#include "logic.h"

namespace {

constexpr Rect UpperTab = {12, 34, 145, 39};
constexpr Rect LowerTab = {163, 34, 145, 39};
constexpr Rect Save = {198, 113, 110, 37};
constexpr Rect Cancel = {198, 155, 110, 37};
constexpr Rect Disable = {198, 197, 110, 37};
constexpr Rect Close = {86, 172, 148, 48};
constexpr char Keys[] = "123456789.0<";

struct ThresholdEditor {
  CryptoAsset asset = CryptoAsset::Bitcoin;
  AlertDirection direction = AlertDirection::Upper;
  char drafts[2][11]{};

  auto& amount() { return drafts[static_cast<unsigned>(direction)]; }
};

ThresholdEditor editor;

const char* symbol(CryptoAsset asset) {
  return asset == CryptoAsset::Bitcoin ? "BTC" : "ETH";
}

uint16_t accent(CryptoAsset asset) {
  return asset == CryptoAsset::Bitcoin ? AMBRE : BLEU_ETH;
}

void control(const Rect& r, const char* label, uint16_t ink, uint16_t bg = CARTE) {
  tft.fillRect(r.x, r.y, r.w, r.h, bg);
  tft.drawRect(r.x, r.y, r.w, r.h, ink);
  texteAjuste(label, r.x + 4, r.y + (r.h - 24) / 2, r.w - 8, 24,
              ink, bg, TextSize::Small, TextAlign::Center);
}

Rect keyBounds(unsigned key) {
  return {int16_t(12 + (key % 3) * 61), int16_t(113 + (key / 3) * 31), 57, 30};
}

void formatThreshold(uint32_t cents, char* amount, size_t size) {
  if (cents > PriceThreshold::MaxCents) {
    snprintf(amount, size, "--");
    return;
  }
  snprintf(amount, size, "%lu.%02lu", static_cast<unsigned long>(cents / 100),
           static_cast<unsigned long>(cents % 100));
}

void drawInput(const char* error = "") {
  const auto threshold = cryptoThreshold(editor.asset, editor.direction);
  const auto& amount = editor.amount();
  texteAjuste(amount[0] ? amount : "--", 12, 77, 174, 29,
              BLANC, FOND, TextSize::Medium);
  texteAjuste(error[0] ? error : threshold.enabled ? "ACTIF / CHF" : "INACTIF / CHF",
              198, 77, 110, 29, error[0] ? ROUGE : GRIS, FOND);
}

void selectDirection(AlertDirection direction) {
  editor.direction = direction;
  const auto ink = accent(editor.asset);
  control(UpperTab, "Seuil haut", direction == AlertDirection::Upper ? ink : GRIS);
  control(LowerTab, "Seuil bas", direction == AlertDirection::Lower ? ink : GRIS);
  drawInput();
}

void editAmount(char key) {
  auto& amount = editor.amount();
  const size_t length = strlen(amount);
  const char* point = strchr(amount, '.');
  if (key == '<') {
    if (length) amount[length - 1] = '\0';
  } else if (key == '.') {
    if (!length) strcpy(amount, "0.");
    else if (!point) strcpy(amount + length, ".");
  } else if (!point && length == 1 && amount[0] == '0') {
    amount[0] = key;
  } else if (point ? strlen(point + 1) < 2 : length < 7) {
    amount[length] = key;
    amount[length + 1] = '\0';
  }
  drawInput();
}

uint32_t inputCents() {
  uint32_t francs = 0, cents = 0;
  const char* digit = editor.amount();
  for (; *digit && *digit != '.'; ++digit) francs = francs * 10 + (*digit - '0');
  if (*digit == '.' && *++digit) {
    cents = (*digit++ - '0') * 10;
    if (*digit) cents += *digit - '0';
  }
  return francs * 100 + cents;
}

}  // namespace

void drawPrivacyButton(const Rect& r, CryptoPrivacy privacy) {
  const int16_t x = r.x + r.w / 2;
  const int16_t y = r.y + r.h / 2;
  const uint16_t ink = privacy.hidden() ? GRIS : CYAN;
  // Replace only the pupil and slash area on toggles.
  tft.fillRect(x - 15, y - 10, 31, 21, FOND);
  tft.drawRoundRect(r.x + 3, r.y + 3, r.w - 6, r.h - 6, 3, FILET);
  tft.drawLine(x - 12, y, x - 6, y - 5, ink);
  tft.drawFastHLine(x - 6, y - 5, 13, ink);
  tft.drawLine(x + 6, y - 5, x + 12, y, ink);
  tft.drawLine(x - 12, y, x - 6, y + 5, ink);
  tft.drawFastHLine(x - 6, y + 5, 13, ink);
  tft.drawLine(x + 6, y + 5, x + 12, y, ink);
  tft.fillCircle(x, y, 3, ink);
  if (privacy.hidden()) {
    tft.drawLine(x - 12, y + 9, x + 12, y - 9, FOND);
    tft.drawLine(x - 12, y + 8, x + 12, y - 10, PINK);
  }
}

void openThresholdEditor(CryptoAsset asset) {
  editor.asset = asset;
  tft.fillScreen(FOND);
  char title[32];
  snprintf(title, sizeof(title), "%s / Alertes de prix", symbol(asset));
  texteAjuste(title, 12, 4, 296, 25, accent(asset), FOND, TextSize::Small);
  for (unsigned i = 0; i < 2; ++i) {
    const auto threshold = cryptoThreshold(asset, static_cast<AlertDirection>(i));
    auto& draft = editor.drafts[i];
    draft[0] = '\0';
    if (threshold.cents) formatThreshold(threshold.cents, draft, sizeof(draft));
  }
  selectDirection(AlertDirection::Upper);
  for (unsigned i = 0; i < sizeof(Keys) - 1; ++i) {
    const char label[] = {Keys[i], '\0'};
    control(keyBounds(i), label, CYAN);
  }
  control(Save, "Enregistrer", accent(asset));
  control(Cancel, "Annuler", GRIS);
  control(Disable, "Desactiver", PINK);
}

bool touchThresholdEditor(int16_t x, int16_t y) {
  if (Cancel.contient(x, y)) return true;
  if (UpperTab.contient(x, y)) selectDirection(AlertDirection::Upper);
  if (LowerTab.contient(x, y)) selectDirection(AlertDirection::Lower);
  if (Save.contient(x, y) || Disable.contient(x, y)) {
    const bool enable = Save.contient(x, y);
    const uint32_t cents = enable ? inputCents() : cryptoThreshold(editor.asset, editor.direction).cents;
    if (enable && (!cents || cents > PriceThreshold::MaxCents)) {
      drawInput("MONTANT INVALIDE");
      return false;
    }
    if (setCryptoThreshold(editor.asset, editor.direction, {cents, enable})) return true;
    drawInput("ECHEC NVS");
  }
  for (unsigned i = 0; i < sizeof(Keys) - 1; ++i) {
    if (keyBounds(i).contient(x, y)) {
      editAmount(Keys[i]);
      break;
    }
  }
  return false;
}

void drawPriceAlert(const PriceAlert& alert) {
  const auto color = accent(alert.asset);
  tft.fillScreen(FOND);
  tft.drawRect(8, 10, 304, 222, FILET);
  tft.drawFastHLine(8, 10, 112, color);
  tft.drawFastHLine(200, 231, 112, color);
  char text[56], amount[40];
  snprintf(text, sizeof(text), "%s / Alerte de prix", symbol(alert.asset));
  texteAjuste(text, 20, 19, 280, 28, color, FOND, TextSize::Medium);
  const bool upper = alert.direction == AlertDirection::Upper;
  texteAjuste(upper ? "Hausse / seuil haut franchi" : "Baisse / seuil bas franchi",
              20, 53, 280, 24, upper ? VERT : ROUGE, FOND, TextSize::Small);
  formaterMontant(alert.price, amount, sizeof(amount));
  snprintf(text, sizeof(text), "%s CHF", amount);
  texteAjuste(text, 20, 85, 280, 37, BLANC, FOND, TextSize::Large);
  formatThreshold(alert.cents, amount, sizeof(amount));
  snprintf(text, sizeof(text), "Seuil  %s CHF", amount);
  texteAjuste(text, 20, 129, 280, 25, GRIS, FOND, TextSize::Small);
  control(Close, "Fermer", color);
}

bool touchPriceAlert(int16_t x, int16_t y) {
  return Close.contient(x, y);
}
