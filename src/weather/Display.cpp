#include "../pocket/Battery.h"
#include "Weather.h"
#include <M5Unified.h>
#include <time.h>
#include "../pocket/Art.h"
namespace weatherApp {
namespace {
M5Canvas canvas(&M5.Display);
constexpr uint32_t ink=0x091423, mist=0xb8d6e4, gold=0xffcf76, ice=0x77e4ed;
void text(int x,int y,const char* s,uint32_t color=0xffffff,int size=1){
  canvas.setTextColor(color);
  canvas.setTextSize(size);
  canvas.drawString(s,x,y);
}
void center(int y,const String& s,uint32_t color=0xffffff,int size=1){
  canvas.setTextSize(size);
  text((135-canvas.textWidth(s))/2,y,s.c_str(),color,size);
}
const char* condition(int k){
  if(k==0)return "Clear";
  if(k<=2)return "Part cloud";
  if(k==3)return "Overcast";
  if(k<=48)return "Fog";
  if(k<=57)return "Drizzle";
  if(k<=67)return "Rain";
  if(k<=77||k==85||k==86)return "Snow";
  if(k<=82)return "Showers";
  return "Thunder";
}
void icon(int x,int y,int k,int phase){
  pocket::Screen s{static_cast<uint16_t*>(canvas.getBuffer())};
  float t=phase*.125f;
  if(k<=2){
    int cx=x+(k?17:24),cy=y+(k?16:22);
    for(int i=0;i<8;i++){
      float a=i*.785398f+t*.16f,u=cosf(a),v=sinf(a);
      s.line(cx+u*14,cy+v*14,cx+u*17,cy+v*17,2.3f,gold);
    }
    s.oval(cx,cy,11,11,0xffa238);
    s.oval(cx,cy-1,10.6f,10,0xffc551);
    s.oval(cx-2,cy-4,6,4.5f,0xffe47f);
    s.oval(cx-5,cy-5,2,1,0xfff3cd);
  }
  if(!k)return;
  float a=x+24+1.6f*sinf(t),b=y+(k>3?17:21);
  for(int i=0;i<2;i++){
    uint32_t col=i?0xdff3ff:(k>3?0x6595b8:0x88bbdd);
    float h=b+3-3*i;
    s.line(a-12,h+3,a+13,h+3,14,col);
    s.oval(a-11,h+2,8.5f,8.5f,col);
    s.oval(a,h-1,11.2f,11.2f,col);
    s.oval(a+11,h+2,7.6f,7.6f,col);
  }
  s.oval(a-1,b-6,6,4,0xffffff,.8f);
  s.line(a-12,b+8,a+13,b+8,2,0xb6d4ee);
  if(k==45||k==48){
    s.line(a-15,b+17,a+7,b+17,2,mist);
    s.line(a-7,b+22,a+15,b+22,2,mist);
  }
  if(k>=51)for(int i=0;i<4;i++){
    int z=(phase+i*3)%8;
    float u=a-13+i*9,v=b+15+z;
    if((k>=71&&k<80)||k==85||k==86){
      s.oval(u+1.5f*cosf(i+t*3),v,1.8f,1.8f,0xfbffff);
    }else s.line(u,v,u-1.7f,v+4,1.85f,0x72daff);
  }
  if(k>=95){
    s.line(a+3,b+8,a-2,b+17,3.5f,gold);
    s.line(a-2,b+17,a+4,b+17,3.5f,gold);
    s.line(a+4,b+17,a-2,b+26,3.5f,gold);
  }
}
void panel(const Day& d,int i,bool old,int phase){
  int y=22+i*96;
  uint32_t accent=i?ice:gold;
  canvas.fillRoundRect(3,y,129,92,7,i?0x21304a:0x112a40);
  text(10,y+7,old?(i?"Day 2":"Day 1"):(i?"Tomorrow":"Today"),accent);
  text(93,y+7,d.date+5,mist);
  icon(8,y+19,d.code,phase);
  text(64,y+22,condition(d.code));
  // Reuse one bounded buffer for both temperatures, precipitation and wind.
  char buf[20];
  snprintf(buf,sizeof buf,"%d C",d.high);
  text(64,y+36,buf,gold,2);
  snprintf(buf,sizeof buf,"Low %d C",d.low);
  text(64,y+56,buf,ice);
  canvas.drawFastHLine(10,y+69,115,0x385065u);
  pocket::Screen s{static_cast<uint16_t*>(canvas.getBuffer())};
  s.oval(13,y+81,3,3,ice);
  s.line(13,y+76,13,y+80,2,ice);
  for(int i=0;i<3;i++)s.line(57+(i==1?0:3),y+78+3*i,69-i*2,y+78+3*i,1,ice);
  snprintf(buf,sizeof buf,"%d%%",d.rain);
  text(21,y+77,d.rain<0?"--%":buf,mist);
  snprintf(buf,sizeof buf,"%d km/h",d.wind);
  text(75,y+77,d.wind<0?"-- km/h":buf,mist);
}
}

static uint32_t shown=0;
void invalidate(){shown=0;}
void draw(){
  static uint32_t last=0;
  if(last && millis()-last<150)return;
  last=millis();
  if(!canvas.getBuffer()){
    canvas.setPsram(true);canvas.setColorDepth(16);
    if(!canvas.createSprite(135,240)){M5.Display.drawString("Low memory",5,30);return;}
    canvas.setTextWrap(false);
  }
  View v{};
  if(!snapshot(v)){v={};strcpy(v.status,"Starting...");}
  // The setup QR stays on the LCD. Only the status strip changes on association.
  static char previous[sizeof v.status]={};
  static uint32_t headerAt=0;
  if(v.setup && shown==v.generation && shown){
    if(strcmp(previous,v.status)!=0 || last-headerAt>=2000) {
      headerAt=last;
      pocket::toolBar(canvas,"Wi-Fi  Scan");
      canvas.fillRect(0,20,135,14,ink);
      center(23,v.status,gold);
      M5.Display.setClipRect(0,0,135,34);
      canvas.pushSprite(0,0);
      M5.Display.clearClipRect();
      strlcpy(previous,v.status,sizeof previous);
    }
    return;
  }
  shown=v.setup?v.generation:0;
  if(v.setup)strlcpy(previous,v.status,sizeof previous);
  canvas.fillScreen(ink);
  if(v.setup)pocket::toolBar(canvas,"Wi-Fi  Scan");
  else {
    char clockText[6]="--:--";
    time_t now=time(nullptr);
    if(now>=1700000000 && v.forecast.updated){
      time_t local=now+v.forecast.offset;
      tm t{};gmtime_r(&local,&t);
      strftime(clockText,sizeof clockText,"%H:%M",&t);
    }
    char top[16];snprintf(top,sizeof top,"%s A Sync",clockText);
    pocket::toolBar(canvas,top);
  }
  if(v.setup){
    center(23,v.status,gold);
    canvas.fillRect(11,36,113,113,0xffffffu);
    String qr=String("WIFI:T:WPA;S:")+v.ap+";P:"+v.key+";;";
    canvas.qrcode(qr.c_str(),11,36,113,3);
    center(156,v.ap);
    center(170,String("Key ")+v.key,gold);
    center(197,"Open on phone",mist);
    center(214,"192.168.4.1",ice);
  } else if(v.forecast.updated){
    auto& f=v.forecast;
    time_t now=time(nullptr);
    time_t local=f.updated+f.offset;
    bool old=now<1700000000 || (now+f.offset)/86400!=local/86400;
    panel(f.day[0],0,old,last/180);
    panel(f.day[1],1,old,last/180+5);
    char buf[24];tm t{};gmtime_r(&local,&t);
    snprintf(buf,sizeof buf,"%s %02d:%02d",old?"Cached":v.status,t.tm_hour,t.tm_min);
    char location[24];
    snprintf(location,sizeof location,"%.10s  Open-Meteo",v.label[0]?v.label:"Local");
    center(216,location,mist);
    center(229,buf,old?gold:ice);

  } else {
    icon(43,64,2,last/180);
    center(126,v.status,gold);
    center(178,"A  Retry",ice);
  }
  canvas.pushSprite(0,0);
}
}
