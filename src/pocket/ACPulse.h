#pragma once
#include "ACData.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace pocket { namespace ac {
// One sample is a mark or space, in us. No terminal idle is saved.
constexpr int capacity=767;
struct View {
    const uint16_t* us;
    uint16_t n;
    uint32_t span()const{
        uint32_t t=0; for(int i=0;i<n;i++)t+=us[i]; return t;
    }
    uint32_t fingerprint()const{
        uint32_t h=2166136261u;
        for(int i=0;i<n;i++)h=(h^us[i])*16777619u;
        return h;
    }
    bool valid()const{
        if(n<13 || !(n&1) || n>capacity)return false;
        uint32_t marks=0;
        for(int i=0;i<n;i++){
            if(us[i]<75 || us[i]>64000)return false;
            if(!(i&1)){if(us[i]>18000)return false;marks+=us[i];}
        }
        return span()>=4500 && span()<=750000 && marks<=330000;
    }
};
struct Signal {
    uint16_t n;
    uint16_t us[capacity];
    View view()const{return {us,n};}
};
template<size_t N> constexpr View fixed(const uint16_t (&v)[N]){return {v,N};}
struct Profile {
    const char* name;
    const char* mode;
    View on,off;
    bool toggle()const{return !off.n;}
    View code(bool nextOn)const{return nextOn || toggle()?on:off;}
};
static constexpr Profile codes[]={
    {"YAP","AUTO 25 C",fixed(yap1),fixed(yap0)},
    {"GREE","AUTO 25 C",fixed(gree1),fixed(gree0)},
    {"MIDEA","AUTO 25 C",fixed(midea1),fixed(midea0)},
    {"COOLIX","AUTO 25 C",fixed(coolix1),fixed(coolix0)},
    {"YR-W02","AUTO 25 C",fixed(yrw021),fixed(yrw020)},
    {"AC160","AUTO 25 C",fixed(haier1601),fixed(haier1600)},
    {"AC176","AUTO 25 C",fixed(haier1761),fixed(haier1760)},
    {"AC72","AUTO 25 C",fixed(haier1),fixed(haier0)},
    {"ELECTRA","AUTO 25 C",fixed(electra1),fixed(electra0)},
    {"KELON168","SMART",fixed(kelon1681),fixed(kelon1680)},
    {"KELON48","TOGGLE",fixed(kelon1),{}},
    {"TCL112","AUTO 25 C",fixed(tcl1),fixed(tcl0)},
    {"TCL96","GYKQ-58",fixed(tcl961),fixed(tcl960)}
};
struct Brand{const char* name;uint32_t color;uint8_t count,profiles[4];};
static constexpr Brand brands[]={
    {"GREE",0x72dcff,2,{0,1}},{"MIDEA",0x58ccff,2,{2,3}},
    {"HAIER",0x7caeff,4,{4,5,6,7}},{"LEADER",0xffbd68,4,{4,5,6,7}},
    {"AUX",0xff8875,1,{8}},{"HISENSE",0x4ae1bf,1,{9}},
    {"KELON",0x8ee4fe,2,{9,10}},{"TCL",0xff766e,2,{11,12}},
    {"DIY 1",0xd0adff,0,{}},{"DIY 2",0xffaad0,0,{}}
};
struct Settings{
    uint8_t brand=0,variant[10]{};
    uint16_t nextOff=0;
    bool valid()const{
        if(brand>=10)return false;
        for(int i=0;i<10;i++)if(variant[i] && variant[i]>=brands[i].count)return false;
        return true;
    }
    bool diy()const{return brand>=8;}
    bool nextOn()const{return !(nextOff&(1u<<brand));}
    void resetNext(){nextOff&=~(1u<<brand);}
    void flip(){nextOff^=1u<<brand;}
    const Profile* profile()const{
        return diy()?nullptr:&codes[brands[brand].profiles[variant[brand]]];
    }
    bool advance(){
        uint8_t count=brands[brand].count;
        if(count<2)return false;
        variant[brand]=(variant[brand]+1)%count;resetNext();return true;
    }
};
// One binary blob per slot. NVS commits both codes in one write and checks CRC.
struct Slot {
    Signal a,b;
    View code(bool on)const{return on||!b.n?a.view():b.view();}
    void clear(){a.n=b.n=0;}
    static constexpr size_t maxWords=3+capacity*2;
    size_t pack(uint16_t* w)const{
        if(!a.view().valid() || (b.n && !b.view().valid()))return 0;
        w[0]=0x3401;w[1]=a.n;w[2]=b.n;
        memcpy(w+3,a.us,2*a.n);memcpy(w+3+a.n,b.us,2*b.n);
        return 2*(3+a.n+b.n);
    }
    bool load(const uint16_t* w,size_t bytes){
        clear();
        if(bytes<6 || w[0]!=0x3401 || w[1]>capacity || w[2]>capacity ||
           bytes!=2u*(3+w[1]+w[2]))return false;
        a.n=w[1];b.n=w[2];memcpy(a.us,w+3,2*a.n);memcpy(b.us,w+3+a.n,2*b.n);
        if(!a.view().valid() || (b.n && !b.view().valid())){clear();return false;}
        return true;
    }
};
// RX is clocked at 500 kHz, letting an entire 39.95 ms gap on the Gree YAP
// family pass through one capture. Normalize polarity and drop only terminal idle.
template<class Symbol> const char* capture(const Symbol* raw,size_t count,bool idleHigh,Signal& dst){
    dst.n=0;
    if(count>=size_t((capacity+1)/2+2))return "OVERFLOW";
    for(size_t i=0;i<count*2;i++){
        auto& s=raw[i/2];
        bool level=(i&1)?s.level1:s.level0;
        unsigned dt=((i&1)?s.duration1:s.duration0)*2u;
        if(!dt)break;
        bool active=level!=idleHigh;
        if(!dst.n && !active)continue;
        if(active!=bool(dst.n%2)){
            if(dst.n>=capacity){
                if(!active && i+2>=count*2)break;
                return "OVERFLOW";
            }
            dst.us[dst.n++]=uint16_t(dt);
        }else{
            if(unsigned(dst.us[dst.n-1])+dt>65535)return "OVERFLOW";
            dst.us[dst.n-1]+=dt;
        }
    }
    if(dst.n && !(dst.n&1))--dst.n;
    // Remove isolated sub-75 us receiver spikes inside longer marks or spaces.
    for(int i=1;i+1<dst.n;){
        if(dst.us[i]>=75){++i;continue;}
        unsigned sum=dst.us[i-1]+dst.us[i]+dst.us[i+1];
        if(sum>65535)return "OVERFLOW";
        dst.us[i-1]=uint16_t(sum);
        memmove(dst.us+i,dst.us+i+2,(dst.n-i-2)*2);
        dst.n-=2;
    }
    if(dst.n<13)return "TOO SHORT";
    return dst.view().valid()?nullptr:"BAD TIMING";
}
// TX is at 1 MHz. Split long silent gaps into consecutive low segments.
// All words have two nonzero lengths. Carrier is enabled only on high marks.
template<class Symbol> size_t encode(View v,Symbol* out,size_t room){
    if(!v.valid())return 0;
    size_t n=0;
    for(int i=0;i<v.n;i+=2){
        // Keep the original YAP post-frame silence on any replay.
        unsigned gap=i+1<v.n?v.us[i+1]:39950;
        if(n>=room)return 0;
        auto& w=out[n++];
        w.level0=1;w.duration0=v.us[i];w.level1=0;
        if(gap<32768)w.duration1=gap;
        else{
            w.duration1=gap/2;gap-=w.duration1;
            if(n>=room)return 0;
            auto& tail=out[n++];
            tail.level0=tail.level1=0;
            tail.duration0=gap/2;tail.duration1=gap-gap/2;
        }
    }
    return n;
}
} }
