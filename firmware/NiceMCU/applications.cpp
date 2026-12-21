#include "navigation.h"

#include <cstdio>

#include "dashboard_draw.h"
#include "display.h"
#include "opencode.h"

void drawApplications() {
  tft.fillScreen(FOND);
  tft.drawRect(3, 5, AppsButton.w - 6, 26, FILET);
  texteAjuste("< Retour", 5, 8, 54, 20, CYAN, FOND, TextSize::Default, TextAlign::Center);
  texteAjuste("Applications", 68, 8, 88, 20, BLANC, FOND, TextSize::Default);
  char modeLabel[28];
  snprintf(modeLabel, sizeof(modeLabel), "MODE %s",
           buddy::smartModeLabel(buddySmartController().mode()));
  tft.drawRect(AppsModeButton.x, AppsModeButton.y,
               AppsModeButton.w, AppsModeButton.h, FILET);
  texteAjuste(modeLabel, AppsModeButton.x + 2, AppsModeButton.y + 2,
              AppsModeButton.w - 4, AppsModeButton.h - 4,
              CYAN, FOND, TextSize::Default, TextAlign::Center);
  tft.drawFastHLine(12, 36, 296, FILET);
  for (const auto& app : Applications) {
    const Rect& r = app.bounds;
    const uint16_t accent = app.view ? CYAN : FILET;
    tft.fillRect(r.x, r.y, r.w, r.h, CARTE);
    tft.drawRect(r.x, r.y, r.w, r.h, accent);
    tft.fillRect(r.x, r.y + 12, 3, 30, accent);
    texteAjuste(app.name, r.x + 14, r.y + 14, 194, 26,
                app.view ? BLANC : GRIS, CARTE, TextSize::Small);
    texteAjuste(app.view ? "OUVRIR >" : "A VENIR", r.x + 210, r.y + 17, 72, 20,
                app.view ? CYAN : GRIS, CARTE, TextSize::Default, TextAlign::Center);
  }
}
