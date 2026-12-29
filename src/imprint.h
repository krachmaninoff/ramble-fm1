#pragma once
/* One travelling exposure. The projected R locks to the first position
   of the mask. Each following sound advances the same writing edge. */
enum { R_LOCK=2240, WRITE_IN=1790, WRITE_OUT=4650 };
#include "overdrive.h"

static int writing_edge(int t){
    static const int cut[]={0,34,70,114,150,178,214};
    int frame=bound(t-WRITE_IN,0,WRITE_OUT-WRITE_IN)*onset_at[6]/(WRITE_OUT-WRITE_IN);
    int j=0;while(j<5&&frame>=onset_at[j+1])j++;
    int n=(frame-onset_at[j])*256/(onset_at[j+1]-onset_at[j]);
    return cut[j]*256+(cut[j+1]-cut[j])*n;
}

/* A stack of tilted contours unfolds from a single shaft of light. Its
   vanishing point is the counter of the R, not the center of the LCD. */
static void prism(int t,int band,int pull){
    int open=ease256(t,1030),depth=256-ease256(t-180,1460);
    int cx=120-(89*pull>>8),cy=119-(10*pull>>8);
    int size=64+((256-pull)*(204-(256-open)/2)>>8);
    int count=sizeof initial1/sizeof initial1[0];
    for(int k=11;k>=0;k--){
        int lag=256-ease256(t-26*k,1010);
        int scale=size+((k*depth)>>4)+((lag*lag)>>8);
        int angle=(lag*(k-6))>>3;
        int lift=256-lag,ca=sinq(angle+128),sa=sinq(angle);
        int strength=k?((13-k)*depth>>8):14;
        if(!strength)continue;
        int px=0,py=0;
        for(int i=0;i<=count;i++){
            const uint8_t *p=initial1[i%count];
            int x=p[0]-72,y=p[1]-80;
            int u=cx+(((x*ca-y*sa)*scale)>>18)+(k*depth>>7);
            int v=cy+(((((x*sa+y*ca)*scale)>>10)*lift)>>16)-(k*depth>>8);
            if(i&&high(py,v)>=band-1&&low(py,v)<band+81)beam(px,py-band,u,v-band,strength,!k);
            px=u;py=v;
        }
    }
}

static void initial_ink(int t,int pull){
    int scale=64+((256-pull)*204>>8);
    int cx=120-(89*pull>>8),cy=119-(10*pull>>8);
    int edge=(t-770)*260/690;
    for(int j=0;j<160;j++){
        int y=cy+((j-80)*scale>>8),end=cy+((j-79)*scale>>8);
        if(end<=y||end<=top||y>=top+H)continue;
        for(int i=0;i<4;i+=2){
            int l=initial_fill[j*4+i],r=initial_fill[j*4+i+1];
            int x=cx+((l-72)*scale>>8),limit=cx+((r-72)*scale>>8);
            int front=cx+((edge-72-j/2)*scale>>8),right=low(front,limit);
            if(right<=x)continue;
            int depth=low(16,6+(j>>4)+(pull>>5));
            int slice=t<1360?high(0,20-mag(t-1130)/8):0;
            int slip=slice*((int)(dust(j/6+29)&15)-7)/12;
            int glint=high(0,16-mag(j-(t-1060)/3)/2);
            if(slip)box(x-slip,y,right-x,end-y,STEEL);
            box(x+slip,y,right-x,end-y,color(color(GLASS,FIRE,depth),PAPER,glint));
            int shine=high(x,front-8);
            if(right>shine)box(shine+slip,y,right-shine,end-y,ICE);
        }
    }
}

/* Fold fine contours of the synthesized utterance around the advancing
   slit. Ahead of it the signal is in flight; behind it the ink is final. */
