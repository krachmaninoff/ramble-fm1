/* Local studio captures. Only synthetic examples; no radio or saved projects. */
#include "core.h"
#include "duet.h"
#include <stdio.h>
#undef NDEBUG
#include <assert.h>

static void press(int key){action(key,1);}

int main(void){
    FILE *video=fopen("build/tour.rgb","wb"),*sound=fopen("build/tour.pcm","wb");
    assert(video&&sound);
    init();
    float voice=0,drums=0,preview[3]={0},beat=0;
    for(int f=0;f<1320;f++){
        switch(f){
        case 0:press(MIX);break;
        case 24:press(SOLO);break;
        case 60:press(PLAY);break;
        case 108:press(HOME);break;
        case 198:press(MIX);break;
        case 204:action(SOLO,-1);break;
        case 236:press(TRACK);press(ACCEPT);break;
        case 276:press(ACCEPT);break;
        case 300:press(PANIC);press(HOME);press(SOURCES);break;
        case 319:press(FAVORITE);break;
        case 336:press(ACCEPT);break;
        case 350:press(SELECT);break;
        case 408:action(KNOB+1,3);action(SELECT,RHODES);press(FAVORITE);press(ACCEPT);break;
        case 454:action(KNOB+1,2);press(SHUFFLE);break;
        case 480:press(DETAIL);action(KNOB+1,-1);action(KNOB+2,2);break;
        case 516:action(DETAIL,0);press(REC);break;
        case 552:press(REC);assert(takes[slots[0]].n>0);break;
        case 564:press(ACCEPT);break;
        case 600:press(PANIC);press(MANAGE);break;
        case 626:press(SELECT);break;
        case 644:press(SELECT);break;
        case 662:press(SELECT);break;
        case 680:press(SELECT);press(ACCEPT);assert(ui.confirming&&!ui.agree);break;
        case 708:press(HOME);assert(takes[slots[0]].n);break;
        case 720:session.page=1;break;
        case 747:session.choice=1;break;
        case 780:
            duet_open(&session.sync,GUEST,111);session.stage=FIND;session.found=1;
            __builtin_memcpy(session.name,"RAMBLE-1234",12);break;
        case 837:session.stage=KEY;break;
        case 930:session.group=2;break;
        /* Use an untouched project: solo, gate and monitor settings must
           not be responsible for the silence around the first two lines. */
        case 960:session=(Session){0};init();break;
        case 986:press(ACCEPT);break;
        case 1060:assert(!preview_line());press(SELECT);break;
        case 1080:press(EDIT);break;
        case 1095:action(VOICE,MARA-project.bank[ui.focus].profile);break;
        case 1110:press(PLAY);break;
        case 1170:assert(!preview_line());press(EDIT);break;
        case 1200:press(PLAY);break;
        case 1240:press(ACCEPT);break;
        case 1316:press(PLAY);break;
        }
        if(f>=845&&f<925&&(f-845)%10==0){
            int i=(f-845)/10;session.group=i/4;session.pass[i]="abcd2345"[i];session.typed=i+1;
        }
        int16_t pcm[2940];
        for(int pos=0;pos<1470;){
            int n=1470-pos;if(n>FRAMES)n=FRAMES;
            float *s=render(n);
            for(int j=0;j<n;j++){pcm[2*(pos+j)]=s[j]*32767;pcm[2*(pos+j)+1]=second[j]*32767;}
            if(f>=60&&f<204){
                /* The fader approaches zero exponentially. Check at output precision. */
                for(int track=1;track<5;track++)assert(strip_pcm[track]<1.f/8388608&&strip_pcm[track]>-1.f/8388608);
                voice+=strip_pcm[0]*strip_pcm[0];
            }
            if(f>=204&&f<236)drums+=strip_pcm[1]*strip_pcm[1];
            if(f>=960&&f<1200){
                assert(!audio.run&&!audio.frames&&!audio.drum&&!audio.clock);
                for(int k=1;k<LANES;k++)assert(!strip_pcm[k]);
            }
            if(f>=960&&audio.preview)preview[(f-960)/120]+=strip_pcm[0]*strip_pcm[0];
            if(f>=1200&&f<1316){
                assert(audio.run&&audio.frames==(unsigned)((f-1200)*1470+pos+n));
                if(audio.preview)beat+=strip_pcm[1]*strip_pcm[1];
            }
            pos+=n;
        }
        assert(fwrite(pcm,2,2940,sound)==2940);
        assert(fwrite(draw(8000+f*1000/30),2,57600,video)==57600);
    }
    assert(voice>.01f&&drums>.01f);
    assert(preview[0]>.01f&&preview[1]>.01f&&preview[2]>.01f&&beat>.001f);
    assert(!fclose(video)&&!fclose(sound));
    puts("Tour: direct SEL and editor PLAY, live preview, solo, mute, source capture, project cancellation and simulated join");
}
