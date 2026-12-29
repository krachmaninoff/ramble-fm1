#include "core.h"
#include <stdio.h>
#undef NDEBUG
#include <assert.h>
/* Author examples entirely through instrument controls. No file input, no
   browser state or takes. Four arrangable drum parts, three synth roles. */
static void press(int key){action(key,1);}
static void track(int t){action(TRACK,t-ui.track);}
static void example(int style){
    static const int tempos[]={146,112,124,78,88,68,120,112,132,126,104,132,166,135,108,76};
    static const int kit[]={1,2,3,4,7,6,3,8,5,2,9,10,1,11,10,4};
    static const int voices[STYLES][3]={
        {REESE,ARP_DN,TAPE_AH},{SLAB,7,BOWED},{FOLD_BASS,5,HALO},{DEEP_BASS,5,DARK},
        {DEEP_BASS,RHODES,TAPE_FL},{DARK,ONDES,DRONE},{REESE,RHODES,8},{2,ARP_UP,TIDAL},
        {1,RHODES,TAPE_STR},{1,7,ONDES},{SLAB,7,TAPE_STR},{3,6,9},
        {REESE,ARP_DN,TAPE_AH},{FOLD_BASS,ARP_UP,HALO},{3,5,BOWED},{DEEP_BASS,13,DARK}};
    init();track(1);action(KNOB,tempos[style-1]-100);
    action(KNOB+1,style);action(KNOB+3,kit[style-1]);
    for(int i=0;i<3;i++){
        track(i+2);action(SELECT,SUB);press(STEPS);action(KNOB+2,3*(style-1)+i+1);press(EDIT);
        int voice=voices[style-1][i];action(VOICE,voice-tone_dial(i,0,0));
        if(i==2){
            int gate=style==7||style==8||style==14?LOOP_MODE:PAD_MODE;
            press(DETAIL);action(KNOB+1,gate-tone_dial(i,0,1));action(DETAIL,0);
        }
        press(MIX);action(KNOB+1,i==1?34:i==2?-27:0);action(KNOB+2,i?19:0);action(KNOB+3,i?31:4);press(MIX);
    }
    press(SONG);action(KNOB+1,6);
    const int pattern_id[]={0,0,1,2,0,1,3,0};
    for(int row=0;row<8;row++){
        track(0);action(SELECT,row-ui.bar);int id=pattern_id[row];
        action(KNOB,(row==1?0:row==5?1:REST)-project.order[row]);
        track(1);if(id)action(KNOB,id);
        if(row==2||row==3||row==6){
            press(LANE_EDIT);action(KNOB+1,style);action(KNOB+2,id);action(KNOB+3,kit[style-1]);press(EDIT);
        }
        if(row==0||row==3){track(3);press(PAUSE_LANE);}
        if(row==3){track(2);press(PAUSE_LANE);}
        if(row==7){track(4);press(PAUSE_LANE);}
    }
    press(HOME);assert(project.length==8&&lane_ref(3,1)==2);
    int n=pack();assert(n>0&&storage()[3]>=10);
    char name[64];snprintf(name,sizeof name,"build/Example-%02d.rmb",style);
    FILE *f=fopen(name,"wb");assert(f&&fwrite(storage(),1,n,f)==(unsigned)n);fclose(f);
    init();assert(unpack(n)&&!sounding()&&!audio.run);
    for(int i=0;i<3;i++)assert(tone_dial(i,0,0)==voices[style-1][i]);
}
int main(void){
    for(int j=1;j<=STYLES;j++)example(j);
    example(7); /* 120 BPM. One bar = 60 frames. */
    FILE *v=fopen("build/band.rgb","wb"),*a=fopen("build/band.pcm","wb");assert(v&&a);
    for(int f=0;f<600;f++){
        switch(f){
        case 0:track(1);press(PLAY);break;
        case 12:press(FILL);break;
        case 60:press(HOME);break;
        case 120:track(2);press(STEPS);break;
        case 180:press(SONG);break;
        case 240:press(HOME);track(4);break;
        case 262:press(DETAIL);press(ACCEPT);assert(synth_frozen(2));break;
        case 318:press(ACCEPT);action(DETAIL,0);break;
        case 338:press(MIX);break;
        case 361:track(1);press(EDIT);track(3);press(ACCEPT);assert(ui.sources==10&&ui.destination==0);break;
        case 385:press(REC);assert(ui.replace==0);press(REC);assert(feed==GROUP_FEED&&audio.source_mask==10);break;
        case 438:press(REC);assert(takes[slots[0]].n>0);break;
        case 480:press(ACCEPT);break;
        case 510:press(SCOPE_VIEW);break;
        case 588:press(PANIC);break;
        }
        for(int left=1470;left;){
            int n=left>256?256:left;float *pcm=render(n);
            for(int j=0;j<n;j++){int16_t pair[2]={pcm[j]*32767,second[j]*32767};fwrite(pair,2,2,a);}left-=n;
        }
        if(f==33)assert(fill_state()==2);
        if(f==259)assert(heads[2].running&&heads[2].tone.sound>>4&LOOP_MODE);
        fwrite(draw(f*1000/30),2,57600,v);
    }
    fclose(v);fclose(a);puts("16 example projects: silent reopen, fill, moving chord, freeze, resample and replay");
}
