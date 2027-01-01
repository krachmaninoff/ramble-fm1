#include "core.h"
#include "scope.h"
#include <stdio.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>

/* Compare the projection at the same point in the independent LCD sweep. */
enum { RASTER_PERIOD=2560 };
static void check_idle_scan(void){
    /* Two exposures half a cycle apart have no overlapping peak. Recover
       the plain ink, then track the beam independently of the waveform. */
    enum { START=4*RASTER_PERIOD, FIRST=8, GAP=4, WIDTH=(240-2*FIRST-2*GAP)/3, PITCH=WIDTH+GAP };
    static uint16_t old[240*240],base[240*240],last[240*240];
    init();memcpy(old,draw(START),sizeof old);
    const uint16_t *alternate=draw(START+RASTER_PERIOD/2);
    for(int i=0;i<240*240;i++)base[i]=old[i]<alternate[i]?old[i]:alternate[i];
    unsigned rows=0;int text=0,changes=0,peak=0,total=0;
    memcpy(last,old,sizeof last);
    for(unsigned t=16;t<=RASTER_PERIOD;t+=16){
        const uint16_t *p=draw(START+RASTER_PERIOD+t);
        changes+=memcmp(last+219*240,p+219*240,16*240*sizeof *last)!=0;
        for(int y=219;y<235;y++){
            for(int j=0;j<3;j++){
                int left=y*240+FIRST+j*PITCH;
                assert(p[left]&&p[left]==p[left+WIDTH-1]);
            }
            if(!(t%512)){
                int lift=((p[y*240+8]>>5)&63)-((base[y*240+8]>>5)&63);
                assert((lift>=5)==((unsigned)y%5==t/512%5));
            }
            if(p[y*240+8]!=old[y*240+8])rows|=1u<<(y-219);
        }
        int center=220+(t/512)%5,energy=0,moment=0;
        for(int dy=-1;dy<=2;dy++)for(int k=0;k<3;k++)for(int x=FIRST;x<FIRST+4;x++){
            int i=(center+dy)*240+PITCH*k+x;
            int lift=((p[i]>>5)&63)-((base[i]>>5)&63);
            energy+=lift;moment+=lift*dy;
        }
        assert(energy>=84&&energy<=108);
        int drift=moment*512-(int)(t%512)*energy;
        assert(drift>=-64*energy&&drift<=64*energy);
        int step=0;
        for(int i=0;i<240*240;i++){
            assert(!!old[i]==!!p[i]);
            assert((base[i]>>11)==(p[i]>>11));
            int g=(p[i]>>5)&63,b=p[i]&31;
            assert(g>=((base[i]>>5)&63)&&b>=(base[i]&31));
            if(i/240>=53&&i/240<75)text+=p[i]!=old[i];
            if(i/240>=175&&i/240<189){
                int dg=g-((last[i]>>5)&63),db=b-(last[i]&31);
                step+=(dg<0?-dg:dg)+2*(db<0?-db:db);
            }
        }
        assert(step>0);total+=step;if(step>peak)peak=step;
        memcpy(last,p,sizeof last);
        if(t==RASTER_PERIOD)assert(!memcmp(old,p,sizeof old));
    }
    assert(rows==0xffff&&text&&!audio.run&&!audio.frames&&changes>=155);
    printf("Knob text: peak change %.2fx mean\n",(double)peak*160/total);
    assert(peak*160<2*total);
    printf("Stationary control: %d/160 distinct scan updates\n",changes);
    ui.reduce=1;memcpy(old,draw(16000),sizeof old);
    assert(!memcmp(old,draw(16300),sizeof old));
    puts("Idle LCD: scrolling text, knobs and all key rows, stable geometry and reduced motion");
}
static void check_scope(void){
    enum { START=240*20, AREA=240*(216-20) };
    static uint16_t silence[AREA],still[AREA];
    init();action(SCOPE_VIEW,1);assert(ui.scope);
    memcpy(silence,draw(2000)+START,sizeof silence);
    action(PLAY,1);assert(ui.scope&&audio.run);
    for(int i=0;i<120;i++)render(256);
    memcpy(still,draw(2000)+START,sizeof still);
    assert(memcmp(still,silence,sizeof still));
    /* No further samples: neither a fast display nor a 2 s stall may
       invent sound motion. Compare the entire plotted region. */
    assert(!memcmp(still,draw(2000+2*RASTER_PERIOD)+START,sizeof still));
    for(int i=0;i<86;i++)render(256);
    assert(memcmp(still,draw(2000+2*RASTER_PERIOD)+START,sizeof still));
    action(PANIC,1);for(int i=0;i<260;i++)render(256);
    assert(ui.scope&&!memcmp(silence,draw(2000+3*RASTER_PERIOD)+START,sizeof silence));
    action(HOME,1);assert(!ui.scope);
    puts("PCM projection: frozen audio held, new audio changed, silence decayed to baseline");
}
/* A repeating buffer must keep turning while the sample clock advances,
   freeze on redraw, and release fully to the original hairline at silence. */
