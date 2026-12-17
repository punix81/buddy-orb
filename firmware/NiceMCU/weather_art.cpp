#include "display.h"
#include "dashboard_draw.h"
#include "weather_art.h"
#include <math.h>

namespace weatherArt {
namespace {
constexpr uint16_t Sky = 0x0844;
constexpr uint16_t Neon = 0x5FFF;
constexpr uint16_t Rose = 0xFAD6;
constexpr uint16_t Gold = 0xFE88;

// A single scanline keeps the panorama out of the ESP32 framebuffer.
uint16_t blend(uint16_t a, uint16_t b, int t) {
  const int r = ((a >> 11) * (64-t) + (b >> 11) * t) >> 6;
  const int g = (((a >> 5) & 63) * (64-t) + ((b >> 5) & 63) * t) >> 6;
  const int blue = ((a & 31) * (64-t) + (b & 31) * t) >> 6;
  return (r << 11) | (g << 5) | blue;
}

void tower(int x, int top, int w, int seed, bool front) {
  const uint16_t wall = front ? 0x0843 : 0x2990;
  const uint16_t light = seed % 3 == 0 ? Rose : 0x45FB;
  tft.fillRect(x, top, w, 152-top, wall);
  if (seed & 1) tft.fillRect(x+2, top-3, w/2, 3, wall);
  if (seed % 4 == 1 && (x >= 206 || top >= 135)) {
    tft.drawFastVLine(x+4, top-12, 12, wall);
    tft.fillRect(x+3, top-13, 2, 2, Rose);
  }
  if (!front) return;
  tft.drawFastHLine(x, top, w, seed & 1 ? 0x7297 : 0x2251);
  if (seed % 3 == 1) tft.drawFastVLine(x+1, top+2, (152-top)/2, light);
  for (int y=top+4; y<150; y+=4)
    for (int i=3; i<w-2; i+=4) {
      const int value = (i*7 + y*3 + seed*y + i*y) % 17;
      if (value < 9) tft.drawFastHLine(x+i, y, 2, value < 2 ? light : 0x2231);
    }
}

// Segment order follows the top, right, bottom and left edges, then the waist.
void digit(int x, int y, char c, int scale, uint16_t ink) {
  static constexpr uint8_t masks[] = {63,6,91,79,102,109,125,7,127,111};
  const uint8_t mask = c >= '0' && c <= '9' ? masks[c-'0'] : 64;
  const int w = 14*scale, h = 12*scale;
  for (int segment=0; segment<7; ++segment) {
    const bool horizontal = segment == 0 || segment == 3 || segment == 6;
    const int left = segment == 1 || segment == 2 ? w-3*scale : 0;
    const int top = segment == 3 ? 2*h : segment == 2 || segment == 4 || segment == 6 ? h : 0;
    const uint16_t color = mask & (1 << segment) ? ink : 0x10E8;
    const int thick = 3*scale;
    const int length = horizontal ? thick : h + thick;
    for (int j=0; j<length; ++j) {
      const int row = top+j;
      const int slant = (2*h+thick-row)/7;
      const int edge = j < length/2 ? j : length-1-j;
      if (horizontal) {
        const int inset = thick-edge;
        tft.drawFastHLine(x+slant+inset, y+row, w-2*inset, color);
      } else if (edge > 0) {
        const int width = edge < thick ? edge : thick;
        tft.drawFastHLine(x+slant+(left ? w-width : 0), y+row, width, color);
      }
    }
  }
}
} // namespace

void skyline() {
  uint16_t strip[320];
  tft.startWrite();
  tft.setAddrWindow(0, 34, 320, 118);
  for (int y=34; y<152; ++y) {
    for (int x=0; x<320; ++x) {
      const int dx=x-251, dy=y-90, d=dx*dx+dy*dy;
      int haze = y > 118 ? (y-118)*2 : 0;
      if (d < 4900) haze += (4900-d)/100;
      uint16_t color = blend(Sky, 0x9812, haze > 64 ? 64 : haze);
      if (d <= 40*40 && (dy < -5 || (dy+5)%8 > (dy+5)/12))
        color = blend(0xFF0A, 0xF815, (dy+40)*4/5);
      strip[x] = color;
    }
    tft.writePixels(strip, 320);
  }
  tft.endWrite();
  for (int i=0; i<58; ++i) {
    int x=(i*73+14)%318, y=36+(i*i*7+11*i)%82;
    if ((x<190 && y>42) || (x-251)*(x-251)+(y-90)*(y-90)<1750) continue;
    tft.drawFastHLine(x,y,1,i%3 ? 0x6396 : BLANC);
  }
  for (int x=0; x<320; x+=10)
    tower(x, (x<210 ? 129 : 107) + (x*7)%17, 10, x/10, false);
  const int heights[] = {17,21,11,16,9,15,22,15,10,19,13,25,26,56,43,27,21,36,61,45};
  for (int i=0; i<20; ++i) tower(i*16, 152-heights[i], 16, i+2, true);
  tft.drawFastHLine(0,152,320,0x3334);
  tft.drawFastHLine(212,152,78,PINK);
}

void timeDigits(const char* digits, bool force) {
  static char last[6]{};
  constexpr int positions[] = {12,46,94,128,166,184};
  for (int i=0; i<6; ++i) {
    if (force || digits[i] != last[i])
      digit(positions[i], i<4 ? 47 : 74, digits[i], i<4 ? 2 : 1, i<4 ? Neon : Rose);
    last[i]=digits[i];
  }
  if (force) {
    tft.fillRect(85,61,6,6,BLANC);
    tft.fillRect(82,81,6,6,BLANC);
    texteAjuste("SEC", 169, 52, 31, 14, Rose, Sky, TextSize::Default, TextAlign::Center);
  }
}

void symbol(int code) {
  tft.fillRect(8,157,62,55,FOND);
  if (code < 0) {
    tft.drawCircle(39,184,18,FILET);
    tft.drawFastHLine(31,184,17,GRIS);
    return;
  }
  if (code <= 2) {
    const int x=code==0 ? 39 : 49, y=code==0 ? 184 : 174;
    for (int i=0; i<8; ++i) {
      float a=i*0.785398f;
      tft.drawLine(x+14*cosf(a),y+14*sinf(a),x+17*cosf(a),y+17*sinf(a),Gold);
    }
    tft.fillCircle(x,y,11,Gold);
    tft.fillCircle(x,y,8,0xFC6A);
  }
  if (code==0) return;
  const int y = code < 45 ? 191 : 182;
  for (int r=2; r>=0; r-=2) {
    const uint16_t c = r ? Neon : 0x1950;
    tft.fillCircle(24,y,8+r,c);
    tft.fillCircle(36,y-5,13+r,c);
    tft.fillCircle(52,y,8+r,c);
    tft.fillRect(24,y-4,28,13+r,c);
  }
  if (code>=95) {
    tft.fillTriangle(38,186,49,186,30,201,Gold);
    tft.fillTriangle(31,199,46,195,34,211,Gold);
  } else if (code>=51) {
    const bool snow=(code>=71 && code<=77) || code==85 || code==86;
    for (int i=0; i<4; ++i) {
      int x=23+11*i, top=196+(i%2)*4;
      if (snow) {
        tft.drawFastHLine(x-3,top+3,7,BLANC);
        tft.drawFastVLine(x,top,7,BLANC);
      } else {
        tft.drawLine(x,top,x-4,top+7,CYAN);
        tft.drawLine(x+1,top,x-3,top+7,CYAN);
      }
    }
  } else if (code>=45) {
    for (int i=0; i<3; ++i) tft.drawFastHLine(17+(i%2)*6,196+5*i,38,GRIS);
  }
}
} // namespace weatherArt
