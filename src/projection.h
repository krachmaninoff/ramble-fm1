#pragma once
/* Project the sampled signal into a small phosphor buffer. A sharp ice
   core and cobalt afterglow accumulate at crossings. Only the emitted image
   is cached; the transport and audio never wait for the display. */
enum { PH=88 };
static POOL uint8_t light[PH*240];
static uint16_t spectrum[256];
static int image_y,limit_y;
static void expose(int cy,int height){
    image_y=cy-height;limit_y=2*height;
    __builtin_memset(light,0,sizeof light);
    if(!spectrum[255])for(int i=0;i<256;i++){
        int glow=i&15,core=i>>4,white=high(0,glow-10);
        int r=low(31,core*2+white*2+glow/6);
        int g=low(63,glow*3+white*3+core*4);
        int b=low(31,glow*3+core*3);
        spectrum[i]=(r<<11)|(g<<5)|b;
    }
}
static inline void lux(int x,int y,int power,int warm){
    if((unsigned)x>=240||(unsigned)y>=(unsigned)limit_y||power<=0)return;
    uint8_t *p=light+y*240+x;int k=*p;
    if(warm)*p=(k&15)|(low(15,(k>>4)+power)<<4);
    else *p=(k&240)|low(15,(k&15)+power);
}
static void develop(void){
    for(int y=high(top-image_y,0);y<low(top+H-image_y,limit_y);y++){
        const uint8_t *s=light+240*y;uint16_t *d=pixels+240*(image_y+y-top);
        for(int x=0;x<240;x++)if(s[x])d[x]=spectrum[s[x]];
    }
}
static void beam(int x0,int y0,int x1,int y1,int intensity,int warm){
    int n=high(mag(x1-x0),mag(y1-y0));
    if(!n){lux(x0,y0,intensity,warm);return;}
    int dx=(x1-x0)*256/n,dy=(y1-y0)*256/n;
    int x=x0*256,y=y0*256,hor=mag(dx)>=mag(dy);
    for(int j=0;j<n;j++,x+=dx,y+=dy){
        int u=x>>8,v=y>>8,frac=hor?(y&255):(x&255);
        int q=(intensity*frac+128)>>8;
        lux(u,v,intensity-q,warm);lux(u+!hor,v+hor,q,warm);
        if(intensity>9){lux(u-!hor,v-hor,1,warm);lux(u+!hor*2,v+hor*2,1,warm);}
    }
}
#include "signature.h"
enum { STARTUP_MS=7400, HANDOFF_MS=6680 };
static int ease256(int t,int span){
    int u=bound(t*256/span,0,256);
    return (u*u*(768-2*u))>>16;
}
#include "silk.h"
#include "imprint.h"
static void boot(int t){
    if(ui.reduce)t=6000;
    int close=ease256(t-HANDOFF_MS,STARTUP_MS-HANDOFF_MS);
    if(t>=HANDOFF_MS){
        /* Reveal the live controls from both edges, meeting on VOICE's trace. */
        int y=110*close>>8;
        box(0,y,240,240-y-(130*close>>8),BLACK);
    }
    imprint_intro(t,close);
    if(t>WRITE_OUT&&t<HANDOFF_MS){
        const char *caption="TEXT TO SPEECH";
        int n=bound((t-WRITE_OUT)/63,0,14),fade=16-(ease256(t-6340,340)>>4);
        for(int j=0;j<n;j++)glyph(52+10*j,147,0,caption[j],color(0,FIRE,fade));
        if(n<14)box(52+10*n,157,6,2,PAPER);
        int strength=low(fade,ease256(t-5260,650)>>4);
        mid(120,207,0,"FM-1   /   " VERSION,color(0,ASH,strength));
    }
}

static int deflect(int v,int range){return v*range/(mag(v)+18);}
static void mixer_traces(void){
    if(!traces||top>=128)return;
    if(!top){
        expose(90,36);
        for(int lane=0;lane<5;lane++){
            int cx=28+lane*46;
            const Filament *f=film+lane;
            if(!f->weight)continue;
            int radius=ui.reduce?0:opening(f->weight)*10/128;
            int px[2]={cx,cx},smooth=0;
            for(int j=0;j<=68;j++){
                int n=j*(TRACE_N-1)/68,y=70-j,twist=11*j-f->roll+lane*37;
                int focus=deflect(3*f->front[n]+f->wake[n],ui.reduce?17:10);
                smooth=(smooth+focus)/2;
                int spread=(radius*(640+(sinq(j*256/68)*3>>3))>>10);
                int offset=spread*sinq(twist)>>10;
                if(!ui.reduce&&j%6==0&&mag(offset)>3)
                    beam(cx+smooth-offset,y,cx+smooth+offset,y,2,0);
                for(int k=0;k<(ui.reduce?1:2);k++){
                    int x=cx+smooth+(k?offset:-offset),depth=(k?-1:1)*sinq(twist+128);
                    if(j)beam(px[k],y+1,x,y,ui.reduce?12:10+(depth>>8),ui.track==lane&&(!radius||depth>0));
                    px[k]=x;
                }
            }
        }
    }
    develop_wave(1);
}
static void strands(int lane,int x0,int span,int cy,int r,int compact){
    if(!traces||cy+r<=top||cy-r>=top+H)return;
    if(!top||cy-r>=top){
        expose(cy,r);
        weave(lane,x0,span,r,compact);
    }
    develop_wave(1);
}
static void stratum(int cy,int r){
    int compact=r<=12;
    strands(0,compact?113:8,compact?118:223,cy,r,compact);
}

