#pragma once
/* Two consecutive captures give one oscilloscope sweep plus a block of
   freedom to choose its trigger. Keep the matching and inertia off the ISR. */
typedef struct {
    int8_t front[TRACE_N],wake[TRACE_N];
    unsigned serial;
    int weight,roll;
} Filament;
static Filament film[TRACE_LANES];
/* Sample the CRT guns at opposite offsets. Split only the signal layer,
   leaving text and transport handles in registration. */
static inline int exposure(uint8_t v){return high(v&15,v>>4);}
static void develop_wave(int helix){
    if(ui.reduce){develop();return;}
    for(int y=high(top-image_y,0);y<low(top+H-image_y,limit_y);y++){
        const uint8_t *s=light+240*y;uint16_t *d=pixels+240*(image_y+y-top);
        int up=y?-240:0,down=y+1<limit_y?240:0;
        for(int x=1;x<239;x++){
            if(!(s[x]|s[x+1+up]|s[x-1+down]))continue;
            unsigned base=s[x]?spectrum[s[x]]:d[x];
            int red=exposure(s[x+1+up]),blue=exposure(s[x-1+down]);
            int r=high(base>>11,red*3>>3),b=high(base&31,(blue*3)>>2);
            int g=high((base>>5)&63,(red+blue)>>2);
            /* Deepen the existing fixed raster on bright signal pixels only.
               Use panel coordinates so the three LCD bands stay in phase. */
            unsigned rgb=(r<<11)|(g<<5)|b;
            if(helix&&((image_y+y)&1))rgb-=(rgb>>3)&0x18e3;
            d[x]=rgb;
        }
    }
}
static void register_trace(int lane){
    Filament *f=film+lane;
    if(!traces->serial){*f=(Filament){0};return;}
    unsigned delta=traces->serial-f->serial;if(!delta)return;
    if(!f->serial||delta>14)*f=(Filament){0};
    f->serial=traces->serial;
    int8_t raw[2*TRACE_N];
    __builtin_memcpy(raw,traces->block[1].pcm[lane],TRACE_N);
    __builtin_memcpy(raw+TRACE_N,traces->block[0].pcm[lane],TRACE_N);
    int peak=0;
    for(int j=TRACE_N;j<2*TRACE_N;j++)peak=high(peak,mag(raw[j]));
    int first=TRACE_N,best=0x7fffffff;
    if(peak>2&&f->weight&&!ui.reduce){
        for(int i=TRACE_N;i>=0;i--){
            int cost=(TRACE_N-i)*2;
            for(int j=1;j<TRACE_N;j+=5)cost+=mag(raw[i+j]-f->front[j]);
            if(cost<best){best=cost;first=i;}
        }
    }
    /* Advance by audio samples, never by redraw count. */
    int blend=ui.reduce||!f->weight?256:bound((int)delta*23,40,204);
    for(int j=0;j<TRACE_N;j++){
        int i=first+j;
        int sample=(raw[high(0,i-1)]+2*raw[i]+raw[low(2*TRACE_N-1,i+1)])/4;
        int old=f->front[j];
        f->wake[j]=(f->wake[j]*(256-blend/2)+old*(blend/2))/256;
        f->front[j]=(old*(256-blend)+sample*blend)/256;
    }
    /* A quiet held pad still opens the helix. Let a transient fold back
       over several exposures instead of pumping the diameter each frame. */
    int energy=144*peak/(peak+9);
    int follow=ui.reduce?256:energy>f->weight?blend:high(24,blend/2);
    f->weight=(f->weight*(256-follow)+energy*follow)/256;
    if(f->weight<3&&!peak)*f=(Filament){.serial=traces->serial};
    else if(!ui.reduce)f->roll=(f->roll+(int)(delta&31)*3)&511;
}
/* A fine trace is coverage, not accumulated light. Two filaments passing
   through the same pixel should not become a solid patch of white. */
static inline void hair(int x,int y,int k,int white){
    if((unsigned)x>=240||(unsigned)y>=(unsigned)limit_y||k<1)return;
    uint8_t *p=light+y*240+x;
    if(white)*p=(high(*p>>4,k)<<4)|low(*p&15,3);
    else if(!(*p>>4))*p=high(*p&15,k);
}
/* Catmull-Rom in fixed point: retain the extrema of the sampled trace,
   interpolate its slope rather than flattening every peak separately. */
