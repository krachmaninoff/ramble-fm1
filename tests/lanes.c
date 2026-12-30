#undef NDEBUG
#include "core.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

_Static_assert(PAUSE_LANE==57&&PAUSE_ROW==58&&INSERT_PAUSE==59&&OFFSET==60&&LANE_EDIT==61,"lane ABI");
enum { STEP=6615,BAR=16*STEP }; /* at the factory tempo */
static void press(int key){action(key,1);}
static void track(int t){action(TRACK,t-ui.track);assert(ui.song&&ui.track==t);}
static void row(int r){action(SELECT,r-ui.bar);assert(ui.song&&ui.bar==r);}
static float advance(int frames){
    float energy=0;
    while(frames){
        int n=frames>FRAMES?FRAMES:frames;
        render(n);frames-=n;
        for(int i=0;i<n;i++){
            float l=samples[i],r=second[i];
            assert(l>-1&&l<1&&r>-1&&r<1);energy+=l*l+r*r;
        }
    }
    return energy;
}
static void instruments(void){
    init();
    for(int i=0;i<SLOTS;i++){
        project.patch[i].mode=SUB;project.part[i].enabled=1;
        project.part[i].step[0]=PAT_ZERO+i;project.part[i].step[8]=PAT_ZERO+7;
    }
    press(SONG);
}
static void variations(void){
    instruments();track(1);assert(lane_uses(1,0)==2);press(COPY);
    assert(lane_ref(0,1)==1&&lane_uses(1,0)==1&&lane_step(1,1,0,0)==2);
    press(ACCEPT);assert(lane_editor()&&lane_edit_ref()==1&&!ui.steps);
    action(DRUM,0);press(SELECT);action(DRUM,0);press(EDIT);
    assert(ui.song&&ui.track==1&&ui.bar==0&&project.drums[0][0]==2&&!project.drums[1][0]);
    assert(!lane_step(1,1,0,0)&&lane_step(1,1,1,0)==1&&lane_step(1,1,2,2)==2);
    for(int t=2;t<LANES;t++){
        track(t);action(KNOB,t-1);press(LANE_EDIT);
        assert(lane_editor()&&ui.steps&&ui.track==t&&lane_edit_ref()==t-1);
        action(KNOB+1,t*3-ui.note);action(DRUM,0);action(DRUM,4);press(UNDO);
        assert(lane_enabled(t,t-1)&&!lane_step(t,t-1,0,4));
        assert(lane_step(t,t-1,0,0)==PAT_ZERO+t*3&&lane_step(t,0,0,0)==PAT_ZERO+t-2);
        press(ACCEPT);assert(!lane_enabled(t,t-1));press(UNDO);assert(lane_enabled(t,t-1));
        press(LANE_EDIT);assert(ui.song&&ui.track==t&&!ui.steps&&!ui.back);
    }
    press(PLAY);assert(advance(1)>0&&audio.snare>0&&!audio.kick);
    for(int t=2;t<LANES;t++)assert(pattern_live.player[t-2].trace.note==t*3);
    row(1);track(2);press(KNOB);assert(lane_uses(2,1)==2);
    press(COPY);assert(lane_ref(1,2)==2&&lane_step(2,2,0,0)==PAT_ZERO+6);
    press(ACCEPT);action(KNOB+1,-24-ui.note);action(DRUM,0);press(CANCEL);
    assert(lane_step(2,2,0,0)==1&&lane_step(2,1,0,0)==PAT_ZERO+6);
    advance(BAR);assert(audio.bar==1&&audio.kick>0&&pattern_live.player[0].trace.note==-24);
    assert(pattern_live.player[1].trace.note==1&&pattern_live.player[2].trace.note==2);
    press(UNDO);press(UNDO);assert(lane_ref(1,2)==1&&!lane_enabled(2,2)&&!lane_step(2,2,0,0));
    assert(audio.ref[2]==2&&audio.run&&audio.frames==BAR+1);
    press(COPY);assert(lane_ref(1,2)==2);press(COPY);assert(lane_ref(1,2)==3);
    press(COPY);assert(ui.notice==FULL&&lane_ref(1,2)==3);
    press(QUEUE);assert(queued_bar()==1);press(LOOP);assert(!project.loop);press(UNDO);assert(project.loop);
    press(PANIC);
}
static void offsets(void){
    instruments();
    const int delay[LANES]={1,2,3,7,15};
    for(int t=0;t<LANES;t++){
        track(t);action(OFFSET,delay[t]);assert(lane_offset(0,t)==delay[t]&&!lane_offset(1,t));
    }
    action(OFFSET,127);assert(ui.notice==LIMIT);press(KNOB+3);
    press(PLAY);assert(!advance(STEP));assert(audio.id==REST&&!audio.speech.playing&&audio.step==1);
    for(int t=0;t<LANES;t++){
        assert(audio.frames==(unsigned)delay[t]*STEP);advance(1);
        assert(lane_position(t)==0&&audio.step==delay[t]&&audio.bar==0&&audio.repeat==1);
        if(!t)assert(audio.speech.playing&&audio.id==0);
        if(t==1)assert(audio.kick>0);
        if(t>=2)assert(heads[t-2].played==1&&pattern_live.player[t-2].trace.position==0);
        for(int k=t+1;k<LANES;k++)assert(lane_position(k)==-1);
        if(t+1<LANES)advance((delay[t+1]-delay[t])*STEP-1);
    }
    advance(STEP-1);assert(audio.repeat==2&&!audio.step&&!audio.clock);
    assert(!advance(STEP)&&!sounding());advance(1);assert(audio.speech.playing);
    advance(BAR-STEP);assert(audio.frames==2*BAR+1&&audio.bar==1&&audio.id==1&&audio.kick>0);
    for(int t=0;t<LANES;t++)assert(lane_position(t)==0);
    /* A delayed row must not quantize the sample clock, even at fractional intervals. */
    press(PANIC);project.bpm=137;unsigned before=audio.frames;
    int start=(RATE*15+136)/137;press(PLAY);assert(!advance(start));advance(1);
    assert(audio.id==0&&audio.speech.playing&&audio.frames==before+start+1);
}
static void silence(void){
    instruments();track(2);press(COPY);action(OFFSET,2);press(PAUSE_LANE);press(PAUSE_ROW);
    assert(row_paused(0)&&lane_paused(0,2)&&!lane_paused(0,0)&&lane_ref(0,0)==0);
    press(PLAY);assert(!advance(BAR)&&!sounding());assert(audio.bar==1&&next_line()==REST);
    press(PAUSE_ROW);assert(!row_paused(0)&&lane_paused(0,2)&&lane_offset(0,2)==2&&lane_ref(0,2)==1);
    assert(advance(BAR)>0);advance(3*STEP);assert(!heads[0].running&&heads[1].running&&audio.speech.playing);
    press(PAUSE_LANE);assert(!lane_paused(0,2));advance(13*STEP+BAR+2*STEP+1);
    assert(heads[0].running&&heads[0].played==1);
    press(PANIC);track(0);press(PAUSE_LANE);press(QUEUE);
    assert(queued_bar()==0&&queued_line()==REST&&next_line()==REST);
    press(PLAY);assert(advance(500)>0&&audio.id==REST&&!audio.speech.playing&&audio.kick>0);
    press(PANIC);press(UNDO);assert(!lane_paused(0,0));
    /* All three free-running sources must also honor the dry mask. */
    instruments();pattern.mode[0]=ORBIT;pattern.phrase[0]=25;
    pattern.mode[1]=EUCLID;pattern.mode[2]=ARP;pattern.drum[0]=1;
    track(4);action(NOTE,5);row(1);press(PAUSE_ROW);row(0);press(PLAY);
    assert(advance(BAR)>0&&pattern_live.player[0].trace.fires&&pattern_live.row[PAT_B].fires&&pattern_live.player[2].trace.fires);
    assert(!advance(BAR)&&!sounding());assert(advance(STEP)>0&&heads[2].running);
    action(NOTE_OFF,5);press(PANIC);
    /* A looping take must stop feeding the bus, but a delayed return survives. */
    for(int wet=0;wet<2;wet++){
        init();project.patch[0].trim[2]=1;takes[0].n=1024;
        for(int j=0;j<1024;j++)takes[0].pcm[j]=10000;
        project.part[0].enabled=1;project.part[0].step[0]=25;
        project.mix.channel[2].delay=wet*100;press(SONG);row(1);press(PAUSE_ROW);row(0);
        press(PLAY);advance(BAR-1);assert(heads[0].running);advance(1);
        if(!wet)assert(samples[0]==0&&second[0]==0);
        float e=advance(2048);assert(!sounding()&&(wet?e>0:e==0));
    }
}
static void replacement(void){
    init();Take *t=&takes[0];t->n=512;t->cuts.count=1;t->cuts.at[1]=512;t->cuts.word[0]=UNNAMED;
    project.detail[0].slice=1;project.part[0].step[0]=25;project.detail[0].step[0]=1;
    press(SONG);track(2);press(COPY);press(ACCEPT);action(DRUM,4);press(EDIT);
    assert(lane_slice(2,1,0)==1&&lane_slice(2,1,4)==1);
    press(PLAY);advance(1);press(REC);assert(ui.replace==0);press(REC);advance(24000);press(REC);
    assert(slots[0]==SLOTS&&!lane_slice(2,1,0)&&!lane_slice(2,1,4));
    press(PANIC);press(SONG);track(2);press(UNDO);
    assert(!lane_slice(2,1,0)&&lane_step(2,1,0,0)==25&&!lane_step(2,1,0,4));
    int n=pack();assert(n&&unpack(n));
}
static void insertion(void){
    instruments();track(3);row(1);action(KNOB,3);action(OFFSET,9);press(PAUSE_LANE);press(KNOB+3);
    press(VOICE);press(QUEUE);row(0);press(INSERT_PAUSE);
    assert(ui.bar==0&&project.length==3&&row_paused(0)&&project.order[0]==REST&&project.repeats[0]==1);
    assert(queued_bar()==2&&project.order[1]==0&&project.order[2]==1&&project.repeats[2]==2);
    assert(lane_offset(2,3)==9&&lane_ref(2,3)==3&&lane_paused(2,3)&&project.section[2]==2);
    press(UNDO);assert(queued_bar()==1&&project.length==2&&project.order[0]==0&&lane_ref(1,3)==3);
    press(PLAY);advance(513);assert(audio.bar==1&&audio.id==1);
    press(INSERT_PAUSE);assert(audio.bar==2&&audio.id==1&&audio.frames==513&&audio.run);
    press(UNDO);assert(audio.bar==1&&audio.repeat==1);advance(BAR);assert(audio.repeat==2);
    press(PANIC);row(1);press(INSERT_PAUSE);press(PLAY);assert(!advance(BAR));advance(1);
    assert(audio.bar==2&&audio.id==1);press(PANIC);
    action(KNOB+1,127);row(BARS-1);press(PAUSE_LANE);action(KNOB+1,-14);
    assert(project.length==2);row(0);press(INSERT_PAUSE);assert(lane_paused(BARS-1,3));
    press(UNDO);action(KNOB+1,127);int depth=ui.undo;press(INSERT_PAUSE);
    assert(ui.notice==FULL&&ui.undo==depth&&project.length==BARS&&lane_paused(BARS-1,3));
}

