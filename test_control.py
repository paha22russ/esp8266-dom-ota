from pathlib import Path
src=Path('src/control.h').read_text()
cfg=Path('src/config.h').read_text().split('static_assert')[0]
ota=Path('src/ota.h').read_text()
c='''#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
uint32_t now;
uint32_t millis(){return now;}
bool trial=false;
int pin[17];
void digitalWrite(int p,int v){pin[p]=v;}
int attempts;
struct Wifi{
 bool up=false;
 int mode(int){return 1;}
 bool isConnected(){return up;}
 bool softAP(const char*,const char*){return true;}
 void softAPdisconnect(bool){}
 void begin(const char* ssid,const char*){assert(*ssid=='A'+attempts%3);attempts++;}
} WiFi;
#define WIFI_AP_STA 3
bool rolled=false;
void rollback(){rolled=true;}

#include "layout.h"
#include <stddef.h>
Record rec;
bool putAt(int,const void*,int){return true;}
struct Log {void println(const char*){}} Serial;
''' + cfg + src[src.index("bool state"):src.index("void scanBus")] + src[src.index("void drive"):src.index("void initIO")] + src[src.index("void regulate"):src.index("bool pending")] + src[src.index("bool command"):src.index("void receive")] + src[src.index("bool ap="):] + ota[ota.index("void guard"):ota.index("bool saveOld")] + '''
int main(){
 auto &r=cfg.relays[0];
 r.pin=5;r.mode=3;r.target=22;r.gap=2;r.invert=true;
 strcpy(r.id,"28");strcpy(cfg.probes[0].id,"28");cfg.probes[0].period=10;
 temp[0]=21;regulate();assert(state[0]&&pin[5]==0);
 temp[0]=22;regulate();assert(state[0]);
 temp[0]=23;regulate();assert(!state[0]&&pin[5]==1);
 r.mode=4;regulate();assert(state[0]);
 now=14001;regulate();assert(!state[0]);
 now=0;temp[0]=NAN;regulate();assert(!state[0]);
 assert(!command(0,true));r.mode=2;r.pulse=2;assert(command(0,true));
 now=1999;regulate();assert(state[0]);now=2000;regulate();assert(!state[0]);
 puts("Heating, cooling, stale, NaN, inverted output and pulse passed");
 for(int i=0;i<3;i++)cfg.nets[i].ssid[0]='A'+i;
 for(now=0;now<60000;now+=15000){network();assert(!ap);}
 network();assert(ap&&attempts==5);
 WiFi.up=true;network();assert(!ap);
 puts("3 WiFi priorities, retry, AP at 60 s and AP shutdown passed");
 trial=true;WiFi.up=false;now=299999;guard();assert(!rolled);
 now=300000;guard();assert(rolled);
 rolled=false;trial=true;WiFi.up=true;now=1000;guard();now=30999;guard();assert(trial);
 now=31000;guard();assert(!trial&&!rolled);
 puts("300 s timeout, 30 s confirmation passed");
}'''

import tempfile,subprocess,sys
with tempfile.TemporaryDirectory() as tmp:
    source=Path(tmp)/'control.cpp'
    target=Path(tmp)/'control.exe'
    source.write_text(c)
    compiler=sys.argv[1:] or ['g++']
    subprocess.run([*compiler,'-I.',source,'-o',target],check=True)
    subprocess.run([target],check=True)

