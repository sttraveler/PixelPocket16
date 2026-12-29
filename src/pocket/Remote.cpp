#include "Remote.h"
#ifndef POCKET_IR_TEST
#include "Battery.h"
#else
static void toolBar(M5Canvas&,const char*){}
#endif
#include "Art.h"
#include "ActionKey.h"
#include "ACPulse.h"
#ifndef POCKET_IR_TEST
#include <Preferences.h>
#include "IRHardware.h"
#else
#include "ir-stubs.h"
#endif
namespace pocket { namespace remote {
namespace {
using namespace ac;
enum Page {Power,Pick,Listen,Check,Retry};
Page page=Power;
ActionKey key;
Settings cfg;
Slot stored,trial;
static uint16_t blob[Slot::maxWords];
int cursor=0,part=0;
bool waitRelease=false;
uint32_t armed=0,noted=0;
const char* hint="";
const char* reason="";
unsigned rejected=0;
void note(const char* text){hint=text;noted=millis();}
const char* slotKey(int brand){return brand==8?"irDiy1":"irDiy2";}
bool readSlot(int brand,Slot& slot){
    slot.clear();
    Preferences p;
    if(!p.begin("pp16page",true))return false;
    const char* k=slotKey(brand);
    size_t bytes=p.getBytesLength(k);
    bool ok=bytes && bytes<=sizeof blob && p.getBytes(k,blob,bytes)==bytes && slot.load(blob,bytes);
    p.end();
    return ok;
}
bool writeSlot(){
    size_t bytes=trial.pack(blob);
    Preferences p;
    if(!bytes || !p.begin("pp16page",false))return false;
    bool ok=p.putBytes(slotKey(cfg.brand),blob,bytes)==bytes;
    p.end();
    return ok;
}
void persist(){
    Preferences p;
    if(!p.begin("pp16page",false)){note("Not stored");return;}
    if(p.putBytes("irSelect",&cfg,sizeof cfg)!=sizeof cfg)note("Not stored");
    p.end();
}
// Raw durations are kept only in an in-memory ring until power off. An explicit
// USB 'I' query also reads both saved slots. No other NVS data is exported.
struct Trace {
    uint32_t at,seq;
    int brand,part,symbols;
    const char* action;
    const char* result;
    bool high,dma;
    Signal signal;
};
constexpr int history=16;
Trace* logs=nullptr;
uint32_t total=0;
void printEvent(const Trace& t,bool detail){
    View v=t.signal.view();
    Serial.printf("IR34 EVENT %u t=%u b=%d part=%d op=%s result=%s symbols=%d idle=%d dma=%d n=%u us=%u hash=%08x\n",
        t.seq,t.at,t.brand+1,t.part+1,t.action,t.result,t.symbols,t.high,t.dma,v.n,v.span(),v.fingerprint());
    if(!detail)return;
    for(int j=0;j<v.n;j+=18){
        char row[152];int n=snprintf(row,sizeof row,"IR34 RAW %u %d",t.seq,j);
        for(int i=j;i<lo(j+18,v.n);i++)n+=snprintf(row+n,sizeof row-n," %u",v.us[i]);
        Serial.println(row);
        if(!(j%72))delay(1);
    }
}
void trace(const char* action,const char* result,int index,View v={},int symbols=0){
    if(!logs)logs=(Trace*)ps_calloc(history,sizeof(Trace));
    if(!logs)return;
    Trace& t=logs[total%history];
    t.seq=++total;t.at=millis();t.brand=cfg.brand;t.part=index;t.symbols=symbols;
    t.high=irhw::idleHigh;t.dma=irhw::dma;t.action=action;t.result=result;
    t.signal.n=v.n;
    if(v.n)memcpy(t.signal.us,v.us,2*v.n);
    if(Serial)printEvent(t,false);
}
void restore(){
    stored.clear();
    if(cfg.diy())readSlot(cfg.brand,stored);
}
void state(Page next){page=next;key={};hint="";}
void fail(const char* why){
    irhw::stop();reason=why;state(Retry);
    trace("STOP",why,part);
}
void learn(int index){
    part=index;rejected=0;
    if(!part)trial.clear();else trial.b.n=0;
    if(!irhw::start()){fail("RX_INIT");return;}
    armed=millis();state(Listen);reason="";
    trace("ARM","OK",part);
}
void receive(){
    int n=irhw::count();
    if(n>=0){
        Signal& dst=part?trial.b:trial.a;
        const char* error=capture(irhw::input,size_t(n),irhw::idleHigh,dst);
        if(error){
            ++rejected;
            trace("REJECT",!strcmp(error,"OVERFLOW")?"OVERFLOW":dst.n<13?"SHORT":"TIMING",part,dst.view(),n);
            reason=error;dst.n=0;
            if(!irhw::arm()){fail("RX_REARM");return;}
        }else{
            trace("RX","OK",part,dst.view(),n);
            irhw::stop();state(Check);
            return;
        }
    }
    if(millis()-armed>=20000)fail(rejected?"BAD_FRAME":"TIMEOUT");
}
bool send(View v,int idx){
    bool ok=irhw::send(v);
    trace("TX",ok?"OK":"TX_ERROR",idx,v);
    if(!ok)note("Send failed");
    return ok;
}
bool one(){
    if(auto p=cfg.profile())return p->toggle();
    return !stored.b.n;
}
void normal(){
    if(cfg.diy() && !stored.a.n){learn(0);return;}
    bool on=cfg.nextOn();
    View v=cfg.diy()?stored.code(on):cfg.profile()->code(on);
    if(send(v,on||one()?0:1)){
        note(one()?"Sent":on?"Sent ON":"Sent OFF");
        if(!one()){cfg.flip();persist();}
    }
}
void accept(){
    if(!writeSlot()){trace("SAVE","NVS_FULL",part);note("Save failed");return;}
    stored=trial;trial.clear();
    cfg.resetNext();state(Power);note("Saved");persist();
    trace("SAVE","OK",part);
}
void action(ActionKey::Event ev){
    if(ev==ActionKey::None)return;
    bool hold=ev==ActionKey::Hold,twice=ev==ActionKey::Double;
    switch(page){
      case Power:
        if(hold){cursor=cfg.brand;state(Pick);}
        else if(twice){
            if(cfg.diy())learn(0);
            else if(cfg.advance()){persist();note("Code changed");}
            else note("One code only");
        }else normal();
        break;
      case Pick:
        if(hold){cfg.brand=cursor;restore();state(Power);persist();}
        else cursor=(cursor+1)%10;
        break;
      case Listen:break;
      case Retry:
        if(hold){trial.clear();state(Power);}
        else learn(part);
        break;
      case Check:
        // Learning never transmits. Replacing OFF keeps the staged ON intact.
        if(hold)accept();
        else if(twice && !part)learn(1);
        else if(!twice)learn(part);
        break;
    }
}
} // internal
void probe(){irhw::probe();}
void dump(){
    Serial.printf("IR34 BEGIN fw=3.4.2 count=%u rx=500000 tx=38000 log=%d\n",total,logs!=nullptr);
    for(unsigned j=total>history?total-history:0;j<total;j++)printEvent(logs[j%history],true);
    // Avoid large transient allocations on the loop task's stack.
    auto* cache=(Slot*)ps_calloc(1,sizeof(Slot));
    auto* item=(Trace*)ps_calloc(1,sizeof(Trace));
    if(cache && item){
        for(int k=8;k<10;k++)if(readSlot(k,*cache)){
            for(int i=0;i<2;i++){
                auto& sig=i?cache->b:cache->a;
                if(!sig.n)continue;
                item->brand=k;item->part=i;item->signal=sig;
                item->action="STORED";item->result="OK";item->seq=total+1+(k-8)*2+i;
                printEvent(*item,true);
            }
        }
    }
    free(cache);free(item);
    Serial.println("IR34 END");
}
void enter(bool legacyOn){
    irhw::enter();
    Preferences p;
    bool ok=false;
    if(p.begin("pp16page",true)){
        ok=p.getBytesLength("irSelect")==sizeof cfg &&
            p.getBytes("irSelect",&cfg,sizeof cfg)==sizeof cfg && cfg.valid();
        p.end();
    }
    if(!ok){cfg=Settings{};if(!legacyOn)cfg.flip();}
    restore();trial.clear();waitRelease=false;state(Power);
}
void close(){
    if(page==Listen)trace("STOP","EXIT",part);
    irhw::stop();trial.clear();waitRelease=false;state(Power);
}
void button(){
    auto& a=M5.BtnA;
    if(waitRelease){
        if(!a.isPressed())waitRelease=false;
        return;
    }
    if(page==Listen){
        if(a.wasHold()){close();return;}
        receive();
        // A press begun during reception cannot save/relearn the new capture.
        if(page!=Listen && a.isPressed())waitRelease=true;
        return;
    }
    if(page==Pick || page==Retry){
        if(a.wasHold())action(ActionKey::Hold);
        else if(a.wasClicked())action(ActionKey::Single);
        return;
    }
    action(key.poll(millis(),a.isPressed(),a.wasClicked(),a.wasHold()));
}
namespace {
constexpr Color black=0x081524,white=0xf4f8ff,quiet=0x99b3ce,gold=0xffc281;
void label(M5Canvas& c,int y,const char* text,Color col,int size=1,int x=67){
    c.setTextSize(size);c.setTextColor(col);c.drawString(text,x-c.textWidth(text)/2,y);
    c.setTextSize(1);
}
void choose(M5Canvas& c){
    // Keep all type black. Use unsigned 24-bit colors throughout: a signed
    // integer literal can select the RGB565 overload on the real display.
    constexpr Color text=0x000000u, paper=0xd9e8e7u, tile=0xf8fcfbu, mint=0x63edb8u;
    c.fillScreen(paper);
    for(int i=0;i<10;i++){
        int x=4+65*(i%2),y=30+35*(i/2);
        bool lit=cursor==i;
        if(lit){
            c.fillRoundRect(x,y,61,30,6,text);
            c.fillRoundRect(x+2,y+2,57,26,4,mint);
        }else{
            c.fillRoundRect(x,y+1,61,30,6,0xa5bfbeu);
            c.fillRoundRect(x,y,61,29,6,tile);
        }
        label(c,y+11,brands[i].name,text,1,x+31);
        if(cfg.brand==i)c.fillRoundRect(x+23,y+23,15,2,1,text);
    }
    label(c,216,"A Next   Hold A OK",text);
}
void powerScreen(M5Canvas& c,Color tint,bool show){
    auto p=cfg.profile();
    bool empty=!p && !stored.a.n;
    bool single=one(),on=cfg.nextOn();
    char line[32];
    if(p)snprintf(line,sizeof line,"%s   %d/%d",brands[cfg.brand].name,cfg.variant[cfg.brand]+1,brands[cfg.brand].count);
    else snprintf(line,sizeof line,"%s   %s",brands[cfg.brand].name,empty?"EMPTY":single?"SINGLE":"ON / OFF");
    label(c,24,line,tint);
    if(p)snprintf(line,sizeof line,"%s  %s",p->name,p->mode);
    else if(!empty)snprintf(line,sizeof line,"%d pulses",stored.code(on).n);
    else strcpy(line,"Ready to learn");
    label(c,38,show?hint:line,show?gold:quiet);
    Color accent=(!single && !on)?gold:tint;
    Screen s{static_cast<uint16_t*>(c.getBuffer())};
    s.oval(67,98,46,46,blend(black,accent,.13f));
    s.oval(67,98,41,41,accent,.90f);
    s.oval(67,98,39,39,0x0d2033);
    if(empty){
        s.line(67,80,67,116,4,accent);
        s.line(49,98,85,98,4,accent);
    }else{
        for(int i=0;i<48;i++){
            float a=.62f+5.0431853f*i/48,b=a+5.0431853f/48;
            s.line(67+20*sinf(a),99-20*cosf(a),67+20*sinf(b),99-20*cosf(b),4,accent);
        }
        s.line(67,75,67,96,4.7f,accent);
    }
    label(c,154,empty?"LEARN":"POWER",white,2);
    label(c,181,empty?"A  Learn":single?"A  Send":on?"A  Send ON":"A  Send OFF",accent);
    bool alternate=p?brands[cfg.brand].count>1:!empty;
    label(c,alternate?202:210,"Hold A   Brands",quiet);
    if(alternate)label(c,218,p?"2x A   Next code":"2x A   Relearn",quiet);
}
void training(M5Canvas& c,Color tint,bool show){
    char line[34];
    snprintf(line,sizeof line,"%s  /  %s",brands[cfg.brand].name,part?"OFF":"ON or SINGLE");
    label(c,24,line,tint);
    if(page==Listen){
        label(c,42,"LEARN",white,2);
        Screen s{static_cast<uint16_t*>(c.getBuffer())};
        float q=(millis()%1500)/1500.f;
        // Draw outside-in so a filled disc never erases the inner waves.
        for(int i=2;i>=0;i--){
            float d=(i+fmodf(q*3,1.f))/3.f;
            float r=6+d*32;
            s.oval(67,105,r,r,tint,1-d);s.oval(67,105,r-2,r-2,black);
        }
        s.oval(67,105,4,4,tint);
        label(c,154,part?"Press remote OFF":"Press remote ON",white);
        snprintf(line,sizeof line,"Listening   %lus",static_cast<unsigned long>(20-lo(20,(millis()-armed)/1000)));
        label(c,173,line,tint);
        label(c,193,*reason?reason:"Aim at IR window",*reason?gold:quiet);
    }else if(page==Check){
        auto v=(part?trial.b:trial.a).view();
        label(c,43,"GOT IT",white,2);
        Screen s{static_cast<uint16_t*>(c.getBuffer())};
        s.block(9,96,117,1,0x315470);
        for(int i=0;i<39;i++){
            int j=(v.n/2)*i/39;
            float h=3+lo(19,v.us[2*j+1]/107);
            s.block(9+3*i,96-int(h),2,int(h)*2,tint);
        }
        snprintf(line,sizeof line,"%u pulses  %ums",v.n,unsigned(v.span()/1000));
        label(c,128,line,quiet);
        label(c,159,show?hint:"A   Relearn",show?gold:white);
        label(c,183,part?"Hold A   Save pair":"Hold A   Save",tint);
        label(c,207,part?"ON + OFF":"2x A   Add OFF",quiet);
    }else{
        label(c,66,"RETRY",gold,2);
        label(c,110,reason,white);
        label(c,150,"A   Listen again",tint);
        label(c,176,stored.a.n?"Old code kept":"No changes",quiet);
    }
    if(page!=Check)label(c,218,"Hold A   Exit",quiet);
}
}
void render(M5Canvas& c){
    c.setTextWrap(false);
    if(page==Pick){choose(c);toolBar(c,"AC  Select");return;}
    c.fillScreen(black);
    bool show=*hint && millis()-noted<1350;
    Color tint=brands[cfg.brand].color;
    if(page==Power)powerScreen(c,tint,show);
    else training(c,tint,show);
    toolBar(c,page==Power?"AIR CONTROL":"DIY  Learn");
}
} }
