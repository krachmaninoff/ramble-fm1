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
int main(void){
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
    press(EDIT);int step=audio.step;unsigned before=audio.frames;
    press(PLAY);play_frames(12288);assert(audio.run&&audio.preview&&audio.frames==before+12288&&audio.step>step&&meters[1]>0);
    press(PLAY);play_frames(512);assert(audio.run&&!preview_line());press(PANIC);
    init();press(EDIT);press(PLAY);press(REC);play_frames(44100*2);
    const Take *t=&takes[slots[0]];
    assert(!audio.run&&!audio.frames&&audio.record<0&&t->n>1000&&t->cuts.count&&!strcmp(t->origin.text,"CATCH THE LIGHT"));
    spoken(ROWAN,"build/Rowan.pcm");spoken(MARA,"build/Mara.pcm");spoken(ELLIS,"build/Ellis.pcm");
    puts("Direct line monitor: silent transport, long draft, live beat, unchanged mix and queue, marked take passed");
}
