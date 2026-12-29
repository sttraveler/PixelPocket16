// Original miniature portraits. Local silhouette fits 64 x 44 units.
// Draw the same animal in the water, on the catch card and in the field guide.
void portrait(int id,float x,float y,float zoom,float t){
    Pen p{x,y,zoom};
    Color c=lakebook::kinds[id].color;
    Color dark=blend(ink,c,.39f),pale=blend(c,milk,.68f);
    float wave=1.6f*sinf(t*3.f);
    auto eye=[&](float u,float v,float a=1.f){
        p.o(u,v,3.2f*a,3.3f*a,milk);p.o(u+.45f*a,v,2.35f*a,2.45f*a,ink);
        p.o(u+1.1f*a,v-1.f*a,.77f*a,.77f*a,0xffffff);
    };
    auto spot=[&](float u,float v,float r){
        p.l(u-r,v,u+r,v,.9f,milk);p.l(u,v-r*1.36f,u,v+r*1.36f,1.2f,milk);
        p.o(u,v,.45f*r,.45f*r,0xffffff);
    };
    auto tail=[&](Color tint,int h){
        p.f(-12,0,-27,-h+wave,-24,1+wave,tint);
        p.f(-12,0,-27,h+wave,-24,-1+wave,tint);
        p.l(-14,0,-25,-h+2+wave,1.1f,blend(tint,milk,.5f));
        p.l(-15,0,-25,h-3+wave,1,blend(tint,ink,.3f));
    };
    auto body=[&](float w,float h,Color main){
        p.o(2,0,w,h,dark);p.o(2,-1,w-.4f,h-.5f,main);
        p.o(3,h*.4f,w*.82f,h*.48f,blend(main,milk,.75f));
        p.o(-1,-h*.67f,w*.47f,1.4f,blend(main,milk,.53f));
    };
    auto mouth=[&](float u,float v){
        p.l(u-2,v-1,u,v,.95f,ink);p.l(u,v,u+2,v-1,.95f,ink);
    };
    switch(id){
    case 0: // broad triangular sunset tail
        p.f(-6,0,-22,-14+wave,-24,12+wave,0xff6643);
        p.f(-8,0,-23,-9+wave,-21,9+wave,honey);
        for(int i=-1;i<=1;i++)p.o(-20,i*6+wave,1.4f,1.4f,0xb53f42);
        p.f(-6,-4,0,-12,8,-4,0xff8150);
        body(14,8,c);p.o(-6,-1,3.2f,3.4f,0xc55236);p.o(-6,-1,1.6f,1.8f,ink);
        eye(10,-2);p.l(1,1,-3,5,2.4f,0xe99041);break;
    case 1: // double fan tail and veil
        for(int i=-1;i<=1;i++){
            p.o(-19,i*6+wave,8-2*ab(i),5,pale);p.l(-11,0,-24,i*9+wave,4,c);
        }
        p.f(-9,-6,-8,-18,5,-10,0xff6644);p.o(3,11,5,5,0xff6854);
        body(16,12,c);p.o(-4,-4,6,6,0xff6147);p.o(7,-5,6,5,0xffbe71);
        p.o(-4,3,5,3,0xff8862);eye(13,-3,1.35f);p.o(18,3,2,1,0xcd4839);break;
    case 2:
        tail(0xffba41,10);
        for(int i=-11;i<7;i+=4)p.f(i,-6,i-2,-16+(i+7)*.18f,i+7,-6,0x44aac8);
        body(19,10,c);
        for(int i=-11;i<8;i+=5)p.f(i,-9,i+4,-9,i+3,4,0x226698);
        p.f(4,2,-5,10,-4,3,honey);eye(14,-2);p.l(17,3,21,2,1,ink);break;
    case 3:
        tail(milk,12);p.f(-9,-5,2,-14,8,-6,pale);
        body(21,9,milk);
        p.o(-9,-3,7,6,c);p.o(2,1,4,4,c);p.o(13,-5,7,4,0xff612b);
        p.o(-1,-5,4,2,ink);p.o(-13,3,2,2,ink);p.f(7,1,-2,13,-3,4,0xff9d37);
        eye(17,-1,.86f);p.l(22,2,25,5,1.2f,pale);p.l(25,5,28,4,1,pale);break;
    case 4:
        tail(0xff7545,12);p.f(-17,-3,-12,-16,3,-9,0xff7242);
        p.f(-16,3,-14,12,3,8,0xfb6c48);body(22,9,c);
        for(int j=0;j<2;j++)for(int i=0;i<6;i++)
            p.o(-13+i*4+j*2,-4+j*5,1.7f,1.7f,j?0xf49935:milk);
        p.f(5,-8,4,-16,11,-9,honey);p.f(9,-8,12,-19,15,-7,honey);
        p.f(13,-7,20,-16,18,-5,honey);eye(17,-1);p.l(21,2,26,0,1,ink);
        p.l(22,1,29,-3,1.2f,honey);p.l(21,1,29,3,1.2f,honey);break;
    case 5:
        p.o(0,12,22,5,0x388d69);p.f(0,12,21,10,22,16,ink);
        for(int d=-1;d<=1;d+=2){
            p.o(12*d,7,6,5,0x7bb444);p.o(8*d,-7,6,6,c);eye(8*d,-8,1.23f);
        }
        p.o(0,1,14,10,c);p.o(0,6,10,6,0xffedab);mouth(0,1);
        for(int d=-1;d<=1;d+=2){
            p.o(9*d,0,2,1.2f,0xff9576);p.l(6*d,5,8*d,12,3,c);
            p.o(8*d,12,3,1.4f,pale);
        }break;
    case 6:
        for(int i=-23;i<=17;i++){
            float v=4*sinf(i*.11f+t*2);float r=3.3f+.07f*(i+23);
            p.o(i,v,r*.60f,r,i<12 && ((i+24)%8)<3?0x583d33:c);
            p.o(i,v+r*.70f,1.5f,1,pale);
        }
        p.o(18,4*sinf(1.9f+t*2),6,5,c);eye(19,4*sinf(1.9f+t*2)-1,.81f);
        for(int i=0;i<3;i++)p.l(22,4*sinf(1.9f+t*2)+1,28,3*i+wave,1,pale);
        break;
    case 7:
        p.o(17,-1,8,6,c);eye(20,-2,.82f);p.f(-14,1,-24,4,-13,5,c);
        for(int d=-1;d<=1;d+=2)p.l(8*d,3,14*d,11+wave,5,0x3a9d7f);
        p.o(-2,0,16,11,0x22584e);p.o(-2,0,14,10,0x53ba8c);
        for(int i=-1;i<=1;i++)p.o(i*8-2,i?0:-3,4,5,0x226a63);
        p.l(-18,3,14,3,4,0xe5cc7f);p.l(-16,2,12,2,1.3f,milk);break;
    case 8:
        tail(c,9);p.f(-16,-3,-10,-12,0,-6,0x247591);
        body(20,7,c);p.f(11,-6,30,0,14,5,pale);
        for(int i=-13;i<10;i+=4)p.l(i,1,i+4,-5,1.6f,0x206687);
        p.l(11,0,26,1,1.2f,0x164260);eye(16,-3,.84f);
        p.l(13,-6,19,-5,1.2f,ink);p.f(-7,3,-13,11,2,5,honey);break;
    case 9:
        p.l(0,3,-9,14,2,c);p.l(-9,14,-20,15+wave,1.2f,pale);
        for(int d=-1;d<=1;d+=2){
            p.f(0,-10,30*d,-13+wave,6*d,10,c);
            p.f(7*d,5,29*d,-13+wave,15*d,3,dark);
            p.l(6*d,-4,22*d,-9+wave,1.5f,0xa6f9ff);
        }
        p.o(0,-2,11,12,c);p.o(0,1,9,6,pale);
        for(int d=-1;d<=1;d+=2)eye(6*d,-5,.8f);
        mouth(0,0);break;
    case 10:
        tail(0xff6179,8);p.f(-2,-5,3,-12,7,-6,c);body(16,7,0x5585c6);
        p.l(-12,2,13,2,3,0xff5562);p.l(-13,-1,10,-1,2,c);
        eye(13,-2,.85f);spot(-6,-2,3.2f);spot(-22,9,1.8f);break;
    case 11:
        for(int i=-3;i<=3;i++){
            float v=i*4+wave;
            p.l(-3,0,-23+ab(i),v,6.8f,i%2?0x9e5ad6:0xe079db);
            p.l(-8,i,-25+ab(i),v,1.55f,i%2?0x7ebdff:pale);
        }
        p.f(-5,0,-12,17,12,2,0xf889c7);p.f(-7,-5,-9,-17,11,-5,0x6e75e0);
        body(16,8,c);eye(13,-2);p.l(6,4,4+wave,15,1.2f,milk);break;
    case 12:
        for(int i=-2;i<=2;i++){
            p.l(3*i,2,4*i,12,2.4f,c);
            p.l(4*i,12,5*i+wave,16-ab(i),2,pale);
        }
        p.f(0,-19,-17,3,17,3,0xcd7da6);p.o(0,0,10,9,c);
        p.f(0,-19,-9,-2,9,-2,c);p.l(-1,-13,-4,-6,2,milk);
        eye(-4,0);eye(4,0);mouth(0,4);break;
    case 13:
        for(int i=-26;i<17;i++){
            float v=7*sinf(.13f*i+1.3f*t);
            p.o(i,v,3,2.8f+.07f*(i+20),dark);p.o(i,v-2,2,1,c);
            if(i%6==0)p.o(i,v+1,1.5f,1.4f,honey);
        }
        p.o(17,7*sinf(2.08f+1.3f*t),8,6,c);eye(20,7*sinf(2.08f+1.3f*t)-1);
        spot(-24,-12,2.7f);break;
    case 14:
        tail(c,13);body(21,12,0x5483d5);
        p.o(9,4,14,6,0xbde8ff);p.o(-4,1,6,4,c);p.l(-4,3,-11,9,4,0x4873b9);
        eye(16,0);mouth(20,4);
        for(int d=-1;d<=1;d+=2){
            p.l(6,-11,6+d*3,-17,1.3f,0x9ee9ff);
            p.o(6+d*5,-18+wave,1.7f,2.8f,0xa7efff);
        }
        spot(-8,-4,2.3f);break;

    case 15:
        for(int i=-2;i<=2;i++){
            p.l(i*4,-1,i*5+wave,10,1.6f,c);p.l(i*5+wave,10,i*5-wave,15-ab(i)*2,1.5f,pale);
        }
        p.o(0,-4,14,11,0x398c9c);p.o(0,-5,13,10,c);
        p.o(-3,-9,5,2,milk);p.o(0,1,15,3,0x5db6be);
        for(int i=-2;i<=2;i++)p.o(i*6,1,2,2,pale);
        eye(-5,-4,.7f);eye(5,-4,.7f);break;
    case 16:
        for(int d=-1;d<=1;d+=2){
            for(int i=0;i<3;i++){
                p.l(9*d,i*3,17*d,i*4+1,2.6f,c);
                p.l(17*d,i*4+1,20*d,i*4+5,1.6f,pale);
            }
            p.l(10*d,1,19*d,-6+wave,4,dark);
            p.o(20*d,-8+wave,6,6,c);
            p.f(15*d,-13+wave,14*d,-6+wave,21*d,-7+wave,ink);
            p.l(5*d,0,6*d,-9,2,c);eye(6*d,-10);
        }
        p.o(0,2,13,8,c);p.o(0,6,8,3,pale);mouth(0,1);break;
    case 17:
        for(int i=-3;i<=3;i++){
            float l=i*7+wave;
            p.l(i*2,0,l,12-ab(i),4.8f,c);
            p.l(l,12-ab(i),l+2,7-ab(i),2.8f,pale);
        }
        p.o(0,-4,14,13,0x9953a9);p.o(0,-6,13,11,c);
        p.o(-5,-13,4,2,pale);eye(-6,-4);eye(6,-4);
        p.o(0,1,3.1f,3.1f,0xff9ac3);p.o(0,1,1.7f,1.7f,ink);break;
    case 18:
        tail(c,11);p.o(-1,1,17,13,dark);
        p.l(0,-9,5,-17,1.5f,c);p.l(5,-17,16,-17,1.4f,c);
        p.l(16,-17,21,-10+wave,1.4f,c);p.o(21,-10+wave,4.1f,4.1f,honey);p.o(21,-10+wave,2.4f,2.4f,milk);
        p.o(12,5,9,8,c);p.o(13,5,7,6,ink);
        for(int i=0;i<3;i++)p.f(8+4*i,1,11+4*i,1,10+4*i,5,milk);
        eye(3,-5,1.22f);p.l(-8,0,-13,4,3,c);break;
    case 19:
        for(int i=-25;i<14;i++){
            float v=-7*sinf(i*.145f+.2f*wave);
            if(i%6==0)p.f(i,v-3,i-4,v-10,i+4,v-4,honey);
            p.o(i,v,3.5f,4.5f,dark);p.o(i,v-1,3.2f,3,c);
            if(i%4==0)p.o(i,v+2,1.6f,1.3f,milk);
        }
        p.f(-21,-3,-31,-13,-28,-2,c);p.f(-21,-3,-31,1,-28,-6,honey);
        p.f(10,-8,2,-18,17,-11,honey);p.f(14,-9,12,-19,20,-8,milk);
        p.o(14,-5,9,8,c);p.o(22,-2,7,4,pale);eye(17,-7);
        p.l(13,-11,20,-9,2,dark);p.l(23,-1,20,7+wave,1,honey);
        p.l(20,7+wave,29,9+wave,1,honey);break;
    case 20:
        for(int i=-2;i<=2;i++){
            float u=7*i+wave;
            p.l(0,14,u,0,2.8f,0x4c9f68);p.l(u,0,u-3,-12+ab(i)*4,3.4f,c);
            p.o(u+2,2,4,2,0x6bc990);p.o(u-4,-10+ab(i)*4,3,5,c);
        }
        p.o(0,14,12,3,0x826858);break;
    case 21:
        p.l(-8,-11,-8,8,16,0x945744);p.l(-7,7,10,8,12,c);
        p.l(-15,-11,1,-11,6,0xffc889);p.l(-15,13,17,13,4,dark);
        for(int i=0;i<3;i++)p.l(-5,-6+i*4,0,-5+i*4,1.5f,milk);
        p.o(-9,5,3,3,ink);p.o(12,6,4,1.5f,pale);break;
    case 22:
        p.o(0,-6,19,10,0xa75b3e);p.l(-14,4,14,4,13,0x994535);
        p.l(-18,-3,18,-3,4,honey);p.l(-18,11,18,11,3,honey);
        for(int d=-1;d<=1;d+=2)p.l(12*d,-12,12*d,10,3,c);
        p.o(0,-1,5,6,honey);p.o(0,-1,2,2.3f,ink);spot(17,-12,4);spot(-19,6,3);break;
    case 23:
        p.o(3,6,13,11,0x507d53);p.o(0,8,10,10,c);p.o(0,9,7,8,0xffe1a3);
        for(int d=-1;d<=1;d+=2){
            p.l(4*d,14,9*d,16,5,c);p.l(7*d,3,14*d,8,5,c);
            p.f(9*d,-10,17*d,-12,11*d,-2,0x32735a);
        }
        p.o(0,-5,14,11,c);eye(-6,-5);eye(6,-5);
        p.o(0,0,6,2.8f,honey);p.l(-5,0,5,0,1,0x824724);
        p.o(0,-14,11,4,0xfdf5c0);p.o(0,-15,8,2,0x44adb8);
        p.o(-3,-15,3,1,milk);break;
    }
}
