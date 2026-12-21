#include "dashboard_draw.h"

#include <Adafruit_GFX.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include "display.h"

namespace {

constexpr int16_t MaxWidth = 296;
constexpr int16_t MaxHeight = 38;

// Bande monochrome reutilisee : 1 406 octets statiques, aucun framebuffer
// RGB565 de 153 600 octets ni allocation a chaque rafraichissement.
// Le fond et les glyphes partent dans une seule transaction SPI.
class BandeTexte : public Adafruit_GFX {
 public:
  BandeTexte() : Adafruit_GFX(MaxWidth, MaxHeight) { setTextWrap(false); }
  uint8_t pixels[((MaxWidth + 7) / 8) * MaxHeight] = {};

  void preparer(int16_t largeur, int16_t hauteur) {
    _width = largeur;
    _height = hauteur;
    memset(pixels, 0, sizeof(pixels));
    setFont(nullptr);
    setTextSize(1);
    setTextColor(1);
  }

  void drawPixel(int16_t x, int16_t y, uint16_t couleur) override {
    if (x < 0 || y < 0 || x >= _width || y >= _height) return;
    const size_t index = y * ((_width + 7) / 8) + x / 8;
    const uint8_t bit = 0x80 >> (x & 7);
    if (couleur) pixels[index] |= bit;
    else pixels[index] &= ~bit;
  }
};

BandeTexte bande;

}  // namespace

// Coordonnees = coin haut gauche de la zone, y compris pour les GFXfont.
// Mesurer largeur ET hauteur evite de couper les grands chiffres ou jambages.
void texteAjuste(const char* texte, int16_t x, int16_t y, int16_t largeur,
                 int16_t hauteur, uint16_t couleur, uint16_t fond,
                 TextSize police, TextAlign align) {
  if (largeur <= 0 || largeur > MaxWidth || hauteur <= 0 || hauteur > MaxHeight) return;
  bande.preparer(largeur, hauteur);
  const GFXfont* polices[] = {nullptr, &FreeSansBold9pt7b,
                             &FreeSansBold12pt7b, &FreeSansBold18pt7b};
  int16_t x1 = 0, y1 = 0;
  uint16_t l = 0, h = 0;
  // Ne jamais agrandir une petite police demandee.
  for (int i = static_cast<int>(police); i >= 0; --i) {
    bande.setFont(polices[i]);
    bande.getTextBounds(texte, 0, 0, &x1, &y1, &l, &h);
    if (l <= largeur && h <= hauteur) break;
  }
  char court[64];
  if (l > largeur) {
    // Dernier recours pour une valeur hors norme : aucune fuite sur la carte voisine.
    strlcpy(court, texte, sizeof(court));
    const size_t maximum = largeur / 6;
    if (maximum >= 3 && strlen(court) > maximum) {
      court[maximum - 3] = '.';
      court[maximum - 2] = '.';
      court[maximum - 1] = '.';
      court[maximum] = '\0';
    }
    texte = court;
    bande.getTextBounds(texte, 0, 0, &x1, &y1, &l, &h);
  }
  const int16_t libre = largeur - l;
  const int16_t marge = align == TextAlign::Right ? libre : align == TextAlign::Center ? libre / 2 : 0;
  bande.setCursor(marge - x1, (hauteur - h) / 2 - y1);
  bande.print(texte);
  // Stream contiguous rows instead of setting an SPI window for each pixel.
  uint16_t line[MaxWidth];
  tft.startWrite();
  tft.setAddrWindow(x, y, largeur, hauteur);
  for (int row = 0; row < hauteur; ++row) {
    const auto* bits = bande.pixels + row * ((largeur+7)/8);
    for (int col = 0; col < largeur; ++col)
      line[col] = bits[col/8] & (0x80 >> (col%8)) ? couleur : fond;
    tft.writePixels(line, largeur);
  }
  tft.endWrite();
}
