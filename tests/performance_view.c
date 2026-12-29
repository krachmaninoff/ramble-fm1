#include "core.h"
#include "scope.h"
#include <stdio.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>

static void check_scope(void){
    enum { START=240*20, AREA=240*(216-20) };
    static uint16_t silence[AREA],still[AREA];
    init();action(SCOPE_VIEW,1);assert(ui.scope);
    memcpy(silence,draw(1800)+START,sizeof silence);
    action(PLAY,1);assert(ui.scope&&audio.run);
    for(int i=0;i<120;i++)render(256);
    memcpy(still,draw(2000)+START,sizeof still);
    assert(memcmp(still,silence,sizeof still));
    /* No further samples: neither a fast display nor a 2 s stall may
       invent sound motion. Compare the entire plotted region. */
    assert(!memcmp(still,draw(4000)+START,sizeof still));
    for(int i=0;i<86;i++)render(256);
    assert(memcmp(still,draw(4000)+START,sizeof still));
    action(PANIC,1);for(int i=0;i<260;i++)render(256);
    assert(ui.scope&&!memcmp(silence,draw(4100)+START,sizeof silence));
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
        unsigned ms=8133+frame*33;
        const uint16_t *p=draw(ms)+START;
        if(frame>4&&frame<30&&memcmp(p,hold,sizeof hold))changed++;
        memcpy(hold,p,sizeof hold);
        assert(!memcmp(hold,draw(ms+12)+START,sizeof hold));
    }
    assert(changed==25&&!memcmp(hold,rest,sizeof rest));
    puts("Helix: periodic input moved, repeat draw held, silence restored baseline");
}
static void check_audio_art(void){
    init();action(PLAY,1);
    static uint16_t old[240*60];int changed=0;
    for(int f=0;f<30;f++){
        for(int j=0;j<6;j++)render(245);
        uint16_t *p=draw(8000+f*33)+240*80;
        if(f&&memcmp(old,p,sizeof old))changed++;
        memcpy(old,p,sizeof old);
        assert(!memcmp(old,draw(8010+f*33)+240*80,sizeof old));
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
    check_scope();check_sustain();check_audio_art();init();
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
