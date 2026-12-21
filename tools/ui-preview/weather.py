"""Render the NiceMCU clock with fictional readings using the actual firmware."""
from preview import ARDUINO, PRINT, ROOT, FIRMWARE, arduinojson_path
import subprocess
import tempfile
from pathlib import Path
from PIL import Image

DISPLAY = '''
#pragma once
#include <Adafruit_GFX.h>
class Adafruit_ST7789 : public GFXcanvas16 {
 public:
  Adafruit_ST7789() : GFXcanvas16(320,240) {}
  int x,y;
  void setAddrWindow(int a,int b,int,int) { x=a; y=b; }
  void writePixels(uint16_t* row,int n) {
    for (int i=0;i<n;i++) drawPixel(x+i,y,row[i]);
    y++;
  }
};
'''
MAIN = '''
#include "display.h"
#include "clock_weather.h"
#include "network_service.h"
#include <cstdio>
#include <ctime>
Adafruit_ST7789 tft;
DashboardSnapshot data;
bool latestSnapshot(DashboardSnapshot& s) { s=data; return true; }
bool networkFailed() { return false; }
bool heureSynchronisee() { return true; }
WifiState wifiEtat(const DashboardSnapshot&) { return WifiState::Connected; }
extern "C" time_t time(time_t*) noexcept { return 1797535776; }
int main() {
  setenv("TZ","CET-1",1); tzset();
  strcpy(data.weather.place,"NEUCHATEL");
  data.weather.zoneValid=true;
  data.weather.fullRule=true;
  for (int code : {2,61,95,75,0,45,-1}) {
    data.weather.reading={code>=0,code==75?-12.8f:18.6f,code==75?-18.4f:17.2f,code,0};
    clockWeatherBegin(true);
    char name[32];
    snprintf(name,sizeof(name),"%d.raw",code);
    FILE* out=fopen(name,"wb");
    fwrite(tft.getBuffer(),2,320*240,out);
    fclose(out);
  }
}
'''

def main():
    gfx = ROOT / '.pio/libdeps/nicemcu-32s-dev/Adafruit GFX Library/src'
    nice = ROOT / 'firmware/NiceMCU'
    output = ROOT / 'docs/ui-preview/clock-weather.png'
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        (tmp/'Arduino.h').write_text(ARDUINO + '\n#define strlcpy(d,s,n) snprintf(d,n,"%s",s)\n')
        (tmp/'Print.h').write_text(PRINT)
        (tmp/'Adafruit_ST7789.h').write_text(DISPLAY)
        for name in ('Adafruit_I2CDevice.h', 'Adafruit_SPIDevice.h'):
            (tmp/name).write_text('#pragma once\n')
        (tmp/'main.cpp').write_text(MAIN)
        subprocess.run(['g++','-std=c++17','-DARDUINO=100',
                        *['-DARDUINOJSON_ENABLE_'+k+'=0' for k in
                          ('PROGMEM','ARDUINO_STRING','ARDUINO_STREAM','ARDUINO_PRINT')],
                        *['-I'+str(p) for p in (tmp,gfx,FIRMWARE,nice,arduinojson_path(ROOT/'.pio/libdeps/nicemcu-32s-dev/ArduinoJson'))],
                        gfx/'Adafruit_GFX.cpp', FIRMWARE/'logic.cpp', FIRMWARE/'state.cpp',
                        nice/'clock_weather.cpp',nice/'weather_art.cpp',nice/'dashboard_draw.cpp',
                        tmp/'main.cpp','-o',tmp/'render'],check=True)
        subprocess.run([tmp/'render'],cwd=tmp,check=True)
        frames = []
        for code in (2,61,95,75,0,45,-1):
            frame = Image.frombytes('RGB',(320,240),(tmp/f'{code}.raw').read_bytes(),'raw','BGR;16')
            frames.append(frame)
        frames[0].resize((960,720),Image.Resampling.NEAREST).save(output)
        board = Image.new('RGB',(976,488),'#283355')
        for i,frame in enumerate(frames[1:]):
            board.paste(frame, ((i%3)*328, (i//3)*248))
        board.save(output.with_name('weather-conditions.png'))
        print(output)

if __name__ == '__main__':
    main()
