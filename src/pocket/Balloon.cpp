#include "Balloon.h"
#include <stdio.h>

namespace pocket {
void Balloon::sample(uint32_t now,float x,float y,float z){
    if(stage==Result)return;
    last=now;
    valid=isfinite(x) && isfinite(y) && isfinite(z) && (x!=0 || y!=0 || z!=0);
    if(valid)pitch=atan2f(y,sqrtf(x*x+z*z))/rad;
}
Balloon::Status Balloon::status(uint32_t now)const{
    if(!fresh(now))return Waiting;
    if(pitch>=89.9f || (stage==Base && pitch>-.1f))return Lower;
    if(pitch<=-89.9f || (stage==Top && high+distance*tanf(pitch*rad)<=0))return Higher;
    return Ready;
}
void Balloon::click(uint32_t now){
    if(stage==Result){reset();return;}
    if(status(now)!=Ready)return;
    if(stage==Base){
        distance=-low/tanf(pitch*rad);
        stage=Top;
        valid=false;
    }else{
        height=high+distance*tanf(pitch*rad);
        start=now;
        stage=Result;
    }
}

namespace {
constexpr Color ivory=0xfff4da, gold=0xffcd72;
void label(Screen s,int y,const char* str,int scale,Color color,int center=67){
    // Column masks, low bit at the top.
    static const char keys[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-+ ";
    static const uint8_t glyph[][5]={
        {62,65,65,65,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
        {24,20,18,127,16},{39,69,69,69,57},{62,73,73,73,50},{1,113,9,5,3},
        {54,73,73,73,54},{38,73,73,73,62},
        {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
        {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
        {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
        {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
        {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
        {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
        {3,4,120,4,3},{97,81,73,69,67},{0,0,96,0,0},{8,8,8,8,8},{8,8,62,8,8},{}};
    int x=center-(int(strlen(str))*6-1)*scale/2;
    for(;*str;str++,x+=6*scale){
        auto p=strchr(keys,*str);
        if(!p)continue;
        for(int i=0;i<5;i++)for(int j=0;j<7;j++)
            if(glyph[p-keys][i]&(1<<j))s.block(x+i*scale,y+j*scale,scale,scale,color);
    }
}
void cloud(Screen s,int x,int y,float k){
    for(int i=-2;i<=2;i++){
        float r=k*(13-3*ab(i));
        s.oval(x+i*10*k,y-r*.5f,r,r*.74f,ivory,.46f);
    }
}
void targetTree(Screen s,bool top,float t){
    s.oval(53,185,36,5,0x082332,.60f);
    for(int j=0;j<60;j++){
        int w=3+j/14+hi(0,j-52);
        s.block(53-w,126+j,w*2,1,0x532f29);
        s.block(54,126+j,w-1,1,0xba6330);
        s.block(53+w-2,126+j,2,1,0xffbf66);
    }
    s.line(54,165,28,129,6,0x693626);
    s.line(53,163,79,121,5,0x9e5026);
    // Layered foliage, with warm light from the right.
    const int crowns[][3]={{53,128,25},{30,128,20},{75,128,19},{50,109,26},
        {32,105,17},{70,105,18},{51,89,21},{25,119,13},{60,128,17},
        {80,117,12},{44,112,15},{66,98,15},{48,87,13}};
    for(auto& c:crowns){
        int x=c[0],y=c[1],r=c[2];
        s.oval(x,y,r,r,0x093f43);
        s.oval(x+1,y-3,r-1,r-2,0x0b6852);
        s.oval(x+3,y-5,r-4,r-5,0x329756);
        for(int i=0;i<24;i++){
            unsigned n=noise(i+x*37+y*117);
            float a=(n%314)*.01f;
            float d=(r-3)*(.48f+((n>>10)%49)*.01f);
            s.oval(x+d*cosf(a),y-d*sinf(a),3,2.6f,
                d>r*.72f && a<2.1f?0xb4dd5d:0x64b84f,.89f);
        }
    }
    // A bright arrow points directly at the root or the highest leaf.
    int y=top?69:184,dir=top?-1:1;
    float pulse=2*sinf(t*4);
    for(int pass=0;pass<2;pass++){
        int w=pass?5:9;
        Color ink=pass?0xffdf49:0x102641;
        s.line(103+pulse,y-dir*(29+pulse),70,y,w,ink);
        s.line(70,y,74,y-dir*16,w,ink);
        s.line(70,y,87,y-dir*2,w,ink);
    }
    s.oval(53,y,6,6,0x102641);
    s.oval(53,y,4,4,0xffe657);
}
void lift(Screen s,int x,int y,bool lit,float t){
    for(int i=-1;i<=1;i+=2)s.line(x+8*i,y+31,x+5*i,y+45,1,0x4c3043);
    if(lit){
        s.oval(x,y+38,11,10,0xff982a,.42f);
        s.oval(x,y+38,3,5+sinf(t*19),0xff7623);
        s.oval(x,y+40,2,3,0xfff59d);
    }
    for(int j=-23;j<=32;j++){
        float w=j<0?24*sqrtf(1-squareF(j/24.f)):24-17*squareF(j/32.f);
        for(int i=-int(w);i<=int(w);i++){
            float u=i/w,v=fabsf(u);
            Color c=v<.30f?0xf04735:v<.71f?0xffdf88:v<.94f?0xef5231:0xad2739;
            if(j>25-4*v*v)c=0xbb3240;
            if(j>29)c=0x542840;
            float shade=clamp(.24f*u+.16f*v*v+.23f*j/32.f);
            s.dot(x+i,y+j,blend(blend(c,0xfff4ca,clamp(-u*.23f-j*.008f)),0x501645,shade));
        }
    }
    s.block(x-6,y+44,13,8,0x673047);
    s.block(x-5,y+45,9,6,0xb56134);
    s.block(x-7,y+43,15,3,0xffbe5b);
    s.block(x-4,y+46,2,4,0xed994a);
}
}
void Balloon::draw(Screen s,uint32_t now)const{
    bool done=stage==Result;
    float t=now*.001f, f=done?clamp((now-start)/1850.f):0;
    float rise=f*f*(3-2*f);
    int drift=int(rise*104);
    for(int y=0;y<240;y++){
        float h=clamp((y-drift*.55f)/186.f);
        s.block(0,y,135,1,h<.6f?blend(0x112650,0x679bc7,h/.6f):blend(0x679bc7,0xffc592,(h-.6f)*2.5f));
    }
    s.oval(109,117+drift,26,26,0xffba76,.19f);
    s.oval(109,117+drift,13,13,0xffe3a0);
    cloud(s,18+6*sinf(t*.3f),100+drift,.85f);
    cloud(s,118,136+drift,.92f);
    if(done)cloud(s,12,-14+drift,.65f);
    cloud(s,105,-22+drift,.55f);
    for(int x=0;x<135;x++){
        int a=146+drift+11*sinf(x*.067f)+5*sinf(x*.16f);
        s.block(x,a,1,64,0x89698c);
        int b=161+drift-9*cosf(x*.051f);
        s.block(x,b,1,45,0x365579);
        int c=177+drift+5*sinf(x*.041f);
        s.block(x,c,1,30,0x32877a);
        s.block(x,186+drift-int(4*sinf(x*.036f)),1,30,0x174c56);
    }
    for(int x=1;x<135;x+=9){
        int h=8+noise(x)%24;
        for(int i=0;i<h;i++)s.block(x-i/5,189+drift-h+i,1+2*(i/5),1,0x164455);
    }
    if(!done)targetTree(s,stage==Top,t);
    else {
        lift(s,67+int(2*sinf(t)),129-int(37*rise+2*sinf(2*t)),true,t);
        for(int i=0;i<=44;i++){
            int y=179+int(100*rise)-5*i;
            if(y>=73 && y<=187)s.block(8,y,i%5?4:10,1,ivory);
        }
    }
    char buf[30];
    if(done)snprintf(buf,sizeof buf,"%.1fM",height*rise);
    else if(!fresh(now))snprintf(buf,sizeof buf,"--.-");
    else snprintf(buf,sizeof buf,"%+.1f",pitch);
    int scale=strlen(buf)>7?2:strlen(buf)>5?3:4;
    label(s,30,buf,scale,ivory,done?67:61);
    if(!done){
        int x=61+int(strlen(buf))*3*scale+4;
        s.oval(x,33,4,4,ivory);s.oval(x,33,2,2,0x263e68);
    }
    s.block(0,196,135,44,0x102641);
    if(stage==Base)strcpy(buf,"HAND 1.30 M");
    else if(stage==Top)snprintf(buf,sizeof buf,"1.70 M   DIST %.1f M",distance);
    else snprintf(buf,sizeof buf,"DIST %.1f M",distance);
    label(s,203,buf,1,ivory);
    const char* hints[]={"WAIT FOR IMU","AIM LOWER","AIM HIGHER","A MEASURE"};
    Status st=status(now);
    label(s,221,done?"A AGAIN":hints[st],1,done || st==Ready?0x7df5d2:gold);
}
}