static void caustic(int t,int band,int edge,int pull){
    int lift=ease256(t-1270,980),fade=256-ease256(t-4130,520);
    if(!lift||!fade)return;
    int root=high(13+(edge>>8),48+((256-pull)*135>>8));
    int range=232-root;if(range<=1)return;
    int tilt=256-pull,phase=(t-1270)/4;
    int previous[2][4]={{0}},last=0;
    int steps=low(range,106);
    for(int j=0;j<=steps;j++){
        int x=root+j*range/steps;
        int bin=bound((x-13)*126/213,2,124);
        int pulse=(imprint[bin-2]+4*imprint[bin-1]+6*imprint[bin]+4*imprint[bin+1]+imprint[bin+2])/4;
        int aperture=low(ease256(x-root,31),ease256(235-x,32));
        int amp=(((pulse*lift>>8)*fade>>8)*aperture)>>9;
        int axis=109+(tilt>>5)+((sinq(phase+2*x)*amp)>>12);
        int turn=4*x-phase+(sinq(phase+2*x)>>5);
        for(int k=3;k>=0;k--){
            int angle=turn+k*13,dy=(amp*sinq(angle)*(14-k))>>14;
            if(!k&&j%5==0&&mag(dy)>7)ray_segment(x,axis-dy,x+(sinq(angle+128)>>7),axis+dy,2,0);
            for(int side=0;side<2;side++){
                int y=axis+(side?dy:-dy),z=(side?-1:1)*sinq(angle+128);
                int strength=k?bound(8-2*k+(z>>9),2,7):bound(11+(z>>8),7,15);
                int prior=previous[side][k];
                if(j&&high(prior,y)>=band-1&&low(prior,y)<band+81)
                    beam(last,prior-band,x,y-band,(strength*low(lift,fade))>>8,!k&&z>320);
                previous[side][k]=y;
            }
        }
        last=x;
    }
}

static void wordmark(int t,int edge,int close){
    int ray=13+(edge>>8),glint=bound(t-WRITE_OUT,0,940)*285/940-28;
    for(int y=0;y<40;y++){
        int seam=(38-y)*17/100;
        int row=109+((y-20)*(256-close)>>8);
        for(int x=0;x<214;x++){
            int i=y*214+x,ink=mark[i];if(ink<12)continue;
            int first=x<34+seam;
            int ahead=x-seam-(edge>>8);
            if(!first&&ahead>33)continue;
            int u=13+x,v=row,c=first?FIRE:PAPER;
            if(!first&&ahead>0){
                int flight=ease256(ahead,34),peak=imprint[x*126/213];
                int warp=sinq(x*5+y*3-t/3)*flight>>13;
                v+=(((y-20)*flight*(peak+24))>>12)+warp;
                u+=(flight*(y-19))>>8;
                ink=((ink*(256-flight)+outline[i]*flight)>>8)*(256-flight)>>8;
                c=color(ICE,GLASS,flight>>4);
                if(outline[i]>115&&flight>20){
                    int trail=(flight*peak)>>9;
                    dot(u+trail,v+trail/3,STEEL);dot(u+2,v-1,GLASS);
                }
            }else if(!first&&ahead>-12&&t<WRITE_OUT)c=color(PAPER,FIRE,12+ahead);
            int shine=high(0,16-mag(x+y/2-glint));
            if(shine)c=color(c,first?PAPER:ICE,shine);
            if(ink>=12)dot(u,v,color(0,c,(ink+1)>>4));
        }
    }
    if(t>=R_LOCK&&t<WRITE_OUT){
        int bin=bound((ray-13)*126/213,0,126);
        int height=20+imprint[bin]/2;
        for(int j=-height;j<=height;j++){
            int x=ray+3-j*17/100,alpha=16-16*mag(j)/height;
            dot(x,109+j,color(0,PAPER,alpha));dot(x+1,109+j,color(0,FIRE,alpha/2));
        }
    }
}

static void imprint_intro(int t,int close){
    int pull=ease256(t-1290,R_LOCK-1290),edge=writing_edge(t);
    if(!ui.reduce&&t<5980){
        for(int band=top;band<top+H;band+=80){
            expose(band+40,40);
            discharge(t,edge,pull);
            if(t<R_LOCK)prism(t,band,pull);
            if(t<WRITE_OUT)caustic(t,band,edge,pull);
            clear_ink(t,band);
            develop_wave(0);
        }
    }
    if(t>=770&&t<R_LOCK)initial_ink(t,pull);
    if(t>=R_LOCK)wordmark(t,edge,close);
}
