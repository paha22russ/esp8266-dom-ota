#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ArduinoJson.h>
#include <DallasTemperature.h>
#include <PubSubClient.h>
#include "version.h"
#include "ota.h"
#include "config.h"
#include "control.h"
#include "page.h"
#include "web.h"
#include <Ticker.h>
Ticker indicator;
volatile uint8_t signalMode=0;
void tickLed(){
 static uint8_t phase=0,previous=255;
 uint8_t m=signalMode;
 if(m!=previous){phase=0;previous=m;}
 bool lit=m==0?(phase%2==0):(phase==0||(m==1&&phase==3));
 digitalWrite(2,lit?LOW:HIGH);
 phase=(phase+1)%50;
}
void updateSignal(){
 if(!WiFi.isConnected()){signalMode=0;return;}
 bool ok=!trial&&(!cfg.host[0]||(mq.connected()&&networkSent)),any=false;
 for(int i=0;i<8;i++)if(cfg.probes[i].id[0]){
  any=true;
  if(!isfinite(temp[i])||millis()-last[i]>=uint32_t(cfg.probes[i].period*1000+4000)||(cfg.host[0]&&pending[i]))ok=false;
 }
 signalMode=ok&&any?2:1;
}
void setup(){
 pinMode(2,OUTPUT);digitalWrite(2,HIGH);indicator.attach_ms(100,tickLed);
 Serial.begin(115200);
 readAt(META,&rec,sizeof(rec));
 trial=rec.magic==TAG&&rec.done&&rec.confirmed;
 WiFi.persistent(false);WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(false);
 loadSettings();initIO();network();

 mq.setServer(cfg.host,cfg.port);mq.setCallback(receive);mq.setSocketTimeout(5);mq.setKeepAlive(60);
 web.collectHeaders("X-ESP");
 web.onNotFound(api);web.begin();logEvent(ESP.getResetReason());
}
void loop(){
 network();
 static bool connected=false;
 if(connected!=WiFi.isConnected()){
  connected=WiFi.isConnected();
  if(connected&&useTLS()&&time(nullptr)<1735689600)configTime(0,0,"pool.ntp.org","time.cloudflare.com","time.google.com");
  logEvent(connected?"Wi-Fi подключён":"Потеря Wi-Fi");
 }
 if(trial){
  guard();
  if(!trial){
   logEvent("Версия подтверждена");
   for(int i=0;i<4;i++)if(cfg.relays[i].mode==1&&cfg.relays[i].onBoot)drive(i,true);
  }
 }
 measure();web.handleClient();broker();updateSignal();
 static uint32_t status=0;
 if(millis()-status>=5000){
  status=millis();
  Serial.printf("Firmware %u wifi %d IP %s heap %u block %u trial %d\n",VERSION,WiFi.status(),WiFi.localIP().toString().c_str(),ESP.getFreeHeap(),ESP.getMaxFreeBlockSize(),trial);
 }
 if(Serial.available()&&Serial.readStringUntil('\n')=="ACCESS")Serial.printf("ACCESS %s %s\n",cfg.admin,cfg.ap);
 if(WiFi.isConnected()&&!trial&&int32_t(millis()-nextCheck)>=0){
  bool pulse=false;for(int i=0;i<4;i++)if(state[i]&&cfg.relays[i].mode==2)pulse=true;
  if(!pulse){
   if(!mq.connected()||!useTLS()||needsImage()){pauseTLS();updateOTA();}
   logEvent(otaMsg);nextCheck=millis()+120000;
  }
 }
 delay(2);
}

