#pragma once

#include <Adafruit_GFX.h>

// Palette RGB565 : seuls les rendements utilisent le vert et le rouge.
constexpr uint16_t FOND = 0x0843;
constexpr uint16_t CARTE = 0x10A6;
constexpr uint16_t FILET = 0x2150;
constexpr uint16_t VERT = 0x27F3;
constexpr uint16_t ROUGE = 0xFAAB;
constexpr uint16_t AMBRE = 0xFDC9;
constexpr uint16_t BLEU_ETH = 0xAD3F;
constexpr uint16_t GRIS = 0xADB6;
constexpr uint16_t BLANC = 0xF79D;

struct Rect {
  int16_t x;
  int16_t y;
  int16_t w;
  int16_t h;

  bool contient(int16_t px, int16_t py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

constexpr uint16_t CYAN = 0x2FDF, PINK = 0xF278;

enum class TextSize { Default, Small, Medium, Large };
enum class TextAlign { Left, Center, Right };

void texteAjuste(const char* texte, int16_t x, int16_t y, int16_t largeur,
                 int16_t hauteur, uint16_t couleur, uint16_t fond,
                 TextSize police = TextSize::Default, TextAlign align = TextAlign::Left);