static void check_sustain(void){
    enum { START=240*80, HEIGHT=60, AREA=240*HEIGHT };
    static uint16_t rest[AREA],hold[AREA];
    init();memcpy(rest,draw(8100)+START,sizeof rest);
    float strips[LANES]={0};
    int changed=0;
    for(int frame=0;frame<60;frame++){
        for(int n=0;n<4*TRACE_N;n++){
            strips[0]=frame<30?((n%40<20?n%40:39-n%40)-10)*.004f:0;
            trace_sample(strips,0);
        }
        /* Hold raster phase constant so motion must come from the signal. */
        unsigned ms=8100+(2*frame+1)*RASTER_PERIOD;
        const uint16_t *p=draw(ms)+START;
        if(frame>4&&frame<30&&memcmp(p,hold,sizeof hold))changed++;
        memcpy(hold,p,sizeof hold);
        assert(!memcmp(hold,draw(ms+RASTER_PERIOD)+START,sizeof hold));
    }
    assert(changed==25&&!memcmp(hold,rest,sizeof rest));
    puts("Helix: periodic input moved, repeat draw held, silence restored baseline");
}
static void check_audio_art(void){
    init();action(PLAY,1);
    static uint16_t old[240*60];int changed=0;
    for(int f=0;f<30;f++){
        for(int j=0;j<6;j++)render(245);
        unsigned ms=8000+2*f*RASTER_PERIOD;
        uint16_t *p=draw(ms)+240*80;
        if(f&&memcmp(old,p,sizeof old))changed++;
        memcpy(old,p,sizeof old);
        assert(!memcmp(old,draw(ms+RASTER_PERIOD)+240*80,sizeof old));
    }
    assert(changed>=16);
    action(MIX,1);action(ACCEPT,1);action(PLAY,1);action(PLAY,1);
    for(int j=0;j<26;j++)render(256);
    const TraceView *tr=trace_snapshot();assert(tr);int drums=0;
    for(int j=0;j<TRACE_N;j++){assert(!tr->block[0].pcm[0][j]);drums|=tr->block[0].pcm[1][j];}
    assert(drums);printf("VOICE: %d/29 live changes; fixed PCM stable; independent mute passed\n",changed);
    FILE *power=fopen("build/power.rgb","wb");assert(power);init();
    for(int i=1;i<=5;i++){
        ui.power=i;fwrite(draw(8000),2,240*30,power);
    }
    fclose(power);
}
int main(void){
    check_idle_scan();check_scope();check_sustain();check_audio_art();init();
    FILE *video=fopen("build/arrangement.rgb","wb"),*pcm=fopen("build/arrangement.pcm","wb");assert(video&&pcm);
    for(int f=0;f<720;f++){
        if(f==45)action(PLAY,1);
        if(f==104)action(SONG,1);
        if(f==124)action(SELECT,1);
        if(f==148)action(PAUSE_LANE,1);
        if(f==182)action(PAUSE_LANE,1);
        if(f==195)action(OFFSET,4);
        if(f==217)action(TRACK,1);
        if(f==234)action(COPY,1);
        if(f==250)action(LANE_EDIT,1);
        if(f==268)action(DRUM,3);
        if(f==279)action(DRUM,14);
        if(f==293)action(LANE_EDIT,1);
        if(f==307)action(TRACK,1);
        if(f==319){action(SONG,1);action(TRACK,2);action(SELECT,-2);}
        if(f==331){action(HOME,1);action(SONG,1);action(TRACK,2);action(COPY,1);}
        if(f==353)action(LANE_EDIT,1);
        if(f==362)action(DRUM,0);
        if(f==373){action(KNOB+1,7);action(DRUM,6);}
        if(f==392){action(KNOB+1,-2);action(DRUM,11);}
        if(f==415)action(LANE_EDIT,1);
        if(f==436){action(DETAIL,1);action(INSERT_PAUSE,1);}
        if(f==465)action(DETAIL,0);
        if(f==480)action(QUEUE,1);
        if(f==566)action(HOME,1);
        if(f==638)action(TRACK,2);
        if(f==672)action(PLAY,1);
        for(int left=1470;left>0;){
            int n=left>256?256:left;float *s=render(n);
            for(int i=0;i<n;i++){short v[2]={s[i]*32767,second[i]*32767};fwrite(v,2,2,pcm);}left-=n;
        }
        fwrite(draw(f*1000/30),2,57600,video);
    }
    assert(project.length==3&&row_paused(1));fclose(video);fclose(pcm);
}
