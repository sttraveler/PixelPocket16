#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
namespace firefly {
// YIN normalized difference, decimated from 16 kHz to 8 kHz.
struct Pitch {
    float wave[1024],d[167];
    float detect(const int16_t *pcm){
        float sum=0,sq=0;
        for(int i=0;i<1024;i++){
            float x=.5f*(pcm[2*i]+pcm[2*i+1]);
            wave[i]=x;sum+=x;sq+=x*x;
        }
        if(sq-sum*sum/1024<1024*22*22)return 0;
        float total=0;d[0]=1;
        for(int k=1;k<=166;k++){
            float v=0;
            for(int j=0;j<850;j++){
                float delta=wave[j]-wave[j+k];v+=delta*delta;
            }
            total+=v;d[k]=total>0?v*k/total:1;
        }
        for(int i=8;i<165;i++){
            if(d[i]>.18f || d[i]>d[i-1] || d[i]>d[i+1])continue;
            int k=i;
            // A strong overtone can mask the open string fundamental.
            for(int n=2;n<=3 && n*i+2<165;n++){
                int j=n*i;
                for(int a=n*i-2;a<=n*i+2;a++)if(d[a]<d[j])j=a;
                if(d[j]+.015f<.35f*d[k])k=j;
            }
            // Refine with the unnormalized local difference to avoid lag bias.
            float v[3]={};
            for(int a=0;a<3;a++)for(int j=0;j<850;j++){
                float diff=wave[j]-wave[j+k+a-1];v[a]+=diff*diff;
            }
            float den=v[0]+v[2]-2*v[1];
            float offset=den>0?.5f*(v[0]-v[2])/den:0;
            return 8000.f/(k+fmaxf(-.5f,fminf(.5f,offset)));
        }
        return 0;
    }
};
inline float midi(float hz){return 69+12*log2f(hz/440.f);}

// Round both readings to the display resolution before subtracting, so the
// reference and signed difference always add up to the number on screen.
struct Reading {
    int key,measured,standard;
    explicit Reading(float hz):key(lroundf(midi(hz))),measured(lroundf(10*hz)),
        standard(lroundf(4400.f*exp2f((key-69)/12.f))){}
    // The 21 ticks span the nearest semitone, centred on the unrounded reference.
    float dialX(float hz)const{
        float cents=100.f*(midi(hz)-key);
        return 67.f+1.1f*fmaxf(-50.f,fminf(50.f,cents));
    }
    static void number(char* buf,size_t n,int tenths){
        if(tenths%10)snprintf(buf,n,"%d.%d",tenths/10,tenths%10);
        else snprintf(buf,n,"%d",tenths/10);
    }
    void frequency(char* buf,size_t n)const{
        snprintf(buf,n,"%d.%d Hz",measured/10,measured%10);
    }
    void comparison(char* buf,size_t n)const{
        char ref[12],diff[12];
        int delta=measured-standard;
        number(ref,sizeof ref,standard);
        number(diff,sizeof diff,delta<0?-delta:delta);
        snprintf(buf,n,"%s %c %s Hz",ref,delta<0?'-':'+',diff);
    }
};
}
