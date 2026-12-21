#include "app.h"
#include "hardware.h"
#include <SPI.h>
#include <math.h>

Adafruit_GC9A01A tft(&SPI, TFT_DC, TFT_CS, TFT_RST);

void afficherErreur(const char* ligne1, const char* ligne2) {
  tft.fillScreen(GC9A01A_BLACK);
  tft.drawCircle(120, 120, 115, GC9A01A_RED);
  tft.drawCircle(120, 120, 114, GC9A01A_RED);

  tft.setTextWrap(false);
  tft.setTextColor(GC9A01A_RED);
  tft.setTextSize(2);
  tft.setCursor(70, 90);
  tft.println(ligne1);

  tft.setTextSize(1);
  tft.setCursor(45, 125);
  tft.println(ligne2);
}

void afficherTexteCentre(
  const char* texte,
  int16_t y,
  uint8_t taille,
  uint16_t couleur
) {
  int16_t largeur = static_cast<int16_t>(strlen(texte) * 6 * taille);
  int16_t x = (tft.width() - largeur) / 2;

  if (x < 0) {
    x = 0;
  }

  tft.setTextSize(taille);
  tft.setTextColor(couleur);
  tft.setCursor(x, y);
  tft.print(texte);
}
const uint16_t HUD_FOND = 0x0843;     // Bleu nuit.
const uint16_t HUD_GRILLE = 0x10C7;
const uint16_t HUD_CYAN = 0x2FDF;
const uint16_t HUD_MAGENTA = 0xF91B;
const uint16_t HUD_BLANC = 0xEFFF;
const uint16_t HUD_GRIS = 0x8496;
const uint16_t HUD_VERT = 0x47F5;
const uint16_t HUD_ROUGE = 0xFAAA;

void dessinerArcHUD(int16_t cx, int16_t cy, int16_t rayon,
                    int16_t debut, int16_t fin, uint16_t couleur) {
  for (int16_t angle = debut; angle < fin; angle += 3) {
    float a = angle * 0.017453293f;
    float b = (angle + 3 < fin ? angle + 3 : fin) * 0.017453293f;
    tft.drawLine(cx + lroundf(cosf(a) * rayon),
                 cy + lroundf(sinf(a) * rayon),
                 cx + lroundf(cosf(b) * rayon),
                 cy + lroundf(sinf(b) * rayon), couleur);
  }
}

void texteHUD(const char* texte, int16_t y, uint16_t couleur,
              const GFXfont* police, uint16_t largeurMax) {
  int16_t x1, y1;
  uint16_t largeur, hauteur;
  tft.setFont(police);
  tft.setTextSize(1);
  tft.getTextBounds(texte, 0, 0, &x1, &y1, &largeur, &hauteur);
  if (largeur > largeurMax && police == &FreeSansBold18pt7b) {
    tft.setFont(&FreeSansBold12pt7b);
    tft.getTextBounds(texte, 0, 0, &x1, &y1, &largeur, &hauteur);
  }
  if (largeur > largeurMax) {
    tft.setFont(&FreeSansBold9pt7b);
    tft.getTextBounds(texte, 0, 0, &x1, &y1, &largeur, &hauteur);
  }
  if (largeur > largeurMax) {
    tft.setFont(nullptr);
    tft.getTextBounds(texte, 0, 0, &x1, &y1, &largeur, &hauteur);
  }
  tft.setTextColor(couleur);
  tft.setCursor(120 - largeur / 2 - x1, y - y1);
  tft.print(texte);
  tft.setFont(nullptr);
}

void dessinerCadreHUD(const char* rubrique, uint16_t accent) {
  tft.fillScreen(HUD_FOND);
  tft.setFont(nullptr);
  tft.setTextWrap(false);
  tft.setTextSize(1);

  // Trame discrete sur les flancs ; centre libre autour des valeurs.
  for (int16_t y = 72; y <= 168; y += 12) {
    tft.drawFastHLine(20, y, 12, HUD_GRILLE);
    tft.drawFastHLine(208, y, 12, HUD_GRILLE);
  }
  tft.drawCircle(120, 120, 115, HUD_GRILLE);
  dessinerArcHUD(120, 120, 112, 192, 246, HUD_CYAN);
  dessinerArcHUD(120, 120, 112, 282, 330, HUD_MAGENTA);
  dessinerArcHUD(120, 120, 112, 12, 66, HUD_CYAN);
  dessinerArcHUD(120, 120, 112, 102, 150, HUD_MAGENTA);
  for (int16_t angle = 0; angle < 360; angle += 15) {
    float a = angle * 0.017453293f;
    tft.drawLine(120 + lroundf(cosf(a) * 106),
                 120 + lroundf(sinf(a) * 106),
                 120 + lroundf(cosf(a) * 109),
                 120 + lroundf(sinf(a) * 109), HUD_GRIS);
  }
  afficherTexteCentre(rubrique, 25, 1, HUD_CYAN);
  tft.drawFastHLine(70, 39, 72, HUD_GRILLE);
  tft.drawFastHLine(145, 39, 25, accent);
  // Reperes de visee autour de la valeur principale.
  for (int16_t x = 37; x <= 197; x += 160) {
    tft.drawFastVLine(x, 112, 17, accent);
    tft.drawFastHLine(x == 37 ? x : x - 5, 112, 6, accent);
    tft.drawFastHLine(x == 37 ? x : x - 5, 128, 6, accent);
  }
}

