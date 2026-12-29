#include "Art.h"
namespace pocket {
void Glass::reset(int d,uint32_t now){
    down=d; start=now; pending=0; counter=0; flow=0;
    for(int y=0;y<rows;y++){
        int dy=ab(y-40);
        // A single-grain neck joins two curved bulbs.
        edge[y]=lo(20,int(.8f*dy+.35f)-hi(dy-34,0)/2);
        for(int x=0;x<cols;x++){
            bool inside=ab(x-22)<=edge[y];
            grid[y][x]=!inside?255:((40-y)*d>=19?1+noise(y*97+x)%5:0);
        }
    }
}
void Glass::step(float gx,float gy){
    if(gx*gx+gy*gy<.035f)return;
    int dy=gy>0?1:-1, dx=gx>0?1:-1;
    float ax=fabsf(gx),ay=fabsf(gy);
    // Scan from the bottom toward the top. A particle moves at most one cell
    // per substep; diagonal slips are only possible into unoccupied cells.
    ++flow;
    for(int j=0;j<rows;j++){
        int y=dy>0?rows-1-j:j;
        seed=1664525u*seed+1013904223u;
        int direction=ax<.08f?(seed>>31?1:-1):dx;
        for(int i=-edge[y];i<=edge[y];i++){
            int x=22-i*direction;
            auto &g=grid[y][x]; if(!g)continue;
            if(y==40 && flow%3)continue;
            auto move=[&](int u,int v){
                if(unsigned(y+v)>=rows || grid[y+v][x+u]!=0)return false;
                grid[y+v][x+u]=g;g=0;return true;
            };
            if(ay<ax){
                if(move(dx,0)||move(dx,dy))continue;
                if(ay>.12f)move(0,dy);
                continue;
            }
            int slip=int((noise(x+flow*139u+y*757u)&255u));
            if(ax>.09f && slip*ay<ax*210 && move(dx,dy))continue;
            if(move(0,dy)||move(direction,dy)||move(-direction,dy))continue;
            if(ax>.27f)move(dx,0);
        }
    }
}
static void readout(Screen s,uint32_t tenths,int orientation){
    // Local coordinates always read upright at the lower physical edge.
    auto plot=[&](float x,float y,float X,float Y,float w){
        Color ink=0xffeac0;
        switch(orientation){
            case 1:s.line(119+y,119-x,119+Y,119-X,w,ink);break;
            case 2:s.line(67-x,26.5f-y*.54f,67-X,26.5f-Y*.54f,w*.78f,ink);break;
            case 3:s.line(15-y,119+x,15-Y,119+X,w,ink);break;
            default:s.line(67+x,224+y,67+X,224+Y,w,ink);
        }
    };
    constexpr uint8_t segments[]={63,6,91,79,102,109,125,7,127,111};
    uint8_t digit[10]; int n=0;
    do{digit[n++]=tenths%10;tenths/=10;}while(tenths || n<2);
    float scale=n<8?1:7.f/n;
    float x=(3-8*n)*scale;
    for(int j=n-1;j>=0;j--,x+=16*scale){
        if(j==0){plot(x-1,8,x-1,8,3.3f); x+=6*scale;}
        int mask=segments[digit[j]];
        auto seg=[&](int b,int u,int v,int U,int V){
            if(mask&(1<<b))plot(x+u*scale,v,x+U*scale,V,2.25f*scale);
        };
        seg(0,1,-9,9,-9);seg(1,10,-8,10,-1);seg(2,10,1,10,8);
        seg(3,1,9,9,9);seg(4,0,1,0,8);seg(5,0,-8,0,-1);seg(6,1,0,9,0);
    }
}
void Glass::draw(Screen s,uint32_t now,unsigned dt,float gx,float gy,bool tap){
    if(!down || tap)reset(gy<-.2f?-1:1,now);
    float ax=fabsf(gx),ay=fabsf(gy);
    if(ax>ay+.12f && ax>.28f)orientation=gx>0?1:3;
    if(ay>ax+.12f && ay>.28f)orientation=gy>0?0:2;
    if(gy*down<-.52f && ay>ax){
        pending+=lo(60,dt);
        if(pending>=150){down=-down; start=now; pending=0;}
    }else pending=0;
    counter+=lo(100,dt);
    while(counter>=10){step(gx,gy);counter-=10;}
    for(int y=0;y<240;y++){
        float lum=1-squareF((y-120)/128.f);
        s.block(0,y,135,1,blend(0x060b17,0x102634,lum));
    }
    for(int j=0;j<rows;j++){
        int w=2*edge[j]+4,y=39+2*j;
        for(int i=-w;i<=w;i++){
            float u=float(i)/w;
            Color c=blend(0x132d3b,0x356073,u*u);
            if(i==-w || i==w)c=0x9cbccc;
            if(i==-w+1 || i==w-1)c=0x54798d;
            s.block(67+i,y,1,2,c);
        }
        constexpr Color sands[]={0,0xee922d,0xffba42,0xf8a52d,0xffcc62,0xffdd85};
        for(int i=22-edge[j];i<=22+edge[j];i++){
            auto g=grid[j][i];
            if(g)s.block(66+2*(i-22),y,2,2,sands[g]);
        }
        if(edge[j]>6 && (j<24 || (j>49 && j<74)))
            s.line(72-w,y,72-w,y+1,1.6f,0xe8ffff,.62f);
    }
    for(int sign=-1;sign<=1;sign+=2){
        int y=sign==1?202:37;
        for(int x=-49;x<=49;x++){
            Color c=blend(0x754423,0xffdb8c,clamp(.55f-.009f*x+.2f*cosf(x*.16f)));
            s.block(67+x,y-3,1,7,c);s.dot(67+x,y-3,0xffdea1);
            s.dot(67+x,y+3,0x8f562c);
        }
        s.block(63,119+sign*2,9,2,0xddad62);
    }
    readout(s,(now-start)/100,orientation);
}
}
