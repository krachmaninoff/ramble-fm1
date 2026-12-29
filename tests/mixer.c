#include "core.h"
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static void full_tracks(void){
    init();
    for(int i=0;i<SLOTS;i++){
        project.patch[i].mode=SUB;trigger(i,0);takes[i].n=512;takes[i].pcm[42]=100+i;
    }
    action(TRACK,2);action(BAKE,1);
    assert(audio.record<0&&ui.notice==CONFIRM&&ui.replace==1);
    action(HOME,1);assert(audio.record<0&&ui.replace==-1&&takes[slots[1]].pcm[42]==101);
    action(BAKE,1);action(REC,1);assert(audio.record==1&&feed==0);
    for(int i=0;i<24;i++)render(256);
    assert(takes[slots[1]].pcm[42]==101&&takes[slots[0]].pcm[42]==100);
    action(REC,1);assert(audio.record<0&&takes[slots[1]].peak&&takes[slots[1]].n==1536);
    assert(!strcmp(takes[slots[1]].origin.text,"SUB")&&takes[slots[2]].pcm[42]==102);
    puts("Full tracks: single-strip bake keeps its source and original take through confirmation");
}
static void first_beat(void){
    for(int test=0;test<3;test++){
        init();project.order[0]=REST;
        if(!test)project.mix.channel[1].flags=MUTED;
        if(test==1)project.mix.channel[0].flags=SOLOED;
        if(test==2)project.mix.channel[1].level=0;
        int n=pack();init();assert(unpack(n));action(PLAY,1);render(FRAMES);
        assert(audio.kick>0); /* The drum actually fired. */
        for(int i=0;i<FRAMES;i++)assert(samples[i]==0&&second[i]==0);
    }
    puts("Muted, excluded and zero-level drums are silent from the first sample after recall");
}
static void group(void){
    static int16_t print[3][8192];
    for(int pass=0;pass<3;pass++){
        init();project.patch[0].mode=SUB;trigger(0,0);
        if(pass==1)project.order[0]=REST;
        action(PLAY,1);action(TRACK,1);action(MIX,1);action(EDIT,1);
        assert(ui.routing&&ui.sources==2&&ui.destination==1);
        action(TRACK,1);if(pass!=2)action(ACCEPT,1);
        action(REC,1);assert(audio.record==1&&feed==GROUP_FEED);
        for(int j=0;j<128;j++)render(256);
        action(REC,1);Take *t=&takes[slots[1]];
        assert(t->n==8192&&t->peak&&heads[0].running&&!strcmp(t->origin.text,"REBAKE"));
        memcpy(print[pass],t->pcm,sizeof print[pass]);
    }
    assert(!memcmp(print[0],print[1],sizeof print[0]));
    assert(memcmp(print[0],print[2],sizeof print[0]));
    action(MIX,1);action(EDIT,1);action(TRACK,1);action(ACCEPT,1);action(TRACK,-2);action(ACCEPT,1);
    assert(ui.sources==28&&ui.destination<0);action(REC,1);assert(audio.record<0&&ui.notice==FULL);
    action(ACCEPT,1);action(REC,1);assert(ui.replace==0&&audio.record<0);
    action(HOME,1);assert(ui.routing&&heads[0].running&&takes[slots[1]].n==8192);
    puts("Rebake: source sum, exclusion, destination lock and cancellation passed");
}
int main(void){
    first_beat();
    full_tracks();
    group();
    init();action(MIX,1);action(KNOB+1,-100);float x[5]={.4f,0,0,0,0},out[2],voice;
    mix_frame(x,out,&voice);assert(out[0]>.39f&&out[1]==0);
    action(ACCEPT,1);for(int i=0;i<20000;i++)mix_frame(x,out,&voice);
    assert(meters[0]<.001f&&out[0]<.001f);
    action(ACCEPT,1);action(KNOB+2,100);action(KNOB+3,100);action(SOLO,1);
    action(FX,1);action(FX,1);action(DETAIL,1);action(KNOB+1,2);action(DETAIL,0);
    action(KNOB+1,-25);action(KNOB+2,90);assert(project.mix.feedback==90&&project.mix.sync==2);
    int n=pack();init();assert(unpack(n)&&project.mix.channel[0].delay==100);
    mix_frame(x,out,&voice);x[0]=0;float returns=0,plate=0;
    for(int i=1;i<20000;i++){
        mix_frame(x,out,&voice);if(i>120&&i<145)returns+=fabsf(out[0]);
        if(i>4000)plate+=fabsf(out[1]);
        assert(isfinite(out[0])&&isfinite(out[1]));
    }
    assert(returns>.1f&&plate>.01f);
    init();action(PLAY,1);action(MIX,1);action(REC,1);for(int i=0;i<160;i++)render(256);action(REC,1);
    assert(takes[slots[0]].n==10240&&takes[slots[0]].origin.n==3);
    init();action(PLAY,1);action(MIX,1);action(SOLO,1);for(int i=0;i<20;i++)render(256);
    action(REC,1);for(int i=0;i<80;i++)render(256);action(REC,1);assert(!takes[slots[0]].n);
    action(INCLUDE,1);action(REC,1);for(int i=0;i<100;i++)render(256);action(REC,1);assert(takes[slots[0]].n>0);
    puts("Stereo pan, mute, comb impulse, plate return, mix capture and voice exclusion passed");
}