void afficherFraicheurHUD(uint32_t recuMs, const char* source) {
  char texte[32];
  uint32_t minutes = (millis() - recuMs) / 60000;
  snprintf(texte, sizeof(texte), "MAJ %lu MIN", (unsigned long)minutes);
  afficherTexteCentre(source, 205, 1, HUD_GRIS);
  afficherTexteCentre(texte, 217, 1, HUD_CYAN);
}

void dessinerNuage(int16_t cx, int16_t cy, uint16_t couleur) {
  dessinerArcHUD(cx - 14, cy + 2, 8, 90, 260, couleur);
  dessinerArcHUD(cx, cy - 3, 13, 200, 345, couleur);
  dessinerArcHUD(cx + 16, cy + 3, 7, 260, 450, couleur);
  tft.drawFastHLine(cx - 14, cy + 10, 31, couleur);
}

void dessinerIconeMeteo(int code, int16_t cx, int16_t cy) {
  if (code == 0 || code == 1 || code == 2) {
    int16_t sx = code == 2 ? cx + 12 : cx;
    int16_t sy = code == 2 ? cy - 10 : cy;
    int16_t rayon = code == 2 ? 7 : 12;
    tft.drawCircle(sx, sy, rayon, HUD_CYAN);
    tft.drawCircle(sx, sy, rayon - 3, HUD_GRILLE);
    for (int16_t angle = 0; angle < 360; angle += 45) {
      float a = angle * 0.017453293f;
      tft.drawLine(sx + lroundf(cosf(a) * (rayon + 4)),
                   sy + lroundf(sinf(a) * (rayon + 4)),
                   sx + lroundf(cosf(a) * (rayon + 8)),
                   sy + lroundf(sinf(a) * (rayon + 8)), HUD_CYAN);
    }
    if (code != 2) return;
    dessinerNuage(cx - 7, cy + 5, HUD_BLANC);
    return;
  }
  if (code == 45 || code == 48) {
    for (int8_t i = -1; i <= 1; i++) {
      tft.drawFastHLine(cx - 21 + (i == 0 ? 5 : 0), cy + i * 9,
                       38, i == 0 ? HUD_MAGENTA : HUD_CYAN);
    }
    return;
  }
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
    for (int16_t angle = 0; angle < 360; angle += 60) {
      float a = angle * 0.017453293f;
      int16_t x = cx + lroundf(cosf(a) * 18);
      int16_t y = cy + lroundf(sinf(a) * 18);
      tft.drawLine(cx, cy, x, y, HUD_CYAN);
      for (int8_t cote = -1; cote <= 1; cote += 2) {
        float b = (angle + 180 + cote * 45) * 0.017453293f;
        tft.drawLine(x, y, x + lroundf(cosf(b) * 7),
                     y + lroundf(sinf(b) * 7), HUD_CYAN);
      }
    }
    return;
  }
  if (code < 0) {
    texteHUD("?", cy - 12, HUD_GRIS, &FreeSansBold18pt7b, 50);
    return;
  }
  dessinerNuage(cx, cy - 6, HUD_BLANC);
  if (code == 3) return;
  if (code >= 95) {
    tft.fillTriangle(cx + 3, cy + 4, cx - 6, cy + 15,
                     cx + 3, cy + 15, HUD_MAGENTA);
    tft.fillTriangle(cx - 3, cy + 13, cx + 6, cy + 13,
                     cx - 3, cy + 23, HUD_MAGENTA);
    return;
  }
  for (int8_t i = -1; i <= 1; i++) {
    tft.drawLine(cx + i * 12, cy + 9, cx + i * 12 - 4, cy + 19, HUD_CYAN);
  }
}

