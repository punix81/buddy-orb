#include "diagnostic.h"

#include <Arduino.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>

#include "board_config.h"
#include "display.h"
#include "state.h"
#include "storage.h"
#include "touch.h"

namespace {

constexpr uint16_t FOND = 0x0843;       // bleu nuit
constexpr uint16_t ENTETE = 0x10C7;     // bleu nuit plus clair
constexpr uint16_t CYAN = 0x2FDF;
constexpr uint16_t VERT = 0x47F5;
constexpr uint16_t ROUGE = 0xFAAA;
constexpr uint16_t GRIS = 0x8496;
constexpr uint16_t BLANC = 0xEFFF;

constexpr int16_t GAUCHE = 48;
constexpr int16_t DROITE = 272;
constexpr int16_t LARGEUR_TEXTE = DROITE - GAUCHE;

constexpr int16_t COINS[4][2] = {
  {24, 24}, {296, 24}, {24, 216}, {296, 216}
};
constexpr int16_t RAYON_COIN = 16;
constexpr int16_t RAYON_APPUI = 24;

constexpr int16_t RAZ_X = 136;
constexpr int16_t RAZ_Y = 222;
constexpr int16_t RAZ_L = 48;
constexpr int16_t RAZ_H = 12;

constexpr int16_t DASH_X = 80;
constexpr int16_t DASH_Y = 222;
constexpr int16_t DASH_L = 40;
constexpr int16_t DASH_H = 12;

bool coinsOk[4] = {false, false, false, false};
bool tousCoinsOk = false;
bool dernierePression = false;
bool derniereLectureOk = true;
uint16_t dernierBrutX = 0;
uint16_t dernierBrutY = 0;
StorageStatus stockage;

void ligneStatut(int16_t y, const char* texte, uint16_t couleur) {
  tft.fillRect(GAUCHE, y - 1, LARGEUR_TEXTE, 9, FOND);
  tft.setFont(nullptr);
  tft.setTextSize(1);
  tft.setTextColor(couleur);
  tft.setCursor(GAUCHE, y);
  tft.print(texte);
}

void dessinerCoin(uint8_t index) {
  const int16_t cx = COINS[index][0];
  const int16_t cy = COINS[index][1];
  const uint16_t couleur = coinsOk[index] ? VERT : CYAN;

  tft.fillCircle(cx, cy, RAYON_COIN, coinsOk[index] ? VERT : FOND);
  tft.drawCircle(cx, cy, RAYON_COIN, couleur);
  tft.drawCircle(cx, cy, RAYON_COIN - 1, coinsOk[index] ? VERT : GRIS);

  tft.setFont(nullptr);
  tft.setTextSize(1);
  tft.setTextColor(coinsOk[index] ? BLANC : CYAN);
  if (coinsOk[index]) {
    tft.setCursor(cx - 6, cy - 4);
    tft.print("OK");
  } else {
    tft.setCursor(cx - 2, cy - 4);
    tft.print(index + 1);
  }
}

void dessinerCoins() {
  for (uint8_t i = 0; i < 4; i++) {
    dessinerCoin(i);
  }
}

void dessinerEtatCoins() {
  char texte[64];
  snprintf(texte, sizeof(texte), "COINS 1:%s 2:%s 3:%s 4:%s",
           coinsOk[0] ? "OK" : "--", coinsOk[1] ? "OK" : "--",
           coinsOk[2] ? "OK" : "--", coinsOk[3] ? "OK" : "--");
  ligneStatut(204, texte, tousCoinsOk ? VERT : BLANC);
}

void dessinerResultat() {
  if (tousCoinsOk) {
    ligneStatut(214, "TACTILE 4/4 OK", VERT);
  } else {
    ligneStatut(214, "TOUCHEZ LES 4 COINS 1-4", GRIS);
  }
}

void dessinerPageStatique() {
  tft.fillScreen(FOND);
  tft.fillRect(0, 0, 320, 28, ENTETE);
  tft.drawFastHLine(0, 28, 320, CYAN);
  tft.drawRect(1, 1, 318, 238, GRIS);

  tft.setFont(nullptr);
  tft.setTextSize(2);
  tft.setTextColor(BLANC);
  tft.setCursor(GAUCHE, 4);
  tft.print("BUDDY ORB");

  tft.setTextSize(1);
  tft.setTextColor(CYAN);
  tft.setCursor(GAUCHE, 20);
  tft.print("DIAGNOSTIC NICEMCU 320x240");

  char enteteEcran[48];
  snprintf(enteteEcran, sizeof(enteteEcran), "ECRAN ST7789 320x240 ROT%u",
           (unsigned)board::kDisplayRotation);
  ligneStatut(34, enteteEcran, BLANC);

  dessinerCoins();

  // Test de lisibilite : barres RVB, niveaux de gris et trois tailles de
  // police, dont les polices utilisees par l'interface crypto.
  const uint16_t couleurs[8] = {
    ST77XX_RED, ST77XX_GREEN, ST77XX_BLUE, ST77XX_WHITE,
    ST77XX_BLACK, ST77XX_YELLOW, ST77XX_CYAN, ST77XX_MAGENTA
  };
  for (uint8_t i = 0; i < 8; i++) {
    tft.fillRect(GAUCHE + i * 28, 104, 28, 14, couleurs[i]);
  }
  tft.drawRect(GAUCHE, 104, 224, 14, BLANC);

  for (uint8_t i = 0; i < 32; i++) {
    const uint8_t niveau = static_cast<uint8_t>(i * 255 / 31);
    tft.fillRect(GAUCHE + i * 7, 122, 7, 10,
                 tft.color565(niveau, niveau, niveau));
  }
  tft.drawRect(GAUCHE, 122, 224, 10, BLANC);

  tft.setFont(&FreeSansBold9pt7b);
  tft.setTextColor(BLANC);
  tft.setCursor(GAUCHE, 146);
  tft.print("FreeSans 9pt");

  tft.setFont(&FreeSansBold12pt7b);
  tft.setCursor(GAUCHE, 166);
  tft.print("FreeSans12");

  tft.setFont(&FreeSansBold18pt7b);
  tft.setCursor(GAUCHE, 196);
  tft.print("18pt ABC 123");
  tft.setFont(nullptr);

  tft.setTextSize(1);
  tft.setTextColor(GRIS);
  tft.setCursor(GAUCHE, 94);
  tft.print("TACTILE : touchez les coins 1-4");

  tft.drawRect(RAZ_X, RAZ_Y, RAZ_L, RAZ_H, GRIS);
  tft.setTextColor(GRIS);
  tft.setCursor(RAZ_X + 12, RAZ_Y + 2);
  tft.print("RAZ");

  tft.drawRect(DASH_X, DASH_Y, DASH_L, DASH_H, GRIS);
  tft.setCursor(DASH_X + 6, DASH_Y + 2);
  tft.print("DASH");

  dessinerEtatCoins();
  dessinerResultat();
}

void rafraichirStatut() {
  char texte[80];

  if (stockage.mounted) {
    snprintf(texte, sizeof(texte), "SD OK CS%d %luMHz %lluMo",
             stockage.csPin, (unsigned long)(stockage.frequency / 1000000),
             (unsigned long long)stockage.cardSizeMB);
    ligneStatut(44, texte, VERT);
  } else {
    ligneStatut(44, "SD ECHEC (CS5/27, 10/4MHz)", ROUGE);
  }

  if (!stockage.mounted) {
    ligneStatut(54, "CFG non verifie (SD absente)", GRIS);
  } else if (!stockage.configPresent) {
    ligneStatut(54, "CFG /config.json absent", GRIS);
  } else if (!stockage.configReadable) {
    ligneStatut(54, "CFG /config.json illisible", ROUGE);
  } else if (!stockage.configValid) {
    snprintf(texte, sizeof(texte), "CFG REFUSEE %.22s", stockage.configError);
    ligneStatut(54, texte, ROUGE);
  } else {
    snprintf(texte, sizeof(texte), "CFG OK %lu octets",
             (unsigned long)stockage.configBytes);
    ligneStatut(54, texte, VERT);
  }

  if (!stockage.configValid) {
    ligneStatut(64, "WIFI non verifie", GRIS);
    ligneStatut(74, "CRYPTO ?", GRIS);
  } else {
    ligneStatut(64, config.wifiConfiguree
                 ? "WIFI configure (SSID masque)"
                 : "WIFI non configure",
                 config.wifiConfiguree ? CYAN : GRIS);
    snprintf(texte, sizeof(texte), "CRYPTO %u", (unsigned)nombreCryptos);
    ligneStatut(74, texte, BLANC);
  }
}

void afficherTactile(const TouchPoint& point) {
  char texte[64];
  if (!point.readOk) {
    ligneStatut(84, "TOUCH I2C ECHEC", ROUGE);
    return;
  }
  if (point.pressed) {
    snprintf(texte, sizeof(texte), "TOUCH %u,%u > %d,%d",
             (unsigned)point.rawX, (unsigned)point.rawY, point.x, point.y);
  } else {
    snprintf(texte, sizeof(texte), "TOUCH REL %u,%u > %d,%d",
             (unsigned)point.rawX, (unsigned)point.rawY, point.x, point.y);
  }
  ligneStatut(84, texte, point.pressed ? CYAN : GRIS);
}

void verifierCoin(const TouchPoint& point) {
  for (uint8_t i = 0; i < 4; i++) {
    if (coinsOk[i]) continue;
    const int32_t dx = static_cast<int32_t>(point.x) - COINS[i][0];
    const int32_t dy = static_cast<int32_t>(point.y) - COINS[i][1];
    if (dx * dx + dy * dy > RAYON_APPUI * RAYON_APPUI) continue;

    coinsOk[i] = true;
    dessinerCoin(i);
    dessinerEtatCoins();
    Serial.printf("TOUCH COIN %u OK (brut=%u,%u ecran=%d,%d).\n",
                  (unsigned)(i + 1), (unsigned)point.rawX, (unsigned)point.rawY,
                  point.x, point.y);

    if (!tousCoinsOk && coinsOk[0] && coinsOk[1] && coinsOk[2] && coinsOk[3]) {
      tousCoinsOk = true;
      dessinerResultat();
      Serial.println("TOUCH 4/4 OK : les quatre coins sont valides.");
    }
    return;
  }
}

void verifierRaz(const TouchPoint& point) {
  if (point.x < RAZ_X - 6 || point.x > RAZ_X + RAZ_L + 6 ||
      point.y < RAZ_Y - 6 || point.y > RAZ_Y + RAZ_H + 6) {
    return;
  }

  for (uint8_t i = 0; i < 4; i++) {
    coinsOk[i] = false;
  }
  tousCoinsOk = false;
  dessinerCoins();
  dessinerEtatCoins();
  dessinerResultat();
  Serial.println("TOUCH RAZ : compteur des coins remis a zero.");
}

bool verifierDash(const TouchPoint& point) {
  if (point.x < DASH_X - 6 || point.x > DASH_X + DASH_L + 6 ||
      point.y < DASH_Y - 6 || point.y > DASH_Y + DASH_H + 6) {
    return false;
  }
  Serial.println("TOUCH DASH : ouverture du tableau de bord crypto.");
  return true;
}

void afficherResumeSerie() {
  Serial.println();
  Serial.println("--- Diagnostic NiceMCU-32S-DEV_2.8IPS ---");
  Serial.printf("Ecran : ST7789 %ux%u natif, rotation %u, paysage %dx%d, %lu Hz.\n",
                (unsigned)board::kPanelWidth, (unsigned)board::kPanelHeight,
                (unsigned)board::kDisplayRotation, (int)tft.width(), (int)tft.height(),
                (unsigned long)board::kDisplayHz);
  Serial.printf("Tactile : CST816D adresse=0x%02X SDA=%d SCL=%d IRQ=%d, swap=%d invX=%d invY=%d.\n",
                (unsigned)board::kTouchAddress, board::kTouchSda, board::kTouchScl,
                board::kTouchIrq, board::kTouchSwapXY,
                board::kTouchInvertX, board::kTouchInvertY);

  if (stockage.mounted) {
    Serial.printf("SD : OK CS=%d, %lu Hz, %llu Mo.\n",
                  stockage.csPin, (unsigned long)stockage.frequency,
                  (unsigned long long)stockage.cardSizeMB);
  } else {
    Serial.println("SD : ECHEC (CS 5/27, 10/4 MHz).");
  }

  if (!stockage.mounted) {
    Serial.println("Config : non verifiee (SD absente).");
  } else if (!stockage.configPresent) {
    Serial.println("Config : /config.json absent.");
  } else if (!stockage.configReadable) {
    Serial.println("Config : /config.json illisible ou vide.");
  } else if (!stockage.configValid) {
    Serial.printf("Config : refusee (%s).\n", stockage.configError);
  } else {
    Serial.printf("Config : OK (%lu octets), WiFi %s, %u crypto(s).\n",
                  (unsigned long)stockage.configBytes,
                  config.wifiConfiguree ? "configure (SSID masque)" : "non configure",
                  (unsigned)nombreCryptos);
  }

  Serial.println("Test : touchez les quatre coins 1-4 ; RAZ pour recommencer.");
  Serial.println("Aucun SSID ni mot de passe WiFi n'est affiche.");
}

}  // namespace

