#include "core.h"
#include <stdio.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>
static void advance(int count){while(count){int n=count>256?256:count;render(n);count-=n;}}
static void press(int key){action(key,1);}
enum { STEP=RATE*15/100 };
int main(void){
    init();press(TRACK);uint8_t bank[STYLES*PARTS][48];int unique=0;
    for(int j=0;j<STYLES;j++){
        press(KNOB+1);
        for(int p=0;p<PARTS;p++){
            assert(library.drum[0].style==j+1&&library.drum[0].part==p);
            int k=0;while(k<unique&&memcmp(project.drums,bank[k],48))k++;
            if(k==unique)memcpy(bank[unique++],project.drums,48);
            press(KNOB+2);
        }
    }
    printf("%d distinct written patterns in %d choices\n",unique,STYLES*PARTS);fflush(stdout);
    assert(unique==STYLES*PARTS);
    float prints[KITS][256];
    for(int k=0;k<KITS;k++){
        init();press(TRACK);press(KNOB+1);action(KNOB+3,k);press(PLAY);
        memcpy(prints[k],render(256),sizeof prints[k]);
        for(int old=0;old<k;old++)assert(memcmp(prints[old],prints[k],sizeof prints[k]));
    }
    press(PANIC);press(SONG);press(TRACK);press(COPY);press(LANE_EDIT);
    assert(lane_edit_ref()==1);action(KNOB+1,4);press(KNOB+3);
    assert(library.drum[1].style==5&&library.drum[1].kit==0);
    press(UNDO);assert(library.drum[1].kit==11);
    int n=pack();assert(storage()[3]==10);init();assert(unpack(n)&&library.drum[1].style==5);
    assert(library.drum[0].style==1&&library.drum[0].kit==11);
    press(TRACK);press(PLAY);advance(1);assert(audio.ref[1]==1);
    press(FILL);assert(fill_state()==1);press(FILL);assert(!fill_state());press(FILL);
    advance(8*STEP);assert(fill_state()==2);advance(8*STEP);assert(!fill_state()&&!audio.ref[1]);
    advance(10*STEP);press(FILL);advance(6*STEP);assert(fill_state()==1);
    advance(8*STEP);assert(fill_state()==2);press(PANIC);assert(!fill_state());
    /* Dry drum feed is independent of speech, its returns and the master. */
    init();assert(unpack(n));press(TRACK);
    press(PLAY);press(REC);assert(feed==DRUM_FEED&&audio.record==0);
    advance(STEP*4);press(REC);Take *t=&takes[slots[0]];
    assert(t->peak>1000&&t->n==STEP&&!strcmp(t->origin.text,"DRUMS"));
    static int16_t pcm[STEP];memcpy(pcm,t->pcm,sizeof pcm);
    init();assert(unpack(n));project.order[0]=REST;press(TRACK);press(PLAY);press(REC);
    advance(STEP*4);press(REC);assert(!memcmp(pcm,takes[slots[0]].pcm,sizeof pcm));
    puts("Kit contrast, arrangement, undo, fill timing, cancel and isolated drum capture passed");
}
