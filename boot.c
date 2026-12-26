// Appended to ESP8266 Arduino 3.1.2 eboot loader by package.py
#include "layout.h"
static int copyImage(uint32_t src,uint32_t len){
 uint32_t a[1024],b[1024];
 if(len<8192 || len>0x100000)return 1;
 // Keep the first sector (loader) immutable.
 for(unsigned i=4096;i<len;i+=4096){
  #ifdef __XTENSA__
  *(volatile uint32_t*)0x60000914=0x73;
  #endif
  if(SPIRead(src+i,a,4096)||SPIRead(i,b,4096))return 1;
  if(!memcmp(a,b,4096))continue;
  if(SPIEraseSector(i/4096)||SPIWrite(i,a,4096)||SPIRead(i,b,4096)||memcmp(a,b,4096))return 1;
 }
 return 0;
}
static int mark(unsigned offset,uint32_t value){
 uint32_t check;
 return SPIWrite(META+offset,&value,4)||SPIRead(META+offset,&check,4)||check!=value;
}
#define SET(field,x) mark(offsetof(struct Record,field),x)
static int run(void){
 struct Record r;
 if(SPIRead(META,&r,sizeof(r)))return 1;
 if(r.magic!=TAG||!r.done)return 0;
 if(!r.restore || (r.confirmed && !(r.attempts&7))){
  if(SET(restore,0)||copyImage(BACK,r.oldSize))return 1;
  return SET(done,0);
 }
 if(r.installed && (copyImage(STAGE,r.newSize)||SET(installed,0)))return 1;
 if(r.confirmed)return SET(attempts,r.attempts<<1);
 return 0;
}
int main(void){

 int error=run();

 if(!error){print_version(0);load_app_from_flash_raw(0);}
 SWRST;
 while(1){}
}


