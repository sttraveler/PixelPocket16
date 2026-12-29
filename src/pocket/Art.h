#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>

namespace pocket {
using Color=uint32_t;
constexpr float pi=3.14159265f;
inline int lo(int a,int b){return a<b?a:b;}
inline int hi(int a,int b){return a>b?a:b;}
inline float clamp(float x,float l=0.f,float h=1.f){return x<l?l:x>h?h:x;}
inline float squareF(float x){return x*x;}
inline int ab(int x){return x<0?-x:x;}
inline uint32_t noise(uint32_t x){
    x^=x>>16; x*=0x7feb352d; x^=x>>15; x*=0x846ca68b;return x^(x>>16);
}
inline Color blend(Color a,Color b,float f){
    int t=int(clamp(f)*256);
    return ((((a&0xff00ff)*(256-t)+(b&0xff00ff)*t)>>8)&0xff00ff) |
           ((((a&0xff00)*(256-t)+(b&0xff00)*t)>>8)&0xff00);
}
inline uint16_t pack(Color c){
    const uint16_t v=((c>>8)&0xf800)|((c>>5)&0x07e0)|((c>>3)&31);
    return (v>>8)|(v<<8);
}
inline Color unpack(uint16_t v){
    unsigned a=uint16_t((v<<8)|(v>>8));
    return ((a&0xf800)<<8)|((a&0x7e0)<<5)|((a&31)<<3);
}
struct Screen{
    uint16_t* data;
    void dot(int x,int y,Color c,float opacity=1.f) const {
        if(unsigned(x)>=135 || unsigned(y)>=240 || opacity<=0)return;
        auto& d=data[y*135+x];
        d=pack(opacity>=1.f?c:blend(unpack(d),c,opacity));
    }
    void block(int x,int y,int w,int h,Color c) const {
        uint16_t v=pack(c);
        for(int j=hi(0,y);j<lo(240,y+h);j++)
            for(int i=hi(0,x);i<lo(135,x+w);i++)data[j*135+i]=v;
    }
    void oval(float x,float y,float rx,float ry,Color c,float a=1) const{
        if(rx<=0||ry<=0)return;
        float u=1/(rx*rx), v=1/(ry*ry), edge=(rx<ry?rx:ry)*.54f;
        for(int j=hi(0,int(y-ry-1));j<=lo(239,int(y+ry+1));j++){
            float q=squareF(j-y)*v;
            for(int i=hi(0,int(x-rx-1));i<=lo(134,int(x+rx+1));i++)
                dot(i,j,c,a*clamp(.5f+edge*(1-q-squareF(i-x)*u)));
        }
    }
    void line(float x,float y,float X,float Y,float width,Color c,float a=1) const{
        float u=X-x,v=Y-y,inv=1/(u*u+v*v+.0001f),r=width*.5f+.5f;
        int left=hi(0,lo(int(x),int(X))-int(r+1)),right=lo(134,hi(int(x),int(X))+int(r+1));
        for(int j=hi(0,lo(int(y),int(Y))-int(r+1));j<=lo(239,hi(int(y),int(Y))+int(r+1));j++)
            for(int i=left;i<=right;i++){
                float t=clamp(((i-x)*u+(j-y)*v)*inv);
                float q=squareF(i-x-t*u)+squareF(j-y-t*v);
                if(q<r*r)dot(i,j,c,a*clamp(r-sqrtf(q)));
            }
    }
};
struct Campfire {
    uint32_t time=0;
    int boost=0;
    void tick(unsigned dt){time+=dt;boost=hi(0,boost-int(dt));}
    void feed(){boost=9500;}
    void draw(Screen s,float gx)const;
};
struct Bottle {
    // Store the fish in gravity coordinates between frames. Compact ranges
    // for the meter and food keep the complete state at 28 bytes.
    float time=0,rotation=0,pellets=-1,fishX=0,fishY=1;
    int16_t tenths=0;
    int8_t target=0,heading=8;
    uint8_t orientation=0;
    bool initial=true,flat=false,right=true;
    void draw(Screen s,unsigned dt,float gx,float gy,float gz,bool imu,bool tap,bool rain);
};
static_assert(sizeof(Bottle)<=28,"Keep the original aquarium memory budget");
struct Glass {
    static constexpr int rows=81,cols=45;
    uint8_t grid[rows][cols]{};
    int down=0, side=0, pending=0, orientation=0;
    uint32_t start=0, counter=0, seed=3, flow=0;
    uint8_t edge[rows]{};
    void reset(int d,uint32_t now);
    void step(float gx,float gy);
    void draw(Screen s,uint32_t now,unsigned dt,float gx,float gy,bool tap);
};
struct Dice {
    static constexpr unsigned scale=10000, durationMs=970;
    unsigned age=1200;
    int face=5,previous=5;
    unsigned fraction=scale;  // uninitialized until the first visit
    void roll(int n,unsigned value){previous=face;face=n;fraction=value;age=0;}
    unsigned displayValue() const {
        // Flash at 20 Hz without changing the independent result of the roll.
        if(age<durationMs)return noise((age/50+1)*0x9e3779b9u+fraction)%scale;
        return fraction;
    }
    void draw(Screen s,unsigned dt);
};
}
