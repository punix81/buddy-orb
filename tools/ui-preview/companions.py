"""Run the NiceMCU Buddy view against a memory-backed ST7789."""
from preview import ROOT, ARDUINO, PRINT
from pathlib import Path
import subprocess
import tempfile
import sys
from PIL import Image

FW = ROOT / 'firmware/NiceMCU'
GFX = ROOT / '.pio/libdeps/nicemcu-32s-dev/Adafruit GFX Library/src'
OUT = ROOT / 'docs/multi-buddy'
DISPLAY = r'''
#pragma once
#include <Adafruit_GFX.h>
#include <cassert>
class Adafruit_ST7789 : public GFXcanvas16 {
  int cursor = 0;
 public:
  Adafruit_ST7789(): GFXcanvas16(320,240) {}
  void setAddrWindow(int x,int y,int w,int h) {
    assert(x>=0 && y>=0 && x+w<=320 && y+h<=240);
    cursor = y*320+x;
  }
  void writePixels(uint16_t* line,int w) {
    memcpy(getBuffer()+cursor,line,2*w);
    cursor += 320;
  }
};
'''
STUBS = r'''
extern uint32_t clockMs;
inline uint32_t millis() { return clockMs; }
inline uint32_t esp_random() { return 0; }
inline float radians(float a) { return a*0.017453293f; }
#define strlcpy hostCopy
inline size_t hostCopy(char* d,const char* s,size_t n) { return snprintf(d,n,"%s",s); }
struct Port {
  int availableForWrite() { return 0; }
  int write(const uint8_t*,size_t) { return 0; }
  int available() { return 0; }
  int read() { return 0; }
};
inline Port Serial;
'''

def main():
    OUT.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory() as directory:
        tmp = Path(directory)
        (tmp/'Arduino.h').write_text(ARDUINO.split('inline uint32_t millis')[0]+STUBS)
        (tmp/'Print.h').write_text(PRINT)
        (tmp/'Adafruit_ST7789.h').write_text(DISPLAY)
        for header in ['Adafruit_I2CDevice.h','Adafruit_SPIDevice.h','SPI.h']:
            (tmp/header).touch()
        sources = [GFX/'Adafruit_GFX.cpp', Path(__file__).resolve().with_suffix('.cpp')]
        sources.extend(FW/(name+'.cpp') for name in [
            'companion','dashboard_draw','multi_buddy','smart_buddy',
            'buddy/AnimationEngine','buddy/StateManager'])
        flags = ['-fsanitize=address,undefined','-no-pie'] if '--sanitize' in sys.argv else []
        subprocess.run(['g++','-std=c++17','-DARDUINO=100','-O2','-ffunction-sections',
                        '-Wl,--gc-sections',*flags,'-I',tmp,'-I',GFX,'-I',FW,
                        '-I',ROOT/'tests/native/nicemcu_stubs',*sources,'-o',tmp/'run'],check=True)
        subprocess.run([tmp/'run'],cwd=tmp,check=True)
        def read(name):
            with Image.open(tmp/name) as im:
                return im.copy()
        def save(name,im):
            im.save(OUT/f'preview-{name}.png')
            im.resize((im.width*4,im.height*4),0).save(OUT/f'preview-{name}-4x.png')
        for name in ['single','dual','triple','quad','expanded','waiting']:
            save(name,read(name))
        sheet = Image.new('RGB',(320,648))
        for i,name in enumerate('abc'):
            sheet.paste(read(name).crop((0,36 if i else 0,320,240)),(0,36+204*i if i else 0))
        save('emotions',sheet)
        frames = [read(f'frame{i:03d}') for i in range(150)]
        frames[0].save(OUT/'demo.gif',save_all=True,append_images=frames[1:],duration=80,loop=0)

if __name__ == '__main__':
    main()
