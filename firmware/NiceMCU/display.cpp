#include "console_log.h"
#include "display.h"

#include <Arduino.h>
#include <SPI.h>

#include "board_config.h"

// Le bus SPI de l'ecran est VSPI (SPI3), matrixe sur les broches officielles.
// La carte SD utilise un second bus HSPI (SPI2) : les deux peripheriques ne
// partagent ni MOSI, ni MISO, ni SCLK, ni CS sur cette carte.
Adafruit_ST7789 tft(&SPI, board::kDisplayCs, board::kDisplayDc, -1);

namespace {

void resetShared() {
  pinMode(board::kSharedReset, OUTPUT);
  digitalWrite(board::kSharedReset, LOW);
  delay(20);
  digitalWrite(board::kSharedReset, HIGH);
  delay(50);
}

}  // namespace

bool displayBegin() {
  pinMode(board::kBacklight, OUTPUT);
  digitalWrite(board::kBacklight, LOW);

  // Le reset est commun a l'ecran et au tactile. On le pulse une seule fois
  // avant d'initialiser les deux peripheriques.
  resetShared();

  SPI.begin(board::kDisplayClock, -1, board::kDisplayMosi, board::kDisplayCs);
  tft.init(board::kPanelWidth, board::kPanelHeight, SPI_MODE0);
  tft.setSPISpeed(board::kDisplayHz);
  tft.setRotation(board::kDisplayRotation);
  tft.invertDisplay(board::kDisplayInvert);
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextWrap(false);
  displaySetBacklight(true);

  BUDDY_LOG(printf("Ecran ST7789 : %u x %u natif, rotation %u -> %d x %d, %lu Hz.\n",
                (unsigned)board::kPanelWidth, (unsigned)board::kPanelHeight,
                (unsigned)board::kDisplayRotation,
                (int)tft.width(), (int)tft.height(),
                (unsigned long)board::kDisplayHz));
  return true;
}

void displaySetBacklight(bool on) {
  digitalWrite(board::kBacklight, on ? HIGH : LOW);
}
