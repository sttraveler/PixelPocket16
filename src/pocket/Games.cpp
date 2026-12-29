#include "Games.h"
#include "EggArt.h"
#include "Lake.h"
#include "LakeLift.h"
#include "ArcadeSounds.h"
#include "../weather/Weather.h"
#include <Preferences.h>
#include <esp_random.h>
namespace arcade {
using namespace pocket;
namespace {
constexpr Color ink=0x09182d,milk=0xfff6dd,honey=0xffc05a,mint=0x7df1ce,red=0xff6054;
const char* titles[count]={"ALPINE","SKY FAWN","MOON LAKE","APOLLO","PRISM","EASY EGG","OAK BOW"};
const char* hints[count]={"Tilt to steer","Tap A to fly","Flick up or tap A","Tilt to steer","Tilt to move","Start flat","Tilt to aim"};
const char* tips[count]={"Pass the flags","Fly between lights","Hook / stop in green","Hold A for thrust","A launches ball","Watch the spoon","Hold A / release"};
constexpr Color accent[count]={0x91ddff,0xffbf96,0x80f2d7,0xa4ccff,0xe0a6ff,0xffd977,0xbced8f};
template<size_t N> void sound(const int16_t (&samples)[N]){
    M5.Speaker.playRaw(samples,N,12000,false,1,0,true);
}
lakebook::Book logbook;
lakebook::Weather lakeWeather;
struct RodTest {
    uint32_t last=0,hit=0,peakAt=0;
    unsigned samples=0,hits=0;
    float peak=0;
    void update(float rate,uint32_t now,bool ok){
        last=now;++samples;
        if(now-peakAt>340 || fabsf(rate)>fabsf(peak)){peak=rate;peakAt=now;}
        if(ok){hit=now;hits++;}
    }
} rod;
struct Angling {
    enum Phase {Idle,Wait,Bite,Ready,Pull,Grade,Landed,Lost} phase=Idle;
    enum Miss {Missed,Early,Late} miss=Missed;
    uint32_t since=0,delay=0,ambient=0;
    int rounds=0,round=0,limit=0,begin=0,id=-1;
    uint32_t duration=0,grams=0,stopped=0;
    lakebook::Climate sky{};
    LakeLift lift{};
    bool first=false,record=false,saved=true,browsing=false,pending=false;
    int page=0,quote=0;
    void phaseAt(Phase p,uint32_t now){
        phase=p;since=now;
    }
    bool due(uint32_t now)const{return int32_t(now-ambient)>=0;}
    bool ended()const{return phase==Landed||phase==Lost;}
    bool menu()const{return phase==Idle||ended();}
    uint32_t firstMs()const{return (duration*begin+99)/100;}
    uint32_t lastMs()const{return duration*limit/100;}
};
struct Game{
    Angling lake;
    uint32_t pressedAt=0,impact=0;
    bool crashing()const{return id==3 && done && !won && millis()-impact<1600;}

