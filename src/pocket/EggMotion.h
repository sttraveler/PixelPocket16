#pragma once
#include "Art.h"

// The spoon is tilted in the device frame, positive components point downhill.
// Position is in pixels on the spoon, velocity in pixels/second, tilt in g.
namespace arcade { namespace spoon {
using namespace pocket;
struct Tilt {float x,y,bump;};
inline float ease(float t){
    t=clamp(t);
    return t*t*(3.f-2.f*t);
}
inline float gain(float seconds){return 1.f+4.f*seconds/(40.f+seconds);}
inline float unitRand(uint32_t n){return (noise(n)&65535u)*(1.f/65536.f);}
inline Tilt slope(float t,uint32_t seed){
    if(t<=3.f)return {0,0,0};
    // Continuous time warp shortens the interval from ~2.9 to ~1.4 s.
    // Deterministic per round, independent of render rate, paused time or redraws.
    float elapsed=t-3.f;
    float phase=elapsed*(.35f+.39f*elapsed/(elapsed+36.f));
    int turn=int(phase);
    float f=phase-turn;
    float difficulty=elapsed/(elapsed+29.f);
    float base=unitRand(seed^0xa53b1u)*2*pi;
    float sign=(seed&1)?1.f:-1.f;
    auto bearing=[&](uint32_t i){
        return base+sign*(i*2.07f+1.35f*(unitRand(seed+i*7919u)-.5f));
    };
    // Rotate the downhill direction along a short arc, with a little dwell
    // before the next turn. The first tilt eases out of horizontal.
    float angle=bearing(turn);
    if(turn){
        float from=bearing(turn-1);
        float change=angle-from;
        if(change>pi)change-=2*pi;
        if(change<-pi)change+=2*pi;
        float travel=.62f+.27f*unitRand(seed^uint32_t(turn*43));
        angle=from+change*ease(f/travel);
    }
    float amount=(.055f+.106f*difficulty)*ease(elapsed/1.15f);
    amount*=1.f+.15f*sinf(phase*4.f+base);
    Tilt out{amount*cosf(angle),amount*sinf(angle),0};
    // Wind up, tip, settle. The jolt adds slope, never teleports the egg.
    if(t>30.f){
        float cycle=(t-30.f)/5.5f;
        uint32_t k=uint32_t(cycle);
        uint32_t key=seed^noise(k+127);
        float local=(cycle-k)*5.5f-.25f-2.75f*unitRand(key);
        if(local>0 && local<1.2f){
            float pulse=-.34f*ease(local/.28f)+1.34f*ease((local-.28f)/.26f)
                        -ease((local-.54f)/.66f);
            float a=base+2*pi*unitRand(key+1);
            out.bump=pulse;
            out.x+=pulse*.114f*cosf(a);
            out.y+=pulse*.114f*sinf(a);
        }
    }
    return out;
}
inline float edge(float x,float y){return squareF(x/38.f)+squareF(y/49.f);}

// Damped rolling on a shallow dish. A change of hand direction changes the
// acceleration only. Integrate in short steps so a slow frame cannot skip a turn.
inline void advance(float& x,float& y,float& vx,float& vy,float t,float dt,
                    float handX,float handY,uint32_t seed){
    if(dt<=0)return;
    const int steps=1+int(dt*119.99f);
    const float h=dt/steps;
    const Tilt a=slope(t-dt,seed),b=slope(t,seed);
    const float drag=1.18f+1.05f*(1.f-ease(t/4.f));
    const float damp=expf(-drag*h), impulse=(1.f-damp)/drag;
    float scale=gain(t)*(.20f+.80f*ease((t-2.45f)/2.55f))*1320.f;
    for(int i=0;i<steps;i++){
        float q=(i+.5f)/steps;
        float dx=handX+a.x+(b.x-a.x)*q,dy=handY+a.y+(b.y-a.y)*q;
        float length=sqrtf(dx*dx+dy*dy);
        float force=length<=.003f?0.f:scale*clamp(length-.003f,0,.56f)/length;
        // A little restoring force near the bottom. The lip flattens out.
        float curve=1.65f-.90f*clamp(edge(x,y));
        float u=vx*damp+(dx*force-x*curve)*impulse;
        float v=vy*damp+(dy*force-y*.69f*curve)*impulse;
        x+=(vx+u)*(.5f*h);
        y+=(vy+v)*(.5f*h);
        vx=u;vy=v;
        if(edge(x,y)>=1.f)break;
    }
}
}}