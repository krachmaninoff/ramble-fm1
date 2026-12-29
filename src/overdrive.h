#pragma once
/* All effects use the same LCD strip as the scope. No frame history: a
   skipped refresh lands directly at the correct point in the exposure. */
static void ray_segment(int x,int y,int u,int v,int power,int white){
    if(power<=0||high(y,v)<image_y-1||low(y,v)>image_y+limit_y||
       high(x,u)<0||low(x,u)>239)return;
    beam(x,y-image_y,u,v-image_y,power,white);
}

/* A narrow anamorphic flare, with the brightest part behind the emitter.
   Keep the brightest white confined to a few pixels. */
static void flare(int cx,int cy,int energy){
    if(energy<=0||cy+16<image_y||cy-16>=image_y+limit_y)return;
    for(int x=0;x<240;x++){
        int d=mag(x-cx),p=energy*8/(d+8);
        lux(x,cy-image_y,p,1);
        for(int n=1;n<=3;n++){
            int y=cy-image_y;
            lux(x,y+n,p>>n,0);lux(x,y-n,p>>n,0);
        }
    }
    for(int y=-15;y<=15;y++)lux(cx+y/4,cy-image_y+y,energy*2/(mag(y)+3),1);
}

/* Twisted, corrugated wavefront. Each strand has a different depth and
   folds with the spectral peak encountered at its polar coordinate. */
static void corona(int cx,int cy,int radius,int tilt,int phase,int strength,int strands){
    if(strength<=0||radius<2)return;
    for(int k=0;k<strands;k++){
        int lag=k*12,px=0,py=0;
        for(int j=0;j<=96;j++){
            int a=j*512/96,p=a+phase+lag;
            int pressure=imprint[((a+phase)&511)*126/512];
            int ripple=(sinq(3*p+phase)*54+sinq(5*a+lag-phase)*(12+pressure/3))>>10;
            int r=radius*(1024+ripple-19*k)>>10;
            int x=r*sinq(a+128)>>10;
            int y=((r*sinq(a)>>10)*tilt>>8)+(sinq(p*2+lag)*radius>>13);
            int u=cx+x+(y>>3),v=cy+y-(x>>3);
            int lit=sinq(a+phase*2+lag),highlight=lit>910;
            int power=(strength*(highlight?14:bound(5+(lit>>8)-k/3,1,8)))>>8;
            if(j)ray_segment(px,py,u,v,power,highlight&&k%3==0);
            px=u;py=v;
        }
    }
}

/* Radial streaks with continuous individual trajectories. During the
   reveal the emission point follows the writing edge from R through E. */
static void eject(int t,int cx,int cy,int strength,int speed,int count){
    if(strength<=0)return;
    for(int j=0;j<count;j++){
        unsigned seed=dust(1759u*j+97u);
        int age=(t*speed+(int)(seed&1023))&1023;
        int angle=(seed>>10)&511;
        int distance=6+(age*age*(int)(100+(seed>>25))>>20);
        int tail=high(2,distance-(distance*(int)(24+((seed>>19)&63))>>8));
        int dx=sinq(angle+128),dy=sinq(angle);
        int power=(strength*(6+(j%8))*(1024-age))>>18;
        int x=cx+((dx*distance)>>10),y=cy+((dy*distance)>>10);
        ray_segment(cx+((dx*tail)>>10),cy+((dy*tail)>>10),x,y,power,!(j%9));
        if(power>1)lux(x,y-image_y,power+3,!(j%4));
    }
}

static void discharge(int t,int edge,int pull){
    if(t<R_LOCK){
        int cx=120-(89*pull>>8),cy=119-(10*pull>>8);
        int launch=ease256(t,790),dive=ease256(t-1170,1010);
        int power=256-dive;
        corona(cx,cy,12+((launch*113+dive*72)>>8),50+((178*launch)>>8),t/3,power,9);
        eject(t+high(0,t-1200),cx,cy,200+(dive>>3),1,100);
        flare(cx,cy,high(0,40-t/14)+high(0,30-mag(t-1250)/9));
    }
    if(t>1460&&t<WRITE_OUT){
        int x=high(13+(edge>>8),48+((256-pull)*135>>8));
        int power=ease256(t-1460,480),crest=imprint[bound((x-13)*126/213,0,126)];
        int pulse=0;
        for(int k=0;k<6;k++){
            int start=WRITE_IN+onset_at[k]*(WRITE_OUT-WRITE_IN)/onset_at[6];
            int age=t-start;if(age<0||age>=560)continue;
            int u=ease256(age,560);
            pulse=high(pulse,256-u);
            corona(x,109,6+u*3/8,240,t/3,((256-u)*power)>>8,5);
        }
        eject(t,x,109,((80+crest*2+pulse/2)*power)>>8,2,68);
        flare(x,109,((19+crest/3+pulse/12)*power)>>8);
    }
    if(t>=4290&&t<6360){
        int impact=ease256(t-4290,360),release=ease256(t-WRITE_OUT,1330);
        int power=impact*(256-release)>>8;
        int radius=10+((impact*64+release*146)>>8);
        int cx=120+((256-impact)*93>>8);
        corona(cx,109,radius,220,t/4,power,12);
        corona(cx,109,radius+19,83,320-t/3,power,5);
        eject(t,cx,109,power,2,152);
        flare(cx,109,high(0,90-mag(t-WRITE_OUT)/4));
    }
}

/* The expanding front goes behind the caption and the word's counters.
   Dim the exposure itself instead of cutting a rectangle out of the ring. */
static void clear_ink(int t,int band){
    if(t<WRITE_OUT||t>=5980)return;
    for(int y=high(band,82);y<low(band+80,170);y++){
        int depth=low(12,high(0,28-mag(y-109)));
        int caption=low(15,high(0,21-mag(y-153)));
        if(!depth&&!caption)continue;
        uint8_t *p=light+240*(y-band);
        for(int x=0;x<240;x++){
            if(!p[x])continue;
            int amount=16-high(depth,low(caption,high(0,86-mag(x-120))));
            p[x]=(((p[x]>>4)*amount)&240)|(((p[x]&15)*amount)>>4);
        }
    }
}
