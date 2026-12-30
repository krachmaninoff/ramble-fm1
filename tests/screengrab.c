/* One uninterrupted minute at 120 BPM. Use the same input paths and audio
   clock as the instrument. No player saves or pre-rendered audio. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#include "core.h"

static void press(int key){action(key,1);}
static void track(int t){action(TRACK,t-ui.track);assert(ui.track==t);}
static void choose(const char *word){
    assert(ui.edit&&!ui.grid);
    for(int i=0;i<(int)ui.choices.count;i++)if(!strcmp(ui.choices.word[i],word)){
        action(SELECT,i-ui.choice);assert(ui.choice==i);return;
    }
    fprintf(stderr,"Missing suggestion: %s\n",word);assert(0);
}
static void preview(int profile){
    assert(!preview_line());action(VOICE,profile-project.bank[0].profile);
    assert(project.bank[0].profile==profile);press(PLAY);
}
static void start(void){
    init();track(1);action(KNOB,20);action(KNOB+1,7);action(KNOB+3,3);
    track(3);action(SELECT,SUB);press(STEPS);action(KNOB+2,19);press(EDIT);
    action(VOICE,REESE-tone_dial(1,0,0));press(MIX);action(KNOB,-20);
    track(1);action(KNOB,-35);press(HOME);
    press(SONG);action(KNOB,REST);press(SELECT);action(KNOB,REST);press(HOME);
    press(EDIT);while(project.bank[0].n)press(ERASE);press(EDIT);
    assert(project.bpm==120&&project.order[0]==REST&&project.order[1]==REST);
    press(PLAY);press(EDIT);
}
static void perform(int f){
    switch(f){
    /* Pick F, E, E on the grid, then let the recommendations finish the line. */
    case 0:action(VOICE,-2);action(KNOB,64-project.bank[0].k[0]);press(GRID);break;
    case 5:case 8:case 11:case 14:case 17:press(KNOB);break;
    case 25:press(ACCEPT);break;
    case 36:action(KNOB,-1);break;
    case 45:case 58:press(ACCEPT);break;
    case 70:assert(ui.grid&&!strcmp(project.bank[0].text,"FEE"));press(GRID);choose("FEEL");break;
    case 93:press(ACCEPT);break;
    case 106:choose("THE");break;
    case 125:press(ACCEPT);break;
    case 136:choose("BASS");break;
    case 151:choose("BEAT");break;
    case 170:press(ACCEPT);break;
    case 185:press(ERASE);press(GRID);break;
    case 189:case 193:case 197:press(KNOB+1);break;
    case 201:action(KNOB,-2);break;
    case 212:press(ACCEPT);break;
    case 230:press(GRID);assert(!strcmp(project.bank[0].text,"FEEL THE BEAT?"));break;
    /* Same speaker, words and dials. Only the punctuation changes. */
    case 240:preview(MARA);break;
    case 279:assert(!preview_line());press(GRID);press(ERASE);break;
    case 283:press(KNOB);break;
    case 289:press(ACCEPT);break;
    case 296:press(GRID);assert(!strcmp(project.bank[0].text,"FEEL THE BEAT!"));break;
    case 300:preview(MARA);break;
    case 360:preview(ROWAN);break;
    case 420:preview(ELLIS);break;
    case 477:press(EDIT);press(SONG);action(SELECT,-ui.bar);break;
    case 495:action(KNOB,-REST);break;
    case 512:press(SELECT);break;
    case 527:action(KNOB,1-REST);break;
    case 548:assert(project.order[0]==0&&project.order[1]==1);press(HOME);press(PHRASES);break;
    case 576:press(HOME);break;
    /* Catch the first line cleanly. The same take feeds all three engines. */
    case 600:press(REC);assert(audio.record==0&&feed==-1);break;
    case 654:press(REC);assert(ui.track==2&&takes[slots[0]].cuts.count>=3);
        assert(takes[slots[0]].origin.profile==ELLIS);
        assert(!strcmp(takes[slots[0]].origin.text,"FEEL THE BEAT!"));break;
    case 660:press(MIX);track(0);press(ACCEPT);break;
    case 688:press(MIX);track(2);press(KNOB+2);press(ACCEPT);break;
    case 720:press(VOICE);action(NOTE,0);break;
    case 735:action(NOTE,7);break;
    case 750:action(NOTE,12);break;
    case 765:action(VOICE,-1);action(NOTE,0);break;
    case 780:press(SELECT);assert(project.patch[0].mode==GRAIN);break;
    case 826:press(ACCEPT);assert(project.patch[0].freeze);break;
    case 873:press(DETAIL);break;
    case 897:action(DETAIL,0);break;
    case 900:press(SELECT);press(KNOB);break;
    case 924:press(KNOB);assert(project.patch[0].ratio==2);break;
    case 958:action(KNOB+2,-7);break;
    case 988:action(KNOB+3,18);break;
    /* Shape the pad, print it with the groove, then play the print. */
    case 1020:press(FX);press(KNOB);break;
    case 1080:press(FX);action(KNOB,38);press(DETAIL);press(KNOB+1);press(KNOB);break;
    case 1110:action(DETAIL,0);break;
    case 1140:press(FX);action(KNOB,55);break;
    case 1154:press(ACCEPT);break;
    case 1183:press(ACCEPT);break;
    case 1200:press(MIX);track(4);break;
    case 1260:press(REC);assert(feed==-2&&audio.record==2);break;
    case 1320:assert(audio.record<0&&takes[slots[2]].n==CAP&&takes[slots[2]].peak);press(PLAY);press(KNOB+2);press(ACCEPT);break;
    case 1378:action(NOTE,7);break;
    case 1410:press(ACCEPT);press(HOME);press(MIX);press(ACCEPT);press(MIX);track(1);press(PLAY);break;
    case 1424:press(FILL);break;
    case 1470:track(3);press(STEPS);break;
    case 1500:action(KNOB+1,7);action(DRUM,5);break;
    case 1530:press(EDIT);press(EUCLID);action(KNOB+1,3);press(ACTIVATE);break;
    case 1560:action(KNOB+2,3);break;
    case 1590:press(ACTIVATE);press(HOME);track(3);press(MORPH);press(SELECT);
        action(KNOB,-67);action(KNOB+1,67);press(KNOB+3);press(ACCEPT);break;
    case 1660:press(HOME);press(SCOPE_VIEW);break;
    case 1725:press(HOME);action(VOICE,PULSE_VOICE-project.bank[0].profile);break;
    case 1794:press(PANIC);break;
    }
    if(f>=339&&f<357&&f%3==0)press(KNOB);
    if(f>=363&&f<387&&f%3==0)action(KNOB+1,-1);
    if(f>=396&&f<414&&f%3==0)press(KNOB+2);
    if(f>=426&&f<459&&f%3==0)action(KNOB+3,2);
    if(f>=786&&f<822&&f%2==0)action(KNOB,-2);
    if(f>=828&&f<870&&f%3==0){action(KNOB+1,3);action(KNOB+2,2);}
    if(f>=1030&&f<1076&&f%2==0)action(KNOB+1,f<1052?-4:4);
}
int main(void){
#ifdef _WIN32
    assert(_setmode(_fileno(stdout),_O_BINARY)!=-1);
#endif
    start();float peak=0;unsigned sounded=0;
    for(int f=0;f<1800;f++){
        perform(f);
        if(f>=780&&f<1020)assert(heads[0].running);
        int16_t block[1470*2];
        for(int pos=0;pos<1470;){
            int n=1470-pos;if(n>FRAMES)n=FRAMES;
            float *s=render(n);
            for(int j=0;j<n;j++){
                float l=s[j],r=second[j];assert(l<1&&l>-1&&r<1&&r>-1);
                if(l>peak)peak=l;if(l< -peak)peak=-l;
                if(l>.001f||l<-.001f)sounded++;
                block[2*(pos+j)]=l*32767;block[2*(pos+j)+1]=r*32767;
            }
            pos+=n;
        }
        assert(fwrite(draw(8000+f*1000/30),2,57600,stdout)==57600);
        assert(fwrite(block,2,2940,stdout)==2940);
    }
    assert(sounded>RATE*40&&peak>.1f);
    fprintf(stderr,"60s native display, peak %.3f, %u active samples\n",peak,sounded);
}
