/* Last Signal. A single native performance, starting from an empty project.
   No imported audio or preset song. The late rhythm section is at 120 BPM. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#include "core.h"

enum { START=1200, DRUMS_IN=1440, CUT=2520, END=2700 };
static const char *const script[]={"CAN YOU HEAR ME?","THE LAST STAR WENT OUT.",
    "WE TAUGHT THE DARK TO SING.","GIVE IT A HEARTBEAT!","I CAN HEAR YOU."};
static void press(int key){action(key,1);}
static void turn(int key,int delta){if(delta)action(key,delta);}
static void track(int t){turn(TRACK,t-ui.track);assert(ui.track==t);}
static void dial(int k,int d){turn(KNOB+k-1,d);}
static void voice(int id){turn(VOICE,id-project.bank[ui.focus].profile);}
static void tone(int id){assert(ui.track==4&&project.patch[2].mode==SUB);turn(VOICE,id-tone_dial(2,0,0));}
static void type_at(int f,int start,int line,int speed){
    int t=f-start;
    if(t>=0&&!(t%speed)&&t/speed<(int)strlen(script[line])){
        assert(ui.edit&&ui.focus==line);action(TYPE,script[line][t/speed]);
    }
}
static void choose(const char *word){
    assert(ui.edit&&!ui.grid);
    for(int i=0;i<(int)ui.choices.count;i++)if(!strcmp(ui.choices.word[i],word)){
        turn(SELECT,i-ui.choice);return;
    }
    fprintf(stderr,"Missing suggestion: %s\n",word);assert(0);
}
static void speak(int line,int print){
    assert(ui.focus==line&&!strcmp(project.bank[line].text,script[line]));
    assert(!preview_line()&&audio.record<0);
    if(print)action(REC,3);else press(ui.edit?PLAY:ACCEPT);
    assert(preview_line()==line+1);
}
static void slice(const char *name,int syllable){
    int i=ui.track-2;assert(i>=0);
    for(int j=0;j<=2*SLICES;j++){
        Slice s=slice_info(i,project.detail[i].slice);
        if(s.name&&!strcmp(name,s.name)&&(!syllable||syllable==s.syllable))return;
        press(VOICE);
    }
    fprintf(stderr,"Missing cut %s %d\n",name,syllable);assert(0);
}
static void hit(int step,int pitch){
    assert(ui.steps&&ui.track==3);dial(2,pitch-ui.note);action(DRUM,step);
}
static void mute(int t){assert(ui.bus==1);track(t);press(ACCEPT);}
static void note(int semitones){assert(ui.track>=2&&!ui.steps&&!ui.bus);action(NOTE,semitones);}

static void transmission(int f){
    /* No clock or backing. Enter letters on the grid, accept predictions,
       then give the same question to two different speakers. */
    type_at(f,167,1,2);type_at(f,277,2,2);
    switch(f){
    case 0:assert(ui.welcome&&empty_drums());break;
    case 7:press(EDIT);break;
    case 11:press(GRID);dial(1,2);break;
    case 16:press(ACCEPT);break;
    case 20:dial(1,-2);break;
    case 24:press(ACCEPT);break;
    case 27:press(GRID);choose("CAN");break;
    case 34:press(ACCEPT);choose("YOU");break;
    case 41:press(ACCEPT);choose("HEAR");break;
    case 49:press(ACCEPT);choose("ME");break;
    case 56:press(ACCEPT);press(ERASE);break;
    case 59:press(GRID);dial(2,3);dial(1,2);break;
    case 67:press(ACCEPT);break;
    case 71:press(GRID);speak(0,0);break;
    case 113:press(EDIT);voice(MARA);break;
    case 126:speak(0,0);break;
    case 147:press(PHRASES);break;
    case 154:press(SELECT);break;
    case 161:press(ACCEPT);voice(ROWAN);break;
    case 214:press(EDIT);assert(ui.bank);press(HOME);break;
    case 219:speak(1,0);break;
    case 256:press(PHRASES);press(SELECT);break;
    case 271:press(ACCEPT);voice(HUSH);break;
    case 337:speak(2,0);break;
    case 397:voice(MARA);dial(1,-23);dial(2,-2);break;
    case 412:speak(2,1);assert(audio.record==0);break;
    }
    if(f>=114&&f<126&&!(f%2))dial(1,-2);
    if(f>=186&&f<213&&!(f%3))dial(1,-2);
}
static void suspension(int f){
    /* Listen to the cut before extending it. The first synth chord enters
       only after the isolated voice has bloomed. */
    type_at(f,1036,3,3);
    switch(f){
    case 480:assert(sample_page()&&ui.track==2);slice("SING",0);break;
    case 494:press(ACCEPT);break;
    case 509:note(7);break;
    case 524:note(12);break;
    case 540:press(DRONE_VIEW);assert(atmosphere(0)==1);break;
    case 616:note(7);break;
    case 647:press(SELECT);assert(atmosphere(0)==2);break;
    case 704:turn(SELECT,-1);break;
    case 739:note(5);break;
    case 761:note(2);break;
    case 780:note(0);break;
    case 795:press(MIX);dial(1,-25);dial(2,-23);break;
    case 818:press(FX);press(FX);press(FX);dial(2,18);break;
    case 841:press(HOME);track(4);break;
    case 856:turn(SELECT,SUB);tone(HALO);break;
    case 866:press(DETAIL);dial(3,1);break;
    case 881:action(DETAIL,0);dial(2,-24);dial(4,-11);break;
    case 888:note(-6);break;
    case 908:press(MIX);dial(2,26);dial(4,70);break;
    case 926:press(MIX);press(DETAIL);dial(3,1);action(DETAIL,0);break;
    case 933:note(-10);break;
    case 978:note(-3);break;
    case 1008:note(4);break;
    case 1023:press(HOME);press(NEW_LINE);voice(ELLIS);dial(1,-11);break;
    case 1104:speak(3,1);assert(audio.record==1);break;
    case 1172:assert(ui.track==3&&can_chop());break;
    }
    if(f>=570&&f<598&&!(f%2))dial(3,1);
    if(f>=672&&f<692&&!(f%4))dial(2,1);
}

