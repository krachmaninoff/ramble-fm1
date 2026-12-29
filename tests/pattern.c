#undef NDEBUG
#include "core.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

_Static_assert(EUCLID==44&&ORBIT==45&&ENV==46&&ARP==47&&GATE==48&&ACTIVATE==49&&
               NOTE_OFF==50&&LATCH_CLEAR==51&&CONTINUOUS==52,"pattern command ABI");
enum { STEP=5513 }; /* 120 bpm; two sixteenths = 11025 frames exactly */
static void press(int key){action(key,1);}
static void knob(int k,int d){action(KNOB+k-1,d);}
static float advance(int frames){
    float energy=0;
    while(frames){
        int n=frames>FRAMES?FRAMES:frames;
        const float *v=render(n);
        for(int j=0;j<n;j++){
            assert(v[j]>-1&&v[j]<1&&second[j]>-1&&second[j]<1);
            energy+=v[j]*v[j];
        }
        frames-=n;
    }
    return energy;
}
static void setup(void){
    init();project.bpm=120;
    memset(project.drums,0,sizeof project.drums);
    for(int i=0;i<BARS;i++)project.order[i]=REST;
    for(int i=0;i<SLOTS;i++)project.patch[i].mode=SUB;
}
static void clip(int i,int mode){
    Take *t=&takes[slots[i]];t->n=2000;t->peak=16000;
    for(unsigned j=0;j<t->n;j++)t->pcm[j]=16000;
    project.patch[i].mode=mode;project.patch[i].trim[2]=1;
}
static void scales(void){
    static const char *const pitches[]={"111111111111","101011010101","101101011010",
                                        "101010010100","100101010010","101101010110"};
    for(int scale=0;scale<PAT_SCALES;scale++)for(int x=-48;x<=48;x++){
        int n=pattern_quantize(x,scale);
        assert(n>=-24&&n<=24&&pitches[scale][(n+24)%12]=='1');
        for(int y=-24;y<=24;y++)if(pitches[scale][(y+24)%12]=='1'){
            int a=(x-y)*(x-y),b=(x-n)*(x-n);assert(a>b||(a==b&&y>=n));
        }
    }
    setup();action(TRACK,2);press(EUCLID);action(VOICE,PAT_MINOR);press(ORBIT);
    action(VOICE,PAT_DORIAN);press(ARP);action(SELECT,PAT_MAJOR_PENT);
    assert(pattern.euclid_scale==PAT_MINOR&&pattern.orbit_scale==PAT_DORIAN&&pattern.arp_scale==PAT_MAJOR_PENT);
    assert(!pattern.mode[0]&&!sounding());
}
static void rhythm(void){
    for(int n=1;n<=16;n++)for(int k=0;k<=n;k++)for(int r=0;r<n;r++){
        EuclidRow row={n,k,r,100};int hits=0,previous=-1;
        for(int s=0;s<n*2;s++)if(pattern_pulse(&row,s%n)){
            assert(k);if(previous>=0){int gap=s-previous;assert(gap>=n/k&&gap<=(n+k-1)/k);}
            previous=s;hits++;
        }
        assert(hits==2*k&&(!k||pattern_pulse(&row,r)));
    }
    setup();action(TRACK,2);press(EUCLID);
    knob(1,-11);knob(2,-2);knob(3,1);action(SELECT,6);press(VOICE);
    assert(pattern_dial(0)==5&&pattern_dial(1)==2&&pattern_dial(2)==1);
    press(PLAY);assert(!advance(STEP));assert(!sounding());
    press(ACCEPT);assert(pattern_active());
    assert(!advance(STEP-1));assert(pattern_live.row[PAT_A].position==0);
    assert(advance(STEP)>0&&heads[0].running);
    PatternTrace *t=&pattern_live.row[PAT_A];assert(t->note==5&&t->hit&&t->fires==1);
    knob(4,-100);advance(11025+STEP-2);assert(t->skipped&&t->position==4&&t->fires==1);
    advance(11025*6);assert(t->position==1&&t->fires==1&&audio.bar==1);
    press(ACCEPT);assert(!pattern_active());advance(128);assert(!sounding());
    action(TRACK,-1);assert(pattern_lane()==PAT_KICK);press(ACCEPT);press(SELECT);
    knob(1,-15);knob(4,-100);press(ACCEPT);assert(pattern.drum[0]&&pattern.drum[1]);
    advance(4*STEP);assert(pattern_live.row[PAT_KICK].fires&&pattern_live.row[PAT_SNARE].skipped);
    press(PANIC);
    setup();clip(0,GRAIN);action(TRACK,2);press(EUCLID);press(CONTINUOUS);press(PLAY);
    advance(11025);assert(heads[0].running&&heads[0].played==11025&&meters[2]>0);
    press(STEPS);press(ACCEPT);assert(!pattern.mode[0]&&project.part[0].enabled);
    advance(128);assert(!sounding());
}
static void gate(void){
    float baseline[FRAMES];
    for(int pass=0;pass<3;pass++){
        init();memset(project.drums,0,sizeof project.drums);
        if(pass==1){press(GATE);press(ACCEPT);}
        if(pass==2){press(EUCLID);knob(2,-4);press(ACTIVATE);}
        press(PLAY);render(FRAMES);
        if(!pass)memcpy(baseline,samples,sizeof baseline);
        else assert(pattern_live.open&&!memcmp(baseline,samples,sizeof baseline));
        assert(advance(6000)>0);
    }
    init();memset(project.drums,0,sizeof project.drums);press(GATE);action(DRUM,1);
    assert(!pattern.voice&&!project.drums[0][1]);press(ACTIVATE);press(PLAY);press(REC);
    assert(!advance(64));assert(!pattern_live.open&&advance(6551)==0&&audio.speech.playing);
    press(REC);assert(takes[slots[0]].peak>100&&takes[slots[0]].n>1000); /* dry tap */
    assert(advance(5000)>0&&pattern_live.open&&audio.step==1);
    press(HOME);press(EUCLID);knob(2,12);knob(4,-100);press(ACCEPT);
    advance(3000);assert(!pattern_live.open&&pattern_live.row[PAT_VOICE].skipped);
    assert(!advance(1000)&&audio.speech.playing);
}
static void three_heads(void){
    setup();press(ORBIT);press(DETAIL);knob(1,-12);action(DETAIL,0);
    for(int i=0;i<4;i++)action(NOTE,i*3);
    assert(!ui.orbit&&pattern.phrase[3]==34);press(SELECT);press(ACCEPT);
    assert(!pattern.phrase[1]);action(NOTE,3);action(SELECT,-2);
    press(VOICE);knob(3,3);knob(4,1);press(TRACK);
    knob(1,-1);knob(2,1);press(DETAIL);knob(4,3);action(DETAIL,0);press(ACTIVATE);
    press(TRACK);knob(1,1);knob(2,2);knob(4,1);press(PLAY);advance(1);
    PatternPlayer *p=pattern_live.player;
    assert(p[0].trace.position==0&&p[0].trace.note==2&&p[1].trace.position==3&&p[1].trace.note==9);
    assert(p[2].trace.position==0&&heads[0].target!=heads[1].target&&heads[2].running);
    press(ARP);press(ENV);press(HOME);assert(!ui.pattern);advance(STEP);
    assert(p[0].trace.position==1&&p[0].trace.note==5); /* 3+3, then snap to major */
    assert(p[1].trace.position==3&&p[2].trace.position==2);
    advance(11025-STEP);
    assert(p[0].trace.position==2&&p[1].trace.position==2&&p[2].trace.position==2);
    assert(p[2].trace.previous==3&&p[2].trace.direction==-1);
    press(ORBIT);press(DETAIL);knob(3,50);action(DETAIL,0);
    advance(11025);assert(p[0].trace.position==0&&p[0].period==992250);
    advance(STEP);assert(p[0].trace.position==0);
    advance(11025-STEP);assert(p[0].trace.position==2); /* no swing drift */
    press(DETAIL);knob(1,-127);assert(pattern_valid(&pattern)&&pattern_dial(3)==1);
    advance(22050);for(int i=0;i<3;i++)assert(p[i].trace.position==0);
    press(PLAY);assert(!audio.run&&!sounding());
    setup();pattern.mode[0]=ORBIT;pattern.length=8;pattern.orbit[0].direction=PAT_PARTICLE;
    press(PLAY);advance(44101);assert(p[0].trace.previous==7&&p[0].trace.position>0&&p[0].trace.position<7);
    assert(p[0].trace.direction==-1&&!sounding());
}
static void envelope(void){
    setup();clip(0,CLIP);action(TRACK,2);press(STEPS);action(DRUM,0);press(ENV);
    knob(1,5);knob(2,-10);knob(3,-6);press(ACCEPT);
    assert(pattern_dial(0)==10&&pattern_dial(1)==20&&pattern_dial(2)==10&&pattern_active());
    press(PLAY);advance(220);float early=samples[219];advance(221);float top=samples[220];
    assert(early>0&&top>early*1.5f&&pattern_live.player[0].gain==1);
    advance(441);assert(pattern_live.player[0].gate);advance(220);
    assert(samples[219]<top&&samples[219]>0&&!pattern_live.player[0].gate);
    advance(221);assert(!heads[0].running&&!advance(500));
    press(EDIT);action(NOTE,0);advance(2000);assert(heads[0].running); /* manual bypass */
    press(PANIC);
}
static void chord(void){
    setup();clip(0,CLIP);press(ARP);press(ACTIVATE);action(NOTE,7);advance(1000);
    PatternPlayer *p=&pattern_live.player[0];assert(p->trace.note==7&&p->gate&&!audio.run);
    advance(11025);assert(p->trace.fires==1); /* single key: no repeats */
    action(NOTE,2);advance(1);assert(p->trace.note==2&&p->trace.fires==2);
    advance(4000);assert(!p->gate&&!sounding());advance(STEP-4000);assert(p->trace.note==7&&p->gate);
    press(TRACK);press(ARP);press(PHRASES);action(NOTE_OFF,2);advance(1);
    assert(pattern_chord(0)->count==1&&p->trace.note==7);
    action(NOTE_OFF,7);advance(64);assert(!sounding()&&!pattern_chord(0)->count);
    press(ARP);knob(4,1);knob(2,PAT_PLAYED);action(NOTE,12);action(NOTE,-5);action(NOTE,0);
    action(NOTE_OFF,12);action(NOTE_OFF,-5);action(NOTE_OFF,0);
    assert(pattern_chord(0)->count==3&&!pattern_chord(0)->down);
    advance(1);assert(p->trace.note==12);advance(STEP);assert(p->trace.note==-5);
    advance(STEP-1);assert(p->trace.note==0);
    action(NOTE,-3);advance(1);assert(pattern_chord(0)->count==1&&p->trace.note==-3);
    action(NOTE_OFF,-3);knob(4,-1);advance(128);assert(!sounding());
    knob(4,1);for(int j=-24;j<=24;j++){action(NOTE,j);action(NOTE,j);}
    assert(pattern_chord(0)->count==49&&pattern_chord(0)->down==49);
    press(LATCH_CLEAR);advance(128);assert(!pattern_chord(0)->count&&!sounding());
    knob(2,-2);action(NOTE,-2);action(NOTE,3);action(NOTE,8);advance(1);assert(p->trace.note==8);
    advance(STEP);assert(p->trace.note==3);press(ACCEPT);advance(128);assert(!sounding());
    press(PLAY);action(NOTE,5);advance(256);press(PLAY);assert(!pattern_chord(0)->count&&!sounding());
    action(NOTE,2);advance(256);press(PANIC);assert(!pattern_chord(0)->down&&!advance(500));
    knob(4,-1);action(NOTE,2);advance(512);action(NOTE_OFF,2);action(NOTE,2);advance(1);
    assert(heads[0].played==1&&p->trace.fires==2);
    action(NOTE_OFF,2);press(PLAY);advance(64);assert(!sounding());
    action(NOTE,-2);action(NOTE,3);action(NOTE,7);advance(256);assert(p->trace.note==7);
    action(NOTE_OFF,7);advance(64);assert(!sounding());advance(STEP);assert(sounding());
}
static void seal(int size){
    unsigned c=~0u;
    for(int i=0;i<size-4;i++){
        c^=storage()[i];for(int j=0;j<8;j++)c=(c>>1)^((c&1)?0xedb88320u:0);
    }
    for(int i=0;i<4;i++)storage()[size-4+i]=(uint8_t)(~c>>(8*i));
}
static void persistence(void){
    setup();for(int i=0;i<SLOTS;i++){
        Take *t=&takes[i];t->n=CAP;t->origin=project.bank[0];t->cuts.count=1;t->cuts.at[1]=CAP;
        t->cuts.word[0]=UNNAMED;t->pcm[CAP-1]=-1234-i;project.detail[i].slice=1;
    }
    int old=pack();assert(old==133992&&storage()[3]==6);
    pattern.mode[0]=ARP;assert(unpack(old)&&!pattern_custom()&&!pattern.mode[0]);
    press(ORBIT);action(NOTE,-17);knob(2,3);press(ACTIVATE);press(TRACK);
    press(EUCLID);knob(3,2);press(ACTIVATE);press(ENV);press(ACTIVATE);press(TRACK);
    press(ARP);knob(4,1);press(ACTIVATE);action(NOTE,2);advance(100);
    Pattern expected=pattern;int n=pack();assert(storage()[3]==7&&n==old+(int)sizeof(Pattern)&&n<=134800);
    init();assert(read_project(storage(),n,0)&&!pattern_custom());
    assert(!unpack(n-1)&&!unpack(n+1));
    int base=4+sizeof(Project)+10;
    const int offsets[]={offsetof(Pattern,length),offsetof(Pattern,row),offsetof(Pattern,mode),
        offsetof(Pattern,arp_scale),offsetof(Pattern,phrase)+15,offsetof(Pattern,env)+3,offsetof(Pattern,orbit)+3};
    for(unsigned j=0;j<sizeof offsets/sizeof offsets[0];j++){
        int x=base+offsets[j];unsigned char b=storage()[x];storage()[x]=255;seal(n);
        assert(!unpack(n)&&!pattern_custom()&&!takes[0].n);storage()[x]=b;
    }
    seal(n);assert(unpack(n)&&!memcmp(&pattern,&expected,sizeof expected));
    assert(!pattern_chord(2)->count&&!ui.pattern&&!audio.run&&!advance(256));
    for(int i=0;i<SLOTS;i++)assert(takes[i].n==CAP&&takes[i].pcm[CAP-1]==-1234-i&&takes[i].cuts.count==1);
    press(PLAY);advance(256);assert(heads[0].running&&!heads[2].running);
    printf("V6 %d, V7 %d, extension %zu bytes, live %zu bytes\n",old,n,sizeof pattern,sizeof pattern_live);
}
int main(void){
    scales();rhythm();gate();three_heads();envelope();chord();persistence();
    puts("Pattern timing, gate, envelopes, chord releases, recall and validation passed");
}