    int id,score=0,best=0,hp=3,step=0,k=0;
    float x=67,y=0,u=0,v=0,t=0,w=0,z=0,r=0,goal=0,drop=0;
    bool active=false,done=false,paused=false,won=false,down=false,press=false,release=false;
    uint32_t seed=0,last=0;
    bool brick[35]{};
    bool waitRelease=false;
    char key[10];
    void record(){
        if(score<=best)return;
        best=score;
        Preferences p;
        if(p.begin("pp16arcade",false)){p.putUInt(key,best);p.end();}
    }
    void finish(bool win=false){
        if(done)return;
        done=true;won=win;record();
        if(id==3 && !win){impact=millis();sound(fx::blast);}
        else if(id!=0)M5.Speaker.tone(win?1350:156,115);
    }
    void reset(int n){
        *this=Game{};id=n;seed=esp_random();last=millis();
        if(id==2){lake.ambient=last+14000+noise(seed)%14000;return;}
        snprintf(key,sizeof key,"best%d",id);
        Preferences p;
        if(p.begin("pp16arcade",false)){best=p.getUInt(key,0);p.end();}
        if(id==0){goal=60;w=1;}
        if(id==1){x=148;y=111;goal=110;}
        if(id==3){y=45;x=37;goal=86;w=9;}
        if(id==4){y=196;z=67;}
        if(id==5)x=0;
        if(id==6){hp=5;z=0;goal=80;}
        
    }
} g;
Screen s{};
M5Canvas* cv;
void label(int y,const char* str,Color col=milk,int size=1){
    cv->setTextSize(size);cv->setTextColor(col);
    cv->drawString(str,(135-cv->textWidth(str))/2,y);
}
float anim;
void band(int from,int to,Color a,Color b){
    for(int y=from;y<to;y++)s.block(0,y,135,1,blend(a,b,float(y-from)/(to-from)));
}
void disc(float x,float y,float r,Color col){
    for(int i=5;i>0;i--)s.oval(x,y,r+i*3,r+i*3,col,.06f);
    s.oval(x,y,r,r,col);
}
void gem(float x,float y,float a,Color color){
    s.line(x-a,y,x+a,y,1,color,.85f);
    s.line(x,y-1.5f*a,x,y+1.5f*a,1,color,.9f);
    s.oval(x,y,a*.48f,a*.48f,milk);
}
void stars(float t){
    for(int i=1;i<85;i++){
        int x=noise(i)%135,y=noise(i+90)%187;
        if(i%19==0)gem(x,y,1.5f+.55f*sinf(t+i),milk);
        else s.dot(x,y,milk,.62f+.36f*sinf(i+t*2));
    }
}
void tri(float x,float y,float X,float Y,float u,float v,Color col){
    cv->fillTriangle(int(x),int(y),int(X),int(Y),int(u),int(v),col);
}
void hills(int base,float t,Color c,int floor){
    for(int i=0;i<135;i++){
        int h=base+10*sinf(i*.048f+t)+4*sinf(i*.12f+t*2);
        s.block(i,h,1,floor-h,c);
    }
}
void pine(float x,float y,float a,Color c,bool snow=false){
    if(x+a*.25f<0 || x-a*.25f>134)return;
    s.line(x,y,x,y-a*.76f,a*.07f,c);
    for(int j=0;j<3;j++){
        float h=y-a*(1-j*.22f),b=a*(.135f+j*.05f);
        tri(x,h,x-b,h+.43f*a,x+b,h+.43f*a,c);
        tri(x,h,x-b,h+.43f*a,x,h+.37f*a,blend(c,0x95ffff,.16f));
        if(snow)tri(x,h,x-b*.8f,h+.31f*a,x+b*.57f,h+.22f*a,0xd9f9ff);
    }
}
// Coordinates below are in local character space, scaled for the title illustration.
struct Pen{
    float x,y,a;
    void l(float u,float v,float X,float Y,float w,Color c){s.line(x+a*u,y+a*v,x+a*X,y+a*Y,a*w,c);}
    void o(float u,float v,float h,float k,Color c){s.oval(x+a*u,y+a*v,a*h,a*k,c);}
    void f(float u,float v,float X,float Y,float p,float q,Color c){tri(x+a*u,y+a*v,x+a*X,y+a*Y,x+a*p,y+a*q,c);}
};
void deer(float x,float y,float a,float phase){
    Pen p{x,y,a};
    float flap=sinf(phase);
    p.l(-6,1,-10,6+2*flap,2.6f,0x65312e);
    p.l(4,1,8,6-2*flap,2.5f,0x65312e);
    p.l(-6,1,-12,-3,3,milk);
    p.o(-1,0,9,5.7f,0xa74b2e);
    p.o(-1,-1,8.7f,5,0xe38443);
    p.o(1,2.5f,5,2.3f,0xffcf8b);
    p.l(4,-2,7,-8,6,0xd26b37);
    for(int d=-1;d<=1;d+=2){
        p.l(8+d,-10,8+d*6,-17,1.5f,0x723525);
        p.l(8+d*3,-13,8+d*3,-18,1.3f,0x723525);
    }
    p.o(3,-11,3.6f,2.6f,0x8d3e2d);p.o(3,-11,2,1.1f,0xffaf93);
    p.o(9,-7,6.1f,6.4f,0x9e472b);p.o(9,-7,5.7f,5.8f,0xef9951);
    p.o(12,-4,4.4f,2.8f,milk);p.o(11,-7.7f,1.5f,1.9f,ink);p.o(11.4f,-8.5f,.55f,.55f,milk);
    p.o(15.4f,-5.5f,1.9f,1.8f,0xe5313d);p.o(15,-6,.65f,.6f,0xffc5a9);
    p.l(4,-4,-10,-8,2.6f,0xbf2343);p.l(-10,-8,-19,-6+flap*2,2.6f,0xea3440);
    p.l(4,-4,8,-2,3.3f,red);
    for(int j=0;j<3;j++)p.l(-2,0,-12+j*3,-6+j*2-6*flap,3.2f,j?milk:0xb4e5ff);
    p.o(0,-1,1,1,milk);
}
void point(){g.score++;M5.Speaker.tone(1050,25);}
void skier(float x,float y,float a,float lean){
    Pen p{x,y,a};
    s.oval(x,y+2*a,16*a,4*a,0x618bbc,.45f);
    float h=lean*6;
    for(int d=-1;d<=1;d+=2){
        p.l(4*d,0,7*d-4*lean,8,3,0x193354);
        p.l(7*d-4*lean,8,7*d-4*lean,6,2.4f,0xff664d);
        p.l(h*.35f+3*d,-9,4*d,-1,4,0x17385e);
        p.l(h+4*d,-15,10*d,-10,4.7f,0x11647d);
        p.l(10*d,-10,15*d-h,5,1.3f,0x2a4d6f);
        p.o(10*d,-10,2.3f,2.3f,ink);p.o(15*d-h,4,2,.9f,ink);
    }
    p.l(h,-17,h*.45f,-9,13,0x084769);
    p.l(h-1,-16,h*.45f-1,-10,10,0x1287a0);
    p.l(h-3,-13,h+2,-13,1.4f,0x64dce0);
    p.o(h,-23,8.6f,8.2f,0x472637);
    p.o(h,-22,7.5f,6,0xfbba78);
    p.l(h-6,-23,h+6,-23,5.5f,0x0f2548);
    p.l(h-4,-23,h+4,-23,3,0x52b9ee);
    p.l(h-3,-24,h-1,-24,1.5f,milk);
    p.o(h,-29,8,5.3f,0xcd233b);p.o(h-1,-30,6.8f,4.6f,0xff5647);
    p.o(h-2,-35,3.5f,3.3f,milk);
    p.l(h-7,-27,h+7,-27,3.3f,milk);
    p.l(h-3,-24,h,-24,1.3f,milk);
    p.l(h+2,-24,h+3,-24,1,0x9bdafe);
    float wave=2*sinf(anim*10);
    float side=lean<-.06f?1:-1;
    p.l(h,-17,h+side*12,-18+wave,4,0xbd1737);
    p.l(h+side*12,-18+wave,h+side*21,-14+wave,4,0xff4237);
    p.l(h+side*19,-15+wave,h+side*18,-12+wave,1.4f,honey);
    p.l(h-5,-17,h+5,-17,4.5f,0xff382b);
}
void alpine(float dt,float gx){
    band(0,87,0x1e68b4,0xffe7cb);disc(103,52,11,0xfff3cd);
    for(int j=0;j<5;j++){
        int x=34*j-9,y=39+int(noise(j+15)%25);
        tri(x-43,90,x,y,x+45,90,0x597eb1);
        tri(x-43,90,x,y,x-5,90,0x96c8e4);
        tri(x-17,y+17,x,y,x+16,y+14,0xfff8e8);
        tri(x,y,x+8,y+8,x+4,y+16,0xd5e9fc);
    }
    for(int i=0;i<29;i++)pine(i*5,90,8+noise(i)%15,0x2b6584);
    band(87,240,0xfafaff,0xa8dafa);
    for(int d=-1;d<=1;d+=2){
        s.line(67+d*10,87,67+d*99,240,3,0x82b5dd);
        for(int i=0;i<6;i++){
            float a=fmodf(anim*.51f+i/6.f,1.f);
            pine(67+d*(18+62*a*a),92+157*a*a,9+62*a*a,0x175270,true);
        }
    }
    if(!g.active){skier(67,142,2.13f,.26f*sinf(anim));return;}
    g.x=clamp(g.x+gx*dt*260,10,125);
    g.w-=dt*fminf(1.24f,.55f+.035f*g.score);
    float p=1-g.w,yy=88+111*p*p,xx=67+(g.goal-67)*p;
    for(int d=-1;d<=1;d+=2){
        float a=xx+d*(6+17*p),pole=yy-9-23*p;
        s.oval(a+2,yy,6,1.5f,0x74a5cc);
        s.line(a,yy,a,pole,2,0x993445);
        tri(a,pole,a+d*(6+8*p),pole+4,a,pole+9,0xff363d);
        s.line(a,yy-3,a,yy-7,1.6f,milk);
        s.line(g.x+d*4,198,g.x+d*8-35*gx,240,3,0x87badf);
        for(int j=0;j<14;j++){
            float f=fmodf(g.t*2.4f+j*.14f,1.f);
            s.oval(g.x+d*(5+f*(noise(j)%20))-22*gx*f,202+f*32,1+f,1+f,milk,1-f);
        }
    }
    skier(g.x,198,1.04f,clamp(gx*2,-1,1));
    if(g.w<=0 && dt){
        if(fabsf(g.x-g.goal)>21){sound(fx::miss);if(!--g.hp)g.finish();}
        else point();
        g.goal=26+noise(++g.seed)%83;g.w=1;
    }
}
void flight(float dt){
    int stage=(g.score/4)%5;
    Color top[]={0x543476,0x2686c8,0x532563,0x111433,0x083251};
    Color low[]={0xffc792,0xbcefff,0xff895a,0x44528d,0x67e2af};
    band(0,161,top[stage],low[stage]);band(161,240,low[stage],0x7e6180);
    if(stage>2)stars(anim);
    disc(96,70,16,milk);
    if(stage==4)for(int j=0;j<135;j+=2)s.line(j,24,j,55+17*sinf(j*.079f+anim),2,mint,.18);
    for(int i=0;i<6;i++){
        float x=175-fmodf(70+i*64+anim*(i%3+1)*4,212),y=58+i*21;
        s.oval(x,y,24,3,milk,.28f);s.oval(x+5,y-4,13,6,milk,.23f);
    }
    hills(182,anim*.15f,0x795a83,240);
    hills(199,anim*.3f,0x493d68,240);
    for(int i=0;i<24;i++)pine(151-fmodf(i*7+anim*25,168),240,18+noise(i)%24,0x252449);
    if(!g.active){
        for(int i=0;i<9;i++)gem(14+noise(i)%105,76+noise(i+40)%75,1.1f+.8f*sinf(anim+i),milk);
        deer(65,115+4*sinf(anim*3),2.15f,anim*6);return;
    }
    if(g.press)g.v=-98;
    g.v+=255*dt;g.y+=g.v*dt;
    g.x-=dt*fminf(88,50+g.score*1.8f);
    if(g.x< -14){point();g.x=149;g.goal=65+noise(++g.seed)%104;}
    for(int d=-1;d<=1;d+=2){
        float yy=g.goal+d*44;
        s.line(g.x,yy,g.x,d<0?0:240,8,0x32203e);
        s.line(g.x-2,yy,g.x-2,d<0?0:240,1,0x93605a);
        for(int j=1;j<10;j++){
            int side=j%2?1:-1;
            s.oval(g.x+5*side,yy+d*j*8,4.7f,6,j%2?0x195661:0x327679);
        }
        s.line(g.x-6,yy+6*d,g.x+6,yy+6*d,3,ink);
        disc(g.x,yy,5,0xfca03c);gem(g.x,yy,3,milk);
    }
    for(int i=1;i<=6;i++)s.oval(23-4*i,g.y-g.v*i*.02f,1.6f,.9f,milk,1-i*.12f);
    deer(34,g.y,.9f,g.t*11);
    if(g.y<12 || g.y>229 || (fabsf(g.x-34)<18 && fabsf(g.y-g.goal)>34))g.finish();
}
#include "LakeArt.h"
#include "LakeGame.h"
void lander(float x,float y,float a,float lean,bool fire){
    Pen p{x,y,a};
    if(fire){
        p.o(0,14,4,7+1.7f*sinf(anim*67),0xe1572a);
        p.o(0,12,2.5f,6,honey);p.o(0,10,1.5f,4,milk);
    }
    for(int d=-1;d<=1;d+=2){
        p.l(5*d,2,10*d,10,1.6f,0xf3c271);
        p.l(5*d,5,10*d,8,.95f,milk);p.l(8*d,10,12*d,10,1.6f,milk);
        p.o(7*d,1,2.5f,4.5f,0xc8d9ed);
    }
    p.f(-2,3,2,3,-4,8,0x8496a7);p.f(2,3,-4,8,4,8,0x8496a7);
    p.o(0,2,8,4.5f,0xbd7124);p.l(-6,1,6,1,3,honey);
    p.l(5,-6,7,-14,.8f,milk);p.o(7,-14,1.2f,1.2f,red);
    p.o(0,-4,7.6f,6.6f,0xddedff);p.o(lean*3,-4,5.2f,4.5f,0x102441);
    p.o(lean*3-1,-5,3.8f,2.5f,0x216f9b);p.o(lean*3-2,-6,1.6f,.9f,milk);
}
// Propulsive ejection from the impact point. Lunar gravity is the same as in flight.
void escapePos(float t,float& x,float& y){
    x=g.x+(67-g.x)*.49f*t+7*sinf(5*t);
    y=192-181*t+8.1f*t*t;
}
void eject(float t){
    float x,y;escapePos(t,x,y);
    if(y<-22)return;
    float a=t*8.4f,cs=cosf(a),sn=sinf(a);
    auto X=[&](float u,float v){return x+cs*u-sn*v;};
    auto Y=[&](float u,float v){return y+sn*u+cs*v;};
    auto limb=[&](float u,float v,float p,float q,float w,Color c){
        s.line(X(u,v),Y(u,v),X(p,q),Y(p,q),w,c);
    };
    for(int i=1;i<=9;i++){
        float px,py;escapePos(fmaxf(0,t-.012f*i),px,py);
        s.oval(px,py+8,3-.2f*i,2,mint,.46f-.048f*i);
    }
    limb(0,-1,0,5,10,ink);
    limb(0,-1,0,5,8,0xe3f5ff);
    limb(-2,2,2,2,2,0xff692c);
    for(int d=-1;d<=1;d+=2){
        float k=d*sinf(t*26)*4;
        limb(3*d,0,8*d,-3+k,3.2f,milk);
        limb(2*d,5,5*d,10+k*.5f,3.6f,0xdfedff);
        limb(5*d,10+k*.5f,6*d,11+k*.5f,2.7f,0x91b4d2);
    }
    s.oval(X(0,-6),Y(0,-6),7.4f,7.4f,ink);
    s.oval(X(0,-6),Y(0,-6),6.6f,6.6f,milk);
    limb(-2,-6,2,-6,6,0x72341a);
    limb(-2,-7,2,-7,3.8f,honey);
    limb(-2,-8,0,-8,1.4f,milk);
}
void explosion(float t){
    float x=g.x;
    if(t>=1.6f){s.oval(x,204,16,3.5f,0x281e30);return;}
    float flash=clamp(1-6*t);
    s.oval(x,193,53,45,0xffc179,.45f*flash);
    s.oval(x,204,16,3.5f,0x281e30);
    for(int d=-1;d<=1;d+=2){
        for(int j=0;j<15;j++){
            float px=x+d*(21.f+noise(j+4)%85)*t;
            float py=204-(16+noise(j+11)%48)*t+42*t*t;
            if(py<=205)s.oval(px,py,2+5*t,1+3*t,0xc9b8ac,clamp(.68f-t*.56f));
        }
    }
    for(int j=1;j<=30 && t<1.55f;j++){
        float a=.25f+2.64f*(noise(j)%1000)*.001f;
        float v=54+noise(j+50)%119;
        float dx=v*cosf(a),dy=v*sinf(a);
        float px=x+dx*t,py=193-dy*t+8.1f*t*t;
        if(py>208 || px<-5 || px>140)continue;
        if(j%4==0){
            float angle=a+j*t;
            s.line(px,py,px+5*cosf(angle),py+5*sinf(angle),3,j%8?0x819ab7:0xde9846,clamp(1.4f-t));
        }else{
            s.line(px,py,px-dx*.05f,py+dy*.05f,1.6f,0xff6932,clamp(1-1.4f*t));
            s.oval(px,py,1.5f,1.5f,honey,clamp(1.3f-1.55f*t));
        }
    }
    for(int i=0;i<12;i++){
        float age=t-i*.023f;
        if(age<0 || age>.83f)continue;
        float px=x+(int(noise(i)%53)-26)*clamp(5*age);
        float py=193-(20+noise(i+4)%50)*age;
        float r=(7+noise(i+75)%11)*clamp(age*11);
        float alpha=clamp(1.43f-age*1.8f);
        Color col=age<.25f?blend(milk,0xff5b19,age*4):blend(0xff5b19,0x51455a,(age-.25f)*3.8f);
        s.oval(px,py,r,r,col,alpha);
        s.oval(px-1,py-3,r*.68f,r*.65f,honey,clamp(1.42f-age*4));
    }
    if(t<.3f)s.oval(x,191,10+28*t,10+22*t,milk,clamp(1-3.33f*t));
    if(t<1.5f)eject(t);
    if(t<1.6f){
        cv->fillRoundRect(28,215,79,17,6,ink);label(220,"EJECT!",honey);
    }
}
void moon(float dt,float gx){
    band(0,202,0x020619,0x202655);stars(anim);
    disc(103,63,17,0x4284c9);
    s.oval(99,58,11,7,0x6ed2af);s.oval(106,67,5,9,0x69c09b);
    s.line(92,55,111,60,2,milk,.66f);s.line(89,59,97,62,1,milk,.58f);
    s.oval(109,66,12,14,0x0e2854,.62f);s.oval(99,49,6,2,milk,.94f);
    hills(186,1.6f,0x3a3a5d,222);hills(196,4.7f,0x575272,222);
    band(210,240,0xa6a0b5,0x565673);
    for(int i=0;i<12;i++){
        int x=noise(i)%135,y=215+noise(i+51)%25,r=4+noise(i+83)%7;
        s.oval(x,y+1,r,2,0xb9b5ca);s.oval(x,y,r,2,0x555272);
    }
    for(int i=0;i<6;i++)s.block(63+i*8,205,6,5,ink);
    s.block(63,204,46,2,mint);disc(63,203,2,mint);disc(109,203,2,mint);
    if(!g.active){lander(61,106+3*sinf(anim*2),2.46f,0,true);return;}
    if(g.done && !g.won){explosion((millis()-g.impact)*.001f);return;}
    g.u+=gx*dt*67;g.v+=1.62f*10*dt;
    bool fire=g.down && g.w>0 && !g.done;
    if(fire){g.v-=39*dt;g.w-=dt;}
    g.x+=g.u*dt;g.y+=g.v*dt;
    if(g.x<9 || g.x>126){g.u*=-.5f;g.x=clamp(g.x,9,126);}
    if(g.y<36){g.v=0;g.y=36;}
    if(!g.done && g.y>=194){
        g.won=fabsf(g.x-g.goal)<=15 && g.v<24 && fabsf(g.u)<17 && fabsf(gx)<.32;
        g.score=g.won?100+int(g.w*10):0;g.finish(g.won);
    }
    if(g.done && !g.won){explosion(0);return;}
    lander(g.x,g.y,1,gx,fire);
    if(g.won){s.line(57,204,57,174,2,milk);s.block(57,174,14,8,red);s.oval(44,188,5,6,milk);s.block(40,193,8,12,milk);}
    char buf[32];snprintf(buf,sizeof buf,"V %.1f   H %.1f",fabsf(g.v)*.1f,fabsf(g.u)*.1f);
    cv->fillRoundRect(10,216,115,15,5,ink);
    label(220,buf,g.v>=24 || fabsf(g.u)>=17 || fabsf(gx)>=.32f?red:mint);
    for(int i=0;i<18;i++)s.block(12+i*6,23,5,3,i<g.w*2?(g.w>2?honey:red):0x263957);
}
void prism(float dt,float gx){
    band(0,240,0x100e36,0x123353);stars(anim);
    for(int j=0;j<11;j++){
        float x=67+(j-5)*27;
        s.line(67+(x-67)*.18f,123,x,240,1,0x4d5fad,.5f);
        float q=fmodf(j*.092f+anim*.14f,1.f);
        s.block(0,124+114*q*q,135,1,0x263e75);
    }
    Color colors[]={red,honey,mint,0x61baff,0xcf84ef};
    g.z=clamp(g.z+gx*dt*275,17,118);
    if(!g.step){g.x=g.z;g.y=194;if(g.press){g.u=49;g.v=-99-g.k*9;g.step=1;}}
    g.x+=g.u*dt;g.y+=g.v*dt;
    if(g.x<4||g.x>130){g.u=-g.u;g.x=clamp(g.x,4,130);}
    if(g.y<25)g.v=fabsf(g.v);
    int left=0;bool hit=false;
    for(int i=0;i<35;i++)if(!g.brick[i]){
        int x=5+i%7*18,y=(g.active?38:57)+i/7*14;
        if(dt && !hit && fabsf(g.x-x-8)<11 && fabsf(g.y-y-5)<8){
            g.brick[i]=hit=true;g.v=-g.v;point();
            if(i%8==3){g.drop=y;g.goal=x+8;}
            continue;
        }
        left++;
        Color c=colors[i/7];
        cv->fillRoundRect(x,y,16,11,3,blend(c,ink,.36f));
        cv->fillRoundRect(x,y,16,9,3,c);
        s.block(x+3,y+1,9,1,blend(c,milk,.78f));
        tri(x+1,y+6,x+5,y+3,x+13,y+3,blend(c,milk,.21f));
    }
    if(!g.active){
        float x=67+22*sinf(anim*2.2f),y=138+6*cosf(anim*4);
        disc(x,y,4,milk);s.line(x-15,155,x+15,155,6,mint);
        return;
    }
    if(!left && dt){
        if(++g.k==3)g.finish(true);
        else {memset(g.brick,0,sizeof g.brick);g.step=0;g.drop=0;g.u=g.v=0;}
    }
    if(g.drop){
        g.drop+=dt*67;disc(g.goal,g.drop,4,honey);
        if(g.drop>196){if(fabsf(g.goal-g.z)<20)g.w=7;g.drop=0;}
    }
    g.w-=dt;int half=g.w>0?25:16;
    if(g.y>=196 && g.y<207 && g.v>0 && fabsf(g.x-g.z)<half+3){
        g.v=-fabsf(g.v);g.u=98*(g.x-g.z)/half;g.y=196;
    }
    if(g.y>230){if(!--g.hp)g.finish();g.step=0;g.u=g.v=0;g.y=194;}
    s.line(g.z-half,204,g.z+half,204,7,g.w>0?honey:mint);
    s.line(g.z-half,202,g.z+half,202,1,milk);
    for(int i=1;i<=5;i++)s.oval(g.x-g.u*i*.027f,g.y-g.v*i*.027f,3-i*.4f,3-i*.4f,mint,.63f-i*.1f);
    disc(g.x,g.y,4,milk);
    if(!g.step && g.active)label(218,"A  LAUNCH");
}
// Positions and velocities stay in the local bowl frame even when its
// projection changes. Keep the little face readable on the small display.
void egg(float dt,float gx,float gy){
    if(dt>0)spoon::advance(g.x,g.y,g.u,g.v,g.t,dt,gx,gy,g.seed);
    float edge=spoon::edge(g.x,g.y);
    float risk=clamp((edge-.29f)/.58f);
    bool hot=g.active && edge>.43f;
    g.score=int(g.t*10);
    if(edge>=1.f)g.finish();

    auto tilt=spoon::slope(g.t,g.seed);
    if(!g.active)tilt={.024f*sinf(anim*1.8f),.018f*cosf(anim*1.8f),0};
    spoon::View b(tilt);
    spoon::table(s);
    spoon::metal(s,b,risk);
    float x=b.px(g.x,g.y),y=b.py(g.x,g.y);
    // The contact shadow moves along the concave bottom. The egg's centre
    // sits higher than its contact point, with a small parallax shift.
    float height=1.f-clamp(edge)*.46f;
    float shadowX=x-14*b.nx*height,shadowY=y-15*b.ny*height;
    s.oval(shadowX+5,shadowY+9,24,27,0x1a1d29,.19f);
    s.oval(shadowX+4,shadowY+8,21,24,0x182137,.25f);
    s.oval(shadowX+2,shadowY+7,18,19,0x201522,.48f);
    float lean=clamp(g.u*.079f+g.x*.10f+2*b.nx,-5.6f,5.6f);
    float nod=clamp(g.v*.06f+g.y*.065f,-5.f,5.f);
    x+=b.nx*(2+3*edge); y+=b.ny*(2+3*edge)-1.6f*tilt.bump;
    x=clamp(x,20.f,114.f);
    float mid=x-lean*.30f;
    s.oval(mid,y+3,21,25,0xbd7638);
    s.oval(mid,y+1,20,25,0xffce7f);
    s.oval(mid-1,y-1,19.5f,24,0xffe6a7);
    s.oval(x-2+lean*.20f,y-4,17.9f,22.4f,0xfff5d7);
    s.oval(x-9+lean*.39f,y-13,4,7,0xffffff);
    s.oval(x-12+lean*.39f,y-5,1.6f,2,0xfffdfa);
    float face=x+lean,eyes=y+nod;
    for(int d=-1;d<=1;d+=2){
        float h=eyes-lean*.20f*d;
        s.oval(face+d*6,h,1.75f,hot?2.85f:2.3f,0x4b2e25);
        s.oval(face+d*9.5f,h+4,2.8f,1.7f,0xff9d77);
    }
    if(hot || tilt.bump>.64f)s.oval(face,eyes+5,2,3,0x662f28);
    else {
        s.line(face-3,eyes+4,face,eyes+6,1.5f,ink);
        s.line(face,eyes+6,face+3,eyes+4,1.5f,ink);
    }
    if(g.done)for(int i=0;i<4;i++)s.line(x-18+i*9,y-12+i%2*8,x-9+i*9,y-12+(1-i%2)*8,2,ink);
    if(g.active){
        char gain[18];
        float sensitivity=spoon::gain(g.t);
        snprintf(gain,sizeof gain,"SENS %.1fx",sensitivity);
        cv->fillRoundRect(31,23,73,17,6,ink);
        label(28,gain,blend(mint,honey,clamp((sensitivity-1.f)*.4f)));
    }
}
void elf(float x,float y,float a,float angle,float power,bool loaded){
    Pen p{x,y,a};
    float cs=cosf(angle),sn=sinf(angle),grip=16;
    // Boots, quiver and travelling cloak behind the archer.
    p.l(-5,18,-9,30,5,0x291e21);p.l(1,18,6,30,5,0x291e21);
    p.l(-9,30,-4,30,4,0x8c492e);p.l(6,30,10,30,4,0x8c492e);
    p.l(-9,14,-14,0,5,0x8e4828);p.l(-14,0,-16,-6,1.5f,honey);
    p.f(-3,0,-17,23,7,22,0x153a34);
    p.f(-3,1,-9,20,7,20,0x328556);
    p.l(-6,13,4,13,3,0x5b3127);p.o(1,13,2,2,honey);
    p.o(-2,-5,10,11,0x552e22);
    p.o(1,-5,8.6f,9,0xffc483);p.o(8,-3,3,2,0xffc483);
    p.f(-3,-5,-17,-9,-7,0,0xf7af67);
    p.l(-12,-6,-6,-4,1.5f,0xde6b49);
    p.o(-4,-8,4.3f,6,0xb35122);p.o(4,-6,1.55f,2.25f,ink);p.o(4,-7,.6f,.6f,milk);
    p.o(2,-2,2.3f,1,0xf0825c);
    // Bent hunter's cap and long amber feather.
    p.f(-16,-11,-2,-26,10,-12,0x165438);
    p.f(-16,-11,-2,-26,-18,-20,0x31894d);
    p.f(-18,-20,-13,-19,-19,-13,0x31894d);
    p.l(-11,-14,8,-13,3,0x694323);
    p.l(-12,-12,11,-11,3.8f,0x69b44c);
    p.l(-4,-14,-12,-28,2.4f,honey);p.f(-10,-21,-15,-30,-7,-26,0xff7735);
    p.o(-5,-16,1.9f,1.9f,milk);
    p.l(-6,3,5,3,3.6f,red);p.l(-5,3,-17,7,3,red);
    float px=grip*cs,py=5+grip*sn;
    p.l(1,6,px,py,4.6f,0x71ba53);p.o(px,py,2.8f,2.8f,0x713a27);
    float pull=grip-4-11*power;
    float bx=pull*cs,by=5+pull*sn;
    for(int d=-1;d<=1;d+=2){
        float tx=px-6*cs-d*19*sn,ty=py-6*sn+d*19*cs;
        float mx=px+.5f*cs-d*10*sn,my=py+.5f*sn+d*10*cs;
        p.l(px,py,mx,my,2.4f,0xffbe50);p.l(mx,my,tx,ty,2,0xc2772e);
        // Keep the upper length of bowstring behind the cap and face.
        for(int j=0;j<16;j++){
            float u=j/16.f,v=(j+1)/16.f;
            float xx=tx+(bx-tx)*u, yy=ty+(by-ty)*u;
            if(yy<0 && yy>-15 && xx<10 && xx>-11)continue;
            p.l(xx,yy,tx+(bx-tx)*v,ty+(by-ty)*v,.85f,0xffdfba);
        }
    }
    p.l(-5,6,bx,by,3.5f,0x326f40);p.o(bx,by,2,2,0xffc483);
    if(loaded){
        p.l(bx,by,bx+23*cs,by+23*sn,1.6f,milk);
        p.f(bx+27*cs,by+27*sn,bx+21*cs-sn*2,by+21*sn+cs*2,bx+21*cs+sn*2,by+21*sn-cs*2,honey);
    }
}
void bow(float dt,float gy){
    band(0,141,0x123c45,0xe3bf70);band(141,240,0xe3bf70,0x155548);
    disc(65,78,19,0xffeaab);
    for(int i=0;i<11;i++)pine(i*14,209,65+noise(i)%82,0x598661);
    for(int i=0;i<6;i++)pine(i*29,223,57+noise(i+2)%92,0x235543);
    for(int i=0;i<2;i++){
        float x=i?127:4;
        s.line(x,0,x+(i?6:-7),219,18,0x123c39);
        for(int j=0;j<6;j++)s.oval(x+(i?-1:1)*int(noise(j)%28),19+j*7,18,13,j%2?0x135040:0x20724c);
    }
    for(int i=0;i<23;i++){
        int n=noise(i)%130;
        s.oval(n+4*sinf(anim+i),76+noise(i+14)%120+4*cosf(anim+i),1,1,honey,.62f+.36f*cosf(anim*2+i));
    }
    hills(207,3,0x153c32,240);
    if(!g.active){
        s.oval(54,157,37,5,0x102f32,.7f);
        elf(54,105,1.54f,-.25f,.7f+.18f*sinf(anim*2),true);return;
    }
    float target=105+43*sinf(g.t*.93f),wind=23*sinf(g.t*.57f);
    s.line(109,target+8,109,207,5,0x623626);
    s.oval(111,target,18,26,0x4a2824);
    for(int j=4;j;j--)s.oval(109,target,j*4,j*6,j%2?0xed3930:milk);
    s.oval(109,target,2.5f,3,honey);
    s.line(66,35,66+wind,35,2,milk);s.oval(66+wind,35,3,3,honey);
    float angle=clamp((gy-.64f)*2.6f-.48f,-1.35f,.58f);
    float ax=cosf(angle),ay=sinf(angle);
    if(!g.step && !g.done){
        g.x=21+16*ax;g.y=153+16*ay;
        if(g.down)g.z=clamp(g.z+dt*1.2f);
        if(g.release && g.z>0){
            g.u=(91+93*g.z)*ax;g.v=(91+93*g.z)*ay;g.step=1;g.z=0;
        }
    }
    s.oval(20,180,38,8,0x507536);s.block(0,181,51,42,0x213b2b);
    for(int i=0;i<17;i++)s.oval(i*3,182+noise(i)%5,3,3,0x427434);
    elf(21,148,1,angle,g.z,!g.step && !g.done);
    if(!g.step && g.z>0){
        for(int i=4;i<=7;i++){
            float t=i*.048f;
            float dx=(91+93*g.z)*ax*t;
            if(g.x+dx<90)s.oval(g.x+dx,g.y+(91+93*g.z)*ay*t+59.5f*t*t,1,1,milk,.92f-.055f*i);
        }
    }
    if(g.step && !g.done){
        g.u+=wind*dt;g.v+=119*dt;
        float dx=g.u*dt,dy=g.v*dt;
        if(g.x<109 && g.x+dx>=109)dy*=((109-g.x)/dx);
        g.x+=dx;g.y+=dy;
        s.line(g.x,g.y,g.x-g.u*.11f,g.y-g.v*.11f,2,milk);
        if(g.x>=109 || g.y>=235){
            float err=fabsf(g.y-target);
            if(g.x>=109 && err<24){g.score+=10-int(err*.4f);M5.Speaker.tone(900,65);}
            g.step=0;if(!--g.hp)g.finish(g.score>=30);
        }
    }
    cv->fillRoundRect(10,216,115,9,4,ink);
    if(g.z>0)s.block(13,219,int(109*g.z),3,g.z>.9f?mint:honey);
}
void value(char* buf,int score){
    if(g.id==5)snprintf(buf,22,"%d.%d s",score/10,score%10);
    else snprintf(buf,22,"%d",score);
}
void hud(){
    if(g.id==2 && (g.active || g.lake.browsing))return;
    char num[24],line[40];Color tint=accent[g.id];
    if(!g.active){
        // Split the title and button prompt so the illustration stays visible.
        band(0,47,0x091327,0x132841);s.block(0,46,135,1,tint);
        snprintf(line,sizeof line,"-  %02d / 07  -",g.id+1);
        label(7,line,tint);label(22,titles[g.id],milk,2);
        band(164,240,0x162c47,0x071327);s.block(0,164,135,1,tint);
        label(172,hints[g.id]);
        if(g.id==2){
            uint32_t now=millis();
            bool fresh=rod.samples && now-rod.last<350;
            bool success=rod.hits && now-rod.hit<820;
            if(!fresh)snprintf(line,sizeof line,"GYRO --");
            else if(success)snprintf(line,sizeof line,"LIFT OK  %u",rod.hits);
            else snprintf(line,sizeof line,"GYRO %+.0f  x%u",rod.peak,rod.hits);
            label(183,line,!fresh?red:success?mint:honey);
        }else label(183,tips[g.id],tint);
        cv->fillRoundRect(26,197,83,21,10,tint);label(204,"A   START",ink);
        if(g.id==2){
            snprintf(line,sizeof line,"Hold A  Guide %d/24",logbook.found());
            label(225,line,mint);
        }else{value(num,g.best);snprintf(line,sizeof line,"BEST  %s",num);label(225,line,0xb0c4df);}
        return;
    }
    value(num,g.score);
    s.block(0,0,135,19,ink);s.block(0,18,135,1,blend(ink,tint,.6f));
    cv->setTextSize(1);cv->setTextColor(tint);cv->drawString(titles[g.id],5,5);
    int n=g.id==0||g.id==4||g.id==6?g.hp:0;
    cv->setTextColor(milk);cv->drawString(num,130-cv->textWidth(num)-n*9,5);
    for(int i=0;i<n;i++){
        int x=127-i*9;
        if(g.id==6){s.line(x-2,12,x+1,6,1.5f,honey);tri(x+3,4,x-1,6,x+2,8,honey);}
        else{tri(x-3,8,x+3,8,x,12,red);s.oval(x-1.5f,7,2,2,red);s.oval(x+1.5f,7,2,2,red);}
    }
    if(g.crashing())return;
    if(g.done || g.paused){
        // Keep the egg's expression visible when it slips over the bottom.
        int top=g.id==3?45:g.id==5?(g.y>18?45:164):82;
        cv->fillRoundRect(7,top,121,68,10,tint);
        cv->fillRoundRect(8,top+1,119,66,9,ink);
        label(top+10,g.paused?"PAUSE":g.won?"VICTORY":"FINISH",tint,2);
        value(num,g.best);snprintf(line,sizeof line,"BEST  %s",num);label(top+34,line,milk);
        label(top+50,g.paused?"A  Resume":"A  Again",tint);
    }
}
}
// Read back the stored count without changing the game or the open guide.
int lakeEntries(){
    lakebook::Book saved;saved.load();return saved.found();
}
void lakeSample(float ax,float az,float gx,float gz,uint32_t now){
    auto& a=g.lake;
    if(g.id!=2 || a.browsing)return;
    if(!g.active){
        bool ok=a.lift.sample(ax,az,gx,gz,!M5.BtnA.isPressed());
        rod.update(a.lift.lastRate,now,ok);
        return;
    }
    if(a.menu())return;
    bool live=(a.phase==Angling::Bite || a.phase==Angling::Pull);
    if(a.lift.sample(ax,az,gx,gz,live && !g.press && !M5.BtnA.isPressed())){
        // Use the same single press and timing checks as the blue button.
        g.press=true;g.pressedAt=now;
    }
}
void open(int n){
    g.reset(n);
    if(n==2){rod={};logbook.load();lakeWeather.enter();}
    M5.Speaker.begin();
}
void close(){if(g.id==2)lakeWeather.close();M5.Speaker.end();}
void resumeAfter(uint32_t elapsed){
    g.lake.since+=elapsed;g.lake.ambient+=elapsed;
    g.impact+=elapsed;g.pressedAt+=elapsed;g.last=millis();
    g.lake.pending=false;g.lake.lift={};
    g.press=g.release=g.down=false;
}
void tick(M5Canvas& c,float gx,float gy,float shake){
    if(!c.getBuffer()){delay(10);return;}
    auto& a=M5.BtnA;
    if(g.id==2 && g.lake.menu()){
        lakeButton(a.wasPressed(),a.isPressed(),a.wasHold(),millis());
    }else if(a.wasPressed() && !g.crashing() && !(g.id==2 && g.press)){
        if(g.paused)g.paused=false;
        else if(!g.active || g.done){
            g.reset(g.id);g.active=true;
            // The start/replay press is never the archer's first draw.
            g.waitRelease=g.id==6;
            g.press=!g.waitRelease;
        }else g.press=true;
        g.pressedAt=millis();
    }
    if((g.id==0 || g.id==1 || g.id==4 || g.id==5) && g.active && !g.done && a.wasHold())g.paused=true;
    if(g.waitRelease){
        if(!a.isPressed())g.waitRelease=false;
        g.down=g.release=false;
    }else{
        if(g.down && !a.isPressed())g.release=true;
        g.down=a.isPressed();
    }
    uint32_t now=millis();
    if(now-g.last<30){delay(1);return;}
    float dt=(!g.active || g.done || g.paused)?0:clamp((now-g.last)*.001f,0,.055f);
    g.t+=dt;g.last=now;
    anim=g.active?g.t:(now%60000)*.001f;
    cv=&c;s.data=(uint16_t*)c.getBuffer();c.setTextWrap(false);
    switch(g.id){
        case 0:alpine(dt,gx);break;
        case 1:flight(dt);break;
        case 2:lake(dt);break;
        case 3:moon(dt,gx);break;
        case 4:prism(dt,gx);break;
        case 5:egg(dt,gx,gy);break;
        case 6:bow(dt,gy);break;
    }
    hud();g.press=g.release=false;c.pushSprite(0,0);
}
}