void diagnosticBegin(bool touchOk) {
  coinsOk[0] = coinsOk[1] = coinsOk[2] = coinsOk[3] = false;
  tousCoinsOk = false;
  dernierePression = false;
  derniereLectureOk = true;
  dernierBrutX = 0;
  dernierBrutY = 0;

  dessinerPageStatique();
  ligneStatut(44, "SD : etat au demarrage", CYAN);
  ligneStatut(54, "CFG : etat au demarrage", GRIS);
  ligneStatut(64, "WIFI : attente config", GRIS);
  ligneStatut(74, "CRYPTO : attente config", GRIS);
  ligneStatut(84, touchOk ? "TOUCH : attente appui" : "TOUCH : premiere lecture ECHEC",
              touchOk ? CYAN : ROUGE);

  stockage = storageStatus();
  rafraichirStatut();
  afficherResumeSerie();
}

bool diagnosticUpdate() {
  static uint32_t derniereLectureMs = 0;
  if (millis() - derniereLectureMs < board::kTouchPollMs) {
    return false;
  }
  derniereLectureMs = millis();

  const TouchPoint point = touchRead();
  if (!point.readOk) {
    if (derniereLectureOk) {
      afficherTactile(point);
      derniereLectureOk = false;
    }
    return false;
  }
  if (!derniereLectureOk) {
    derniereLectureOk = true;
    afficherTactile(point);
  }

  const bool frontAppui = point.pressed && !dernierePression;
  const bool frontRelache = !point.pressed && dernierePression;

  if (frontAppui) {
    Serial.printf("TOUCH DOWN brut=%u,%u ecran=%d,%d.\n",
                  (unsigned)point.rawX, (unsigned)point.rawY, point.x, point.y);
  } else if (frontRelache) {
    Serial.printf("TOUCH UP brut=%u,%u ecran=%d,%d.\n",
                  (unsigned)point.rawX, (unsigned)point.rawY, point.x, point.y);
  }
  dernierePression = point.pressed;
  if (frontAppui || frontRelache) {
    afficherTactile(point);
  }

  if (!point.pressed) {
    if (point.rawX != dernierBrutX || point.rawY != dernierBrutY) {
      afficherTactile(point);
      dernierBrutX = point.rawX;
      dernierBrutY = point.rawY;
    }
    return false;
  }

  if (point.rawX != dernierBrutX || point.rawY != dernierBrutY) {
    afficherTactile(point);
    dernierBrutX = point.rawX;
    dernierBrutY = point.rawY;
  }

  // Les coins et les boutons sont traites au front d'appui, pas a chaque
  // lecture, pour eviter les remises a zero repetees pendant un maintien.
  if (frontAppui) {
    if (verifierDash(point)) {
      return true;
    }
    verifierRaz(point);
    verifierCoin(point);
  }
  return false;
}
