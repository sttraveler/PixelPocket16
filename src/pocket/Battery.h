#pragma once
#include <M5Unified.h>
namespace pocket {
inline void battery(M5Canvas& canvas){
  static int level=-1;
  static bool charging=false;
  static uint32_t next=0;
  if(!next || int32_t(millis()-next)>=0){level=M5.Power.getBatteryLevel();charging=M5.Power.isCharging();next=millis()+2000;}
  uint32_t color=level<20?0xff987b:0x77e4ed;
  char percent[16];
  snprintf(percent,sizeof percent,"%d%%",level);
  canvas.setTextSize(1);canvas.setTextColor(color);
  canvas.drawString(level<0?" --%":percent,85,6);
  canvas.drawRect(112,5,17,10,color);canvas.fillRect(129,8,2,4,color);
  if(level>0)canvas.fillRect(114,7,(level*13+99)/100,6,color);
  if(charging){
    const uint8_t x[]={122,121,120,119,118,117,117,120,119,119,118,118};
    const uint8_t w[]={1,2,3,3,4,7,7,3,3,2,2,1};
    for(int i=0;i<12;i++)canvas.fillRect(x[i]-1,i+3,w[i]+2,3,0x071423u);
    for(int i=0;i<12;i++)canvas.fillRect(x[i],i+4,w[i],1,0xffd448u);
  }
}
inline void toolBar(M5Canvas& c,const char* hint){
    c.fillRect(0,0,135,20,0x091423u);
    c.setTextWrap(false);c.setTextSize(1);c.setTextColor(0xffefccu);
    c.drawString(hint,5,6);
    battery(c);
    c.drawFastHLine(0,19,135,0x284359u);
}
}
