#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include "layout.h"
static unsigned char flash[4194304];
int SPIRead(unsigned a,void *b,int n){memcpy(b,flash+a,n);return 0;}
int SPIWrite(unsigned a,void *b,int n){while(n--)flash[a+n]&=((unsigned char*)b)[n];return 0;}
int SPIEraseSector(unsigned i){memset(flash+i*4096,255,4096);return 0;}
#define main device
#define SWRST return 1
#define ets_wdt_disable()
#define ets_wdt_enable()
#define load_app_from_flash_raw(a)
#define print_version(a)
#include "boot.c"
#undef main
int main(){
 struct Record *r=(void*)(flash+META);
 memset(flash,255,sizeof flash);
 assert(!run());
 r->magic=TAG;r->oldSize=16384;r->newSize=16384;
 flash[STAGE+4096]=2;flash[BACK+4096]=1;
 unsigned first=flash[0]=233;
 for(int i=0;i<3;i++){assert(!run());assert(flash[4096]==2);}
 assert(!run() && flash[4096]==1 && !r->done);
 r->installed=r->done=r->restore=r->attempts=~0u;
 assert(!run());r->confirmed=0;
 for(int i=0;i<8;i++){assert(!run());assert(flash[4096]==2);}
 r->restore=0;assert(!run() && flash[4096]==1 && flash[0]==first);
 puts("Boot: trial, 3 resets, confirm, Wi-Fi/manual restore passed");
}
