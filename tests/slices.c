#undef NDEBUG
#include "core.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void press(int key){action(key,1);}
static void advance(int frames){
    while(frames){int n=frames>FRAMES?FRAMES:frames;render(n);frames-=n;}
}
static void setup(const char *text){
    init();action(NEXT,2);
    while(*text)action(TYPE,*text++);
    press(PHRASES);press(PLAY);press(REC);
}
static int play_length(int note){
    action(NOTE,note);int n=0,audible=0;
    while(heads[0].running){float v=sampler_tick(0);if(v>.001f||v<-.001f)audible++;assert(++n<=8*CAP);}
    assert(audible>50);return n;
}
static void named(void){
    setup("HELLO LIGHT");advance(65000);press(REC);
    Take *t=&takes[slots[0]];Cuts *c=&t->cuts;Detail *d=&project.detail[0];
    assert(audio.run&&ui.track==2&&c->count==3&&!c->truncated&&!heads[0].running);
    static int16_t original[CAP];memcpy(original,t->pcm,t->n*2);
    int total=t->n;Line origin=t->origin;
    press(DETAIL);press(SELECT);Slice word=slice_info(0,d->slice);
    assert(word.name&&!strcmp(word.name,"HELLO")&&!word.syllable&&word.lo==0&&word.end==2);
    /* DEADPAN: the second syllable starts on /l/ after h + schwa. */
    assert(c->at[1]==(70+79)*40/4);
    press(ACCEPT);advance(800);assert(heads[0].running&&heads[0].slice==d->slice);
    press(SELECT);assert(heads[0].slice!=d->slice&&heads[0].played==800);
    Slice one=slice_info(0,d->slice);assert(one.syllable==1&&one.hi==c->at[1]);
    press(ACCEPT);assert(heads[0].slice==d->slice&&!heads[0].played);
    assert(play_length(0)==4*one.hi&&play_length(12)==2*one.hi&&play_length(-12)==8*one.hi);
    action(KNOB+1,19);assert(c->at[1]==one.hi+19);
    press(SELECT);Slice two=slice_info(0,d->slice);assert(two.lo==one.hi+19&&two.syllable==2&&two.hi==word.hi);
    action(KNOB,-7);assert(c->at[1]==one.hi+12);
    press(SELECT);Slice last=slice_info(0,d->slice);
    assert(!strcmp(last.name,"LIGHT")&&last.lo==word.hi&&last.hi<total);
    assert(play_length(0)==4*(last.hi-last.lo));
    press(SELECT);assert(!d->slice);press(KNOB);action(KNOB+1,-1);
    Slice all=slice_info(0,0);assert(all.lo==1&&all.hi==total-1);
    for(int j=0;j<320;j++){press(KNOB);action(KNOB+1,-1);}
    all=slice_info(0,0);assert(all.lo==321&&all.hi==total-321);
    for(int j=0;j<3;j++){action(KNOB,-127);action(KNOB+1,127);}
    all=slice_info(0,0);assert(!all.lo&&all.hi==total);
    action(SELECT,3);press(EDIT);assert(d->auto_gain&&project.patch[0].mode==CLIP);
    action(KNOB+2,37);press(KNOB+3);assert(d->fade==40&&d->autoplay);
    action(DETAIL,0);press(KNOB+3);assert(!d->auto_gain&&project.patch[0].trim[3]==86);
    press(STEPS);action(DRUM,0);action(VOICE,-2);action(KNOB+1,12);action(DRUM,1);
    assert(d->step[0]==2&&d->step[1]==SLICES+1);
    press(PANIC);press(PLAY);advance(1);assert(heads[0].slice==2&&heads[0].pos>=c->at[1]);
    advance(6615);assert(heads[0].slice==SLICES+1&&heads[0].rate==.5f);
    press(PANIC);press(HOME);press(ERASE);assert(project.bank[2].n==origin.n-1);
    Cuts saved=*c;Detail settings=*d;
    int size=pack();init();assert(size&&unpack(size)&&!audio.run&&!sounding());
    t=&takes[slots[0]];
    assert(t->n==(unsigned)total&&!memcmp(t->pcm,original,2*total)&&!memcmp(&origin,&t->origin,sizeof origin));
    assert(!memcmp(&saved,&t->cuts,sizeof saved)&&!memcmp(d,&settings,sizeof settings));
    assert(!strcmp(slice_info(0,d->slice).name,"HELLO"));
    /* A cancelled replacement must not retarget the running head, labels,
       user-corrected boundary, or the per-step slice assignments. */
    action(TRACK,2);press(PLAY);advance(1);press(REC);press(DETAIL);action(DETAIL,0);
    assert(ui.notice==CONFIRM&&ui.replace==0);press(REC);advance(2048);press(CANCEL);
    assert(&takes[slots[0]]==t&&!memcmp(&saved,&t->cuts,sizeof saved)&&!memcmp(d,&settings,sizeof settings));
    press(REC);press(REC);advance(24000);press(REC);
    assert(ui.track==2&&heads[0].running&&heads[0].take==slots[0]&& &takes[slots[0]]!=t);
    assert(!d->slice&&!d->step[0]&&!d->step[1]&&d->autoplay&&d->fade==40);
}
static void sources(void){
    init();press(PLAY);advance(101000);press(REC);advance(72000);press(REC);
    const Take *t=&takes[slots[0]];
    assert(t->cuts.count==3&&t->cuts.at[0]==1210&&t->origin.n==project.bank[1].n);
    assert(!strcmp(slice_info(0,1).name,"SEND")&&!strcmp(slice_info(0,3).name,"BACK"));
    press(MIX);press(REC);advance(4096);press(REC);
    const Cuts *c=&takes[slots[1]].cuts;assert(c->count==8);
    Slice hit=slice_info(1,2);assert(!hit.name&&hit.lo==128&&hit.hi==256);
    press(DETAIL);action(SELECT,2);action(KNOB,-127);action(KNOB,-127);assert(c->at[1]==3);
    action(KNOB+1,127);action(KNOB+1,127);assert(c->at[2]==381);
    press(PANIC);int n=pack();init();assert(unpack(n)&&takes[1].cuts.at[2]==381);
    setup("RADIO 7");advance(4000);action(KNOB,51);advance(53000);press(REC);
    assert(takes[slots[0]].cuts.count==5&&slice_info(0,3).syllable==3);
    assert(!strcmp(slice_info(0,5).name,"7"));
    setup("GO!GO?A4");advance(75000);press(REC);
    assert(takes[slots[0]].cuts.count==4&&!strcmp(slice_info(0,4).name,"4"));
    /* A line longer than the marker list must retain its unlabelled tail. */
    char dense[TEXT_LIMIT+1];memset(dense,'I',TEXT_LIMIT);dense[TEXT_LIMIT]=0;
    setup(dense);action(KNOB,127);advance(4*CAP);press(PANIC);
    c=&takes[slots[0]].cuts;
    assert(c->count==SLICES&&c->truncated&&c->at[SLICES]<CAP&&slice_info(0,0).hi==CAP);
    n=pack();init();assert(unpack(n)&&takes[0].cuts.truncated&&takes[0].n==CAP);
}
int main(void){
    named();sources();
    puts("Named slices, live clock, audition, octave lengths, trims, step locks, replacement and silent recall passed");
}
