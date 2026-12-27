ESP8266WebServer web(80);
uint32_t nextCheck=15000;
String journal[6];int ji=0;
void logEvent(String s){journal[ji++%6]=String(millis()/1000)+" c · "+s;}
void reply(int code,String msg){web.send(code,"text/plain; charset=utf-8",msg);}
void api(){
 static unsigned failures=0;static uint32_t until=0;
 if(failures>=5&&int32_t(until-millis())>0){reply(429,"Повторите через 30 секунд");return;}
 if(!web.authenticate("admin",cfg.admin)){
  if(web.header("Authorization").length()&&++failures>=5)until=millis()+30000;
  web.requestAuthentication(DIGEST_AUTH,"ESP");return;
 }
 failures=0;
 web.sendHeader("X-Frame-Options","DENY");
 web.sendHeader("Cache-Control","no-store");
 String u=web.uri();
 if(web.method()==HTTP_GET&&u=="/"){web.send_P(200,"text/html; charset=utf-8",PAGE);return;}
 if(web.header("X-ESP")!="1"){reply(403,"Forbidden");return;}
 if(web.method()==HTTP_POST){
  if(u=="/security"&&!trial){
   pauseTLS();
   StaticJsonDocument<512> d;
   if(deserializeJson(d,web.arg("plain"))){reply(400,"JSON");return;}
   String a=d["web"]|"",b=d["ap"]|"";
   if((!a.length()&&!b.length())||(a.length()&&(a.length()<5||a.length()>24))||(b.length()&&(b.length()<8||b.length()>16))){reply(400,"Проверьте длину пароля");return;}
   for(char ch:a+b)if(ch<33||ch>126){reply(400,"Используйте латиницу, цифры и знаки без пробелов");return;}
   std::unique_ptr<Config> c(new Config(cfg));
   if(a.length())a.toCharArray(c->admin,sizeof c->admin);
   if(b.length())b.toCharArray(c->ap,sizeof c->ap);
   if(!save(*c)){reply(500,"Ошибка записи");return;}
   reply(200,"OK");delay(350);restartNow();
  }
  if(u=="/wifi-scan"){
   if(WiFi.scanComplete()!=-1){WiFi.scanDelete();WiFi.scanNetworks(true);}
   reply(200,"OK");return;
  }
  if(u=="/switch"&&web.hasArg("on")&&web.hasArg("i")){bool ok=command(web.arg("i").toInt(),web.arg("on")=="1");reply(ok?200:409,ok?"OK":"Ручное управление недоступно");return;}
  if(u=="/restart"&&!trial){reply(200,"OK");delay(300);restartNow();}
  if(u=="/scan"){scanBus();reply(200,"OK");return;}
  if(u=="/check"&&!trial){nextCheck=millis();reply(200,"OK");return;}
  if(u=="/rollback"&&rec.magic==TAG&&rec.done){reply(200,"OK");delay(300);rollback();return;}
  if(u=="/save"&&!trial){
   pauseTLS();DynamicJsonDocument j(11500);std::unique_ptr<Config> c(new Config(cfg));
   if(deserializeJson(j,web.arg("plain"))||!decode(*c,j.as<JsonObject>())){reply(400,"Проверьте значения, привязку датчика, уникальность адресов, GPIO и топиков реле");return;}
   if(!save(*c)){reply(500,"Ошибка записи");return;}
   reply(200,"OK");delay(400);restartNow();
  }
  reply(409,"Дождитесь подтверждения версии");return;
 }
 if(u=="/wifi-results"){
  int n=WiFi.scanComplete();
  DynamicJsonDocument list(5100);list["count"]=n;
  auto nets=list.createNestedArray("nets");
  for(int i=0;i<n&&nets.size()<40;i++){
   String ssid=WiFi.SSID(i);if(!ssid.length())continue;
   auto row=nets.createNestedObject();row["ssid"]=ssid;row["rssi"]=WiFi.RSSI(i);
   row["open"]=WiFi.encryptionType(i)==ENC_TYPE_NONE;row["ch"]=WiFi.channel(i);
  }
  if(n>=0)WiFi.scanDelete();
  String out;serializeJson(list,out);web.send(200,"application/json",out);return;
 }
 bool config=u=="/config";

 DynamicJsonDocument doc(config?5120:3200);
 if(config){
  doc["host"]=cfg.host;doc["user"]=cfg.user;doc["port"]=cfg.port;doc["password"]="";
  JsonArray a=doc.createNestedArray("nets");
  for(auto &w:cfg.nets){auto o=a.createNestedObject();o["ssid"]=w.ssid;o["pass"]="";o["saved"]=bool(w.pass[0]);}
  a=doc.createNestedArray("probes");
  for(auto &p:cfg.probes){auto o=a.createNestedObject();o["id"]=p.id;o["name"]=p.name;o["topic"]=p.topic;o["period"]=p.period;o["offset"]=p.offset;}
  a=doc.createNestedArray("relays");
  for(auto &r:cfg.relays){auto o=a.createNestedObject();o["id"]=r.id;o["name"]=r.name;o["topic"]=r.topic;o["mode"]=r.mode;o["pin"]=r.pin;o["invert"]=r.invert;o["onBoot"]=r.onBoot;o["target"]=r.target;o["gap"]=r.gap;o["pulse"]=r.pulse;}
 }else{
  doc["v"]=VERSION;doc["trial"]=trial;doc["remote"]=remote;doc["message"]=otaMsg;
  if(rec.magic==TAG){if(rec.done)doc["backup"]=rec.oldVersion;else doc["blocked"]=rec.newVersion;}
  doc["ip"]=ap?WiFi.softAPIP().toString():WiFi.localIP().toString();doc["ssid"]=ap?"ESP-Setup":WiFi.SSID();
  doc["rssi"]=WiFi.RSSI();doc["mqtt"]=mq.connected();doc["heap"]=ESP.getFreeHeap();doc["up"]=millis()/1000;
  doc["networkReports"]=reports;doc["chip"]=String(ESP.getChipId(),HEX);doc["reset"]=ESP.getResetReason();
  doc["weak"]=strlen(cfg.admin)<10;
  int32_t left=mqNext?int32_t(mqNext-millis()):0;
  bool online=mq.connected();
  doc["mqRetry"]=left>0?(left+999)/1000:0;
  doc["mqConnections"]=mqConnects;
  doc["mqSeconds"]=online?(millis()-mqSince)/1000:0;
  doc["mqStatus"]=!cfg.host[0]?"Не настроен":trial?"Проверка версии":!WiFi.isConnected()?"Нет Wi-Fi":online?mqStatus.c_str():mqFailures?mqStatus.c_str():time(nullptr)<1735689600&&useTLS()?"Синхронизация часов":"Подключение…";doc["tls"]=useTLS();
  auto a=doc.createNestedArray("found");for(int i=0;i<countFound;i++)a.add(found[i]);
  a=doc.createNestedArray("state");for(bool b:state)a.add(b);
  a=doc.createNestedArray("temp");for(float v:temp)a.add(isfinite(v)?roundf(v*10)/10:NAN);
  a=doc.createNestedArray("log");for(int i=0;i<6;i++)a.add(journal[(ji+i)%6]);
 }
 if(doc.overflowed()){reply(500,"RAM");return;}
 String out;out.reserve(measureJson(doc)+1);serializeJson(doc,out);web.send(200,"application/json",out);
}
