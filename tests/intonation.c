/* Listen to identical words with a single changed punctuation mark.
   Measure the sounding part separately so extra silence cannot pass as
   a change of inflection. All four takes use the same render gain. */
#undef NDEBUG
#include "speech.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    unsigned duration,pause,voiced;
    double power,peak,landing;
} Reading;

static Reading read_line(unsigned style,char mark,FILE *preview){
    char text[]="WE ARE READY. WE CAN GO.";
    const unsigned stop=12;
    assert(text[stop]=='.');text[stop]=mark;
    Phrase p;Speech s;int k[]={64,48,64,15};
    assert(phrase_compile(&p,text,strlen(text)));
    speech_start(&s,&p);s.profile=style;
    Reading r={0};unsigned total=0;
    while(s.playing){
        PhoneEvent ev=p.events[s.cursor];float x;
        speech_render(&s,k,&x,1);assert(isfinite(x)&&fabsf(x)<1&&++total<44100*6);
        if(ev.index<stop){
            r.duration++;
            if(ev.index>=7&&strchr("AEIOUaeiou@VR",ev.phone)){
                double hz=s.pitch*44100.;
                if(hz>r.peak)r.peak=hz;
                r.landing=hz;r.power+=x*x;r.voiced++;
            }
        }else if(ev.index==stop)r.pause++;
        if(preview){int16_t sample=(int16_t)(x*32767);assert(fwrite(&sample,2,1,preview)==1);}
    }
    if(preview){static const int16_t gap[16538]={0};assert(fwrite(gap,1,sizeof gap,preview)==sizeof gap);}
    assert(r.voiced&&r.power>0&&r.pause);r.power=sqrt(r.power/r.voiced);
    printf("%u %c | clause %4.0f ms, pause %3.0f ms, READY peak %.1f Hz, last %.1f Hz, RMS %.4f\n",
           style,mark,r.duration/44.1,r.pause/44.1,r.peak,r.landing,r.power);
    return r;
}
int main(void){
    setbuf(stdout,NULL);
    FILE *f=fopen("build/Punctuation.pcm","wb");assert(f);
    for(unsigned style=DEADPAN;style<SPEECH_PROFILES;style++){
        Reading r[4];
        for(int i=0;i<4;i++)r[i]=read_line(style,",.!?"[i],style==MARA?f:NULL);
        if(style==DEADPAN){
            for(int j=1;j<4;j++)assert(r[j].peak==r[0].peak&&r[j].landing==r[0].landing);
            continue;
        }
        if(style<ROWAN){
            assert(r[0].pause<r[2].pause&&r[2].pause<r[3].pause&&r[3].pause<r[1].pause);
            assert(r[0].landing>r[1].landing&&r[3].landing>r[0].landing);
            assert(r[2].peak>r[1].peak&&r[2].landing<r[2].peak);
            continue;
        }
        /* Verify audible differences on the word, not just punctuation
           token durations. Keep the question inside a conversational range. */
        assert(r[0].pause<r[2].pause&&r[2].pause<r[3].pause&&r[3].pause<r[1].pause);
        assert(r[0].duration<r[1].duration&&r[0].landing>r[1].landing*1.05);
        assert(r[2].power>r[1].power*1.08&&r[2].peak>r[1].peak*1.04);
        assert(r[2].landing<r[2].peak*.9);
        assert(r[3].landing>r[0].landing&&r[3].landing<r[1].landing*1.2);
    }
    assert(!fclose(f));
}