/* Full-screen MASTER projection. Each pass intersects one LCD strip, so
   the host and the panel use the same phosphor budget. Nothing continues
   to rotate when the audio clock stops. */
static void project_line(int x0,int y0,int x1,int y1,int strength,int warm){
    if(high(y0,y1)<image_y-2||low(y0,y1)>image_y+limit_y+1)return;
    beam(x0,y0-image_y,x1,y1-image_y,strength,warm);
}
/* Delay-coordinate surface. Each spoke samples the actual PCM. No random
   animation or wall-clock input: hold the sample clock and the mesh holds. */
static void phase_shell(int cy,int rx,int ry,int drive){
    /* A fixed radius reference remains visible through rests. All moving
       spokes converge onto it, instead of switching plots at silence. */
    if(!drive){
        int px=190,py=cy;
        for(int j=1;j<=128;j++){
            int x=120+((sinq(j*4+128)*70+512)>>10),y=cy+((sinq(j*4)*70+512)>>10);
            project_line(px,py,x,y,6,0);px=x;py=y;
        }
        return;
    }
    const scope_row *w=scope->row;
    int steps=ui.reduce?4:16;
    int turntable=ui.reduce?0:(int)((scope->serial*3)&511);
    int oldx[65],oldy[65];
    for(int k=0;k<steps;k++){
        int angle=k*192/steps-96;
        int px=0,py=0;
        const scope_row *row=w+k;
        for(int j=0;j<=64;j++){
            int phi=j*8;
            int q=(j*2)&127,r=(q+11)&127;
            int sample=0,side=0;
            for(int t=-2;t<=2;t++){
                int m=(q+t)&127;
                sample+=scope->trace[0].left[m]+scope->trace[0].right[m];
                side+=scope->trace[0].left[(r+t)&127]-scope->trace[0].right[m];
            }
            sample/=6;side/=6;
            int energy=low(80,row->low+row->mid+row->high);
            int bend=sinq(phi*3+angle*2+w->mid+turntable)+2*row->wave[(j/2)&31];
            int radius=703+((sinq(2*phi+angle+w->low-turntable)*133)>>10)+energy+sample;
            int x=(sinq(phi+128)*radius)>>10;
            int y=(sinq(phi)*radius)>>10;
            int z=(bend>>2)+side*2;
            int turn=angle/2+13+w->width;
            int y3=(y*sinq(turn+128)-z*sinq(turn))>>10;
            int z3=(y*sinq(turn)+z*sinq(turn+128))>>10;
            int x3=(x*sinq(angle/2+128)-z3*sinq(angle/2))>>10;
            int depth=(x*sinq(angle/2)+z3*sinq(angle/2+128))>>10;
            int lens=1050+(depth>>2);
            int u=sinq(phi+128)*70,t=sinq(phi)*70;
            int dx=120+((u+((((x3*rx*lens)>>10)-u)*drive>>8)+512)>>10);
            int dy=cy+((t+((((y3*ry*lens)>>10)-t)*drive>>8)+512)>>10);
            int v=bound(3+(depth>>8)+energy/30,1,9);
            int power=!k?6+drive/36:((k==8?12:v)*drive+96)>>8;
            if(j&&power)project_line(px,py,dx,dy,power,k%8==0&&drive>92);
            if(k&&drive>105&&j%8==0&&!ui.reduce)project_line(oldx[j],oldy[j],dx,dy,2,0);
            oldx[j]=px=dx;oldy[j]=py=dy;
        }
    }
}
static void scope_page(void){
    int drive=0;
    if(scope)for(int j=0;j<SCOPE_ROWS;j++){
        const scope_row *row=scope->row+j;
        int peak=high(row->positive,-row->negative);
        int power=peak*300/(peak+520);
        drive=high(drive,power*(256-ease256(j,31))>>8);
    }
    for(int band=top;band<top+H;band+=80){
        expose(band+40,40);
        phase_shell(119,103,97,low(256,drive));
        develop();
    }
    box(0,0,240,20,BLACK);box(0,216,240,24,BLACK);
    tag(8,5,"SCOPE",PAPER);txt(65,7,"MASTER",ASH);
    end(RIGHT,7,number(scope?scope->row[0].width:0,1," SIDE"),ASH);
    footer("HOME","BACK","PLAY",audio.run?"STOP":"START");
}
