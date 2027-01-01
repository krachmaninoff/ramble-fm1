#include "core.h"
#include <stdio.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>
static void press(int key){action(key,1);}
static float play_frames(int n){
    float energy=0;
    while(n){int count=n<FRAMES?n:FRAMES;render(count);n-=count;
        for(int i=0;i<count;i++)energy+=samples[i]*samples[i];}
    return energy;
}
/* Render through the same dry SEL monitor as the device, with no external
   voice input, accompaniment, normalization or postprocessing. */
static void spoken(int profile,const char *path){
    static const char *lines[]={"HELLO. CAN YOU HEAR ME?", "THE SUN IS GOING DOWN.",
        "WHERE ARE YOU GOING?", "I WILL SEE YOU IN THE MORNING.", "GOOD NIGHT."};
    FILE *f=fopen(path,"wb");assert(f);
    init();action(VOICE,profile);
    const int controls[]={64,48,64,15};
    for(int k=0;k<4;k++)action(KNOB+k,controls[k]-project.bank[0].k[k]);
    for(unsigned i=0;i<sizeof lines/sizeof *lines;i++){
        press(EDIT);while(project.bank[0].n)press(ERASE);
        for(const char *p=lines[i];*p;p++)action(TYPE,*p);
        press(EDIT);press(ACCEPT);int count=0;
        do{
            render(FRAMES);assert(!audio.run&&++count<1200);
            for(int j=0;j<FRAMES;j++){
                assert(samples[j]==second[j]&&samples[j]>-1&&samples[j]<1);
                int16_t v=(int16_t)(samples[j]*32767);
                assert(fwrite(&v,2,1,f)==1);
            }
        }while(preview_line());
        assert(count>30&&audio.current.line.profile==profile);
        assert(!strcmp(audio.current.line.text,lines[i]));
        static const int16_t rest[11025]={0};assert(fwrite(rest,2,11025,f)==11025);
    }
    assert(!fclose(f));
    press(ACCEPT);press(REC);play_frames(2*RATE);
    const Take *take=&takes[slots[0]];
    assert(take->origin.profile==profile&&take->n>1000&&take->cuts.count>=2);
    assert(!strcmp(take->origin.text,"GOOD NIGHT.")&&pack()>0&&storage()[3]==14);
}
static void whole_line(void){
    const char *line="THE LAST TRAIN LEFT THE STATION AND THE STREETS ARE EMPTY NOW.";
    for(int v=0;v<SPEECH_PROFILES;v++){
        empty_project();press(EDIT);action(VOICE,v);
        for(const char *p=line;*p;p++)action(TYPE,*p);
        press(PLAY);int frames=0;
        while(preview_line()){render(1);assert(++frames<30*RATE);}
        assert(frames>2*RATE);action(REC,3);int expected=print_length();
        play_frames(frames+256);assert(ui.track==2&&audio.record<0);
        const Take *t=&takes[slots[0]];int stride=take_stride(t);
        assert(t->stride&&expected==frames/stride&&t->n==(unsigned)(frames-1)/stride);
        assert(!strcmp(t->origin.text,line)&&t->cuts.count>8);
        int n=pack();assert(n>0&&storage()[3]==15);
        static uint8_t bytes[2*CAP];unsigned used=take_bytes(t);memcpy(bytes,t->pcm,used);
        init();assert(unpack(n)&&!audio.run&&take_bytes(&takes[slots[0]])==used);
        assert(!memcmp(bytes,takes[slots[0]].pcm,used));
        action(TRACK,2);press(ACCEPT);assert(play_frames(frames-512)>1&&heads[0].running);
        play_frames(1024);assert(!heads[0].running);
        if(v==MARA){
            Patch original=project.patch[0];press(DRONE_VIEW);
            for(int j=1;j<=3;j++){
                assert(atmosphere(0)==j&&play_frames(3*RATE)>1&&heads[0].running);
                assert(play_frames(RATE)>1);if(j<3)press(SELECT);
            }
            press(DRONE_VIEW);assert(!atmosphere(0)&&!memcmp(&original,&project.patch[0],sizeof original));
            press(DRONE_VIEW);int size=pack();init();assert(size>0&&unpack(size)&&atmosphere(0)==1&&!sounding());
            action(TRACK,2);press(ACCEPT);assert(play_frames(RATE)>1);press(PANIC);
        }
        printf("Whole line %d: %d frames, stride %d, %d bytes\n",v,frames,stride,n);
    }
}
int main(void){
    whole_line();
    empty_project();assert(ui.welcome&&empty_drums()&&!project.bank[0].n&&!audio.run);
    press(EDIT);action(TYPE,'A');press(LINE_BEAT);assert(audio.run&&!empty_drums());
    press(LINE_BEAT);press(UNDO);assert(empty_drums()&&project.bank[0].n==1);
    press(HOME);action(MANAGE,2);assert(ui.operation==NEW_SONG);press(ACCEPT);press(ACCEPT);
    assert(!ui.confirming&&project.bank[0].n==1);press(ACCEPT);press(SELECT);press(ACCEPT);
    assert(empty_drums()&&!project.bank[0].n);press(ACCEPT);assert(project.bank[0].n==15&&!audio.run);
    init();press(NEW_LINE);assert(ui.focus==2&&ui.edit&&!project.bank[2].n);
    press(REC);assert(ui.notice==NO_WORDS&&audio.record<0);
    action(TYPE,'G');action(TYPE,'O');action(TYPE,'?');press(LINE_BEAT);
    assert(play_frames(8000)>1&&audio.run&&audio.audition==3&&audio.id==2&&meters[1]>0);
    press(LINE_BEAT);assert(!audio.run&&ui.edit);
    press(ADD_BAR);assert(ui.song&&ui.bar==2&&project.length==3&&project.order[2]==2);
    press(UNDO);assert(project.length==2&&project.order[2]==REST&&ui.bar==1);
    press(HOME);press(REC);assert(audio.record==0&&!audio.run);play_frames(2*RATE);
    assert(ui.track==2&&takes[slots[0]].n>1000&&!strcmp(takes[slots[0]].origin.text,"GO?"));
    assert(!strcmp(project.bank[2].text,"GO?")&&takes[slots[0]].cuts.count);
    assert(can_chop());press(CHOP);assert(ui.steps&&audio.run&&!can_chop());
    assert(play_frames(8000)>1&&audio.id==REST&&meters[2]>0&&!audio.speech.playing&&!audio.preview);
    action(KNOB+2,1);action(KNOB+3,100);play_frames(RATE/2);
    assert(project.mix.channel[2].plate==100&&heads[0].mode==GRAIN&&audio.run);
    action(KNOB+2,1);play_frames(RATE/2);assert(heads[0].mode==STRETCH);
    action(KNOB+2,-2);action(KNOB+3,-100);play_frames(RATE/2);assert(heads[0].mode==CLIP);
    action(DETAIL,1);action(DRUM,0);assert(!lane_step(2,0,0,0));press(UNDO);action(DETAIL,0);
    assert(lane_step(2,0,0,0)&&lane_slice(2,0,0)==1);
    int step=audio.step;unsigned before=audio.frames;
    press(NEW_LINE);assert(ui.focus==3&&ui.edit&&!ui.track&&!ui.steps&&audio.run);
    for(const char *p="AFTER THE RAIN";*p;p++)action(TYPE,*p);
    press(REC);play_frames(2*RATE);assert(ui.track==3&&can_chop());
    assert(!strcmp(takes[slots[1]].origin.text,"AFTER THE RAIN"));
    assert(takes[slots[1]].cuts.count>=3&&audio.frames>before);
    before=audio.frames;press(CHOP);assert(audio.frames==before&&ui.steps);
    assert(project.part[0].enabled&&project.part[1].enabled);
    int hit=0;while(hit<16&&!lane_step(3,0,0,hit))hit++;
    assert(hit<16);int cut=lane_slice(3,0,hit);action(VOICE,2);action(DRUM,hit);
    assert(lane_slice(3,0,hit)!=cut);press(UNDO);assert(lane_slice(3,0,hit)==cut);
    play_frames(3*RATE);press(PLAY);assert(!audio.run);int size=pack();assert(size>0);
    init();assert(unpack(size)&&!audio.run&&lane_slice(3,0,hit)==cut&&project.part[0].enabled);
    assert(has_beat());press(BEAT_RECALL);assert(play_frames(8000)>1&&audio.run&&audio.id==REST);press(PLAY);
    action(TRACK,3);press(STEPS);press(PLAY);play_frames(1000);assert(audio.id==REST);press(PANIC);
    press(HOME);press(MIX);action(SELECT,-1);assert(ui.bus==1&&ui.track==4);
    init();project.mix.channel[0].flags=MUTED;project.mix.channel[1].flags=SOLOED;
    project.bpm=180;project.part[0].step[0]=25;project.part[0].enabled=1;project.patch[0].mode=SUB;
    audio.queued=1;Project saved=project;press(ACCEPT);
    assert(play_frames(8000)>1&&!audio.run&&audio.preview==1&&!ui.edit);
    assert(!audio.frames&&!audio.clock&&!audio.kick&&!audio.snare&&!audio.hat&&!heads[0].running);
    assert(!meters[1]&&!meters[2]&&audio.queued==1&&!memcmp(&saved,&project,sizeof saved));
    press(ACCEPT);play_frames(512);assert(!preview_line()&&!play_frames(4096));
    action(NEXT,2);press(EDIT);press(PLAY);assert(!audio.run&&!preview_line()&&ui.notice==NO_WORDS);
    for(const char *p="THE SOUND OF THE RAIN IS FALLING ON MY WINDOW AGAIN";*p;p++)action(TYPE,*p);
    press(GRID);press(PLAY);play_frames(256);assert(ui.grid&&audio.preview==3);
    press(GRID);int n=audio.current.line.n;action(TYPE,'!');assert(audio.current.line.n==n);
    assert(play_frames(60000)>1&&audio.preview&&audio.queued==1&&!audio.frames&&!meters[1]);
    for(int i=0;i<4000&&preview_line();i++)render(256);
    assert(!preview_line()&&!play_frames(44100)&&!audio.run&&!audio.frames&&ui.caret[2]==n+1);
    press(EDIT);press(PLAY);render(128);assert(audio.run&&audio.bar==1&&audio.kick>0);
    press(EDIT);step=audio.step;before=audio.frames;
    press(PLAY);play_frames(12288);assert(audio.run&&audio.preview&&audio.frames==before+12288&&audio.step>step&&meters[1]>0);
    press(PLAY);play_frames(512);assert(audio.run&&!preview_line());press(PANIC);
    init();press(EDIT);press(PLAY);press(REC);play_frames(44100*2);
    const Take *t=&takes[slots[0]];
    assert(!audio.run&&!audio.frames&&audio.record<0&&t->n>1000&&t->cuts.count&&!strcmp(t->origin.text,"CATCH THE LIGHT"));
    spoken(ROWAN,"build/Rowan.pcm");spoken(MARA,"build/Mara.pcm");spoken(ELLIS,"build/Ellis.pcm");
    puts("Direct line monitor: silent transport, long draft, live beat, unchanged mix and queue, marked take passed");
}