/* Small NOR fixture for a real full-size V9 snapshot and readback. */
#define FM1B_ERASE_SLICED 0
static uint8_t nor[2*33*4096];
static uint32_t plat_ms(void){static uint32_t clock;return clock+=10;}
static int plat_usb_audio_rec(void){return 0;}
static const uint8_t *plat_data(unsigned off){assert(off>=0x97000&&off<0xd9000);return nor+(off-0x97000);}
static int plat_data_write(unsigned off,const void *p,unsigned n){
    assert(off>=0x97000&&off+n<=0xd9000&&n<=256);memcpy(nor+(off-0x97000),p,n);return 0;
}
static int plat_data_erase_begin(unsigned off){
    assert(off>=0x97000&&off<0xd9000&&!(off&4095));memset(nor+(off-0x97000),255,4096);return 0;
}
static int plat_data_erase_more(void){return -1;}
#include "../board/journal.h"
static void seal(int n){
    unsigned c=~0u;
    for(int i=0;i<n-4;i++){
        c^=storage()[i];for(int j=0;j<8;j++)c=(c>>1)^((0u-(c&1))&0xedb88320u);
    }
    for(int j=0;j<4;j++)storage()[n-4+j]=~c>>(8*j);
}
static void persistence(void){
    instruments();
    for(int i=0;i<SLOTS;i++){
        Take *t=&takes[i];t->n=CAP;t->origin=project.bank[i%2];t->cuts.count=1;
        t->cuts.at[1]=CAP;t->cuts.word[0]=UNNAMED;t->pcm[CAP-1]=-123-i;
        project.patch[i].mode=i;project.detail[i].step[0]=1;
    }
    assert(pack()==133992&&storage()[3]==6);
    sampler_turn(2,1,1);assert(stretch_quality[2]==1);
    assert(unpack(133992)&&!stretch_quality[2]); /* legacy recall resets to AUTO */
    sampler_turn(2,1,2);assert(pack()==134791&&storage()[3]==9);
    sampler_turn(2,1,-2);assert(pack()==133992&&storage()[3]==6);
    pattern.orbit_scale=PAT_MINOR;
    assert(pack()==134103&&storage()[3]==7);press(MORPH);press(ACCEPT);press(SONG);
    assert(pack()==134343&&storage()[3]==8);
    press(PAUSE_ROW);press(UNDO);assert(pack()==134343&&storage()[3]==8);
    for(int t=1;t<LANES;t++){track(t);press(COPY);action(OFFSET,t);}
    press(PAUSE_LANE);row(1);press(PAUSE_ROW);row(0);
    stretch_quality[0]=1;stretch_quality[2]=2;
    int n=pack();assert(storage()[3]==9&&n==134791&&n<=MAX_DATA);
    memset(nor,255,sizeof nor);assert(journal_begin());assert(writer.used==2491&&writer.count==20);
    stretch_quality[2]=0;
    press(PAUSE_ROW);int status=0;
    for(int i=0;i<2000&&journal_busy();i++)status=journal_poll();
    assert(status==SAVED&&!memcmp(nor+HEADER,storage(),n));
    init();project.bpm=123;assert(read_project(storage(),n,0)&&!takes[0].n&&project.bpm==123);
    assert(!unpack(n-1)&&!unpack(n+1));
    int start=4+sizeof(Project)+10+sizeof(Pattern)+sizeof(Morph);
    const int bad[]={1,2,7*BARS,7*BARS+36,7*BARS+36+16,7*BARS+36+32,444,445,446,447};
    for(unsigned j=0;j<sizeof bad/sizeof *bad;j++){
        int k=start+bad[j];uint8_t old=storage()[k];storage()[k]=255;seal(n);
        assert(!unpack(n)&&!takes[0].n&&project.bpm==123);storage()[k]=old;
    }
    seal(n);assert(journal_load()==1&&!audio.run&&!sounding()&&!ui.undo&&morph_custom());
    assert(stretch_quality[0]==1&&!stretch_quality[1]&&stretch_quality[2]==2);
    assert(pattern.orbit_scale==PAT_MINOR&&lane_paused(0,4)&&!row_paused(0)&&row_paused(1));
    for(int t=1;t<LANES;t++){
        assert(lane_ref(0,t)==1&&lane_offset(0,t)==t);
        if(t>1)assert(lane_slice(t,1,0)==1&&takes[t-2].pcm[CAP-1]==-123-(t-2));
    }
    assert(pack()==n&&!memcmp(nor+HEADER,storage(),n));
    press(PLAY);advance(3*STEP+1);assert(heads[0].slice==1&&heads[1].slice==1&&!heads[2].running);
    printf("V9 %d bytes (%d spare), journal %u metadata bytes, %u spans\n",n,MAX_DATA-n,writer.used,writer.count);
    press(PANIC);library.drum[1]=(Beat){STYLES,PARTS-1,KITS-1};
    assert(pack()==n&&storage()[3]==10&&journal_begin());
    for(int j=0;j<2400&&journal_busy();j++)status=journal_poll();
    assert(status==SAVED);init();assert(journal_load()==1&&library.drum[1].kit==KITS-1);
    assert(pack()==n&&!memcmp(nor+BANK+HEADER,storage(),n));
    int at=4+__builtin_offsetof(Project,drums)+12;
    storage()[at]=STYLES+1;seal(n);assert(!unpack(n));
    printf("V10 %d bytes, journal %u metadata bytes, %u spans\n",n,writer.used,writer.count);
    for(int i=0;i<SLOTS;i++)for(int j=0;j<VARIATIONS;j++)library.synth[i][j]=(Sound){(uint8_t)(i+4*j),0,(uint8_t)((i+j)%2)};
    advance(FRAMES); /* Flush the previous render before recycling bank A. */
    assert(pack()==n&&storage()[3]==11&&journal_begin());
    for(int j=0;j<2400&&journal_busy();j++)status=journal_poll();
    assert(status==SAVED);init();assert(journal_load()==1&&library.drum[1].kit==KITS-1);
    for(int i=0;i<SLOTS;i++)for(int j=0;j<VARIATIONS;j++)assert(tone_dial(i,j,0)==i+4*j+16*((i+j)%2));
    assert(pack()==n&&!memcmp(nor+HEADER,storage(),n));
    storage()[at+2]|=128;seal(n);assert(!unpack(n));
    browser.stars[5]=64;browser.pick=46;browser.length=3;browser.send=3;
    advance(FRAMES);assert(pack()==MAX_DATA&&storage()[3]==12&&journal_begin());
    for(int j=0;j<2400&&journal_busy();j++)status=journal_poll();
    assert(status==SAVED);init();assert(journal_load()==1&&source_star(46)&&browser.pick==46);
    assert(browser.length==3&&browser.send==3&&!browser.open&&!browser.playing);
    assert(pack()==MAX_DATA&&!memcmp(nor+BANK+HEADER,storage(),MAX_DATA));
    printf("V12 %d bytes, journal %u metadata bytes, %u spans\n",MAX_DATA,writer.used,writer.count);
    advance(FRAMES);action(VOICE,CHOIR);takes[slots[2]].origin.profile=GRAVEL;
    assert(pack()==MAX_DATA&&storage()[3]==13&&journal_begin());
    for(int j=0;j<2400&&journal_busy();j++)status=journal_poll();
    assert(status==SAVED);init();assert(journal_load()==1&&project.bank[0].profile==CHOIR);
    assert(takes[slots[2]].origin.profile==GRAVEL&&!sounding()&&!audio.run);
    assert(pack()==MAX_DATA);storage()[3]=12;seal(MAX_DATA);assert(!unpack(MAX_DATA));
    printf("V13 %d bytes, new phrase and take profiles restored\n",MAX_DATA);
    advance(FRAMES);takes[slots[2]].origin.profile=MARA;
    assert(pack()==MAX_DATA&&storage()[3]==14);
    storage()[3]=13;seal(MAX_DATA);assert(!unpack(MAX_DATA));
    action(VOICE,ROWAN-CHOIR);assert(journal_begin());
    for(int j=0;j<2400&&journal_busy();j++)status=journal_poll();
    assert(status==SAVED);init();assert(journal_load()==1&&!audio.run&&!sounding());
    assert(project.bank[0].profile==ROWAN&&takes[slots[2]].origin.profile==MARA);
    assert(pack()==MAX_DATA&&storage()[3]==14);
    /* V14 development snapshots may carry an obsolete upper nibble.
       Decode the new voice and clear those bits before resaving. */
    project.bank[0].profile=ELLIS|0x70;takes[slots[2]].origin.profile=MARA|0x80;
    assert(pack()==MAX_DATA&&unpack(MAX_DATA));
    assert(project.bank[0].profile==ELLIS&&takes[slots[2]].origin.profile==MARA);
    project.bank[0].profile=ROWAN;
    takes[slots[2]].origin.profile=GRAVEL;assert(pack()==MAX_DATA&&storage()[3]==14);
    storage()[3]=13;seal(MAX_DATA);assert(!unpack(MAX_DATA));
    printf("V14 %d bytes, Rowan and Mara restored\n",MAX_DATA);
}
int main(void){
    variations();offsets();silence();replacement();insertion();persistence();
    puts("Five-track edits, COPY/undo, offsets, repeats, dry rests, tails, insert, recall and validation passed");
}
