/* One uninterrupted minute. 100 BPM, 72 video frames per bar. All sound,
   including the sustained layer, comes from the live instrument. */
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
        action(SELECT,i-ui.choice);return;
    }
    fprintf(stderr,"Missing suggestion: %s\n",word);assert(0);
}
static void note(int step,int pitch){
    assert(ui.steps);action(KNOB+1,pitch-ui.note);action(DRUM,step);
}
static void mute(int t){assert(ui.bus==1);track(t);press(ACCEPT);}
static void tone(int voice){
    int i=ui.track-2;assert(i>=0&&project.patch[i].mode==SUB);
    action(VOICE,voice-tone_dial(i,0,0));
}
static void perform(int f){
    /* A question over a pulse. Build the first word on the hardware grid,
       finish with suggestions, then print the emphatic answer. */
    switch(f){
    case 0:assert(empty_drums()&&!project.bank[0].n);break;
    case 10:press(EDIT);break;
    case 17:press(GRID);break;
    case 22:action(KNOB,22);break;
    case 26:press(ACCEPT);break;
    case 30:action(KNOB,-22);break;
    case 34:press(ACCEPT);break;
    case 38:press(GRID);action(TYPE,'K');break;
    case 42:choose("WAKE");break;
    case 50:press(ACCEPT);choose("THE");break;
    case 56:press(ACCEPT);break;
    case 59:action(TYPE,'C');break;
    case 62:action(TYPE,'I');choose("CITY");break;
    case 69:press(ACCEPT);break;
    case 75:press(ERASE);press(GRID);action(KNOB+1,3);action(KNOB,2);break;
    case 84:press(ACCEPT);break;
    case 90:press(GRID);action(VOICE,-2);action(KNOB,-12);break;
    case 108:assert(!strcmp(project.bank[0].text,"WAKE THE CITY?"));press(LINE_BEAT);break;
    case 151:press(ERASE);press(GRID);press(KNOB);break;
    case 162:press(ACCEPT);press(GRID);break;
    case 180:assert(!strcmp(project.bank[0].text,"WAKE THE CITY!"));action(REC,3);break;
    case 239:assert(can_chop()&&ui.track==2&&takes[slots[0]].cuts.count>=4);press(CHOP);break;

    /* Answer the last cut an octave down, then pitch the pickup into the
       backbeat. Change the pocket underneath, keeping the phrase intact. */
    case 265:action(VOICE,2);break;
    case 277:note(8,-5);break;
    case 291:action(VOICE,2);note(14,7);break;
    case 306:action(KNOB+3,36);break;
    case 326:track(1);break;
    case 344:action(KNOB+1,5);action(KNOB+3,4);break;
    case 370:action(DRUM,6);break;
    case 388:action(SELECT,2);action(DRUM,7);action(DRUM,15);break;
    case 410:press(FILL);break;
    case 431:track(4);break;
    case 443:action(SELECT,SUB);tone(DEEP_BASS);action(KNOB+1,25);break;
    case 457:press(STEPS);note(0,-2);break;
    case 470:note(6,5);break;
    case 484:note(9,1);break;
    case 498:note(13,-4);break;
    case 521:press(STEPS);press(MIX);action(KNOB,-17);break;
    case 545:track(2);action(KNOB,-19);action(KNOB+1,-28);action(KNOB+2,29);break;
    case 566:press(FX);press(FX);action(KNOB+1,20);action(KNOB+2,12);break;
    case 590:press(DETAIL);press(KNOB);press(KNOB+1);break;

    /* A second speaker. The dry print is heard once against the first
       pattern, then a single tap suspends the voice over the bass. */
    case 610:action(DETAIL,0);press(HOME);press(NEW_LINE);assert(ui.focus==1);break;
    case 666:action(VOICE,-3);action(KNOB,-11);break;
    case 684:assert(!strcmp(project.bank[1].text,"INTO THE NIGHT."));action(REC,3);break;
    case 748:assert(ui.track==3&&can_chop());press(DRONE_VIEW);break;
    case 780:action(KNOB+1,-2);break;
    case 804:action(KNOB+2,11);break;
    case 828:press(MIX);action(KNOB+1,32);break;
    case 852:track(1);press(MIX);press(FILL);break;
    case 892:track(4);tone(REESE);break;
    case 922:press(MIX);break;

    /* Subtract one layer at a time. Leave the cloud and a chord made
       from the former bass track, then bring the words back in space. */
    case 954:mute(2);break;
    case 972:mute(1);break;
    case 991:track(4);press(MIX);press(STEPS);press(ACCEPT);break;
    case 1010:press(STEPS);tone(HALO);press(DETAIL);press(KNOB+2);break;
    case 1026:action(DETAIL,0);press(MIX);action(KNOB+3,74);press(MIX);break;
    case 1044:action(NOTE,-2);break;
    case 1080:action(NOTE,5);break;
    case 1116:action(NOTE,1);break;
    case 1152:action(NOTE,-4);break;
    case 1168:press(HOME);break;
    case 1188:press(ACCEPT);break;
    case 1228:track(4);press(DETAIL);action(KNOB+2,-1);action(DETAIL,0);tone(DEEP_BASS);break;
    case 1240:press(STEPS);press(ACCEPT);break;
    case 1244:note(3,10);break;
    case 1248:note(11,8);break;
    case 1251:press(STEPS);press(MIX);action(KNOB+3,-74);break;
    case 1259:mute(1);mute(2);break;

    /* Last six bars: the bass returns, hats open up, chops stretch out
       of time and snap back. A final unaccompanied answer and FX decay. */
    case 1284:track(1);press(MIX);press(KNOB+2);break;
    case 1320:track(2);press(STEPS);break;
    case 1348:press(KNOB+2);break;
    case 1392:press(KNOB+2);break;
    case 1424:action(KNOB+2,-2);break;
    case 1443:press(STEPS);track(1);press(FILL);break;
    case 1480:press(SCOPE_VIEW);break;
    case 1540:press(HOME);press(MIX);break;
    case 1584:mute(4);break;
    case 1620:mute(1);break;
    case 1656:mute(2);break;
    case 1664:press(HOME);action(SELECT,-1);break;
    case 1692:press(PLAY);press(ACCEPT);break;
    }
    if(f>=618&&f<663&&(f-618)%3==0)action(TYPE,"INTO THE NIGHT."[(f-618)/3]);
}
int main(int argc,char **argv){
    /* Feed the manual from the same performance, without keeping the
       full raw movie in a normal build. Keep the order in screens.py. */
    static const int shots[]={4,45,80,122,192,232,296,412,503,796,1098,1699};
    FILE *stills=NULL;unsigned shot=0;
    if(argc>1){
        assert(argc==2&&!strcmp(argv[1],"--stills"));
        stills=fopen("build/first.rgb","wb");assert(stills);
    }
#ifdef _WIN32
    assert(_setmode(_fileno(stdout),_O_BINARY)!=-1);
#endif
    empty_project();float peak=0;unsigned sounded=0;double energy=0,side=0;
    for(int f=0;f<1800;f++){
        perform(f);
        if(f>=108&&f<1692)assert(audio.run&&audio.frames==(unsigned)(f-108)*1470);
        int16_t block[1470*2];
        for(int pos=0;pos<1470;){
            int n=1470-pos;if(n>FRAMES)n=FRAMES;
            float *s=render(n);
            for(int j=0;j<n;j++){
                float l=s[j],r=second[j];assert(l<1&&l>-1&&r<1&&r>-1);
                float a=l<0?-l:l,b=r<0?-r:r;if(a>peak)peak=a;if(b>peak)peak=b;
                if(a>.001f||b>.001f)sounded++;
                energy+=l*l+r*r;side+=(l-r)*(l-r);
                block[2*(pos+j)]=l*32767;block[2*(pos+j)+1]=r*32767;
            }pos+=n;
        }
        if(f>=108&&(f-107)%72==0){
            fprintf(stderr,"bar %02d energy %7.1f side %6.1f\n",(f-107)/72,energy,side);
            assert(energy>1);energy=side=0;
        }
        uint16_t *lcd=draw(8000+f*1000/30);
        if(stills){
            if(shot<sizeof shots/sizeof *shots&&f==shots[shot]){
                assert(fwrite(lcd,2,57600,stills)==57600);shot++;
            }
        }else{
            assert(fwrite(lcd,2,57600,stdout)==57600);
            assert(fwrite(block,2,2940,stdout)==2940);
        }
    }
    assert(!audio.run&&!preview_line()&&sounded>RATE*40&&peak>.1f);
    if(stills)assert(shot==sizeof shots/sizeof *shots&&!fclose(stills));
    fprintf(stderr,"60s native display, peak %.3f, %u active samples\n",peak,sounded);
}