void afficherMeteo() {
  dessinerCadreHUD("ATMOSPHERE / METEO", HUD_MAGENTA);
  texteHUD(config.lieu, 47, HUD_BLANC, &FreeSansBold9pt7b, 178);
  dessinerIconeMeteo(meteo.code, 120, 84);

  char texte[40];
  snprintf(texte, sizeof(texte), "%.1f", meteo.temperature);
  texteHUD(texte, 113, HUD_BLANC, &FreeSansBold18pt7b, 152);
  afficherTexteCentre("CELSIUS", 145, 1, HUD_CYAN);
  texteHUD(libelleMeteo(meteo.code), 160, HUD_BLANC, nullptr, 184);

  tft.fillRoundRect(53, 177, 134, 21, 5, HUD_GRILLE);
  tft.drawRoundRect(53, 177, 134, 21, 5, HUD_MAGENTA);
  snprintf(texte, sizeof(texte), "RESSENTI %.1f C", meteo.ressenti);
  afficherTexteCentre(texte, 184, 1, HUD_BLANC);
  afficherFraicheurHUD(meteo.recuMs, "OPEN-METEO");
}

void dessinerFondHorloge() {
  dessinerCadreHUD("CHRONO / HEURE LOCALE", HUD_MAGENTA);
  texteHUD(config.lieu, 47, HUD_BLANC, &FreeSansBold9pt7b, 178);
  tft.drawCircle(120, 115, 55, HUD_GRILLE);
  dessinerArcHUD(120, 115, 57, 195, 270, HUD_CYAN);
  dessinerArcHUD(120, 115, 57, 15, 90, HUD_MAGENTA);
  for (uint8_t seconde = 0; seconde < 60; seconde++) {
    float a = (seconde * 6 - 90) * 0.017453293f;
    int16_t interieur = seconde % 5 == 0 ? 46 : 51;
    tft.drawLine(120 + lroundf(cosf(a) * interieur),
                 115 + lroundf(sinf(a) * interieur),
                 120 + lroundf(cosf(a) * 53),
                 115 + lroundf(sinf(a) * 53),
                 seconde % 5 == 0 ? HUD_CYAN : HUD_GRIS);
  }
}

void dessinerAiguille(float degres, int16_t rayon, int16_t epaisseur, uint16_t couleur) {
  float a = (degres - 90.0f) * 0.017453293f;
  int16_t x = 120 + lroundf(cosf(a) * rayon);
  int16_t y = 115 + lroundf(sinf(a) * rayon);
  int16_t dx = lroundf(-sinf(a) * epaisseur);
  int16_t dy = lroundf(cosf(a) * epaisseur);
  tft.fillTriangle(120 - dx, 115 - dy, 120 + dx, 115 + dy, x, y, couleur);
  tft.drawLine(120, 115, x, y, couleur);
}

void actualiserHorloge(const struct tm& locale) {
  tft.fillCircle(120, 115, 44, HUD_FOND);
  dessinerAiguille((locale.tm_hour % 12) * 30 + locale.tm_min * 0.5f, 28, 3, HUD_BLANC);
  dessinerAiguille(locale.tm_min * 6 + locale.tm_sec * 0.1f, 40, 2, HUD_CYAN);
  dessinerAiguille(locale.tm_sec * 6, 43, 1, HUD_MAGENTA);
  tft.fillCircle(120, 115, 4, HUD_MAGENTA);
  tft.fillCircle(120, 115, 1, HUD_BLANC);

  char texte[40];
  tft.fillRect(32, 173, 176, 28, HUD_FOND);
  strftime(texte, sizeof(texte), "%H:%M:%S", &locale);
  texteHUD(texte, 173, HUD_BLANC, &FreeSansBold18pt7b, 176);
  static const char* jours[] = {"DIM", "LUN", "MAR", "MER", "JEU", "VEN", "SAM"};
  static const char* mois[] = {"JAN", "FEV", "MAR", "AVR", "MAI", "JUN",
                              "JUL", "AOU", "SEP", "OCT", "NOV", "DEC"};
  tft.fillRect(52, 205, 136, 8, HUD_FOND);
  snprintf(texte, sizeof(texte), "%s %02d %s %04d", jours[locale.tm_wday],
           locale.tm_mday, mois[locale.tm_mon], locale.tm_year + 1900);
  afficherTexteCentre(texte, 205, 1, HUD_GRIS);
  char abreviation[16];
  strftime(abreviation, sizeof(abreviation), "%Z", &locale);
  int32_t decalage = decalageHoraire(locale);
  int32_t absolu = decalage < 0 ? -decalage : decalage;
  snprintf(texte, sizeof(texte), "%.7s UTC%c%02ld:%02ld", abreviation,
           decalage < 0 ? '-' : '+', (long)(absolu / 3600),
           (long)((absolu % 3600) / 60));
  tft.fillRect(52, 217, 136, 8, HUD_FOND);
  afficherTexteCentre(texte, 217, 1, HUD_CYAN);
}

