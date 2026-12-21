#include "console_log.h"
#include "touch.h"

#include <Arduino.h>
#include <Wire.h>

#include "board_config.h"

namespace {

constexpr uint8_t kRegisterFinger = 0x02;
constexpr uint8_t kRegisterChipId = 0xA7;

uint16_t dernierBrutX = 0;
uint16_t dernierBrutY = 0;
int16_t dernierEcranX = 0;
int16_t dernierEcranY = 0;

bool lirePaquet(uint8_t* donnees, uint8_t longueur) {
  Wire.beginTransmission(board::kTouchAddress);
  Wire.write(kRegisterFinger);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  const uint8_t recus = Wire.requestFrom(
    static_cast<uint8_t>(board::kTouchAddress), longueur);
  if (recus != longueur) {
    while (Wire.available() > 0) {
      Wire.read();
    }
    return false;
  }

  for (uint8_t i = 0; i < longueur; i++) {
    donnees[i] = static_cast<uint8_t>(Wire.read());
  }
  return true;
}

uint8_t lireOctet(uint8_t registre) {
  Wire.beginTransmission(board::kTouchAddress);
  Wire.write(registre);
  if (Wire.endTransmission(false) != 0) {
    return 0;
  }
  if (Wire.requestFrom(static_cast<uint8_t>(board::kTouchAddress),
                       static_cast<uint8_t>(1)) != 1) {
    return 0;
  }
  return static_cast<uint8_t>(Wire.read());
}

int16_t borner(int32_t valeur, int16_t minimum, int16_t maximum) {
  if (valeur < minimum) return minimum;
  if (valeur > maximum) return maximum;
  return static_cast<int16_t>(valeur);
}

}  // namespace

bool touchBegin() {
  pinMode(board::kTouchIrq, INPUT);
  Wire.begin(board::kTouchSda, board::kTouchScl, board::kTouchHz);
  Wire.setClock(board::kTouchHz);
  delay(50);

  const uint8_t identifiant = lireOctet(kRegisterChipId);
  BUDDY_LOG(printf("Tactile CST816D : I2C SDA=%d SCL=%d IRQ=%d adresse=0x%02X",
                board::kTouchSda, board::kTouchScl, board::kTouchIrq,
                (unsigned)board::kTouchAddress));
  if (identifiant != 0 && identifiant != 0xFF) {
    BUDDY_LOG(printf(" chipID=0x%02X", (unsigned)identifiant));
  }
  BUDDY_LOG(println());

  // Une lecture de paquet valide vaut mieux qu'un identifiant de chip :
  // certains modules CST816D renvoient une valeur differente de 0xB5.
  uint8_t paquet[5] = {};
  const bool lectureOk = lirePaquet(paquet, sizeof(paquet));
  BUDDY_LOG(printf("Tactile : premiere lecture %s.\n", lectureOk ? "OK" : "ECHEC"));
  return lectureOk;
}

void touchMap(uint16_t rawX, uint16_t rawY, int16_t& x, int16_t& y) {
  int32_t mx = rawX;
  int32_t my = rawY;
  int32_t maxX = board::kPanelWidth - 1;
  int32_t maxY = board::kPanelHeight - 1;

  if (board::kTouchSwapXY) {
    const int32_t temporaire = mx;
    mx = my;
    my = temporaire;
    maxX = board::kPanelHeight - 1;
    maxY = board::kPanelWidth - 1;
  }
  if (board::kTouchInvertX) mx = maxX - mx;
  if (board::kTouchInvertY) my = maxY - my;

  x = borner(mx, 0, board::kScreenWidth - 1);
  y = borner(my, 0, board::kScreenHeight - 1);
}

TouchPoint touchRead() {
  TouchPoint point;
  uint8_t paquet[5] = {};

  if (!lirePaquet(paquet, sizeof(paquet))) {
    point.readOk = false;
    point.pressed = false;
    point.rawX = dernierBrutX;
    point.rawY = dernierBrutY;
    point.x = dernierEcranX;
    point.y = dernierEcranY;
    return point;
  }

  point.readOk = true;
  if (paquet[0] == 0) {
    // Aucun doigt : conserver les dernieres coordonnees pour l'affichage.
    point.pressed = false;
    point.rawX = dernierBrutX;
    point.rawY = dernierBrutY;
    point.x = dernierEcranX;
    point.y = dernierEcranY;
    return point;
  }

  const uint16_t brutX = static_cast<uint16_t>(
    ((paquet[1] & 0x0F) << 8) | paquet[2]);
  const uint16_t brutY = static_cast<uint16_t>(
    ((paquet[3] & 0x0F) << 8) | paquet[4]);

  int16_t ecranX = 0;
  int16_t ecranY = 0;
  touchMap(brutX, brutY, ecranX, ecranY);

  dernierBrutX = brutX;
  dernierBrutY = brutY;
  dernierEcranX = ecranX;
  dernierEcranY = ecranY;

  point.pressed = true;
  point.rawX = brutX;
  point.rawY = brutY;
  point.x = ecranX;
  point.y = ecranY;
  return point;
}
