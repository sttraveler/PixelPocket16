#pragma once
#include <stdint.h>
namespace pocket {
// A hold cancels a pending tap. A double never dispatches the first tap.
struct ActionKey {
    enum Event {None,Single,Double,Hold};
    uint32_t first=0;
    bool pending=false;
    Event poll(uint32_t now,bool down,bool click,bool hold){
        if(hold){pending=false;return Hold;}
        if(click){
            if(pending && now-first<=340){pending=false;return Double;}
            first=now;pending=true;
        }
        if(pending && !down && now-first>340){pending=false;return Single;}
        return None;
    }
};
// A page change is committed on release, never while waiting for a reset.
struct SideKey {
    enum Event {None,Click,Page,Show,Cancel,Confirm,Block};
    enum Phase {Normal,Release,Armed,Drain} phase=Normal;
    uint32_t start=0,shown=0,first=0;
    bool down=false,pending=false;
    Event cancel(){phase=Drain;pending=down=false;return Cancel;}
    Event poll(uint32_t now,bool b,bool other){
        if(phase==Drain){
            if(!b && !other)phase=Normal;
            return Block;
        }
        if(phase==Normal){
            if(b && !down){down=true;start=now;}
            if(!down)return None;
            if(now-start>=3000){
                down=pending=false;
                if(other){phase=Drain;return Block;}
                shown=now;phase=b?Release:Armed;return Show;
            }
            if(b)return None;
            down=false;
            return now-start>=300?Page:Click;
        }
        if(other || now-shown>=12000)return cancel();
        if(phase==Release){
            if(!b)phase=Armed;
            return Block;
        }
        if(pending && now-first>380)return cancel();
        if(b && !down){start=now;down=true;}
        if(down && now-start>=300)return cancel();
        if(!b && down){
            down=false;
            if(pending){phase=Drain;pending=false;return Confirm;}
            first=now;pending=true;
        }
        return Block;
    }
};
}
