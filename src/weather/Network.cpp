#include "Weather.h"
#include <WiFi.h>
#include "Portal.h"
#include <Preferences.h>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <cJSON.h>
#include <atomic>
#include <time.h>
#include <esp_system.h>

namespace weatherApp {
namespace {
std::atomic<uint32_t> epoch{0}, rainAt{0};
std::atomic<bool> radioBusy{false};
std::atomic<bool> noPortal{false};
std::atomic<bool> enabled{false}, manual{false};
QueueHandle_t mailbox=nullptr;
View v{};
portMUX_TYPE skyLock=portMUX_INITIALIZER_UNLOCKED;
LakeFix lastSky{};
Preferences prefs;
struct Config {
  char ssid[33], password[65], city[81];
  double lat, lon;
  bool resolved;
} cfg{};
bool current() {return enabled && epoch.load()==v.generation;}
void status(const char* text) {
  strlcpy(v.status,text,sizeof v.status);
  xQueueOverwrite(mailbox,&v);
}
bool nap(int ms) {
  while(ms>0 && current()){ delay(50); ms-=50; }
  return current();
}

String escapeQuery(const char* s) {
  String result;
  while(*s) {char b[4]; snprintf(b,sizeof b,"%%%02X",(unsigned char)*s++); result+=b;}
  return result;
}
esp_err_t receive(esp_http_client_event_t* e) {
  if(!current()) return ESP_FAIL;
  if(e->event_id==HTTP_EVENT_ON_DATA) {
    String& body=*static_cast<String*>(e->user_data);
    if(body.length()+e->data_len>16384 || !body.concat((const char*)e->data,e->data_len)) return ESP_FAIL;
  }
  return ESP_OK;
}
cJSON* getJson(const String& url) {
  String body;
  esp_http_client_config_t options{};
  options.url=url.c_str();
  options.timeout_ms=6500;
  options.crt_bundle_attach=esp_crt_bundle_attach;
  options.event_handler=receive;
  options.user_data=&body;
  options.disable_auto_redirect=true;
  options.buffer_size_tx=1024;
  options.buffer_size=2048;
  auto client=esp_http_client_init(&options);
  if(!client) return nullptr;
  bool ok=esp_http_client_perform(client)==ESP_OK && esp_http_client_get_status_code(client)==200;
  esp_http_client_cleanup(client);
  return ok && current()?cJSON_Parse(body.c_str()):nullptr;
}
cJSON* field(cJSON* obj,const char* name) {return cJSON_GetObjectItemCaseSensitive(obj,name);}
bool locate() {
  if(cfg.resolved) return true;
  status("Finding city");
  cJSON* root=getJson("https://geocoding-api.open-meteo.com/v1/search?count=1&language=en&name="+escapeQuery(cfg.city));
  if(!root) {status("City API error");return false;}
  auto first=cJSON_GetArrayItem(field(root,"results"),0);
  auto lat=field(first,"latitude"),lon=field(first,"longitude");
  if(cJSON_IsNumber(lat)&&cJSON_IsNumber(lon)) {
    cfg.lat=lat->valuedouble;cfg.lon=lon->valuedouble;cfg.resolved=true;
    if(current()) prefs.putBytes("config",&cfg,sizeof cfg);
  } else status("City not found");
  cJSON_Delete(root);
  return cfg.resolved;
}
bool decode(cJSON* root,Forecast& f) {
  auto daily=field(root,"daily"),offset=field(root,"utc_offset_seconds");
  if(!cJSON_IsNumber(offset)) return false;
  f.offset=offset->valueint;
  for(int i=0;i<2;i++){
    auto at=[&](const char* name){return cJSON_GetArrayItem(field(daily,name),i);};
    Day& d=f.day[i];
    auto date=at("time"),hi=at("temperature_2m_max"),lo=at("temperature_2m_min");
    auto code=at("weather_code"),rain=at("precipitation_probability_max"),wind=at("wind_speed_10m_max");
    if(!cJSON_IsString(date)||strlen(date->valuestring)!=10||!cJSON_IsNumber(hi)||
       !cJSON_IsNumber(lo)||!cJSON_IsNumber(code)) return false;
    strlcpy(d.date,date->valuestring,sizeof d.date);
    d.high=lround(hi->valuedouble);d.low=lround(lo->valuedouble);d.code=code->valueint;
    d.rain=cJSON_IsNumber(rain)?rain->valueint:-1;
    d.wind=cJSON_IsNumber(wind)?lround(wind->valuedouble):-1;
  }
  f.updated=time(nullptr);
  return true;
}
bool requestForecast() {
  if(!locate()||!current())return false;
  status("Updating");
  String url="https://api.open-meteo.com/v1/forecast?latitude="+String(cfg.lat,5)+"&longitude="+String(cfg.lon,5)
    +"&timezone=auto&forecast_days=2&current=precipitation,weather_code&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,wind_speed_10m_max";
  auto root=getJson(url);
  Forecast f{};
  bool ok=root && decode(root,f);
  if(ok && current()){
    auto live=field(root,"current");
    auto code=field(live,"weather_code"), mm=field(live,"precipitation");
    int k=cJSON_IsNumber(code)?code->valueint:-1;
    bool wet=(k>=51&&k<=67)||(k>=80&&k<=82)||
             (k>=95&&k<=99&&cJSON_IsNumber(mm)&&mm->valuedouble>0);
    rainAt=wet?millis():0;
    portENTER_CRITICAL(&skyLock);
    lastSky={f.updated,f.offset,k};
    portEXIT_CRITICAL(&skyLock);
  }
  cJSON_Delete(root);
  if(ok && current()) {
    v.forecast=f;
    prefs.putBytes("forecast",&f,sizeof f);
    status("Live");
  } else status("API retry");
  return ok;
}

bool connected(){
  return WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())!=0;
}
void beginJoin(){
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  WiFi.setTxPower(WIFI_POWER_17dBm);
  WiFi.begin(cfg.ssid,cfg.password);
}

// Only one radio mode at a time. HTTP runs on ESP-IDF's own task and sends
// complete form data to this worker via a one-element queue.
static std::atomic<uint32_t> savedEpoch{0};
bool portal(){
  bool retry=false;
  while(current()){
    v.setup=false;
    status("Scanning");
    if(!provisioning::startPortal()){
      status("AP error");
      while(current() && !manual.exchange(false))delay(50);
      continue;
    }
    strlcpy(v.ap,provisioning::apName(),sizeof v.ap);
    strlcpy(v.key,provisioning::setupKey,sizeof v.key);
    v.setup=true;
    status(retry?"Join failed - retry":"Scan to join");
    provisioning::Credentials info{};
    bool got=false,phone=false,visited=false;
    uint32_t checked=0;
    while(current()){
      if(provisioning::pollPortal(info)){
        status("Received");
        got=nap(1000);
        break;
      }
      if(millis()-checked>=400){
        checked=millis();
        bool present=WiFi.softAPgetStationNum()>0;
        bool page=present && provisioning::pageViews()>0;
        if(phone!=present || visited!=page){
          phone=present;visited=page;
          status(!present?"Scan to join":page?"Page opened":"Phone joined");
        }
      }
      delay(5);
    }
    provisioning::stopPortal();
    v.setup=false;
    if(!got || !current())return false;

    cfg={};
    strlcpy(cfg.ssid,info.ssid,sizeof cfg.ssid);
    strlcpy(cfg.password,info.password,sizeof cfg.password);
    strlcpy(cfg.city,info.city,sizeof cfg.city);
    if(strchr(cfg.city,','))
      cfg.resolved=sscanf(cfg.city,"%lf ,%lf",&cfg.lat,&cfg.lon)==2;

    status("Connecting");
    beginJoin();
    uint32_t started=millis();
    while(current() && !connected() && millis()-started<20000)nap(100);
    if(!current())return false;
    if(connected()){
      if(prefs.putBytes("config",&cfg,sizeof cfg)!=sizeof cfg){
        status("Save failed");
        nap(1600);
        if(!current())return false;
        WiFi.mode(WIFI_OFF);
        retry=true;continue;
      }
      savedEpoch=v.generation;
      status("Connected");
      return current();
    }
    WiFi.mode(WIFI_OFF);
    retry=true;
    status("WiFi failed");
    nap(1400);
  }
  return false;
}

void run(){
  cfg={};
  if(prefs.getBytesLength("config")==sizeof cfg)prefs.getBytes("config",&cfg,sizeof cfg);
  if(prefs.getBytesLength("forecast")==sizeof(Forecast))prefs.getBytes("forecast",&v.forecast,sizeof v.forecast);
  if(!cfg.ssid[0] || !cfg.city[0] || cfg.ssid[32] || cfg.password[64] || cfg.city[80]){
    cfg={};
    v.forecast={};
    switch(esp_reset_reason()){
      case ESP_RST_PANIC: strcpy(v.label,"Crash boot"); break;
      case ESP_RST_BROWNOUT: strcpy(v.label,"Power dip"); break;
      case ESP_RST_WDT: case ESP_RST_TASK_WDT: case ESP_RST_INT_WDT:
        strcpy(v.label,"WDT boot"); break;
      default: break;
    }
    if(noPortal || !current() || !portal())return;
  }
  WiFi.mode(WIFI_STA);
  if(cfg.resolved && strchr(cfg.city,','))strcpy(v.label,"Local");
  else {
    bool ascii=true;
    for(const unsigned char c:cfg.city) if(c>126|| (c>0&&c<32))ascii=false;
    strlcpy(v.label,ascii?cfg.city:"Local",sizeof v.label);
    v.label[10]=0;
  }
  uint32_t interval=0,stamp=0;
  bool clockStarted=false;
  while(current()){
    if(!connected()){
      status("Connecting");
      beginJoin();
      for(int i=0;i<150 && current()&&!connected();i++)nap(100);
      if(!current())break;
      if(!connected()){
        status("No WiFi");
        for(int i=0;i<200&&current()&&!manual;i++)nap(100);
        manual=false;
        continue;
      }
    }
    if(!clockStarted){
      configTime(0,0,"ntp.aliyun.com","pool.ntp.org","time.cloudflare.com");
      clockStarted=true;
    }
    if(time(nullptr)<1700000000){
      status("Sync clock");
      for(int i=0;i<120&&time(nullptr)<1700000000&&current();i++)nap(100);
      if(time(nullptr)<1700000000){status("Clock retry");nap(5000);continue;}
    }
    if(!current())break;
    auto now=time(nullptr)+v.forecast.offset;
    auto prev=v.forecast.updated+v.forecast.offset;
    if(!interval || millis()-stamp>=interval || manual.exchange(false) ||
       (interval>60000 && now/86400!=prev/86400)){
      manual=false;
      interval=requestForecast()?1800000u:60000u;stamp=millis();
    }
    nap(250);
  }
}
void worker(void*){
  prefs.begin("pp16net",false);
  WiFi.persistent(false);
  while(true) {
    uint32_t id=epoch.load();
    if(!enabled){delay(60);continue;}
    radioBusy=true;
    if(!enabled || id!=epoch.load()){radioBusy=false;continue;}
    v={};v.generation=id;
    if(current())run();
    // A failed start should not spin up another AP on its own.
    while(current())delay(100);

    WiFi.mode(WIFI_OFF);
    radioBusy=false;
    delay(100);
  }
}
}
bool credentials(char* ssid,char* password){
    Preferences stored;Config c{};
    if(!stored.begin("pp16net",true))return false;
    bool ok=stored.getBytesLength("config")==sizeof c && stored.getBytes("config",&c,sizeof c)==sizeof c;
    stored.end();
    if(!ok || !c.ssid[0] || c.ssid[32] || c.password[64] || !c.city[0] || c.city[80])return false;
    memcpy(ssid,c.ssid,33);memcpy(password,c.password,65);
    return true;
}
int32_t zoneOffset(){
    Preferences stored;Forecast f{};
    if(!stored.begin("pp16net",true))return INT32_MIN;
    bool ok=stored.getBytesLength("forecast")==sizeof f && stored.getBytes("forecast",&f,sizeof f)==sizeof f;
    stored.end();
    return ok && f.offset>=-43200 && f.offset<=50400?f.offset:INT32_MIN;
}
bool radioIdle(){return !enabled && !radioBusy;}
LakeFix lakeFix(){
    portENTER_CRITICAL(&skyLock);
    LakeFix out=lastSky;
    portEXIT_CRITICAL(&skyLock);
    return out;
}
bool isRaining(){
  uint32_t t=rainAt.load();
  return t && uint32_t(millis()-t)<2100000u;
}
bool provisioned(){return savedEpoch.load()==epoch.load() && enabled;}
void open(bool silent){
  noPortal=silent;
  if(!mailbox) {
    mailbox=xQueueCreate(1,sizeof(View));
    if(mailbox && xTaskCreatePinnedToCore(worker,"weather",16384,nullptr,1,nullptr,0)!=pdPASS){
      v={};strcpy(v.status,"Low memory");xQueueOverwrite(mailbox,&v);
    }
  }
  manual=false;epoch++;enabled=true;
}
void close(){enabled=false;epoch++;}
void refresh(){manual=true;}
bool snapshot(View& out){
  if(!mailbox){strcpy(out.status,"Low memory");return true;}
  return xQueuePeek(mailbox,&out,0)==pdTRUE && (!out.generation||out.generation==epoch.load());
}
}
