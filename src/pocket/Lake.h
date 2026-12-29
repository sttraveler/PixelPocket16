#pragma once
#include "../weather/Weather.h"
#include "Art.h"
#include <Preferences.h>
#include <time.h>

namespace arcade { namespace lakebook {
using namespace pocket;
constexpr int fishCount=20, total=24;
struct Climate {int scene=0;bool snow=false;};
inline bool fresh(const weatherApp::LakeFix& f,int64_t utc){
    return f.utc>=1700000000 && utc>=f.utc && utc-f.utc<1800 &&
           f.offset>=-43200 && f.offset<=50400 && f.code>=0 && f.code<=99;
}
inline Climate sky(const weatherApp::LakeFix& f,int64_t utc){
    if(!fresh(f,utc))return {};
    int hour=((utc+f.offset)/3600)%24;
    bool night=hour<6 || hour>=18;
    bool snow=(f.code>=71 && f.code<=77)||f.code==85||f.code==86;
    bool wet=snow||(f.code>=51 && f.code<=67)||(f.code>=80 && f.code<=82)||f.code>=95;
    return {2*night+wet,snow};
}
struct Weather {
    bool paired=false,asking=false,tried=false;
    uint32_t started=0,checked=0;
    Climate current{};
    void close(){
        if(asking)weatherApp::close();
        asking=false;
    }
    void update(uint32_t now,bool force=false){
        if(!paired || (!force && now-checked<500))return;
        checked=now;
        auto f=weatherApp::lakeFix();
        int64_t utc=time(nullptr);
        current=sky(f,utc);
        if(fresh(f,utc)){close();tried=false;return;}
        if(asking){
            if(now-started>=23000)close();
        }else if(!tried || now-started>=300000){
            // Reuse the weather worker. Silent mode never opens a setup portal.
            weatherApp::open(true);asking=tried=true;started=now;
        }
    }
    void enter(){
        *this=Weather{};
        char ssid[33],pass[65];
        paired=weatherApp::credentials(ssid,pass);
        update(millis(),true);
    }
};
struct Kind {const char* name; Color color;};
constexpr Kind kinds[total]={
    {"Sun Guppy",0xffb044},{"Peach Gold",0xff9674},{"Blue Perch",0x54d4ea},{"Maple Koi",0xff7842},{"Crown Fin",0xf7c857},
    {"Reed Frog",0xaedb68},{"Zebra Loach",0xeeb776},{"Jade Turtle",0x77d8ad},{"Storm Pike",0x71b6da},{"Thunder Ray",0x859bff},
    {"Star Tetra",0x79e9ff},{"Silk Betta",0xe38dff},{"Moon Squid",0xffb8cf},{"Comet Eel",0x64dde4},{"Cloud Whale",0x86b9ff},
    {"Glow Jelly",0x96efd9},{"Ember Crab",0xfb775d},{"Veil Octo",0xc698ff},{"Lantern Maw",0x69bddc},{"Abyss Dragon",0x68ecba},
    {"Pond Weed",0x92d478},{"Old Boot",0xd19a6d},{"Treasure",0xffca50},{"Kappa",0x95dd7e}
};
constexpr const char* sizeName[]={"MINI","SMALL","MEDIUM","LARGE","GIANT"};
constexpr const char* sceneName[]={"DAY","WET DAY","NIGHT","WET NIGHT"};
struct Entry {uint32_t count,grams;};
struct Book {
    Entry row[total]{};
    void load(){
        *this=Book{};
        Preferences p;
        if(p.begin("pp16arcade",true)){
            if(p.getBytesLength("lakeBook1")==sizeof row && p.getBytes("lakeBook1",row,sizeof row)!=sizeof row)
                *this=Book{};
            p.end();
        }
    }
    bool save()const{
        Preferences p;
        if(!p.begin("pp16arcade",false))return false;
        bool ok=p.putBytes("lakeBook1",row,sizeof row)==sizeof row;
        p.end();return ok;
    }
    int found()const{
        int n=0;for(const auto& e:row)n+=e.count>0;
        return n;
    }
    int page(int index)const{
        // Only unlocked species. Actual record weight orders fish within a size,
        // then the curios follow in catalogue order, regardless of their weight.
        uint8_t ids[total];
        int n=0;
        for(int i=0;i<total;i++)if(row[i].count){
            int j=n++;
            if(i<fishCount)while(j && row[ids[j-1]].grams>row[i].grams){
                ids[j]=ids[j-1];--j;
            }
            ids[j]=i;
        }
        return index>=0 && index<n?ids[index]:-1;
    }
};
static_assert(sizeof(Book)==192,"One compact save per landed catch");
// Weight bands in grams, inclusive. The four curios are separate from fish records.
constexpr uint32_t low[]={20,150,650,2800,12000,15,260,1450,4500};
constexpr uint32_t high[]={149,649,2799,11999,49999,100,950,6800,11000};
struct Catch {
    int id,rounds;
    uint32_t grams;
};
inline Catch draw(uint32_t& seed,int scene){
    int n=noise(++seed)%1000;
    int tier=int(noise(++seed)%5);
    int id=scene*5+tier;
    // 1.6%, 1.2%, 0.8%, 0.4%. Cumulative chance of a curio is 4%.
    if(n<40)id=n<16?20:n<28?21:n<36?22:23;
    int band=id<fishCount?tier:5+id-fishCount;
    int rounds=id<fishCount?tier+1:id==20?1:id==21?2:id==22?3:4;
    return {id,rounds,low[band]+noise(++seed)%(high[band]-low[band]+1)};
}
inline void weight(char* out,unsigned grams){
    if(grams<1000)snprintf(out,16,"%ug",grams);
    else snprintf(out,16,"%u.%03ukg",grams/1000,grams%1000);
}
}}
