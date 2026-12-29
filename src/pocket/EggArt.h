#pragma once
#include "EggMotion.h"

namespace arcade { namespace spoon {
// Orthographic projection of the bowl plane around the handle. The angular
// motion is enlarged on a 135-pixel screen. Gravity uses the original tilt.
struct View {
    float x,y,nx,ny,zz,xx,xy,yx,yy;
    explicit View(Tilt a){
        float k=7.2f/sqrtf(1.f+70.f*(a.x*a.x+a.y*a.y));
        nx=k*a.x;ny=k*a.y;
        zz=sqrtf(1.f-nx*nx-ny*ny);
        float m=1.f/(1.f+zz);
        // Small wrist rotation about the foot of the handle.
        float sinYaw=nx*.165f,cosYaw=sqrtf(1-sinYaw*sinYaw);
        xx=cosYaw*(1-m*nx*nx)+sinYaw*m*nx*ny;
        xy=-sinYaw*(1-m*ny*ny)-cosYaw*m*nx*ny;
        yx=sinYaw*(1-m*nx*nx)-cosYaw*m*nx*ny;
        yy=cosYaw*(1-m*ny*ny)-sinYaw*m*nx*ny;
        x=67+nx*13.f;
        y=112+ny*17.f-6.f*a.bump;
    }
    float px(float u,float v)const{return x+xx*u+xy*v;}
    float py(float u,float v)const{return y+yx*u+yy*v;}
};

inline void table(Screen s){
    // Thin alternating walnut strips with the grain cut at slightly different angles.
    static uint16_t wood[64];
    if(!wood[0])for(int j=0;j<64;j++)wood[j]=pack(blend(0x4a201b,0xb9663b,j/63.f));
    for(int y=19;y<240;y++){
        int fade=ab(y-120)/7;
        int warp=int(2*sinf(y*.033f)+sinf(y*.081f));
        for(int x=0;x<135;x++){
            int plank=(x+6)/29,u=(x+6)%29;
            int p=27+u/6+(plank*11%13)-fade+(int(noise(17*x+warp+y/20)%10)-4);
            p+=u==0?-16:u==1?10:0;
            s.data[135*y+x]=wood[hi(0,lo(63,p))];
        }
    }
    // Two corners of a folded coffee cloth.
    for(int j=0;j<39;j++){
        for(int i=0;i<39-j;i++){
            int level=((i/8)&1)+((j/8)&1);
            Color c=level==0?0xb44231:level==1?0xe98864:0xffdfaa;
            if(i+j==38)c=0x661e16;
            if(i+j==35)c=0xffe7be;
            s.dot(i,j+19,c);s.dot(134-i,239-j,c);
        }
    }
}

inline void drawHandle(Screen s,const View& b){
    float x=b.px(0,41),y=b.py(0,41);
    float bottom=65-19*b.nx+9*b.ny;
    float thin=1-.45f*b.nx*b.nx;
    auto stripe=[&](float offset,float width,Color col){
        float u=offset*thin;
        s.line(x+u,y,bottom+u,252,width*thin,col);
    };
    s.line(x+7,y+10,bottom+7,253,27*thin,0x280d0b,.5f);
    stripe(0,22,0x282936); stripe(0,20,0xe2eaf1);
    stripe(1,17,0x53637a); stripe(1,14,0x94aabd);
    stripe(2,10,0x354453); stripe(1,7,0x677e8c);
    stripe(-4+6*b.nx,3.7f,0xd0e1e8);stripe(-5+6*b.nx,1.3f,0xfff5df);
    stripe(8,1.65f,0xffdeb0);
}

// A strip of window light, a dark reflected horizon, and the warm table.
// Index with a warped reflection coordinate, so the glints sweep over the
// concave surface rather than sticking to the pixels as the spoon turns.
inline Color steel(float p){
    static Color ramp[256];
    if(!ramp[255]){
        const Color stop[]={0x283345,0x617489,0xb1c7d8,0xf8fcfa,0x91aabb,
             0x3e5067,0x243347,0x758ba1,0xd9e7ea,0xfff7de,0xb99779,0x4c4250,0x74889a};
        const int idx[]={0,37,54,64,74,96,101,110,155,182,195,217,255};
        for(int i=0;i<12;i++)for(int j=idx[i];j<=idx[i+1];j++)
            ramp[j]=blend(stop[i],stop[i+1],float(j-idx[i])/(idx[i+1]-idx[i]));
    }
    return ramp[hi(0,lo(int(p),255))];
}

inline void metal(Screen s,const View& b,float risk){
    constexpr float rx=51,ry=65;
    float sx=7-14*b.nx,sy=10-13*b.ny;
    // Cast shadow and handle contact.
    for(int j=3;j>=0;--j)s.oval(b.x+sx,b.y+sy,rx+j*2-17*b.nx*b.nx,
                                      ry+j*2-21*b.ny*b.ny,0x240c0c,.16f);
    drawHandle(s,b);
    float inv=1.f/b.zz;
    float du=b.yy*inv/rx,dv=-b.yx*inv/ry;
    float su=-b.xy*inv/rx,sv=b.xx*inv/ry;
    // Inverse project each scanline. Offset the bottom relative to the rim
    // to show the bowl's depth and the rolled edge on the raised side.
    float lightX=34*b.nx,lightY=49*b.ny;
    for(int j=hi(19,int(b.y-70));j<lo(240,int(b.y+71));j++){
        int start=hi(0,int(b.x-54)),end=lo(135,int(b.x+55));
        float u=(start-b.x)*du+(j-b.y)*su,v=(start-b.x)*dv+(j-b.y)*sv;
        for(int i=start;i<end;i++,u+=du,v+=dv){
            float q=u*u+v*v;
            float d=u*b.nx+v*b.ny;
            if(q>1.026f){
                // A glimpse of the underside on the side closer to the eye.
                if(d<0 && q<1.f-.26f*d)
                    s.dot(i,j,blend(0x182230,0x809097,1+(q-1)*5.f/d),
                          clamp((1.f-.26f*d-q)*23.f));
                continue;
            }
            float facing=-.62f*u-.78f*v;
            Color c;
            if(q>.801f){
                float shine=clamp(.5f+.5f*facing+.38f*d);
                Color lip=blend(0x76848e,0xfffdf0,shine);
                // Blend bevel transitions over roughly one device pixel so
                // narrow silver bands don't flicker when the ellipse rotates.
                Color outer=blend(lip,0xffffff,.46f);
                Color bevel=blend(0x53657b,0xe2d5bd,1-shine);
                Color inner=blend(0x233645,0x8299a8,1-shine);
                c=blend(inner,0xebf4f6,(q-.842f)*26);
                c=blend(c,bevel,(q-.875f)*26);
                c=blend(c,outer,(q-.91f)*24);
                c=blend(c,0xff7738,risk*clamp((q-.842f)*10.f));
                c=blend(c,0x242938,(q-.957f)*22);
            }else{
                float depth=.8f-q;
                float a=u+.50f*b.nx*depth,h=v+.43f*b.ny*depth;
                float r=a*a+h*h;
                float refl=121+lightY+lightX+91*h+38*a+42*a*a-29*h*h;
                c=steel(refl);
                float arcs=clamp((r-.36f)*2.3f);
                c=blend(c,steel(105+132*a-58*h+lightX*2),.64f*arcs);
                c=blend(c,0xd5e2e9,.22f*(1-arcs));
                float glint=clamp(1.f-fabsf(a+.69f-.46f*h*h+.12f*b.nx)*21);
                if(glint>0)c=blend(c,0xfffcf4,glint*clamp(.85f-h*h*3));
                if(q>.70f)c=blend(c,0x18283a,(q-.70f)*5.f);
            }
            s.dot(i,j,c,clamp((1.025f-q)*23.f));
        }
    }
}
}}