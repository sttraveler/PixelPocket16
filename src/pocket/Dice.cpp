#include "Art.h"
namespace pocket {
namespace {
struct Axis{float x,y,z;};
struct Pose{float yaw,pitch;};
const Pose rolls[]={{0,0},{0,0},{0,pi/2},{-pi/2,0},{pi/2,0},{0,-pi/2},{pi,0}};
int opposite(int n){return 7-n;}
float pip(int face,float u,float v){
    float d=8;
    if(face&1)d=u*u+v*v;
    if(face>=4 || (face>1 && u*v>0)){
        float q=squareF(fabsf(u)-.534f)+squareF(fabsf(v)-.534f);
        if(q<d)d=q;
    }
    if(face==6){
        float q=squareF(fabsf(u)-.534f)+v*v;
        if(q<d)d=q;
    }
    return d;
}
// Fixed-width seven-segment digits match the hourglass. Draw the literal
// "0." separately so that rounding can never produce 1.0000.
void drawFraction(Screen s,unsigned value,Color ink){
    constexpr uint8_t masks[]={63,6,91,79,102,109,125,7,127,111};
    auto digit=[&](int x,unsigned n){
        const unsigned mask=masks[n];
        constexpr int8_t bars[][4]={
            {1,-8,8,-8},{9,-7,9,-1},{9,1,9,7},{1,8,8,8},
            {0,1,0,7},{0,-7,0,-1},{1,0,8,0}
        };
        for(int i=0;i<7;i++)if(mask&(1u<<i)){
            const auto& p=bars[i];
            s.line(x+p[0],33+p[1],x+p[2],33+p[3],2.1f,ink);
        }
    };
    digit(28,0);
    s.oval(43,40.5f,1.7f,1.7f,ink);
    for(int x=97;x>=49;x-=16){
        digit(x,value%10);
        value/=10;
    }
}
}
void Dice::draw(Screen s,unsigned dt){
    age=lo(age+dt,1200);
    float t=clamp(float(age)/durationMs), k=1-(1-t)*(1-t)*(1-t);
    float hop=fabsf(sinf(t*pi*2.7f))*(1-t);
    float yaw=rolls[previous].yaw+(rolls[face].yaw-rolls[previous].yaw+4*pi)*k-.23f;
    float pitch=rolls[previous].pitch+(rolls[face].pitch-rolls[previous].pitch+2*pi)*k+.25f;
    float angle=-.065f+.36f*sinf(4*pi*k);
    float u=cosf(yaw),v=sinf(yaw),q=cosf(pitch),p=sinf(pitch);
    Axis b[3]={{u,p*v,-q*v},{0,q,p},{v,-p*u,q*u}};
    for(auto &a:b){float x=a.x;a.x=x*cosf(angle)-a.y*sinf(angle);a.y=x*sinf(angle)+a.y*cosf(angle);}
    for(int y=0;y<240;y++){
        float h=clamp(1-squareF((y-122)/127.f));
        s.block(0,y,135,1,blend(0x061320,0x13515b,h*h));
    }
    for(int i=0;i<38;i++){
        unsigned r=noise(454+i);
        float x=r%131+2,y=(r/131)%233+3;
        if(y<46 && x>17 && x<118)continue;
        float z=(r%3)*.45f;
        s.oval(x,y,z+.45f,z+.45f,0x7ad9ca,.38f);
    }
    int cy=int(125-12*hop);
    float size=37-3*hop;
    s.oval(67,178,52,10,0x4aac9b,.20f);
    s.oval(67,178,50,9,0x0b293b);
    s.oval(67,177,39-14*hop,7,0x030c19,.65f-hop*.48f);
    constexpr int faces[]={3,2,1};
    // Inverse orthographic projection. Rasterize the three visible planes
    // against an analytic rounded edge; the opposite sides always sum to 7.
    for(int i=0;i<3;i++){
        auto n=b[i],a=b[(i+1)%3],c=b[(i+2)%3];
        if(fabsf(n.z)<.01f)continue;
        float sign=n.z<0?-1.f:1.f;
        int number=sign>0?faces[i]:opposite(faces[i]);
        float gain=clamp(.57f+.40f*sign*(n.z-.38f*n.y-.24f*n.x));
        Color base=blend(0x45637b,0xfff8e8,gain);
        for(int j=-64;j<=64;j++)for(int l=-64;l<=64;l++){
            float x=l/size-sign*n.x,y=j/size-sign*n.y;
            float f=(x*c.y-y*c.x)/n.z,g=(a.x*y-a.y*x)/n.z;
            if(fabsf(f)>1 || fabsf(g)>1)continue;
            float F=clamp(fabsf(f)-.81f),G=clamp(fabsf(g)-.81f);
            float bevel=F*F+G*G;
            if(bevel>.038f)continue;
            Color color=blend(base,0xffffff,clamp(.09f-.08f*g-.07f*f));
            color=blend(color,0x628190,bevel*8.f);
            if(F>.133f && G<.02f)color=blend(color,0xffffff,.37f);
            float d=pip(number,f,g);
            if(d<.06f){
                float r=sqrtf(d),radius=number==1?.203f:.137f;
                Color ink=(number==1||number==4)?0xcd3d2b:0x0c3043;
                color=blend(color,0xffffff,clamp((radius+.053f-r)*30));
                color=blend(color,ink,clamp((radius+.013f-r)*36));
                if(r<radius-.045f)color=blend(color,0xffffff,.08f);
            }
            s.dot(67+l,cy+j,color);
        }
    }
    drawFraction(s,displayValue(),t<1?0x8de7de:0xffd281);
    // Repeat the final result as lit indices, so oblique faces are unambiguous.
    for(int i=0;i<6;i++)s.oval(31+14.5f*i,213,3,3,i<(t<1?(age/73)%6+1:face)?0xffd281:0x315060);
}
}
