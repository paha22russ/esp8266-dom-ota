#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include "key.h"
#include "version.h"
#if __has_include("provision.h")
#include "provision.h"
#endif
ESP8266WebServer web(80);
String status="waiting";
uint32_t due=15000;
const char* poll(){
 BearSSL::WiFiClientSecure tls;
 tls.setInsecure(); // Only signed images from the device-specific key can boot.
 HTTPClient http;
 http.useHTTP10(true);http.setTimeout(15000);
 http.begin(tls,String("https://raw.githubusercontent.com/paha22russ/esp8266-dom-ota/server-start/update.bin?from=")+VERSION);
 int code=http.GET(),size=http.getSize()-260;
 if(code!=200||size<8192||size>471040||size%4)return "download error";
 auto &s=http.getStream();s.setTimeout(15000);
 uint32_t version;
 uint8_t signature[256];static uint8_t buf[512];
 if(s.readBytes((char*)&version,4)!=4)return "header error";
 if(version<=VERSION)return "up to date";
 if(s.readBytes(signature,256)!=256)return "signature missing";
 BearSSL::HashSHA256 h;h.begin();h.add(&version,4);
 if(!Update.begin(size))return "no space";
 // Keep final chunk out of flash until the signature passes.
 while(size>0){
  int len=min(size,512);
  if(s.readBytes(buf,len)!=size_t(len)){Update.end(false);return "read error";}
  h.add(buf,len);
  if(size==len)break;
  if(Update.write(buf,len)!=size_t(len)){Update.end(false);return "write error";}
  size-=len;
  yield();
 }
 http.end();h.end();
 BearSSL::PublicKey key(KEY);BearSSL::SigningVerifier verifier(&key);
 if(!verifier.verify(&h,signature,sizeof(signature))){Update.end(false);return "bad signature";}
 if(Update.write(buf,size)!=size_t(size)||!Update.end())return "install error";
 delay(100);ESP.restart();return "restarting";
}
void setup(){
 WiFi.persistent(false);WiFi.mode(WIFI_STA);
#ifdef SEED
 WiFi.persistent(true);WiFi.begin("Dom124",SEED);WiFi.persistent(false);
#else
 WiFi.begin();
#endif
 WiFi.setAutoReconnect(true);
 web.on("/",HTTP_GET,[]{
  web.sendHeader("Cache-Control","no-store");
  web.send(200,"text/plain; charset=utf-8",String("ESP-01S Server Start v")+VERSION+"\nPower button: DISABLED\nIP: "+WiFi.localIP().toString()+"\nMAC: "+WiFi.macAddress()+"\nFlash: "+ESP.getFlashChipRealSize()+"\nSigned OTA: "+status+"\nUptime: "+millis()/1000);
 });
 web.begin();
}
void loop(){
 web.handleClient();
 if(WiFi.isConnected()&&int32_t(millis()-due)>=0){status=poll();due=millis()+120000;}
 delay(2);
}
