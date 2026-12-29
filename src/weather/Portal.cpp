#include "Portal.h"
#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_http_server.h>
#include <atomic>

namespace provisioning {
namespace {
httpd_handle_t server=nullptr;
WiFiUDP dns;
bool dnsReady=false;
IPAddress localIP;
char name[20];
String html;
QueueHandle_t results=nullptr;
std::atomic<uint32_t> views{0};
std::atomic<bool> accepted{false};

constexpr char form[] = R"PAGE(<!doctype html><html lang="zh-CN"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Pixel Weather · 配网</title>
<style>
*{box-sizing:border-box}body{max-width:470px;margin:0 auto;padding:30px 22px;background:#091423;color:#eff8ff;font:16px system-ui,sans-serif}
header{color:#77e4ed;font:700 13px monospace;letter-spacing:2px}h1{font-size:25px;margin:10px 0 22px}
p{color:#b8d6e4;line-height:1.55;font-size:14px;margin:8px 0 14px}
label{display:block;margin:16px 0 7px}input,select,button{display:block;width:100%;border:1px solid #43627c;border-radius:9px;background:#142c42;color:#fff;font:inherit;padding:12px}
select{cursor:pointer;min-height:48px}option{color:#0d2133;background:white}input::placeholder{color:#9bb4c9}
details{margin-top:12px}summary{color:#77e4ed;cursor:pointer;padding:3px 0}
button{background:#ffcf76;color:#11253a;font-weight:bold;cursor:pointer;margin:20px 0 12px}
</style></head><body><header>STICKS3 · PIXEL WEATHER</header><h1>连接网络，选择城市</h1>
<form method="post" action="http://192.168.4.1/connect" autocomplete="off">
<label for="nearby">附近的 Wi-Fi · 2.4 GHz</label>
<select id="nearby" name="s">%OPTIONS%</select>
<details %OPEN%><summary>找不到网络？手动输入</summary>
<label for="manual">手填名称优先于上方选择</label>
<input id="manual" name="m" maxlength="32" placeholder="输入完整的 Wi-Fi 名称" autocapitalize="none" autocorrect="off" spellcheck="false"></details>
<label for="pass">家庭 Wi-Fi 密码</label>
<input id="pass" type="password" name="p" autocomplete="new-password" placeholder="开放网络可留空" maxlength="64">
<label for="city">预报城市（英文或拼音）</label>
<input id="city" name="c" maxlength="60" required placeholder="Beijing, Singapore, London" spellcheck="false">
<p>请用英文或拼音，例如 Beijing 或 Singapore。同名城市使用第一个匹配结果。也可输入纬度和经度，用英文逗号分隔。</p>
<button type="submit">连接并查看天气</button></form>
<p>提交后临时热点会关闭。连接失败时，可用同一二维码重试。密码仅在连接成功后保存到设备。预报由 Open-Meteo 提供。</p>
</body></html>)PAGE";
constexpr char submittedPage[]=R"PAGE(<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<body style="background:#091423;color:#e4f1ff;padding:8%;font:17px system-ui"><b style="color:#77e4ed">PIXEL WEATHER</b>
<h2>已收到，正在连接</h2>临时热点将关闭。请查看开发板上的连接状态和天气预报。连接失败可扫描原二维码重试。</body></html>)PAGE";

esp_err_t respond(httpd_req_t* r, const char* body, const char* status="200 OK") {
  httpd_resp_set_status(r,status);
  httpd_resp_set_type(r,"text/html; charset=utf-8");
  httpd_resp_set_hdr(r,"Cache-Control","no-store");
  httpd_resp_set_hdr(r,"Connection","close");
  httpd_resp_sendstr(r,body);
  // Explicitly close this one HTTP connection after responding. The AP stays on.
  return ESP_FAIL;
}
esp_err_t getPage(httpd_req_t* r) {
  if (strcmp(r->uri,"/") && strncmp(r->uri,"/?",2)) {
    httpd_resp_set_hdr(r,"Location","http://192.168.4.1/");
    return respond(r,"","302 Found");
  }
  ++views;
  return respond(r,html.c_str());
}
esp_err_t submit(httpd_req_t* r) {
  if (accepted.load()) return respond(r,submittedPage);
  char body[768];
  if(!r->content_len || r->content_len>sizeof body)
    return respond(r,"Invalid form size","400 Bad Request");
  size_t have=0;
  const uint32_t start=millis();
  while(have<r->content_len) {
    if(millis()-start>=3000) return ESP_FAIL;
    int n=httpd_req_recv(r,body+have,r->content_len-have);
    if(n<=0) return ESP_FAIL;  // including timeout: no spin and no partial commit
    have+=n;
  }
  Credentials candidate{};
  if(!parseForm(body,have,candidate))
    return respond(r,"<meta charset=utf-8>请选择或填写 Wi-Fi，检查密码长度和预报城市。<a href='/'>重新填写</a>","400 Bad Request");
  for(const unsigned char c:candidate.city) if(c>127)
    return respond(r,"<meta charset=utf-8>请用英文或拼音填写城市，例如 Beijing。<a href='/'>重新填写</a>","400 Bad Request");
  if(strchr(candidate.city,',')){
    double lat=0,lon=0;
    char extra;
    if(sscanf(candidate.city,"%lf ,%lf %c",&lat,&lon,&extra)!=2 ||
        !(lat>=-90 && lat<=90 && lon>=-180 && lon<=180))
      return respond(r,"<meta charset=utf-8>请使用英文城市名，或输入纬度,经度。<a href='/'>重新填写</a>","400 Bad Request");
  }
  // No radio calls, NVS writes or server shutdown from inside an HTTP callback.
  accepted=true;
  respond(r,submittedPage);
  xQueueOverwrite(results,&candidate);
  return ESP_FAIL;
}
bool serve() {
  httpd_config_t c=HTTPD_DEFAULT_CONFIG();
  c.recv_wait_timeout=2;
  c.send_wait_timeout=2;
  c.stack_size=8192;
  c.max_req_hdr_len=2048;
  c.max_open_sockets=5;
  c.lru_purge_enable=true;
  c.uri_match_fn=httpd_uri_match_wildcard;
  if(httpd_start(&server,&c)!=ESP_OK)return false;
  httpd_uri_t get{},post{};
  get.uri="/*";get.method=HTTP_GET;get.handler=getPage;
  post.uri="/connect";post.method=HTTP_POST;post.handler=submit;
  return httpd_register_uri_handler(server,&post)==ESP_OK &&
         httpd_register_uri_handler(server,&get)==ESP_OK;
}
String networks(){
  // A real select works in captive browsers with no JS or datalist support.
  String list;
  WiFi.setScanTimeout(5500);
  int n=WiFi.scanNetworks(false,false,false,220);
  if(n<=0){
    WiFi.scanDelete();
    delay(200);
    n=WiFi.scanNetworks(false,false,false,220);
  }
  String seen[40];
  int count=0;
  for(int i=0;i<n && count<40;i++){
    String ssid=WiFi.SSID(i);
    if(ssid.isEmpty())continue;
    bool duplicate=false;
    for(int k=0;k<count;k++)if(ssid==seen[k]){duplicate=true;break;}
    if(duplicate)continue;
    seen[count++]=ssid;
    ssid.replace("&","&amp;");ssid.replace("<","&lt;");ssid.replace(">","&gt;");ssid.replace("\"","&quot;");
    int rssi=WiFi.RSSI(i);
    list+="<option value=\""+ssid+"\">"+ssid;
    list+=(rssi>=-60?" · 强":rssi>=-75?" · 中":" · 弱");
    list+="</option>";
  }
  WiFi.scanDelete();
  if(count)list="<option value=\"\">请选择网络（"+String(count)+" 个）</option>"+list;
  return list;
}

// Only serve the setup address on our local AP. Poll in the same task as the
// form, so there is no asynchronous DNS callback during network teardown.
void pollSetupDns(WiFiUDP& udp, const IPAddress& ip){
  int count=udp.parsePacket();
  if(count<=0)return;
  uint8_t p[512];
  if(count<17 || count>int(sizeof p)){udp.clear();return;}
  if(udp.read(p,count)!=count || (p[2]&0xf8) || p[4]!=0 || p[5]!=1)return;
  size_t n=count,pos=12;
  while(pos<n && p[pos]){
    if(p[pos]>63)return;
    pos+=1+p[pos];
  }
  if(pos+5>n || pos>266 || p[pos+3] || p[pos+4]!=1)return;
  bool ipv4=p[pos+1]==0 && (p[pos+2]==1 || p[pos+2]==255);
  size_t bytes=pos+5;
  p[2]=0x84 | (p[2]&1);
  p[3]=0;
  memset(p+6,0,6);
  if(ipv4){
    p[7]=1;
    const uint8_t answer[]={0xc0,12,0,1,0,1,0,0,0,0,0,4,ip[0],ip[1],ip[2],ip[3]};
    memcpy(p+bytes,answer,sizeof answer);
    bytes+=sizeof answer;
  }
  if(udp.beginPacket(udp.remoteIP(),udp.remotePort())){
    udp.write(p,bytes);udp.endPacket();
  }
}



} // namespace
const char* apName(){return name;}
uint32_t pageViews(){return views.load();}
bool startPortal(){
  if(!results)results=xQueueCreate(1,sizeof(Credentials));
  if(!results)return false;
  xQueueReset(results);
  views=0;
  accepted=false;
  {
    String options;
    if(WiFi.mode(WIFI_STA)){
      WiFi.setAutoReconnect(false);
      options=networks();
    }
    html=form;
    html.replace("%OPEN%",options.isEmpty()?"open":"");
    if(options.isEmpty())options="<option value=\"\">未发现网络，请在下方手填</option>";
    html.replace("%OPTIONS%",options);
  }
  snprintf(name,sizeof name,"PixelSetup-%04X",unsigned(ESP.getEfuseMac()&65535));
  if(!WiFi.mode(WIFI_AP) || !WiFi.softAP(name,setupKey,6,0,2)){
    WiFi.mode(WIFI_OFF);return false;
  }
  WiFi.setTxPower(WIFI_POWER_13dBm);
  localIP=WiFi.softAPIP();
  dnsReady=dns.begin(localIP,53);
  if(serve())return true;
  stopPortal();
  return false;
}
bool pollPortal(Credentials& result) {
  if(dnsReady)pollSetupDns(dns,localIP);
  return results && xQueueReceive(results,&result,0)==pdTRUE;
}
void stopPortal(){
  if(server){httpd_stop(server);server=nullptr;}
  dns.stop();dnsReady=false;
  html=String();
  if(results)xQueueReset(results);
  WiFi.mode(WIFI_OFF);
}
}
