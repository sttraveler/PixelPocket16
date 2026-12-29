#pragma once
#include "Art.h"

namespace pocket {
struct Balloon {
    enum Stage {Base,Top,Result} stage=Base;
    enum Status {Waiting,Lower,Higher,Ready};
    static constexpr float low=1.30f, high=1.70f, rad=pi/180.f;
    float pitch=0,distance=0,height=0;
    bool valid=false;
    uint32_t last=0,start=0;
    void reset(){*this=Balloon{};}
    void sample(uint32_t now,float x,float y,float z);
    bool fresh(uint32_t now)const{
        // A frame can start just before the IMU sample, including at millis wrap.
        return valid && (now-last<=100u || last-now<=20u);
    }
    Status status(uint32_t now)const;
    void click(uint32_t now);
    void draw(Screen s,uint32_t now)const;
};
}
