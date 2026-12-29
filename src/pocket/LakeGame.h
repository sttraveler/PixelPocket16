void nextPull(uint32_t now){
    auto& a=g.lake;
    a.round++;
    int old=a.limit;
    a.limit=56+int(noise(++g.seed)%40);
    if(ab(a.limit-old)<10)a.limit=56+(a.limit-56+21)%40;
    a.begin=a.limit-(19-a.round);
    a.duration=1230u+noise(++g.seed)%250-37*a.round;
    a.phaseAt(Angling::Ready,now);
}
void cast(uint32_t now){
    auto& a=g.lake;
    g.active=true;g.press=g.release=false;
    a.lift={};
    a.first=a.record=false;a.round=a.rounds=a.limit=0;
    a.id=-1;a.grams=0;
    lakeWeather.update(now,true);
    a.sky=lakeWeather.current;
    a.delay=1600+noise(++g.seed)%2801;
    a.phaseAt(Angling::Wait,now);
}
// Consume an entire menu gesture. The release of a hold can never cast or
// turn a page, and the last pull cannot turn into a menu gesture.
void lakeButton(bool press,bool down,bool held,uint32_t now){
    auto& a=g.lake;
    if(press){a.pending=true;g.pressedAt=now;}
    if(!a.pending)return;
    if(held || uint32_t(now-g.pressedAt)>=300){
        a.pending=false;a.browsing=!a.browsing;a.page=0;
    }else if(!down){
        a.pending=false;
        if(a.browsing){int n=logbook.found();a.page=n?(a.page+1)%n:0;}
        else cast(now);
    }
}
void fishing(uint32_t now){
    using A=Angling;
    auto& a=g.lake;
    auto lose=[&](A::Miss why){
        a.miss=why;a.phaseAt(A::Lost,now);sound(fx::splash);
    };
    uint32_t elapsed=now-a.since;
    uint32_t at=g.press?g.pressedAt-a.since:elapsed;
    switch(a.phase){
    case A::Idle:case A::Landed:case A::Lost:return;
    case A::Wait:
        if(elapsed>=a.delay){
            a.phaseAt(A::Bite,now);sound(fx::bite);
        }else if(a.due(now) && a.delay-elapsed>850){
            if(noise(++g.seed)&1)sound(fx::splash);else sound(fx::crow);
            a.ambient=now+21000+noise(++g.seed)%20000;
        }
        break;
    case A::Bite:
        if(at>1350)lose(A::Missed);
        else if(g.press){
            auto bite=lakebook::draw(g.seed,a.sky.scene);
            a.id=bite.id;a.rounds=bite.rounds;a.grams=bite.grams;
            sound(fx::snap);nextPull(now);
        }
        break;
    case A::Ready:
        if(g.press){lose(A::Early);break;}
        if(elapsed>=460)a.phaseAt(A::Pull,now);
        break;
    case A::Pull:
        if(at>a.lastMs())lose(A::Late);
        else if(g.press){
            if(at<a.firstMs()){lose(A::Early);break;}
            a.stopped=at;a.phaseAt(A::Grade,now);sound(fx::snap);
        }
        break;
    case A::Grade:
        if(elapsed>=520){
            if(a.round==a.rounds){
                auto& e=logbook.row[a.id];
                a.first=e.count==0;a.record=a.grams>e.grams;
                if(e.count<UINT32_MAX)++e.count;
                if(a.record)e.grams=a.grams;
                a.saved=logbook.save();
                if(a.id==23)a.quote=noise(++g.seed)%8;
                a.phaseAt(A::Landed,now);sound(fx::land);
            }else nextPull(now);
        }
        break;
    }
}
void ripple(float x,float y,float r,float alpha){
    for(int i=0;i<32;i++){
        float angle=i*.19635f;
        s.line(x+r*cosf(angle),y+.22f*r*sinf(angle),x+r*cosf(angle+.20f),y+.22f*r*sinf(angle+.20f),1.3f,0xb9faff,alpha);
    }
}
void bobber(float age,bool bite){
    float plunge=bite?clamp(age*4.2f):0;
    float surface=159+1.9f*sinf(anim*4);
    float x=77+3*sinf(anim*2.1f),y=surface-9+29*plunge;
    s.line(38,132,x,y-21,1,milk,.88f);
    ripple(x,surface,14+6*sinf(anim*2),.62f);
    ripple(x,surface,28+4*sinf(anim*2),.34f);
    // Preserve the actual lake and its moving reflections under the float.
    // A fixed dark rectangle is conspicuous on the bright daytime water.
    uint16_t water[36][19];
    int top=int(surface),left=int(x)-9;
    for(int j=0;j<36;j++)memcpy(water[j],s.data+(top+j)*135+left,sizeof water[j]);
    s.line(x,y-20,x,y+16,3.8f,ink);
    s.line(x,y-20,x,y+11,2.1f,milk);
    s.oval(x,y-20,3,3,honey);
    s.oval(x,y,8.6f,12,ink);s.oval(x,y,7.3f,11,0xff3824);
    s.oval(x,y+4,7,6,0xfffcef);s.oval(x-2,y-5,2,3,0xffb07e);
    for(int j=0;j<36;j++)for(int i=0;i<19;i++){
        if(water[j][i]==s.data[(top+j)*135+left+i])continue;
        s.dot(left+i,top+j,unpack(water[j][i]),.54f+.29f*plunge);
    }
    s.oval(x,surface,13,1.4f,0xafffff,.72f);
    if(bite){
        ripple(x,surface,12+40*clamp(age*1.5f),clamp(1-age));
        for(int i=-5;i<=5;i++){
            float t=age*2.2f;
            if(t<1)s.oval(x+i*t*6,surface-90*t*(1-t),1.4f,2,milk,1-t);
        }
    }
}
void lakeFooter(bool guide){
    s.block(0,207,135,33,0x071627);s.block(10,207,115,1,0x30526b);
    label(214,guide?"A  Next":"A  Cast again",milk);
    label(227,guide?"Hold A  Back":"Hold A  Guide",mint);
}
void trophy(bool guide){
    const auto& a=g.lake;
    int id=guide?logbook.page(a.page):a.id;
    char line[36],weight[16];
    const bool odd=id>=lakebook::fishCount;
    const Color tint=odd?honey:mint;
    band(0,240,0x17384c,0x071326);
    if(id<0){
        label(12,"FIELD GUIDE",mint);
        disc(67,87,35,0x245077);
        s.line(63,56,63,73,1.4f,milk);
        s.oval(63,84,8,13,red);s.oval(63,89,8,7,milk);
        ripple(63,92,14,.75f);ripple(63,92,26,.42f);
        label(141,"No catches yet",milk);
        label(162,"Hook your first!",mint);
        label(220,"Hold A  Back",mint);return;
    }
    const auto& e=logbook.row[id];
    const auto& item=lakebook::kinds[id];
    if(guide){
        snprintf(line,sizeof line,"FIELD GUIDE  %02d/%02d",a.page+1,logbook.found());
        label(8,line,mint);
    }else label(8,!a.saved?"NOT SAVED":a.first?(odd?"NEW FIND":"NEW SPECIES"):a.record?"NEW MAX":"LANDED",a.saved?tint:red);
    Color deep=blend(0x102341,item.color,.23f);
    cv->fillRoundRect(5,24,125,114,10,blend(deep,item.color,.52f));
    cv->fillRoundRect(6,25,123,112,9,deep);
    if(odd)label(33,"*  ODDITY  *",honey);
    else {
        snprintf(line,sizeof line,"%s / %s",lakebook::sceneName[id/5],lakebook::sizeName[id%5]);
        label(33,line,tint);
    }
    for(int j=0;j<12;j++){
        float h=48+fmodf(noise(j)%61+anim*(2+j%3),62.f);
        float xx=14+noise(j+100)%107;
        s.oval(xx,h,1+j%2,1+j%2,milk,.19f);
    }
    s.oval(67,107,34,3,0x0c162d,.45f);
    portrait(id,67,77+2*sinf(anim*3),1.57f,anim);
    label(121,item.name,milk);
    if(guide){
        snprintf(line,sizeof line,"Caught  %lu",(unsigned long)e.count);label(148,line,0xb9d4e9);
        lakebook::weight(weight,e.grams);label(164,"MAX WEIGHT",tint);
        label(180,weight,milk,2);
    }else{
        lakebook::weight(weight,a.grams);label(146,weight,milk,2);
        if(id==23){
            static const char* lines[][2]={
                {"A cucumber?","Now we're talking."},{"That was MY bait.","Rude."},
                {"Your other sock?","I know where it is."},{"Shh. The moon","is having a bath."},
                {"I had you hooked","first, actually."},{"You caught me.","Make a wish."},
                {"Keep my pond","off the map, OK?"},{"Tell the boot","I miss it."}};
            label(171,lines[a.quote][0],honey);label(186,lines[a.quote][1],milk);
        }else{
            snprintf(line,sizeof line,"Caught  %lu",(unsigned long)e.count);label(172,line,tint);
            lakebook::weight(weight,e.grams);snprintf(line,sizeof line,"Max  %s",weight);label(187,line,milk);
        }
    }
    lakeFooter(guide);
}
void lakeGame(){
    using A=Angling;
    const auto& a=g.lake;
    float age=(millis()-a.since)*.001f;
    if(a.phase==A::Wait || a.phase==A::Bite){
        bobber(age,a.phase==A::Bite);
        cv->fillRoundRect(8,202,119,29,7,ink);
        if(a.phase==A::Bite){
            cv->fillRoundRect(22,28,91,28,8,ink);
            label(34,"HOOK!",honey,2);
            s.block(27,59,81*clamp(1-age/1.35f),3,honey);
            label(210,"FLICK / A",milk,2);
        }else label(213,"Watch the float");
    }
    if(a.phase>=A::Ready && a.phase<=A::Grade){
        float nearFish=float(a.round)/a.rounds;
        float x=97-22*nearFish+8*sinf(6*anim),y=130+10*nearFish+3*cosf(10*anim);
        s.line(38,132,x+10,y-3,1,milk,.82f);
        ripple(x,y+4,13+nearFish*18,.7f);
        portrait(a.id,x,y,.40f+.52f*nearFish,anim);
        cv->fillRoundRect(5,165,125,71,8,ink);
        char text[24];snprintf(text,sizeof text,"PULL  %d / %d",a.round,a.rounds);
        label(172,text,milk);
        uint32_t elapsed=millis()-a.since;
        auto pos=a.phase==A::Ready?0u:a.phase==A::Grade?a.stopped:elapsed;
        int l=12+111*a.begin/100,r=12+111*a.limit/100;
        int tip=12+int(111*clamp(float(pos)/a.duration));
        bool hit=pos>=a.firstMs() && pos<=a.lastMs();
        s.block(12,191,111,14,0x2b445e);
        s.block(r+1,191,123-r,14,0x692f42);
        s.block(12,195,tip-12,6,0x6abbff);
        s.block(l,188,r-l+1,20,0x249e76);
        s.block(l,188,2,20,mint);s.block(r-1,188,2,20,mint);
        s.block(tip-2,186,5,24,ink);s.block(tip-1,186,3,24,hit?honey:milk);
        label(217,a.phase==A::Ready?"GET READY":a.phase==A::Grade?"GOT IT!":"GREEN   FLICK / A",
              a.phase==A::Grade?honey:mint);
    }
    if(a.phase==A::Lost){
        ripple(78,144,17+clamp(age)*25,clamp(1-age));
        cv->fillRoundRect(5,147,125,53,8,ink);
        label(155,"GOT AWAY",red,2);
        label(181,a.miss==A::Early?"Too early":a.miss==A::Late?"Too late":"Missed the bite",milk);
        lakeFooter(false);
    }
}
void lakeView(lakebook::Climate sky){
    const bool night=sky.scene>=2,wet=sky.scene&1;
    const Color top[]={0x227dc1,0x566e91,0x0c183b,0x0b1531};
    const Color haze[]={0xffedb3,0xcfdde2,0xdd8595,0x786d9a};
    const Color water[]={0x36bfb8,0x668da4,0x466285,0x2f5073};
    const Color horizon[]={0x65a290,0x647c92,0x514569,0x394363};
    int k=sky.scene;
    band(0,112,top[k],haze[k]);
    if(night)stars(anim);
    float moonY=g.active?51:63;
    disc(93,moonY,12,night?0xffeac6:wet?0xe1edf0:0xffee96);
    if(night)s.oval(98,moonY-4,10,10,blend(top[k],haze[k],.45f));
    if(!night || wet)for(int i=0;i<(wet?7:3);i++){
        int y=34+(i*17)%42;
        float x=fmodf(anim*(2+i*.13f)+i*81,204.f)-32;
        Color cloud=wet?blend(top[k],haze[k],.36f+.06f*i):0xfff9e5;
        s.oval(x,y,23,5,cloud);s.oval(x-8,y-3,9,6,cloud);s.oval(x+5,y-5,10,8,cloud);
    }
    hills(86,.3f,horizon[k],112);hills(96,2.3f,blend(horizon[k],0x08253c,.47f),112);
    for(int i=0;i<13;i++)pine(i*12,112,13+noise(i)%24,night?0x122f41:0x215347);
    band(112,240,water[k],night?0x081f34:0x0c4162);
    for(int i=0;i<41;i++){
        float y=115+i*2.9f;
        s.oval(95+sinf(i+anim)*6,y,2+noise(i)%11,1,wet?0xaac2ce:0xffe5a5,.56f-i*.01f);
        s.oval(noise(i+7)%135+2*sinf(anim*1.7f+i),y,3+noise(i)%9,.85f,0xb3e5ff,.37f);
    }
    s.block(33,95,26,17,night?0x482d42:0xb26846);
    tri(29,97,46,82,63,97,ink);tri(40,97,47,90,54,97,0x794053);
    s.block(52,85,4,9,ink);
    if(sky.snow){s.line(29,96,46,82,3,milk);s.line(46,82,63,96,3,milk);}
    for(int i=0;i<2;i++){
        disc(39+13*i,103,2.6f,honey);s.block(37+i*13,100,4,6,milk);
        for(int j=0;j<6;j++)s.oval(39+13*i+2*sinf(j+anim),115+j*3,4,1,honey,.45f-.07f*j);
    }
    if(wet)for(int i=0;i<60;i++){
        int x=noise(i)%135;
        float y=fmodf(noise(i+57)%240+anim*(sky.snow?19+i%14:169+i%40),240);
        if(sky.snow)s.oval(x+4*sinf(anim+i),y,1.2f,1.3f,milk,.84f);
        else s.line(x,y,x-2,y+7,1,milk,.45f);
    }
}
void lake(float dt){
    auto& a=g.lake;
    lakeWeather.update(millis());
    if(a.browsing){trophy(true);return;}
    if(dt)fishing(millis());
    if(a.phase==Angling::Landed){trophy(false);return;}
    auto sky=g.active?a.sky:lakeWeather.current;
    lakeView(sky);
    if(!g.active){portrait(sky.scene*5+1,69,138+2*sinf(anim*3),1.23f,anim);return;}
    s.line(0,220,17,156,4,0xaf5c3b);s.line(17,156,38,132,2,0xe3924a);
    s.line(2,213,6,199,6,0x513524);s.oval(12,193,6,6,ink);s.oval(12,193,3,3,honey);
    s.block(0,0,135,19,ink);
    cv->setTextSize(1);cv->setTextColor(mint);cv->drawString("MOON LAKE",5,5);
    const char* condition=sky.snow?(sky.scene==3?"SNOW NIGHT":"SNOW DAY"):
                          sky.scene==3?"RAIN NIGHT":sky.scene==2?"NIGHT":sky.scene==1?"RAIN DAY":"DAY";
    cv->setTextColor(milk);cv->drawString(condition,130-cv->textWidth(condition),5);
    lakeGame();
}
