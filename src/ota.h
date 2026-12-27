#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include "key.h"
#include "../layout.h"
Record rec;
bool trial=false;
uint32_t remote=0;
String otaMsg="Ожидание";
bool readAt(uint32_t addr,void *p,size_t n){return ESP.flashRead(addr,(uint32_t*)p,n);}
bool putAt(uint32_t addr,const void *p,size_t n){
 if(!ESP.flashWrite(addr,(const uint32_t*)p,n))return false;
 uint32_t tmp[64];
 for(size_t i=0;i<n;i+=sizeof(tmp)){
  size_t k=min(n-i,sizeof(tmp));
  if(!readAt(addr+i,tmp,k)||memcmp(tmp,(const char*)p+i,k))return false;
 }
 return true;
}
void mqttShutdown();
void restartNow(){mqttShutdown();delay(150);ESP.restart();while(true)delay(10);}
void rollback(){
 uint32_t z=0;
 if(rec.magic==TAG && rec.done && putAt(META+offsetof(Record,restore),&z,4))restartNow();
}
void guard(){
 if(!trial)return;
 if(millis()>=300000){rollback();return;}
 static uint32_t since=0;
 if(!WiFi.isConnected()){since=0;return;}
 if(!since)since=millis();
 uint32_t z=0;
 if(millis()-since>=30000 && putAt(META+offsetof(Record,confirmed),&z,4)){
  trial=false;rec.confirmed=0;Serial.println("Firmware confirmed");
 }
}
bool saveOld(uint32_t len){
 uint32_t buf[128];
 if(len<8192||len>STAGE)return false;
 for(uint32_t i=0;i<len;i+=sizeof(buf)){
  if(!(i%4096)&&!ESP.flashEraseSector((BACK+i)/4096))return false;
  if(!readAt(i,buf,sizeof(buf))||!putAt(BACK+i,buf,sizeof(buf)))return false;
  yield();
 }
 return true;
}
void measure();
const char* fetchImage(){
 BearSSL::WiFiClientSecure tls;
 tls.setInsecure();
 HTTPClient http;
 http.useHTTP10(true);http.setTimeout(12000);
 http.begin(tls,String("https://raw.githubusercontent.com/paha22russ/esp8266-dom-ota/main/update.bin?from=")+VERSION);
 int code=http.GET(),len=http.getSize()-260;
 Serial.printf("HTTP %d bytes %d\n",code,len);
 if(code!=200||len<8192||len>1044464||len%4)return "Ошибка HTTP или размера";
 auto &s=http.getStream();s.setTimeout(12000);
 uint8_t sig[256];static uint32_t buf[128];
 if(s.readBytes((char*)&remote,4)!=4)return "Нет версии";
 if(remote<=VERSION)return "Актуальная версия";
 if(rec.magic==TAG && !rec.done && remote<=rec.newVersion)return "Версия заблокирована после отката";
 if(s.readBytes(sig,256)!=256)return "Нет подписи";
 BearSSL::HashSHA256 h;h.begin();h.add(&remote,4);
 uint32_t start=millis();
 for(int i=0;i<len;i+=512){
  int k=min(512,len-i);
  if(millis()-start>180000||s.readBytes((char*)buf,k)!=size_t(k))return "Обрыв загрузки";
  if(i<4096){uint32_t orig[32];for(int j=0;j<512;j+=128)if(!readAt(i+j,orig,128)||memcmp(orig,(char*)buf+j,128))return "Другой загрузчик";}
  if(i==4096 && ((buf[0]&255)!=233 || buf[4]!=uint32_t(len)))return "Неверный образ";
  h.add(buf,k);measure();
  if(!(i%4096)&&!ESP.flashEraseSector((STAGE+i)/4096))return "Ошибка стирания";
  if(!putAt(STAGE+i,buf,k))return "Ошибка записи";
  yield();
 }
 http.end();h.end();
 BearSSL::PublicKey key(KEY);BearSSL::SigningVerifier verifier(&key);
 if(!verifier.verify(&h,sig,256))return "Неверная подпись";
 return nullptr;
}
// Read only the small version header while MQTT owns a TLS socket.
// This hint can never authorize an installation: fetchImage verifies RSA.
bool needsImage(){
 if(ESP.getFreeHeap()<14500||ESP.getMaxFreeBlockSize()<6500){
  otaMsg="Проверка отложена: память";return false;
 }
 BearSSL::WiFiClientSecure probe;
 probe.setInsecure();probe.setBufferSizes(4096,512);probe.setTimeout(5000);
 HTTPClient h;h.useHTTP10(true);h.setTimeout(5000);
 h.begin(probe,"https://raw.githubusercontent.com/paha22russ/esp8266-dom-ota/main/src/version.h");
 int code=h.GET();
 if(code!=200||h.getSize()<16||h.getSize()>80){otaMsg="Проверка версии: HTTP "+String(code);return false;}
 String line=h.getString();line.trim();
 if(!line.startsWith("#define VERSION ")){otaMsg="Нет номера версии";return false;}
 long num=line.substring(16).toInt();
 if(num<=0){otaMsg="Ошибка номера версии";return false;}
 remote=num;
 if(remote<=VERSION){otaMsg="Актуальная версия";return false;}
 if(rec.magic==TAG&&!rec.done&&remote<=rec.newVersion){otaMsg="Отклонена после отката";return false;}
 return true;
}
void updateOTA(){
 const char* msg=fetchImage();
 if(msg){otaMsg=msg;Serial.println(msg);return;}
 uint32_t n=ESP.getSketchSize(),len;
 if(!readAt(STAGE+4112,&len,4)||!ESP.flashEraseSector(META/4096)||!saveOld(n)){otaMsg="Ошибка резервной копии";return;}
 Record r;memset(&r,255,sizeof(r));r.magic=TAG;r.oldSize=n;r.newSize=len;r.oldVersion=VERSION;r.newVersion=remote;
 if(!putAt(META+4,((char*)&r)+4,sizeof(r)-4)||!putAt(META,&r,4)){otaMsg="Ошибка журнала";return;}
 Serial.println("Signed OTA OK");restartNow();
}


