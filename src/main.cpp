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
void setup(){
 Serial.begin(115200);
 readAt(META,&rec,sizeof(rec));
 trial=rec.magic==TAG&&rec.done&&rec.confirmed;
 WiFi.persistent(false);WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(false);
 loadSettings();initIO();network();
 mq.setServer(cfg.host,cfg.port);mq.setCallback(receive);mq.setSocketTimeout(2);
 web.collectHeaders("X-ESP");
 web.onNotFound(api);web.begin();logEvent(ESP.getResetReason());
}
void loop(){
 network();guard();measure();web.handleClient();broker();
 static uint32_t status=0;
 if(millis()-status>=5000){
  status=millis();
  Serial.printf("Firmware %u wifi %d IP %s heap %u block %u trial %d\n",VERSION,WiFi.status(),WiFi.localIP().toString().c_str(),ESP.getFreeHeap(),ESP.getMaxFreeBlockSize(),trial);
 }
 if(Serial.available()&&Serial.readStringUntil('\n')=="ACCESS")Serial.printf("ACCESS %s %s\n",cfg.admin,cfg.ap);
 if(WiFi.isConnected()&&!trial&&int32_t(millis()-nextCheck)>=0){
  bool pulse=false;for(int i=0;i<4;i++)if(state[i]&&cfg.relays[i].mode==2)pulse=true;
  if(!pulse){updateOTA();logEvent(otaMsg);nextCheck=millis()+120000;}
 }
 delay(2);
}