void afficherStatutCrypto(const Crypto& crypto) {
  char texte[40];
  // Efface uniquement le statut pour actualiser l'age sans scintillement.
  tft.fillRect(64, 217, 112, 8, HUD_FOND);
  uint32_t age = ageCoursCrypto(crypto, time(nullptr));
  const char* statut = cryptoErreurReseau ? "CACHE" : age > 120 ? "RETARD" : "COURS";
  if (age < 120) {
    snprintf(texte, sizeof(texte), "%s %lu S", statut, (unsigned long)age);
  } else {
    snprintf(texte, sizeof(texte), "%s %lu MIN", statut, (unsigned long)(age / 60));
  }
  afficherTexteCentre("COINGECKO", 205, 1, HUD_GRIS);
  afficherTexteCentre(texte, 217, 1, age > 120 || cryptoErreurReseau ? HUD_ROUGE : HUD_CYAN);
}

void afficherCrypto(Crypto& crypto) {
  dessinerCadreHUD("MARCHE / CRYPTO", crypto.couleur);
  texteHUD(crypto.nom, 47, HUD_BLANC, &FreeSansBold9pt7b, 178);

  // Embleme en anneaux : le symbole et sa couleur restent configurables.
  tft.drawCircle(120, 83, 17, HUD_GRILLE);
  dessinerArcHUD(120, 83, 19, 205, 350, crypto.couleur);
  dessinerArcHUD(120, 83, 19, 25, 170, HUD_MAGENTA);
  texteHUD(crypto.symbole, 77, crypto.couleur, &FreeSansBold9pt7b, 27);
  tft.drawFastHLine(70, 83, 22, HUD_GRILLE);
  tft.drawFastHLine(148, 83, 22, HUD_GRILLE);

  char montant[24];
  char texte[40];
  formaterMontant(crypto.chf, montant, sizeof(montant));
  texteHUD(montant, 113, HUD_BLANC, &FreeSansBold18pt7b, 152);
  afficherTexteCentre("CHF", 145, 1, HUD_CYAN);
  formaterMontant(crypto.usd, montant, sizeof(montant));
  snprintf(texte, sizeof(texte), "%s USD", montant);
  afficherTexteCentre(texte, 160, 1, HUD_GRIS);

  uint16_t tendance = !crypto.variationValide ? HUD_GRIS :
    (crypto.variation24h >= 0.0 ? HUD_VERT : HUD_ROUGE);
  tft.fillRoundRect(53, 177, 134, 21, 5, HUD_GRILLE);
  tft.drawRoundRect(53, 177, 134, 21, 5, tendance);
  if (crypto.variationValide) {
    snprintf(texte, sizeof(texte), "24H  %+.2f %%", crypto.variation24h);
  } else {
    snprintf(texte, sizeof(texte), "24H  --");
  }
  afficherTexteCentre(texte, 184, 1, tendance);
  afficherStatutCrypto(crypto);
}

void afficherCryptoIndisponible(const Crypto& crypto) {
  dessinerCadreHUD("MARCHE / CRYPTO", crypto.couleur);
  texteHUD(crypto.nom, 47, HUD_BLANC, &FreeSansBold9pt7b, 178);
  texteHUD("--", 113, HUD_GRIS, &FreeSansBold18pt7b, 152);
  afficherTexteCentre("COURS INDISPONIBLE", 160, 1, HUD_ROUGE);
  afficherTexteCentre(cryptoEtat, 184, 1, HUD_GRIS);
  afficherTexteCentre("COINGECKO", 205, 1, HUD_GRIS);
}

void afficherAttenteHeure(bool heureValide) {
  dessinerCadreHUD("CHRONO / HEURE LOCALE", HUD_MAGENTA);
  texteHUD(config.lieu, 47, HUD_BLANC, &FreeSansBold9pt7b, 178);
  texteHUD("--:--", 113, HUD_GRIS, &FreeSansBold18pt7b, 152);
  afficherTexteCentre(heureValide ? "FUSEAU INDISPONIBLE" : "ATTENTE SYNCHRO NTP", 160, 1, HUD_ROUGE);
}
