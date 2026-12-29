#include "Firefly.h"
#include "Pitch.h"
#include "Art.h"
#include "Battery.h"
#include <new>
namespace firefly {
using namespace pocket;
namespace {
struct State{
    Pitch estimator;
    int16_t pcm[2][2048];
    int rd=0,queued=0;
    uint32_t heard=0,paint=0;
    bool running=false;
    float freq=0,fly=67;
} *v=nullptr;
void label(M5Canvas& c,int y,const char* str,Color ink,int sz=1){
    c.setTextColor(ink);c.setTextSize(sz);c.drawString(str,(135-c.textWidth(str))/2,y);
}
void render(M5Canvas& c,uint32_t now){
    if(!c.getBuffer())return;
    Screen s{(uint16_t*)c.getBuffer()};c.setTextWrap(false);
    bool valid=v->freq>0;
    float t=(now%60000)*.001f;
    Color light=0x82ffcb;
    for(int y=0;y<240;y++)s.block(0,y,135,1,blend(0x080f25,0x154156,y/239.f));
    for(int i=0;i<44;i++){
        unsigned k=noise(i+230);s.oval(k%135,23+(k/137)%120,.8f,.8f,0xb5ebff,.5f+.3f*sinf(i+t));
    }
    toolBar(c,"FIREFLY  Hz");
    char buf[32];
    const char* names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    float aim=67;
    if(valid){
        Reading reading(v->freq);
        int key=reading.key;
        aim=reading.dialX(v->freq);
        snprintf(buf,sizeof buf,"%s%d",names[key%12],key/12-1);
        label(c,40,buf,0xfff4cf,5);
        reading.frequency(buf,sizeof buf);
        label(c,91,buf,light,2);
        reading.comparison(buf,sizeof buf);
        c.fillRoundRect(6,115,123,20,8,0x102439u);
        label(c,121,buf,0xd5eaff);
    }else{
        label(c,43,v->running?"--":"MIC",0xffeed2,4);
        label(c,91,v->running?"--.- Hz":"Reopen",light,2);
    }
    s.block(12,174,111,1,0x709cae);
    for(int i=-10;i<=10;i++){
        int h=i%5?4:10;
        s.block(67+int(roundf(i*5.5f)),174-h,1,h,0xa2cbdb);
    }
    s.block(66,140,3,35,light);
    v->fly+=.42f*(aim-v->fly);
    float x=v->fly,y=155;

    for(int j=7;j;j--)s.oval(x,y,j*3,j*3,light,.08f);
    for(int a=-1;a<=1;a+=2)s.oval(x+a*5,y-4,4,2.5f+sinf(t*23),0xe7ffec,.86f);
    s.oval(x,y-4,2.5f,3,0x293441);s.oval(x,y,3,4,0xfff383);
    for(int i=0;i<135;i++){
        int top=183+5*sinf(i*.043f);s.block(i,top,1,240-top,0x0b2935);
        int h=201+5*cosf(i*.065f);
        s.line(i,h,i+2,h-3-noise(i)%11,1,0x388075);s.block(i,h,1,240-h,0x081b27);
    }
    for(int i=0;i<14;i++)
        s.oval(6+noise(i)%123,194+noise(40+i)%39,1.3f,1.3f,0xffed95,.52f+.4f*sinf(t*2+i));
    c.setTextSize(1);
    c.pushSprite(0,0);
}
}
void open(){
    if(v)return;
    v=new(std::nothrow) State;
    if(!v)return;
    if(M5.Speaker.isRunning())M5.Speaker.end();
    auto cfg=M5.Mic.config();cfg.sample_rate=16000;cfg.stereo=false;
    M5.Mic.config(cfg);v->running=M5.Mic.begin();
}
void close(){if(v){M5.Mic.end();delete v;v=nullptr;}}
void tick(M5Canvas& c){
    if(!v){M5.Display.drawString("Low memory",2,20);delay(50);return;}
    if(v->running){
        int n=M5.Mic.isRecording();
        while(v->queued>n){
            float hz=v->estimator.detect(v->pcm[v->rd]);
            if(hz>48 && hz<1020){
                if(v->freq>0 && millis()-v->heard<400 && fabsf(hz-v->freq)<hz*.014f)
                    hz=.4f*v->freq+.6f*hz;
                v->freq=hz;v->heard=millis();
            }
            v->rd^=1;v->queued--;
        }
        while(v->queued<2){
            if(!M5.Mic.record(v->pcm[(v->rd+v->queued)&1],2048,16000,false)){v->running=false;break;}
            v->queued++;
        }
    }
    if(millis()-v->paint>=41){v->paint=millis();render(c,v->paint);}
    delay(2);
}
}