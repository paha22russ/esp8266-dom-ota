OneWire bus(4);
DallasTemperature ds(&bus);
#include "ca.h"
WiFiClient tcp;
std::unique_ptr<BearSSL::WiFiClientSecure> encrypted;
std::unique_ptr<BearSSL::X509List> roots;
bool useTLS(){return cfg.port==5375||cfg.port==8883;}
String mqStatus;
uint32_t mqNext,mqSince,mqConnects,mqFailures;
void logEvent(String);
void retryMQ(String why){
 mqFailures++;
 unsigned wait=mqFailures<3?5:mqFailures<6?10:30;
 mqNext=millis()+wait*1000;
 mqStatus=why;
 logEvent(why);
}

PubSubClient mq(tcp);
bool state[4],dirty[4],converting=false;
uint32_t offAt[4],last[8],started;
float temp[8];
char found[8][17];int countFound=0;
void scanBus(){
 ds.begin();ds.setWaitForConversion(false);countFound=0;
 DeviceAddress a;
 for(int i=0;i<ds.getDeviceCount()&&countFound<8;i++){
  if(!ds.getAddress(a,i)||a[0]!=0x28)continue;
  for(int j=0;j<8;j++)sprintf(found[countFound]+2*j,"%02X",a[j]);
  countFound++;
 }
}
void drive(int i,bool on){
 auto &r=cfg.relays[i];
 if(!r.mode)return;
 digitalWrite(r.pin,on^r.invert);
 state[i]=on;dirty[i]=true;
 if(on&&r.mode==2)offAt[i]=millis()+1000*r.pulse;
}
void initIO(){
 for(int i=0;i<4;i++){
  auto &r=cfg.relays[i];
  if(r.mode){drive(i,r.mode==1&&r.onBoot&&!trial);pinMode(r.pin,OUTPUT);drive(i,state[i]);}
 }
 for(auto &v:temp)v=NAN;
 scanBus();
}
void regulate(){
 for(int i=0;i<4;i++){
  auto &r=cfg.relays[i];
  if(r.mode==2 && state[i] && int32_t(millis()-offAt[i])>=0)drive(i,false);
  if(r.mode<3)continue;
  float t=NAN;
  for(int k=0;k<8;k++)if(!strcmp(r.id,cfg.probes[k].id)&&millis()-last[k]<uint32_t(cfg.probes[k].period*1000+4000))t=temp[k];
  bool on=state[i];
  if(isnan(t)||trial)on=false;
  else if(t<=r.target-r.gap/2)on=r.mode==3;
  else if(t>=r.target+r.gap/2)on=r.mode==4;
  if(on!=state[i])drive(i,on);
 }
}
bool pending[8],networkSent;
IPAddress reportedIp;
String reportedSsid;
uint32_t reports;
void measure(){
 bool due=false;
 for(int i=0;i<8;i++){
  auto &p=cfg.probes[i];
  if(!p.id[0]||(last[i]&&millis()-last[i]<uint32_t(p.period*1000)))continue;
  due=true;
  if(!converting||millis()-started<800)continue;
  DeviceAddress a;
  for(int j=0;j<8;j++){char part[]={p.id[j*2],p.id[j*2+1],0};a[j]=strtoul(part,nullptr,16);}
  float x=ds.getTempC(a);
  temp[i]=(x < -55||x>125)?NAN:x+p.offset;last[i]=millis();
  pending[i]=p.topic[0];
 }
 if(converting&&millis()-started>=800)converting=false;
 else if(!converting&&due){ds.requestTemperatures();started=millis();converting=true;}
 regulate();
}
bool command(int i,bool on){
 if(i<0||i>3||trial)return false;
 int m=cfg.relays[i].mode;if(m!=1&&m!=2)return false;
 drive(i,on);return true;
}
void receive(char *topic,uint8_t *b,unsigned n){
 String value;for(unsigned i=0;i<n;i++)value+=char(b[i]);
 if(value!="ON"&&value!="OFF"&&value!="1"&&value!="0")return;
 for(int i=0;i<4;i++)if(cfg.relays[i].topic[0]&&String(cfg.relays[i].topic)+"/set"==topic)command(i,value=="ON"||value=="1");
}
const char* availabilityTopic(){
 static char topic[24];
 if(!topic[0])snprintf(topic,sizeof(topic),"esp/%06x/status",ESP.getChipId());
 return topic;
}
bool announced=false;
void mqttShutdown(){
 if(mq.connected()){
  if(mq.publish(availabilityTopic(),"offline",true))mq.disconnect();
  else if(encrypted)encrypted->stop();
  else tcp.stop();
 }
 announced=false;
}
void pauseTLS(){
 if(!encrypted)return;
 mqttShutdown();encrypted->stop();mq.setClient(tcp);
 encrypted.reset();roots.reset();mqNext=millis()+2000;
}
void broker(){
 if(!cfg.host[0]||!WiFi.isConnected()||trial)return;
 if(!mq.connected()){
  if(mqNext&&int32_t(millis()-mqNext)<0)return;
  if(useTLS()){
   if(time(nullptr)<1735689600){mqStatus="Ожидание времени NTP";return;}
   if(!encrypted){
    roots.reset(new BearSSL::X509List(ROOT));
    encrypted.reset(new BearSSL::WiFiClientSecure);
    encrypted->setTrustAnchors(roots.get());
    encrypted->setBufferSizes(6144,512);
    mq.setClient(*encrypted);
   }
  }
  IPAddress ip;
  if(!WiFi.hostByName(cfg.host,ip,3000)){retryMQ("MQTT: ошибка DNS");return;}
  String id="esp-"+String(ESP.getChipId(),HEX);
  if(!mq.connect(id.c_str(),cfg.user[0]?cfg.user:nullptr,cfg.password,availabilityTopic(),1,true,"offline")){
   int err=mq.state(),ssl=encrypted?encrypted->getLastSSLError():0;
   if(encrypted)encrypted->stop();
   if(ssl)retryMQ("MQTT: ошибка TLS "+String(ssl));
   else if(err==4||err==5)retryMQ("MQTT: отказ в доступе");
   else if(err==-2)retryMQ("MQTT: сервер недоступен");
   else retryMQ("MQTT: код "+String(err));
   return;
  }
  mqFailures=0;mqNext=0;mqSince=millis();mqConnects++;
  networkSent=false;announced=false;
  for(int i=0;i<8;i++)if(last[i]&&cfg.probes[i].topic[0])pending[i]=true;
  logEvent("MQTT подключён");
  mqStatus=useTLS()?"Подключено · TLS":"Подключено · TCP";
  for(int i=0;i<4;i++){
   auto &r=cfg.relays[i];
   if(r.mode&&r.topic[0]){
    if(r.mode<=2)mq.subscribe((String(r.topic)+"/set").c_str());
    dirty[i]=true;
   }
  }
 }
 if(!mq.loop())return;
 if(!announced)announced=mq.publish(availabilityTopic(),"online",true);
 static uint32_t nextReport=0,nextIp=0;
 uint32_t now=millis();
 if(int32_t(now-nextReport)>=0||int32_t(now-nextIp)>=0){
  IPAddress ip=WiFi.localIP();
  String ssid=WiFi.SSID();
  bool changed=!networkSent||ip!=reportedIp||ssid!=reportedSsid;
  if(changed||int32_t(now-nextIp)>=0){
   char base[24];snprintf(base,sizeof(base),"esp/%06x/",ESP.getChipId());
   networkSent=mq.publish((String(base)+"ip").c_str(),ip.toString().c_str(),true)
            && (!changed||mq.publish((String(base)+"ssid").c_str(),ssid.c_str(),true));
   if(networkSent){reportedIp=ip;reportedSsid=ssid;reports++;}
   nextIp=now+(networkSent?10000:1000);
  }
  nextReport=now+1000;
 }
 for(int i=0;i<8;i++)if(pending[i]){
  bool valid=isfinite(temp[i])&&millis()-last[i]<uint32_t(cfg.probes[i].period*1000+4000);
  if(mq.publish(cfg.probes[i].topic,valid?String(temp[i],1).c_str():"offline",true))pending[i]=false;
 }
 for(int i=0;i<4;i++)if(dirty[i]&&cfg.relays[i].topic[0]&&mq.publish((String(cfg.relays[i].topic)+"/state").c_str(),state[i]?"ON":"OFF",true))dirty[i]=false;
}
bool ap=false;
void network(){
 static int index=0;
 static uint32_t next=0,lost=0;
 if(WiFi.isConnected()){
  lost=millis();index=0;
  if(ap){WiFi.softAPdisconnect(true);ap=false;}
  return;
 }
 if(!ap&&millis()-lost>=60000){
  WiFi.mode(WIFI_AP_STA);ap=WiFi.softAP("ESP-Setup",cfg.ap);
 }
 if(int32_t(millis()-next)<0)return;
 next=millis()+15000;
 for(int i=0;i<10;i++){
  auto &w=cfg.nets[index];index=(index+1)%10;
  if(w.ssid[0]){WiFi.begin(w.ssid,w.pass);return;}
 }
}

