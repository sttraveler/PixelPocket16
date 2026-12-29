#include "Art.h"
namespace pocket {
namespace {
// Local X is parallel to the waterline. Local Y points along gravity.
// Construct the plants, fish, food and bubbles directly in that frame.
struct Tank {
    Screen s;
    float sn,cs;
    float X(float u,float v)const{return 67+u*cs+v*sn;}
    float Y(float u,float v)const{return 120-u*sn+v*cs;}
    void line(float x,float y,float a,float b,float w,Color ink,float alpha=1)const{
        s.line(X(x,y),Y(x,y),X(a,b),Y(a,b),w,ink,alpha);
    }
    void dot(float x,float y,float radius,Color ink,float alpha=1)const{
        s.oval(X(x,y),Y(x,y),radius,radius,ink,alpha);
    }
    void leaf(float x,float y,float dx,float dy,float width,Color color)const{
        float r=1/sqrtf(dx*dx+dy*dy+.001f);
        for(int j=0;j<=14;j++){
            float t=j/14.f;
            float a=x+dx*t,b=y+dy*t,q=width*4*t*(1-t)*r;
            line(a,b,a-dy*q,b+dx*q,1.5f,color);
            line(a,b,a+dy*q,b-dx*q,1.5f,blend(color,0x074934,.34f));
        }
        line(x,y,x+.78f*dx,y+.78f*dy,.7f,0xbaffba,.51f);
    }
    void fish(float x,float y,float dir,float z,float t,Color body,Color fin)const{
        float d=z*dir,wag=2.2f*sinf(t*7);
        // Two lobes of a fan tail and the dorsal fin.
        for(int j=0;j<=9;j++){
            float q=j/9.f;
            line(x-6*d,y,x-d*(12+4*fabsf(2*q-1)),y+z*((2*q-1)*6+wag),1.45f,
                 blend(fin,0xffcf6f,q*.5f));
        }
        if(fabsf(dir)<.65f)dot(x,y,5.45f*z,body);
        line(x-5*d,y-4*z,x,y-5.1f*z,3*z,fin);
        for(int j=-9;j<=9;j++){
            float u=j/9.5f,h=5.9f*sqrtf(1-u*u)*z*(1+.19f*u);
            float a=x+j*d;
            line(a,y-h,a,y+h,1.42f,body);
            line(a,y+h*.46f,a,y+h,1.24f,0xffebbc,.72f);
        }
        line(x-d,y+.6f*z,x-5*d,y+2.7f*z,2.8f*z,fin);
        line(x-3*d,y-4*z,x+2*d,y-4.3f*z,.9f,0xfff5bf,.88f);
        dot(x+5.5f*d,y-z,2.05f*z,0xfff8e0);
        dot(x+5.9f*d,y-z,1.45f*z,0x102139);
        dot(x+6.2f*d,y-1.5f*z,.67f,0xffffff);
    }
};

float wrap(float a){
    if(a>pi)a-=2*pi;
    if(a<-pi)a+=2*pi;
    return a;
}
void meter(Screen s,int value,int orientation,bool valid,bool flat){
    // The readout occupies the empty space above the globe in portrait,
    // or the left margin in landscape. The level vial sits opposite it.
    float sn=orientation==1?1:orientation==3?-1:0;
    float cs=orientation==0?1:orientation==2?-1:0;
    Tank d{s,sn,cs};
    bool side=orientation&1;
    float ox=side?-84:0, oy=side?-12:-83;
    Color tint=!valid?0x7592a1:ab(value)<=3?0x8dffc2:0xffdc99;
    auto stroke=[&](float x,float y,float X,float Y,float w=1.8f){
        d.line(ox+x,oy+y,ox+X,oy+Y,w,tint);
    };
    const uint8_t mask[]={63,6,91,79,102,109,125,7,127,111};
    int n=ab(value);
    float left=n>=100?-17:-11;
    if(!valid){stroke(-11,0,-4,0);stroke(4,0,11,0);return;}
    if(value && !flat){
        stroke(left-8,0,left-3,0,1.3f);
        if(value>0)stroke(left-5.5f,-2.5f,left-5.5f,2.5f,1.3f);
    }
    for(int j=n>=100?2:1;j>=0;j--){
        uint8_t flags=mask[(n/(j==2?100:j==1?10:1))%10];
        if(!j){d.dot(ox+left-1,oy+6,1.35f,tint);left+=4;}
        // Segment ends in fifths of a pixel. One loop shares the transform.
        constexpr int8_t bars[][4]={
            {3,-35,32,-35},{35,-30,35,-5},{35,5,35,30},{3,35,32,35},
            {0,5,0,30},{0,-30,0,-5},{3,0,32,0}
        };
        for(int bit=0;bit<7;bit++)if(flags&(1<<bit)){
            const auto& p=bars[bit];
            stroke(left+p[0]*.2f,p[1]*.2f,left+p[2]*.2f,p[3]*.2f);
        }
        left+=11;
    }
    d.dot(ox+left+.4f,oy-6,2.45f,tint);
    d.dot(ox+left+.4f,oy-6,1.1f,0x07192a);
    float bx=side?84:0,by=side?0:84,L=side?19:32;
    d.line(bx-L,by,bx+L,by,13,0x376372);
    d.line(bx-L,by,bx+L,by,11,0x0e2b3c);
    for(int i=-1;i<=1;i+=2){
        d.line(bx+6*i,by-6,bx+6*i,by+6,.85f,0xc4eede,.82f);
        d.line(bx+L*i,by-3,bx+L*i,by+3,.8f,0x68a3a5);
    }
    float offset=-clamp(value/95.f,-1,1)*L;
    d.dot(bx+offset,by,4.25f,tint);
    d.dot(bx+offset-1.2f,by-1.3f,1.05f,0xffffff);
}
}
void Bottle::draw(Screen s,unsigned dt,float gx,float gy,float gz,bool imu,bool tap,bool rain){
    float delta=.001f*lo(dt,90);
    time+=delta;
    float t=time;
    float projected=sqrtf(gx*gx+gy*gy);
    bool valid=imu && projected*projected+gz*gz>.16f;
    if(valid){
        // Laying the board face-up removes the 2-D down direction. Keep the
        // last waterline, then show the tilt of the entire screen from flat.
        flat=projected<(flat?.27f:.18f) && fabsf(gz)>.7f;
        float angle=atan2f(gx,gy);
        if(!flat && projected>.13f){
            if(initial){rotation=angle;initial=false;}
            rotation=wrap(rotation+wrap(angle-rotation)*clamp(delta*15.f));
            if(fabsf(gx)>fabsf(gy)+.055f)orientation=gx>0?1:3;
            if(fabsf(gy)>fabsf(gx)+.055f)orientation=gy>0?0:2;
        }
        float relative=flat?atan2f(projected,fabsf(gz)):wrap(angle-(orientation==3?-1:orientation)*pi*.5f);
        tenths=int(roundf(relative*(1800.f/pi)));
    }
    Tank globe{s,sinf(rotation),cosf(rotation)};
    if(tap){
        pellets=0;
        target=int8_t(19*sinf(t*2.6f));
        right=target>=fishX;
    }
    if(pellets>=0){pellets+=delta;if(pellets>4.2f)pellets=-1;}
    for(int j=0;j<240;j++){
        float k=clamp(1-squareF((j-119)/117.f));
        s.block(0,j,135,1,blend(0x040c1b,rain?0x18263c:0x0d3447,k*k));
    }
    for(int i=0;i<37;i++){
        unsigned h=noise(561+i);
        int x=h%131+2,y=(h>>9)%185+27;
        float a=.5f+.36f*sinf(t*1.2f+i);
        s.oval(x,y,.6f+a*.64f,.6f+a*.64f,i%3?0xb3efef:0xffdb91,a);
    }
    // Smooth circular globe. Depth is measured perpendicular to the instantaneous
    // water surface, even at a 90-degree turn. Glass highlights stay in screen space.
    float surface[129];
    for(int i=-64;i<=64;i++)
        surface[64+i]=-17+1.22f*sinf(.098f*i+t*2.4f)+.56f*cosf(.16f*i-t*3.2f);
    float ray=420+5*sinf(t);
    for(int j=-64;j<=64;j++)for(int i=-64;i<=64;i++){
        int r2=i*i+j*j;
        if(r2>4096)continue;
        float u=i*globe.cs-j*globe.sn, v=i*globe.sn+j*globe.cs;
        float depth=v-surface[int(u+64)];
        float rim=r2/4096.f,shade=rim*rim*rim;
        Color c=blend(0x0e273c,0x2c6277,clamp((v+63)/53.f));
        if(depth>0){
            float z=clamp(depth/78.f);
            c=blend(0x23c5c0,0x07305a,clamp(z*1.15f));
            float shaft=clamp(1-squareF((u+v*.32f+10)/49.f))*(1-z);
            c=blend(c,0x96fae6,shaft*.26f);
            if(int(u*3+v+ray)%72<17)c=blend(c,0xb5ffdd,shaft*.18f);
            if(depth<2.6f)c=blend(c,0xb1fff8,1-depth/2.6f);
        }
        if(depth<=0 && depth>-1)c=blend(c,0x8ceeea,1+depth);
        c=blend(c,0x03152d,.77f*shade);
        if(r2>3450)c=blend(c,0x6bc1da,.36f*clamp((r2-3450)/430.f));
        if(r2>3835)c=blend(c,0xc0f7ff,clamp(1-fabsf(r2-3960)/125.f)*.83f);
        s.dot(67+i,120+j,c,clamp((4096-r2)/125.f));
    }
    if(rain){
        for(int i=0;i<17;i++){
            int x=int(noise(502+i)%81)-40;
            float start=-sqrtf(55.f*55-x*x);
            float end=surface[64+x];
            float f=t*(1.15f+.041f*i)+i*.37f;
            f-=floorf(f);
            if(f<.76f){
                float y=start+(end-start)*f/.76f;
                globe.line(x,y,x+1,y-4.6f,1.2f,0xc6efff,.8f);
            }else{
                float q=(f-.76f)/.24f;
                globe.line(x-7*q,end,x+7*q,end,1.3f,0xecffff,1-q);
                globe.dot(x+q*3,end-3*sinf(q*pi),1,0xffffff,1-q);
            }
        }
    }else{
        for(int i=0;i<9;i++){
            float k=.5f+.5f*sinf(1.2f*t+i);
            globe.dot(int(noise(i*231)%62)-31,-23-i*2,.75f+.6f*k,0xffeb96,k);
        }
    }
    for(int i=0;i<7;i++){
        int sign=i%2?1:-1;
        float root=sign*(42-(i/2)*10),bottom=sqrtf(53.f*53-root*root);
        float h=39-i*2.1f;
        float prev=root;
        for(int j=1;j<=int(h);j++){
            float x=root+(2.5f*sinf(j*.13f+i+1.6f*t)-2*sign)*j/h;
            globe.line(prev,bottom-j+1,x,bottom-j,1.6f,0x259771);
            if(j%9==1 && j>4)globe.leaf(x,bottom-j,(j/9%2?1:-1)*6.1f,-7.3f,2.9f,
                                      (i+j)%2?0x67da9b:0x24b28a);
            prev=x;
        }
    }
    for(int k=0;k<3;k++)for(int i=-9;i<=9;i++){
        unsigned h=noise((k+17)*51+i);
        int x=5*i;
        float y=sqrtf(squareF(56-k*4)-x*x);
        globe.dot(x,y,3.6f+(h%7)*.16f,blend(0x15495a,0xbf8959,(h%17)*.055f));
        globe.line(x-1.5f,y-2,x,y-2.4f,1.3f,0xffde9f,.42f);
    }
    float fx=29*sinf(.84f*t),fy=1+5*sinf(t*1.39f);
    if(pellets>=0){
        float f=pellets,h=clamp(-37+f*32,-37,-12+f*6);
        fx=target+(right?-8:8);
        fy=clamp(h+4,-7,11);
        for(int j=0;j<5;j++)if(f<1.62f+j*.38f)
            globe.dot(target+3*sinf(t+j),h-j*2,1.5f,0xffcb65);
    }else if(fabsf(fx-fishX)>1.2f)right=fx>fishX;
    // Retarget only the destination, even on rapid taps and when food expires.
    // Ease in on approach. Limit travel and turn rate on a slow frame.
    fishX+=clamp((fx-fishX)*5.f,-38.f,38.f)*delta;
    fishY+=clamp((fy-fishY)*5.f,-17.f,17.f)*delta;
    const int step=hi(1,lo(4,int(dt)/16));
    heading=right?lo(8,heading+step):hi(-8,heading-step);
    globe.fish(fishX,fishY,heading*.125f,1.08f,t,0xff9126,0xf24927);
    globe.fish(21*cosf(.97f*t+.5f),23+5*sinf(1.73f*t),clamp(-6.f*sinf(.97f*t+.5f),-1,1),
               .82f,t+.4f,0xffedbf,0xeb863e);
    for(int i=0;i<12;i++){
        float x=(i%2?32:-32)+5*sinf(t*1.4f+i);
        float y=38-int(i*23+t*(9+i%5))%57;
        if(y<surface[64+int(x)]+3)continue;
        float r=1.26f+i%3*.7f;
        globe.dot(x,y,r,0xc2fafa,.72f);
        globe.dot(x,y+.2f,r*.7f,0x166485,.85f);
        globe.dot(x-.3f,y-r*.45f,.68f,0xffffff);
    }
    // Draw all four glass highlights with the same short loop.
    static constexpr float arcs[][5]={
        {-1.37f,-.53f,57,2.2f,.58f},{-1.08f,-.68f,53,3.3f,.27f},
        {-.42f,-.18f,57,1.4f,.59f},{1.26f,2.31f,59,1.4f,.33f}
    };
    for(const auto& arc:arcs){
        float a=arc[0], b=arc[1], r=arc[2], w=arc[3], strength=arc[4];
        for(int i=0;i<20;i++){
            float p=a+(b-a)*i*.05f,q=p+(b-a)*.05f;
            s.line(67+r*sinf(p),120-r*cosf(p),67+r*sinf(q),120-r*cosf(q),
                    w,0xe6fbff,strength*(.45f+.55f*sinf(i*pi/20)));
        }
    }
    meter(s,tenths,orientation,valid,flat);
}
}

