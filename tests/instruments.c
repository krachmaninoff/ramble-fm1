#include "core.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#undef NDEBUG
#include <assert.h>
static void press(int key){action(key,1);}
static void advance(int count){while(count){int n=count>256?256:count;render(n);count-=n;}}
static void select_bank(void){action(TRACK,2);action(SELECT,3);assert(project.patch[0].mode==SUB);}
int main(void){
    static int16_t signature[TIMBRES][1024];
    for(int j=0;j<TIMBRES;j++){
        init();select_bank();action(VOICE,j);press(ACCEPT);float power=0;
        for(int s=0;s<1024;s++){
            float v=sampler_tick(0);assert(isfinite(v)&&fabsf(v)<.8f);power+=v*v;signature[j][s]=(int16_t)(v*32767);
        }
        assert(power>.01f);for(int k=0;k<j;k++)assert(memcmp(signature[j],signature[k],sizeof signature[j]));
    }
    init();select_bank();press(STEPS);
    for(int j=1;j<=PART_LINES;j++){
        press(KNOB+2);assert(lane_enabled(2,0)&&(library.synth[0][0].phrase&63)==j);
        int hits=0;for(int s=0;s<16;s++){int n=lane_step(2,0,0,s);assert(n>=0&&n<=49);hits+=!!n;}assert(hits);
    }
    press(UNDO);assert((library.synth[0][0].phrase&63)==47);
    press(EDIT);press(SONG);action(TRACK,2);press(COPY);press(LANE_EDIT);press(KNOB+2);
    assert((library.synth[0][1].phrase&63)==48);int n=pack();assert(storage()[3]==10);
    init();assert(unpack(n));press(PLAY);advance(1);assert(audio.ref[2]==1&&heads[0].running);
    assert((heads[0].tone.phrase&63)==48);advance(105840);assert(!audio.ref[2]&&!heads[0].running);
    advance(6615);assert(heads[0].running&&(heads[0].tone.phrase&63)==47);
    init();select_bank();action(VOICE,8);press(DETAIL);press(KNOB+1);press(KNOB+2);action(DETAIL,0);
    press(NOTE);advance(4*RATE);assert(heads[0].running&&heads[0].meter>.01f);
    press(ICE_HOLD);assert(synth_frozen(0));advance(512);
    float last=heads[0].last,peak=0,jump=0;
    for(int j=0;j<2*RATE;j++){
        float v=sampler_tick(0);if(fabsf(v)>peak)peak=fabsf(v);
        if(fabsf(v-last)>jump)jump=fabsf(v-last);last=v;
    }
    assert(peak>.02f&&jump<.015f);printf("Frozen triad peak %.4f, max sample step %.5f\n",peak,jump);
    press(BAKE);assert(audio.record==1);advance(RATE/2);press(REC);
    assert(synth_frozen(0)&&takes[slots[1]].n==RATE/8&&!strcmp(takes[slots[1]].origin.text,"VELVET"));
    action(TRACK,-1);press(ICE_HOLD);advance(512);assert(!synth_frozen(0)&&heads[0].running);
    press(PANIC);assert(!sounding());
    init();select_bank();action(VOICE,TAPE_STR);press(ACCEPT);advance(RATE*7);
    assert(heads[0].running&&heads[0].meter>.01f);advance(RATE+256);assert(!sounding());
    press(DETAIL);press(KNOB+1);action(DETAIL,0);press(ACCEPT);advance(RATE*9);
    assert(heads[0].running&&heads[0].meter>.01f);
    press(PANIC);action(VOICE,ONDES-TAPE_STR);action(KNOB+2,80);action(NOTE,0);advance(RATE);
    float start=heads[0].rate;action(NOTE,12);advance(RATE/4);
    assert(heads[0].rate>start*1.15f&&heads[0].rate<start*1.75f);
    advance(RATE*2);assert(heads[0].rate>start*1.97f);
    action(KNOB+3,-127);advance(2048);assert(heads[0].meter<.001f&&heads[0].running);
    press(PANIC);n=pack();assert(storage()[3]==11);init();assert(unpack(n)&&tone_dial(0,0,0)==ONDES);
    puts("32 timbres, 48 parts, PCM freeze, bake, 8 s strip, circulating tape, legato pitch and expression passed");
}
