#pragma once
#include <math.h>

namespace arcade {
// A quick lift in the normal StickS3 grip produces a NEGATIVE pitch rate.
// Treat the threshold like a button: one press on entry, release on exit.
// No minimum duration, angle integral, confirmation frame or cooldown.
struct LakeLift {
    static constexpr float triggerDps=-16.f;
    float axisX=1.f,axisZ=0,lastRate=0;
    bool pressed=false;

    bool sample(float ax,float az,float gx,float gz,bool enabled){
        // Use gravity only to account for roll. Keep the last usable axis
        // near vertical, and use screen X if no accelerometer sample yet.
        float h=sqrtf(ax*ax+az*az);
        if(isfinite(h) && h>.14f && !pressed){
            axisX=az/h;
            axisZ=-ax/h;
        }
        if(!isfinite(gx) || !isfinite(gz))return false;
        lastRate=axisX*gx+axisZ*gz;
        bool wasPressed=pressed;
        pressed=lastRate<=triggerDps;
        return enabled && pressed && !wasPressed;
    }
};
}