/* Play the low counterline at exact sixteenth boundaries, independently
   of the 30 Hz LCD cadence. The second pass reaches up an octave. */
static void bass(int frame,int pos){
    int local=frame-START;
    if(local<0||frame>=CUT)return;
    int bar=local/60,sample=(local%60)*1470+pos;
    if(sample%11025&&sample%11025!=5512)return;
    int step=2*(sample/11025)+(sample%11025!=0);
    enum { R=-99 };
    static const int groove[][16]={
        {6,R,R,6,R,R,13,R,R,6,R,R,4,R,6,R},
        {2,R,R,R,R,2,R,9,R,R,14,R,9,R,R,4},
        {9,R,R,9,R,R,R,4,R,9,R,R,4,R,13,R},
        {4,R,R,R,11,R,4,R,R,R,8,R,11,8,R,4},
        {6,R,R,13,R,R,9,R,6,R,R,9,R,4,6,R},
        {2,R,9,R,R,14,R,9,R,R,2,R,4,R,9,R},
        {9,R,R,4,R,R,13,R,R,4,R,9,R,R,8,R},
        {4,R,R,11,R,13,R,R,8,R,11,R,4,R,6,R}
    };
    if((bar>=8&&bar<12)||(bar>=16&&bar<20)){
        int n=groove[bar<12?bar-8:bar-12][step];
        if(n!=R)note(n);
    }
}
static void heartbeat(int f){
    /* B speaks in fragments first. The percussion lane remains empty for
       four complete bars. Build the kick, snare and hats in that order. */
    switch(f-START){
    case 0:press(CHOP);dial(1,20);assert(audio.run&&project.bpm==120);break;
    case 16:slice("HEARTBEAT",1);break;
    case 26:hit(0,-12);break;
    case 38:slice("HEARTBEAT",2);break;
    case 48:hit(10,7);break;
    case 60:dial(4,28);break;
    case 78:press(STEPS);press(MIX);dial(1,-24);dial(2,21);dial(3,27);break;
    case 103:press(FX);press(FX);dial(2,1);dial(3,4);break;
    case 118:press(DETAIL);dial(1,1);dial(2,1);break;
    case 134:action(DETAIL,0);press(HOME);track(4);break;
    case 150:press(ACCEPT);press(DETAIL);dial(3,-2);action(DETAIL,0);tone(DEEP_BASS);break;
    case 166:press(MIX);dial(2,-26);dial(4,-70);break;
    case 174:track(2);dial(1,-34);break;
    case 185:press(MIX);track(1);dial(4,3);break;
    case 205:action(DRUM,0);break;
    case 215:action(DRUM,6);break;
    case 225:action(DRUM,10);break;
    case 246:press(SELECT);action(DRUM,4);break;
    case 261:action(DRUM,12);break;
    case 280:press(SELECT);action(DRUM,2);action(DRUM,6);break;
    case 292:action(DRUM,10);action(DRUM,14);break;
    case 320:dial(2,12);break;
    case 341:action(DRUM,3);action(DRUM,15);break;
    case 368:turn(SELECT,-2);action(DRUM,8);break;
    case 385:press(FILL);break;
    case 418:press(MIX);track(3);dial(1,-19);break;
    case 437:track(4);press(MIX);dial(2,-15);dial(4,39);break;
    case 453:tone(REESE);break;
    /* A short vacuum before the bass answers. Mute the inputs, but let
       the plate ring across the downbeat. */
    case 465:press(MIX);mute(1);mute(3);mute(2);break;
    case 480:mute(1);mute(3);mute(2);track(4);press(MIX);break;
    case 575:dial(1,18);break;
    case 610:press(SCOPE_VIEW);break;
    case 701:press(HOME);break;
    case 720:press(MIX);mute(1);mute(3);track(2);dial(1,34);break;
    case 736:press(HOME);turn(SELECT,-3);assert(!ui.focus);speak(0,0);break;
    case 783:press(PHRASES);break;
    case 800:turn(SELECT,2);break;
    case 814:press(HOME);speak(2,0);break;
    /* The answer breaks into smeared syllables, then the original
       consonants snap back against the second, busier drum pattern. */
    case 877:track(3);press(STEPS);dial(3,2);break;
    case 889:press(MIX);mute(3);track(2);dial(1,-34);break;
    case 902:press(MIX);track(1);dial(3,1);break;
    case 915:track(3);press(STEPS);dial(3,-1);break;
    case 930:dial(3,-1);press(STEPS);press(MIX);mute(3);break;
    case 945:mute(2);break;
    case 960:mute(1);mute(2);mute(3);track(4);press(MIX);tone(DEEP_BASS);dial(2,9);break;
    case 1070:tone(SLAB);break;
    case 1200:track(1);press(FILL);break;
    case 1220:press(SCOPE_VIEW);break;
    case 1260:press(HOME);press(MIX);mute(1);track(2);dial(1,29);break;
    case 1290:mute(3);break;
    case 1301:press(HOME);turn(SELECT,-2);speak(0,0);break;
    case 1342:press(PLAY);press(NEW_LINE);voice(ROWAN);dial(1,-26);break;
    case 1398:press(EDIT);press(PHRASES);break;
    case 1421:press(HOME);speak(4,0);break;
    }
    type_at(f,START+1347,4,3);
}
int main(int argc,char **argv){
    static const int shots[]={4,31,64,140,446,475,1256,1580,1728,586,952,2634};
    FILE *stills=NULL;unsigned shot=0;
    if(argc>1){
        assert(argc==2&&!strcmp(argv[1],"--stills"));
        stills=fopen("build/first.rgb","wb");assert(stills);
    }
#ifdef _WIN32
    assert(_setmode(_fileno(stdout),_O_BINARY)!=-1);
#endif
    empty_project();float peak=0;unsigned sounded=0;double energy=0,side=0;
    for(int f=0;f<END;f++){
        transmission(f);suspension(f);heartbeat(f);
        if(f>=START&&f<CUT)assert(audio.run&&audio.frames==(unsigned)(f-START)*1470);
        int16_t block[1470*2];
        for(int pos=0;pos<1470;){
            bass(f,pos);
            int n=1470-pos;if(n>FRAMES)n=FRAMES;
            int at=(f%60)*1470+pos,left=11025-at%11025;
            if(left>5513)left-=5513;
            if(left<n)n=left;
            float *s=render(n);
            if(f<DRUMS_IN)assert(!audio.kick&&!audio.snare&&!audio.hat&&!meters[1]);
            for(int j=0;j<n;j++){
                float l=s[j],r=second[j];assert(l<1&&l>-1&&r<1&&r>-1);
                float a=l<0?-l:l,b=r<0?-r:r;if(a>peak)peak=a;if(b>peak)peak=b;
                if(a>.001f||b>.001f)sounded++;
                energy+=l*l+r*r;side+=(l-r)*(l-r);
                block[2*(pos+j)]=l*32767;block[2*(pos+j)+1]=r*32767;
            }pos+=n;
        }
        if(f%60==59){
            if(!stills)fprintf(stderr,"%02ds energy %7.1f side %6.1f\n",f/30-1,energy,side);
            if(f>=615&&f<CUT)assert(energy>1);
            energy=side=0;
        }
        uint16_t *lcd=draw(8000+f*1000/30);
        if(stills){
            for(unsigned j=0;j<sizeof shots/sizeof *shots;j++)if(f==shots[j]){
                assert(!fseek(stills,(long)j*115200,SEEK_SET));
                assert(fwrite(lcd,2,57600,stills)==57600);shot++;
            }
        }else{
            assert(fwrite(lcd,2,57600,stdout)==57600);
            assert(fwrite(block,2,2940,stdout)==2940);
        }
    }
    for(int i=0;i<5;i++)assert(!strcmp(project.bank[i].text,script[i]));
    assert(!audio.run&&!preview_line()&&sounded>RATE*60&&peak>.1f);
    if(stills)assert(shot==sizeof shots/sizeof *shots&&!fclose(stills));
    fprintf(stderr,"90s native display, peak %.3f, %u active samples\n",peak,sounded);
}
