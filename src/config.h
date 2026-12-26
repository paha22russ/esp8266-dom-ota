struct Network{char ssid[33],pass[65];};
struct Probe{char id[17],name[34],topic[65];float offset;int period;};
struct Relay{char name[34],topic[65],id[17];int pin,mode,pulse;bool invert,onBoot;float target,gap;};
struct Config{
 uint32_t seq,checksum;
 char admin[25],ap[17];
 Network nets[10];
 Probe probes[8];
 Relay relays[4];
 char host[65],user[49],password[65];int port;
} cfg;
static_assert(sizeof(cfg)<4096,"settings too large");
uint32_t slot=0x301000;
uint32_t digest(Config &c){
 uint32_t x=2166136261u;
 for(unsigned i=8;i<sizeof(c);i++)x=(x^((uint8_t*)&c)[i])*16777619u;
 return x^c.seq;
}
bool save(Config &c){
 c.seq=cfg.seq+1;c.checksum=digest(c);
 unsigned dst=slot==0x301000?0x302000:0x301000;
 if(!ESP.flashEraseSector(dst/4096)||!putAt(dst,&c,sizeof(c)))return false;
 slot=dst;cfg=c;return true;
}
void secret(char *dest,int n){
 const char* alphabet="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
 for(int i=0;i<n;i++)dest[i]=alphabet[ESP.random()&31];
}
void loadSettings(){
 std::unique_ptr<Config> c(new Config());
 for(uint32_t a:{0x301000u,0x302000u}){
  if(readAt(a,c.get(),sizeof(cfg))&&c->seq>cfg.seq&&c->checksum==digest(*c)){cfg=*c;slot=a;}
 }
 if(cfg.seq)return;
 secret(cfg.admin,24);secret(cfg.ap,16);
 WiFi.SSID().toCharArray(cfg.nets[0].ssid,33);
 WiFi.psk().toCharArray(cfg.nets[0].pass,65);
 if(!cfg.nets[0].ssid[0])strcpy(cfg.nets[0].ssid,"Dom124");
 cfg.port=1883;
 for(int i=0;i<4;i++){
  auto &r=cfg.relays[i];r.pin=(int[]){5,14,12,13}[i];r.invert=true;r.target=22;r.gap=1;r.pulse=2;
  snprintf(r.name,sizeof(r.name),"Реле %d",i+1);
  snprintf(r.topic,sizeof(r.topic),"esp/%06x/relay/%d",ESP.getChipId(),i+1);
 }
 for(auto &p:cfg.probes)p.period=10;
 save(cfg);
}
template<size_t N> bool field(char (&dst)[N],JsonVariant v){
 const char *s=v.as<const char*>();if(!s||strlen(s)>=N)return false;
 strcpy(dst,s);return true;
}
bool topicOK(const char *s){return !strpbrk(s,"+#\r\n");}
bool decode(Config &c,JsonObject j){
 if(j["nets"].size()!=10||j["probes"].size()!=8||j["relays"].size()!=4)return false;
 int i=0;
 for(JsonObject a:j["nets"].as<JsonArray>()){
  auto &w=c.nets[i++];
  if(!field(w.ssid,a["ssid"]))return false;
  if(strcmp(w.ssid,cfg.nets[i-1].ssid))w.pass[0]=0;
  if(a["pass"].as<String>().length()||a["clear"]==true||!w.ssid[0]){
   if(!field(w.pass,a["pass"]))return false;
  }
  if(w.pass[0]&&strlen(w.pass)<8)return false;
 }
 if(i!=10)return false;
 i=0;
 for(JsonObject a:j["probes"].as<JsonArray>()){
  auto &p=c.probes[i++];
  if(!field(p.id,a["id"])||!field(p.name,a["name"])||!field(p.topic,a["topic"])||!topicOK(p.topic))return false;
  p.period=a["period"];p.offset=a["offset"];
  if(p.period<2||p.period>3600||fabs(p.offset)>20||(p.id[0]&&(strlen(p.id)!=16||strspn(p.id,"0123456789ABCDEF")!=16)))return false;
 }
 if(i!=8)return false;
 for(int k=0;k<8;k++)for(int l=0;l<k;l++)
  if(c.probes[k].id[0]&&!strcmp(c.probes[k].id,c.probes[l].id))return false;
 i=0;uint32_t mask=0;
 for(JsonObject a:j["relays"].as<JsonArray>()){
  auto &r=c.relays[i++];
  if(!field(r.name,a["name"])||!field(r.topic,a["topic"])||!topicOK(r.topic)||!field(r.id,a["id"]))return false;
  r.pin=a["pin"];r.mode=a["mode"];r.pulse=a["pulse"];r.target=a["target"];r.gap=a["gap"];r.invert=a["invert"];r.onBoot=a["onBoot"];
  if((r.pin!=5&&r.pin!=12&&r.pin!=13&&r.pin!=14)||r.mode<0||r.mode>4||r.pulse<1||r.pulse>3600||r.gap<0.1||r.gap>50||r.target < -55||r.target>125)return false;
  if(r.mode){
   if(mask&(1u<<r.pin))return false;
   mask|=1u<<r.pin;
   if(r.mode>=3){
    bool linked=false;
    for(auto &p:c.probes)if(p.id[0]&&!strcmp(p.id,r.id))linked=true;
    if(!linked)return false;
   }
   for(int k=0;k<i-1;k++)if(c.relays[k].mode&&r.topic[0]&&!strcmp(c.relays[k].topic,r.topic))return false;
  }
 }
 c.port=j["port"];
 if(i!=4||!field(c.host,j["host"])||!field(c.user,j["user"])||c.port<1||c.port>65535)return false;
 if(String(c.host).endsWith(".wqtt.ru")&&c.port!=5375)return false;
 if(strcmp(c.host,cfg.host)||c.port!=cfg.port)c.password[0]=0;
 if(j["password"].as<String>().length()||j["clear"]==true)if(!field(c.password,j["password"]))return false;
 return true;
}