static int spline(const int8_t *v,int j,int u){
    int a=v[high(0,j-1)],b=v[j],c=v[j+1],d=v[low(TRACE_N-1,j+2)];
    int q=2*a-5*b+4*c-d+((u*(3*(b-c)+d-a))>>8);
    return b*256+((u*(c-a+((u*q)>>8)))>>1);
}
static void thread_line(int x,int a,int b,int strength,int white){
    /* Sample the major axis. Steep consonants should cross a column, not
       fill a stack of full-intensity pixels on one side of the segment. */
    if(mag(b-a)>256){
        int lo=low(a,b),hi=high(a,b),inc=65536/(hi-lo);
        int y=(lo+255)>>8,frac=((y*256-lo)*inc)>>8;
        for(;y*256<hi;y++,frac+=inc){
            int w=b>a?frac:256-frac;
            hair(x-1,y,(strength*(256-w)+128)>>8,white);
            hair(x,y,(strength*w+128)>>8,white);
        }
    }else{
        int frac=b&255;
        hair(x,b>>8,(strength*(256-frac)+128)>>8,white);
        hair(x,(b>>8)+1,(strength*frac+128)>>8,white);
    }
}
/* Two luminous edges around the signed pressure contour. Depth exchanges
   at each crossing; the trailing silk samples older, quieter audio. No
   frame-time phase: paused sound freezes the whole field, including ties. */
static int opening(int weight){return low(128,weight*184/(weight+50));}
static void weave(int lane,int x0,int span,int r,int compact){
    const Filament *f=film+lane;
    if(!f->weight||span<3){
        for(int x=0;x<=span;x++)hair(x0+x,r,1+low(3,low(x,span-x)/9),0);
        return;
    }
    int phase=f->roll,peak=0;
    int form=lane==0?(int)vowel:0;
    int prev[4][2]={{0}},layers=compact?2:4;
    for(int j=0;j<TRACE_N;j++)peak=high(peak,mag(f->front[j]));
    int gain=(r-3)*256/high(26,peak+9);
    int wave=opening(f->weight),pitch=compact?780:947;
    int axis0=0,axis1=0;
    for(int x=0;x<=span;x++){
        int t=x*((TRACE_N-1)*256-1)/span,j=t>>8,u=t&255;
        int a=spline(f->front,j,u)*gain>>8,b=spline(f->wake,j,u)*gain>>8;
        if(ui.reduce){
            int y=bound((r<<8)-a,256,(2*r-2)*256);
            if(x)thread_line(x0+x,prev[0][0],y,14,1);
            prev[0][0]=y;continue;
        }
        int arc=x*256/span, taper=360+(sinq(arc)*664>>10);
        int twist=x*pitch/span-phase+(sinq(arc*2+phase+form/2)>>5);
        /* Gently round the spine across two columns. Short changes in
           pressure remain in the trailing fibres rather than jagging both edges. */
        int signed_mid=(a*3+b)>>3;
        if(!x)axis0=axis1=signed_mid;
        axis0+=(signed_mid-axis0)>>1;axis1+=(axis0-axis1)>>1;
        int axis=(r<<8)-axis1;
        int radius=((r-2)*wave*taper)>>9;
        radius=radius*(compact?125:169)>>8;
        radius=low(radius,((r-2)<<8)-mag(axis-(r<<8)));
        int z=sinq(twist+128);
        for(int k=layers-1;k>=0;k--){
            int center=axis+((a-b)*k>>5);
            int amp=(radius*(20-k*2))/20;
            int angle=twist+k*12+(sinq(arc*3-phase)>>8)*k;
            int dy=amp*sinq(angle)>>10;
            int y[2]={bound(center-dy,256,(2*r-2)*256),bound(center+dy,256,(2*r-2)*256)};
            /* The sparse bridges are on the inside of a turn. Fade them
               near crossings and suppress them over a recorded time axis. */
            if(!compact&&!k&&mag(dy)>5*256&&(x+phase/8)%8==0){
                int lean=z>>8;
                beam(x0+x, y[0]>>8, bound(x0+x+lean,x0,x0+span),y[1]>>8,2,0);
            }
            for(int side=0;side<2;side++){
                int depth=side?-z:z;
                int power=k?bound(8-2*k+(depth>>9),2,7):bound(11+(depth>>8),7,15);
                if(x)thread_line(x0+x,prev[k][side],y[side],power,!k&&depth>320);
                prev[k][side]=y[side];
            }
        }
    }
}
