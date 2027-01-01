#pragma once
/* Fixed signed extrema. Only the inner trace follows the live output. */
typedef struct { uint8_t up,down; } PrintBin;
static POOL PrintBin print_bins[WAVE_W];
static void read_print(const Take *t){
    int scale=(34<<14)/high(16,t->peak),n=t->n;
    for(int x=0;x<WAVE_W;x++){
        int a=x*n/WAVE_W,b=high(a+1,(x+1)*n/WAVE_W),up=0,down=0;
        for(int j=a;j<b;j++){int v=take_pcm(t,j);up=high(up,v);down=high(down,-v);}
        print_bins[x]=(PrintBin){low(136,(up*scale+2048)>>12),low(136,(down*scale+2048)>>12)};
    }
}
static void graticule(int y,int h){
    /* One ruler, five major divisions. The trim rails provide the frame. */
    for(int j=0;j<=16;j++){
        int x=WAVE_X+WAVE_W*j/16;
        box(x,y+h-(j%4?1:3),1,j%4?1:3,j%4?STEEL:ASH);
    }
}
static void scanned_print(const Head *h,int mode,int at,int a,int b,int lo,int hi,int active){
    if(mode!=CLIP&&a>0)box(a,54,b-a+1,81,SHADE);
    if(!top){
        expose(WAVE_MID,39);
        int last[2]={39*256,39*256};
        for(int j=0;j<WAVE_W;j++){
            int x=WAVE_X+j,dist=h->reverse?x-at:at-x;
            int trail=active?high(0,16-(dist<0?-dist*3:dist/2)):0;
            int strength=x<lo||x>=hi?3:low(15,(active?8:11)+trail/2);
            /* Quarter-pixel input times 64 filter weights = 8.8 coordinates. */
            static const uint8_t filter[]={1,6,15,20,15,6,1};
            int up=0,down=0;
            for(int k=0;k<7;k++){
                PrintBin bin=print_bins[bound(j+k-3,0,WAVE_W-1)];
                up+=bin.up*filter[k];down+=bin.down*filter[k];
            }
            int y[2]={39*256-up,39*256+down};
            if(j)for(int k=0;k<2;k++)thread_line(x,last[k],y[k],up+down?strength:3,0);
            last[0]=y[0];last[1]=y[1];
        }
        if(active)weave(ui.track,lo,high(1,hi-lo),39,1);
    }
    develop_wave();
}
/* Every plume below belongs to a real birth event. The solid bracket spans
   the samples in a grain. Fine points outside the bracket are persistence,
   never extra readers. Trails can outlive a short window by at most 180ms. */
static void vapor(int track,const Head *h,int n,int spread){
    static Emission cloud[GRAIN_TRAILS];
    if(!top)for(int j=0;j<GRAIN_TRAILS;j++)cloud[j]=emissions[track][j];
    for(int j=0;j<GRAIN_TRAILS;j++){
        const Emission *e=cloud+j;unsigned age=(unsigned)h->played-e->born;
        if(!e->life||age>=e->life+4410u)continue;
        int progress=(int)age*256/(e->life+4410),u=low(255,(int)age*256/e->life);
        int live=age<e->life,seed=e->seed,dir=seed&1?1:-1;
        int start=source_x(e->start,n),end=source_x(e->start+e->span,n);
        int x=start+(end-start)*u/256;
        int y=dir>0?60:131;
        if(live){
            int weight=4+(sinq(u)*sinq(u)>>17);
            int row=y+(j%4)*dir*3;
            box(start,row,high(2,end-start),1,color(STEEL,ICE,weight));
            box(x,row-1,2,2,ICE);
        }
        if(ui.reduce)continue;
        int length=12+low(32,e->span*WAVE_W/n)+spread/3;
        int drift=(seed&2)?1:-1;
        int strength=live?4+(sinq(u)>>8):high(1,5-(int)(age-e->life)*5/4410);
        /* A short, faint wake per emitted grain rather than a full spray. */
        for(int k=0;k<14;k++){
            unsigned q=dust(seed+741u*k);int delay=q&31;
            if(progress<delay)continue;
            int phase=progress-delay,angle=phase+(int)((q>>6)&127);
            int distance=length+(int)((q>>12)&15)-7;
            int px=x+drift*phase*distance/225+(sinq(2*angle)*phase>>14);
            int py=WAVE_MID-dir*((sinq(phase)*((int)((q>>20)&15)+14)>>10)+3);
            if(px<9||px>230||py<55||py>137)continue;
            int c=color(0,FIRE,strength);
            dot(px,py,c);
        }
    }
}
/* Show each synthesis window as a separate ray expanding out of the
   real source. The crossing follows the 1024-sample overlap envelope. */
static void dilation(const Head *h,const Take *t,int at,int ratio){
    int phase=bound(h->hop>>2,0,256);
    for(int j=0;j<2;j++){
        int origin=source_x((int)(j?h->newer:h->old),t->n);
        int fade=j?phase:256-phase;
        int dir=j?1:-1,span=ratio*3+10;
        int cap=low(16,3+(fade>>4));
        int z=bound(origin,10,229);
        for(int k=0;k<span;k++){
            int x=z+k*dir;if(x<=8||x>=232)break;
            int y=j?60:131;
            int index=bound((int)(j?h->newer:h->old)+k*dir*2,0,(int)t->n-1);
            int amp=take_pcm(t,index)*9/high(t->peak,16);
            int c=color(0,ICE,cap*(span-k)/span);
            dot(x,y+amp,c);
            if(!ui.reduce&&k%6==0)dot(x,y+amp+dir,color(0,c,8));
        }
        box(z-1,j?56:132,3,3,color(0,PAPER,cap));
    }
    box(10,144,low(220,at-10),1,FIRE);
}
