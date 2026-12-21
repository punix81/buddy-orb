#include "companion.h"
#include "dashboard_draw.h"
#include "display.h"
#include <algorithm>

namespace buddy {
namespace {
using S = BuddyState;
struct Paint { uint16_t rim, shell, light, iris; };
constexpr Paint paints[] PROGMEM = {
  {0x2336, 0x25df, 0xbfff, 0x47ff},
  {0x5934, 0xb47f, 0xe6ff, 0xd59f},
  {0xa94d, 0xfc0c, 0xff33, 0xfdea},
  {0x12f1, 0x4ed6, 0xbffa, 0x77f9}
};

int wave(uint32_t time, int period, int amplitude) {
  const int phase = time % period;
  return (abs(phase * 2 - period) * amplitude * 2 + period/2) / period - amplitude;
}

int openness(S s) {
  switch (s) {
    case S::Offline: return 0;
    case S::PermissionRequired: return 11;
    case S::Working: case S::Retrying: return 6;
    case S::Interrupted: return 3;
    case S::Compacting: return 4;
    default: return 9;
  }
}
}  // namespace

uint16_t Companion::accent(uint8_t id) { return paints[id].iris; }

void Companion::drawPixel(int16_t x, int16_t y, uint16_t ink) {
  if (unsigned(x) >= W || unsigned(y) >= H) return;
  auto& byte = pixels[y][x >> 1];
  byte = x & 1 ? (byte & 15) | (ink << 4) : (byte & 240) | ink;
}

void Companion::star(int x, int y, int r, Ink color) {
  fillTriangle(x-r,y,x,y-1,x,y+1,color);
  fillTriangle(x+r,y,x,y-1,x,y+1,color);
  drawFastVLine(x,y-r,2*r+1,color);
  fillCircle(x,y,r/3,color);
}

void Companion::curve(int x, int y, int r, int bend, Ink color) {
  for (int i=-r; i<=r; ++i)
    fillCircle(x+i,y+bend*(r*r-i*i)/(r*r),1,color);
}

void Companion::paint(uint8_t id, S s, const MotionFrame& f, int look, int bounce) {
  memset(pixels, 0, sizeof pixels);
  const uint32_t t = f.quiet ? 0 : f.elapsedMs;
  const bool sleep = s == S::Offline, happy = s == S::Success;
  const bool ask = s == S::PermissionRequired, error = s == S::Error;
  const bool think = s == S::Thinking, work = s == S::Working;
  const bool retry = s == S::Retrying, speak = s == S::Generating;
  const bool input = s == S::UserInputRequired;
  const int squash = s == S::Compacting ? 3 + wave(t,1100,2) : 0;
  const int jump = happy && !f.quiet && f.age < 600 ? 5-abs(int(f.age)-300)/60 : 0;
  const int bob = f.quiet ? 0 : wave(t, 2350+id*603, id==3 ? 2 : 1);
  const int y = std::max(id==3 ? 34 : 31, 38 + bob - jump + squash/2 - bounce);
  const int x = 60 + (think ? wave(t,3200,2) : look);
  const int w = id==0 ? 43 : 47;
  const int h = 26-squash;
  const int top = y-h;
  const int lift = wave(t,1400,2);

  // Hinges and accessories behind the enamel shell.
  fillRoundRect(30,65,60,4,2,Shadow);
  if (id==0) {
    fillRoundRect(x-46,top-5,92,44,22,Rim);
    fillRoundRect(x-44,top-4,88,43,21,Light);
    fillRoundRect(x-42,top-2,84,40,20,Black);
  } else if (id==3) {
    const int ax = x+6+lift;
    const int tip = std::max(3,top-7);
    drawLine(x,top+2,ax,tip+1,Light);
    fillCircle(ax,tip+1,4,Rim);
    fillCircle(ax,tip,3,sleep ? Shell : Iris);
    fillCircle(ax-1,tip-1,1,White);
  }
  for (int side : {-1,1}) {
    const int a = x+side*w;
    if (id==2) {
      int tip = std::max(1, top-9+(sleep ? 8 : error ? 5 : side*lift));
      fillTriangle(a-side*3,tip,a,top+22,a-side*28,top+6,Shell);
      fillTriangle(a-side*6,tip+5,a-side*5,top+15,a-side*21,top+7,Rim);
      drawLine(a-side*4,tip+1,a-side*15,tip+6,Light);
    } else if (id!=0) {
      fillRoundRect(a-6,y-9,13,21,6,Rim);
      fillRoundRect(a-5,y-8,11,17,5,Light);
    }
  }
  fillRoundRect(x-w,top,2*w+1,2*h+2,23,Rim);
  fillRoundRect(x-w,top,2*w+1,2*h-2,22,Shell);
  fillRoundRect(x-w+3,top,2*w-5,2*h-9,19,Light);
  fillRoundRect(x-w+3,top+2,2*w-5,2*h-7,19,Shell);
  fillRoundRect(x-23,top+1,16,2,1,White);
  fillRoundRect(x-5,top+1,4,2,1,White);
  fillRoundRect(x-39,top+5,79,2*h-8,18,Light);
  fillRoundRect(x-39,top+4,79,2*h-9,18,Glass);
  fillRoundRect(x-37,top+8,75,2*h-14,16,Black);
  fillRoundRect(x-23,top+6,11,2,1,Glint);
  if (id==0) {
    for (int side : {-1,1}) {
      int a = x+side*45;
      fillRoundRect(a-9,y-13,19,30,8,Rim);
      fillRoundRect(a-8,y-13,17,27,8,Shell);
      fillRoundRect(a-6,y-11,13,23,6,Light);
      fillRoundRect(a-5,y-8,11,19,5,Glass);
      for (int i=-1; i<=1; ++i) {
        int bar = 4-i*i*2+(work || speak ? wave(t+150*i+300,540,1) : 0);
        drawFastVLine(a+3*i,y+1-bar,2*bar,Iris);
      }
    }
  }

  const int progress = f.quiet ? 240 : std::min<uint32_t>(240,f.age);
  const int open = (openness(f.previous)*(240-progress)+openness(s)*progress)/240;
  const int eye = open*(255-f.lid)/255;
  const int gaze = work ? wave(t,870+id*47,3) : think ? -3 :
                   s==S::Idle ? look*2+wave(t,3700+id*300,1) : 0;
  const int ey = y-1-(think ? 3 : 0);
  if (id==1) drawFastHLine(x-6,ey,13,Light);
  for (int side : {-1,1}) {
    const int a = x+side*18;
    const int b = ey+(input || think ? side : 0);
    const int cheek = a+side*9;
    fillRoundRect(cheek-5,y+10,11,4,2,Berry);
    fillRoundRect(cheek-4,y+10,9,2,1,Rose);
    if (id==2) {
      for (int j : {-1,1})
        drawLine(x+side*32,y+8+j*2,x+side*39,y+8+j*4,Light);
    }
    if (id==1) {
      drawCircle(a,b,14,Shell);
      drawCircle(a,b,13,Light);
      drawFastHLine(a+(side<0?-19:14),b-2,6,Light);
    }
    if (happy) {
      curve(a,b+3,8,-8,Iris);
      curve(a,b+4,8,-8,Iris);
    } else if (error && f.age<850) {
      for (int i=-6;i<=6;++i) {
        fillCircle(a+i,b+i,2,Rose);
        fillCircle(a+i,b-i,2,Rose);
      }
    } else if (sleep || eye<2) {
      curve(a,b,8,sleep ? 3 : 1,Iris);
    } else {
      int r = std::min(eye, id==1 ? 7 : ask ? 10 : 9);
      int cx = a+gaze;
      fillRoundRect(cx-r,b-eye,2*r+1,2*eye+1,r,Iris);
      if (eye>=5) {
        fillRoundRect(cx-r+2,b-eye+1,2*r-3,2*eye-3,r-2,Rim);
        fillRoundRect(cx-r+3,b-eye+1,2*r-5,2*eye-5,r-3,Black);
        fillCircle(cx-3,b-eye+4,eye>=8 ? 3 : 2,White);
        fillCircle(cx+3,b+2,1,White);
        if (speak) star(cx+2,b+1,4,Gold);
      }
      if (think || work || retry || error) {
        int slope = (error ? -1 : 1)*side;
        int brow = id==1 ? b-9 : b-eye-3;
        for (int i=-5;i<=5;++i)
          drawFastVLine(a+i,brow-i*slope/2,2,retry ? Gold : Light);
      }
    }
  }

  const int m = y+9;
  if (happy || speak || (s==S::Idle && id==0)) {
    const int size = happy ? 8 : 6;
    const int depth = speak ? 6+wave(t,540,2) : size;
    // Open smile, with high corners and a little pink tongue.
    for (int i=-size; i<=size; ++i) {
      int rows = 2 + depth*(size*size-i*i)/(size*size);
      drawFastVLine(x+i,m-2,rows,Berry);
      if (rows>depth) drawFastVLine(x+i,m+rows-5,3,Rose);
    }
    curve(x,m-2,size,1,White);
  } else if (error) {
    for (int i=-7;i<=7;++i) fillCircle(x+i,m+wave(t+i*100+700,650,2),1,Rose);
  } else if (ask || input || sleep) {
    drawCircle(x,m,ask ? 4 : 2,Light);
    if (ask) drawCircle(x,m,3,Light);
  } else if (id==2 && !retry && !work) {
    for (int i : {-4,4}) curve(x+i,m,4,3,Light);
  } else {
    curve(x,m,5,retry ? -3 : work ? 0 : 2,Light);
  }

  // A small peripheral glyph leaves the gaze and mouth unobstructed.
  if (think || input) {
    fillRoundRect(94,2,25,15,7,Light);
    fillTriangle(98,13,105,13,97,20,Light);
    if (think) {
      for (int i=0;i<3;++i) fillCircle(100+6*i,9,i==int(t/300%3)?2:1,Black);
    } else {
      drawFastHLine(100,7,13,Black);
      drawFastHLine(100,11,8,Black);
    }
  } else if (ask) {
    fillCircle(108,12,10,f.pulse>128 ? Gold : Orange);
    setTextColor(Black);
    setTextSize(2);
    setCursor(103,5+lift/2);
    print("?");
  } else if (sleep) {
    setTextColor(Light);
    setTextSize(1);
    for (int i=0;i<2;++i) {
      setCursor(100+i*9,11-i*7+lift);
      print("Z");
    }
  } else if (happy || (work && t%2400<650)) {
    star(9,19+lift,5,Gold);
    star(109,10,5+lift,Gold);
    star(115,22,3,White);
  } else if (error) {
    fillTriangle(106,5,101,15+lift,111,15+lift,Ice);
    fillCircle(106,15+lift,5,Ice);
    fillCircle(104,15+lift,1,White);
  } else if (speak) {
    for (int i=0;i<6;++i)
      fillRect(i%2 ? 110+i : 3+i,52-(t/50+i*13)%43,3,3,i%3 ? Iris : White);
  } else if (retry) {
    for (int i=0;i<3;++i) fillCircle(99+i*7,10,i==int(t/380%3)?3:1,Gold);
  } else if (s==S::Interrupted) {
    for (int i : {102,109}) fillRoundRect(i,6,4,13,2,Rose);
  }
}

void Companion::render(uint8_t id, S state, const MotionFrame& frame,
                       int x, int y, int w, int h, int look, int bounce,
                       uint32_t* lastImage) {
  paint(id,state,frame,look,bounce);
  // A scheduled frame often produces exactly the same indexed pixels.
  // Each grid slot retains only a fingerprint, invalidated on layout changes.
  if (lastImage) {
    uint32_t hash = 2166136261u ^ id;
    for (const auto& row : pixels)
      for (auto value : row) hash = (hash ^ value) * 16777619u;
    hash |= 1;
    if (*lastImage == hash) return;
    *lastImage = hash;
  }
  const auto& p = paints[id];
  const uint16_t palette[] = {FOND,0x1086,p.rim,p.shell,p.light,0x18e9,0x0804,0x31ad,
                              0xffff,0xfc58,0xb151,0xff48,0x565f,0xfb86,p.iris,0x504b};
  uint16_t line[240];
  uint8_t source[240];
  if (w>240 || w<=1 || h<=1) return;
  // Half-pixel sampling. Mask channel boundaries before averaging RGB565.
  auto mix = [](uint16_t a, uint16_t b) -> uint16_t {
    return (a & b) + (((a ^ b) & 0xf7de) >> 1);
  };
  for (int i=0;i<w;++i) source[i] = (i*2*(W-1)+(w-1)/2)/(w-1);
  tft.startWrite();
  tft.setAddrWindow(x,y,w,h);
  for (int j=0;j<h;++j) {
    const int sy = (j*2*(H-1)+(h-1)/2)/(h-1);
    for (int i=0;i<w;++i) {
      const int sx = source[i];
      auto sample = [&](int row) {
        auto ink = [&](int col) {
          return palette[(pixels[row][col/2] >> ((col&1)*4)) & 15];
        };
        uint16_t c = ink(sx/2);
        return sx&1 ? mix(c,ink(sx/2+1)) : c;
      };
      uint16_t c = sample(sy/2);
      line[i] = sy&1 ? mix(c,sample(sy/2+1)) : c;
    }
    tft.writePixels(line,w);
  }
  tft.endWrite();
}
}  // namespace buddy
