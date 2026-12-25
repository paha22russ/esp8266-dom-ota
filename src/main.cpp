#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include "key.h"
#include "version.h"
void checkOTA(){
 BearSSL::WiFiClientSecure tls;
 tls.setInsecure(); // Trust comes from the signed version and payload.
 HTTPClient http;
 http.useHTTP10(true);
 http.setTimeout(15000);
 http.begin(tls,"https://raw.githubusercontent.com/paha22russ/esp8266-dom-ota/main/update.bin");
 int code=http.GET(), n=http.getSize()-260;
 Serial.printf("HTTP %d bytes %d\n",code,n);
 if(code!=200 || n<1024 || n>1044464)return;
 auto &s=http.getStream();
 s.setTimeout(15000);
 uint32_t v;
 uint8_t sig[256],buf[512];
 if(s.readBytes((char*)&v,4)!=4)return;
 Serial.printf("remote %u\n",v);
 if(v<=VERSION || s.readBytes(sig,256)!=256)return;
 BearSSL::HashSHA256 hash;
 hash.begin(); hash.add(&v,4);
 if(!Update.begin(n)){Update.printError(Serial);return;}
 int tail=0; while(n){
  int len=min(n,512);
  if(s.readBytes(buf,len)!=size_t(len))break;
  hash.add(buf,len);
  if(len==n){tail=len;n=0;break;} if(Update.write(buf,len)!=size_t(len))break;
  n-=len;
  yield();
 }
 hash.end();
 http.end();
 BearSSL::PublicKey key(KEY);
 BearSSL::SigningVerifier verifier(&key);
 if(n || !verifier.verify(&hash,sig,256)){
  Serial.println("Rejected");Update.end(false);return;
 }
 if(Update.write(buf,tail)==size_t(tail) && Update.end()){Serial.println("Signed OTA OK");delay(200);ESP.restart();}
 Update.printError(Serial);
}
void setup(){
 Serial.begin(115200);
 pinMode(2,OUTPUT);
 WiFi.persistent(false);
 WiFi.mode(WIFI_STA);
 WiFi.begin();
 WiFi.setAutoReconnect(true);
}
void loop(){
 static uint32_t led=0,status=0,next=10000;
 uint32_t now=millis();
 if(now-led>=500){led=now;digitalWrite(2,!digitalRead(2));}
 if(now-status>=5000){
  status=now;
  Serial.printf("Firmware %u wifi %d IP %s heap %u\n",VERSION,WiFi.status(),WiFi.localIP().toString().c_str(),ESP.getFreeHeap());
 }
 if(Serial.available()){
  String line=Serial.readStringUntil('\n');
  if(line.startsWith("SET ") && line.indexOf('\t')>4){
   int i=line.indexOf('\t');
   WiFi.persistent(true);
   WiFi.begin(line.substring(4,i).c_str(),line.substring(i+1).c_str());
   WiFi.persistent(false);
  }
 }
 if(WiFi.isConnected() && int32_t(now-next)>=0){
  checkOTA(); next=millis()+120000;
 }
 delay(2);
}

