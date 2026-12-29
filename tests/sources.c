#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "core.h"
static float advance(int n){
    float energy=0;
    while(n){int k=n>FRAMES?FRAMES:n;render(k);n-=k;
        for(int i=0;i<k;i++)energy+=samples[i]*samples[i]+second[i]*second[i];}
    return energy;
}
static void press(int key){action(key,1);}
int main(void){
    init();Project before=project;press(SOURCES);press(ACCEPT);
    assert(advance(RATE/4)>1&&!audio.run&&browser.playing==1);
    press(SELECT);assert(browser.pick==1&&browser.playing==1);
    press(FAVORITE);press(ACCEPT);assert(browser.playing==2);
    action(KNOB+1,5);press(SHUFFLE);assert(browser.pick==1);
    press(FAVORITE);assert(!source_available(1));press(ACCEPT);assert(!browser.playing);
    action(KNOB+1,-2);assert(browser.pick==SOURCE_TONE);
    for(int i=0;i<TIMBRES;i++){
        press(ACCEPT);assert(advance(RATE/4)>.01f);press(SELECT);
    }
    press(KNOB+1);press(ACCEPT);assert(advance(RATE/4)>1);
    press(HOME);assert(!sounding()&&!memcmp(&before,&project,sizeof project));
    press(PLAY);advance(2000);press(SOURCES);action(KNOB+1,-4);browser.pick=0;
    press(ACCEPT);advance(2000);assert(audio.frames==4000&&audio.run);
    press(PANIC);assert(!sounding()&&!browser.open&&!audio.run);
    init();press(SOURCES);press(DETAIL);action(KNOB+3,-1);action(DETAIL,0);
    press(REC);assert(audio.record==0&&feed==SOURCE_FEED);assert(!advance(RATE*2+256));
    assert(takes[slots[0]].n>100&&takes[slots[0]].peak>0&&!browser.open);
    press(SOURCES);action(KNOB+1,2);assert(browser.pick==SOURCE_TAKE);
    press(REC);assert(audio.record==1);press(HOME);assert(audio.record==-1&&!takes[slots[1]].n);
    press(FAVORITE);press(HOME);int n=pack();assert(storage()[3]==12);init();assert(unpack(n));
    assert(source_star(SOURCE_TAKE)&&browser.mute&&!browser.playing&&!audio.run);
    init();press(SOURCES);action(KNOB,-2);action(KNOB+2,2);press(ACCEPT);advance(RATE/2+128);
    assert(browser.playing==2&&browser.pick==0);press(HOME);assert(!sounding());
    init();press(PLAY);press(MANAGE);assert(!ui.manage);press(PANIC);
    action(TRACK,2);takes[0].n=12;takes[1].n=56;project.part[0].step[1]=27;
    project.patch[0].pitch=32;press(MANAGE);press(ACCEPT);press(ACCEPT);
    assert(ui.manage&&!ui.confirming&&takes[0].n==12);
    press(ACCEPT);press(SELECT);press(ACCEPT);
    assert(!takes[0].n&&takes[1].n==56&&project.part[0].step[1]==27&&project.patch[0].pitch==32);
    press(MANAGE);press(SELECT);press(SELECT);press(SELECT);assert(ui.operation==CLEAN_TRACK);
    press(ACCEPT);press(SELECT);press(ACCEPT);
    assert(!project.part[0].step[1]&&project.patch[0].pitch==24&&takes[1].n==56);
    press(MANAGE);for(int i=0;i<4;i++)press(SELECT);press(ACCEPT);press(SELECT);press(ACCEPT);
    assert(!project.bank[0].n&&!takes[1].n&&project.length==1&&!advance(512));
    puts("Sources: independent preview, 32 timbres, drum/voice/take, next, monitor, cancel and recall passed");
}
