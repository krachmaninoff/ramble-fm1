/* Two questions, three instruments. Performance and panel cues are driven
   by the same actions. No input audio, imported project or external stems. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#include "core.h"

enum { START=96*30, KICK=104*30, BRIDGE=600, END=186*30+BRIDGE };
static const char first[]="HELLO?",second_line[]="CAN YOUR HEAR ME?";
/* UI events on the wire: two button/key masks, seven signed dial turns,
   keyboard mode, written steps, playhead and transport. Little-endian. */
enum { FX_KEY,SEL_KEY,ENV_KEY,LFO_KEY,EDIT_KEY,GLO_KEY,HOME_KEY,SAVE_KEY,
       ARP_KEY,SEQ_KEY,PLAY_KEY,REC_KEY,DOWN_KEY,UP_KEY };
enum { SELECT_DIAL,PRESETS_DIAL,ALGO_DIAL,DIAL1 };
static int32_t panel[13];
static void tap(int button,int cmd,int d){panel[0]|=1<<button;action(cmd,d);}
static void turn(int dial,int cmd,int d){if(d){panel[2+dial]+=d;action(cmd,d);}}
static void knob(int j,int d){turn(DIAL1+j-1,KNOB+j-1,d);}
static void select_item(int d){turn(SELECT_DIAL,SELECT,d);}
static void algo(int d){turn(ALGO_DIAL,VOICE,d);}
static void track(int d){turn(PRESETS_DIAL,TRACK,d);}
static void sel(void){tap(SEL_KEY,ACCEPT,1);}
static void edit(void){tap(EDIT_KEY,EDIT,1);}
static void home(void){tap(HOME_KEY,HOME,1);}
static void mixer(void){tap(GLO_KEY,MIX,1);}
static void steps(void){tap(SEQ_KEY,STEPS,1);}
static void detail(int on){if(on)panel[0]|=1<<DOWN_KEY;action(DETAIL,on);}
static void play(void){tap(PLAY_KEY,PLAY,1);}
static void print_line(int id){
    assert(ui.focus==id&&!strcmp(project.bank[id].text,id?second_line:first));
    tap(REC_KEY,REC,3);assert(audio.record==id);
}
static void check_cut(int i,const char *word,int syllable){
    Slice s=slice_info(i,project.detail[i].slice);
    assert(s.name&&!strcmp(s.name,word)&&s.syllable==syllable);
}
static void letter(char c){
    int k=c==' '?26:c-'A';assert(k>=0&&k<27&&ui.edit&&!ui.grid);
    panel[1]|=1<<k;action(TYPE,c);
}
static void key(int note){
    assert(ui.track>=2&&!ui.steps&&!ui.bus&&note>=-12&&note<=14);
    panel[1]|=1<<(note+12);action(NOTE,note);
}
static void step(int n){
    static const int white[]={0,2,4,6,7,9,11,12,14,16,18,19,21,23,24,26};
    assert((ui.steps||ui.track==1)&&n>0&&n<=16);
    panel[1]|=1<<white[n-1];action(DRUM,n-1);
}
/* An encoder gesture takes time. Ease into the target in detents rather
   than jumping dozens of values in one frame. */
static int sweep(int frame,int start,int length,int amount){
    int n=frame-start;
    if(n<0||n>=length)return 0;
    int a=n*n*(3*length-2*n);++n;
    int b=n*n*(3*length-2*n),denom=length*length*length;
    return b*amount/denom-a*amount/denom;
}
static void pad(int f){
    switch(f){
    case 16:sel();break;
    case 74:case 85:algo(-1);break;
    case 103:case 109:case 114:knob(2,-1);break;
    case 132:assert(project.bank[0].profile==MARA);sel();break;
    case 254:print_line(0);break;
    case 319:case 334:case 349:algo(1);break;
    case 406:check_cut(0,"HELLO",2);sel();break;
    case 465:tap(UP_KEY,DRONE_VIEW,1);assert(atmosphere(0)==1);break;
    case 662:key(0);break;
    case 707:key(7);break;
    case 737:key(5);break;
    case 797:key(0);break;
    default:break;
    }
    knob(1,sweep(f,180,51,-35));
    knob(4,sweep(f,359,36,-26));
    knob(2,sweep(f,533,42,-5)+sweep(f,600,44,5));
    knob(3,sweep(f,590,50,5));
}
/* A slowly breathing B-flat minor chord below the held F. The chord
   continues to change in level while the second line is being written. */
static void harmony(int t){
    switch(t){
    case 22:case 42:track(1);break;
    case 82:case 97:case 112:select_item(1);break;
    case 225:detail(1);break;
    case 247:knob(2,1);break;
    case 293:knob(3,1);break;
    case 337:knob(4,1);break;
    case 368:detail(0);break;
    case 423:assert(tone_dial(2,0,0)==HALO);key(-2);break;
    case 475:key(5);break;
    case 520:key(-9);break;
    case 563:key(-2);break;
    }
    turn(ALGO_DIAL,VOICE,sweep(t,153,49,-12));
    knob(4,sweep(t,378,35,-14));
}
static void write_reply(int f){
    static const char prefix[]="CAN YOUR HE";
    static const int at[]={955,964,976,986,1004,1014,1027,1037,1052,1065,1074};
    for(unsigned i=0;i<sizeof at/sizeof *at;i++)if(f==at[i])letter(prefix[i]);
    switch(f){
    case 846:home();break;
    case 907:tap(ENV_KEY,NEW_LINE,1);assert(ui.focus==1);break;
    case 1108:
        for(unsigned j=0;j<ui.choices.count;j++)if(!strcmp(ui.choices.word[j],"HEAR")){select_item((int)j-ui.choice);break;}
        assert(ui.choices.count&&!strcmp(ui.choices.word[ui.choice],"HEAR"));break;
    case 1154:sel();break;
    case 1197:assert(ui.choices.count&&!strcmp(ui.choices.word[ui.choice],"ME"));sel();break;
    case 1236:tap(DOWN_KEY,ERASE,1);break;
    case 1275:tap(LFO_KEY,GRID,1);break;
    case 1314:case 1324:case 1332:knob(2,1);break;
    case 1364:case 1376:knob(1,1);break;
    case 1411:sel();assert(!strcmp(project.bank[1].text,second_line));break;
    case 1450:case 1460:case 1470:algo(-1);break;
    case 1508:assert(project.bank[1].profile==ROWAN);play();break;
    case 1571:tap(LFO_KEY,GRID,1);break;
    case 1713:print_line(1);break;
    }
    knob(1,sweep(f,1602,40,-30));
    knob(2,sweep(f,1653,32,-4));
}
static void bass(int f){
    switch(f){
    case 1790:case 1803:case 1816:case 1829:algo(1);break;
    case 1866:check_cut(1,"ME",0);sel();break;
    case 1987:key(-12);break;
    case 2025:key(-5);break;
    case 2055:key(-12);break;
    case 2116:tap(ENV_KEY,ENV,1);break;
    case 2165:knob(4,1);break;
    case 2293:edit();break;
    /* Enter a blank step lane from Grain instead of auto-chopping all
       words; switch the written notes back to straight clip playback. */
    case 2334:select_item(1);break;
    case 2389:steps();assert(ui.steps&&ui.track==3);break;
    case 2430:knob(3,-1);break;
    case 2630:step(3);break;
    case 2658:step(7);break;
    case 2688:step(11);break;
    case 2717:step(15);break;
    case 2828:step(16);break;
    case START:assert(ui.steps&&project.bpm==120&&empty_drums());play();break;
    }
    knob(1,sweep(f,1903,50,32));
    knob(4,sweep(f,2064,40,-18));
    knob(2,sweep(f,2210,34,6));
    knob(3,sweep(f,2252,27,5));
    knob(1,sweep(f,2470,58,20));
    knob(2,sweep(f,2550,48,-12));
    knob(2,sweep(f,2757,43,7));
}
static void house(int f){
    switch(f){
    case 2947:track(-1);break;
    case 2965:track(-1);assert(ui.track==1);break;
    case 3032:case 3040:case 3050:knob(4,1);break;
    case 3086:step(1);break;
    case 3103:step(5);break;
    case 3122:step(9);break;
    case 3139:step(13);break;
    case 3178:select_item(1);break;
    case 3220:step(5);break;
    case 3247:step(13);break;
    case 3281:select_item(1);break;
    case 3321:step(3);break;
    case 3338:step(7);break;
    case 3356:step(11);break;
    case 3371:step(15);break;
    case 3418:case 3430:case 3443:knob(2,1);break;
    case 3496:tap(SEQ_KEY,FILL,1);break;
    case 3553:mixer();break;
    case 3598:case 3617:track(1);break;
    case 3727:track(1);break;
    case 3766:mixer();assert(ui.track==4&&!ui.bus);break;
    case 3810:sel();break;
    case 4010:assert(tone_dial(2,0,0)==RHODES&&tone_dial(2,0,2)==1);break;
    }
    knob(1,sweep(f,3647,49,-15));
    turn(ALGO_DIAL,VOICE,sweep(f,3860,44,7));
    knob(4,sweep(f,3950,53,54));
}
static void return_to_voice(int f){
    switch(f){
    case 4287:case 4299:track(1);break;
    case 4326:knob(3,1);break;
    case 4358:tap(SEQ_KEY,FILL,1);break;
    case 4389:mixer();break;
    case 4416:track(1);break;
    case 4440:tap(SEL_KEY,SOLO,1);panel[0]|=1<<UP_KEY;break;
    case 4500:home();break;
    case 4545:select_item(-1);break;
    case 4580:sel();break;
    case 4640:select_item(1);break;
    case 4680:sel();break;
    case 4722:mixer();break;
    case 4742:case 4750:track(1);break;
    case 4770:sel();break;
    case 4800:tap(SEL_KEY,SOLO,-1);panel[0]|=1<<DOWN_KEY;break;
    case 4825:sel();break;
    case 4845:case 4860:track(1);break;
    case 4880:mixer();break;
    case 5275:home();break;
    case 5322:tap(UP_KEY,SCOPE_VIEW,1);panel[0]|=1<<EDIT_KEY;break;
    case 5413:home();break;
    case 5460:play();break;
    case 5501:sel();break;
    }
}
static void keys(int f){
    /* Chord stabs on the offbeats. Keep the final beat free for the
       downbeat pickup, and give the second pass its own contour. */
    int t=f>=4920?f-4920:f-4020;
    if(t<0||t>=(f>=4920?300:260))return;
    static const int roots[]={-2,5,-9,-2,5};
    int bar=t/60,n=t%60;
    if(n==8||n==38||(n==23&&bar%2))key(roots[bar]);
    if(n==53&&(bar==1||bar==3))key(roots[bar+1]+(bar==1?12:0));
    if(f>=4920&&(n==0||n==30))key(bar==2?3:10);
}
static void perform(int f){
    memset(panel,0,sizeof panel);
    if(f<840)pad(f);
    else if(f<840+BRIDGE)harmony(f-840);
    else {f-=BRIDGE;write_reply(f);bass(f);house(f);return_to_voice(f);keys(f);}
    if(ui.detail)panel[0]|=1<<DOWN_KEY;
    int rhythm=!ui.bus&&!ui.scope&&(ui.track==1||ui.steps);
    panel[9]=rhythm?2:ui.edit&&!ui.grid?1:0;
    if(rhythm)for(int j=0;j<16;j++)if(lane_step(ui.track,0,ui.lane,j))panel[10]|=1<<j;
    panel[11]=rhythm?lane_position(ui.track):-1;
    panel[12]=audio.run|(audio.record>=0?2:0);
}
int main(int argc,char **argv){
    static const int shots[]={4,1716,1990,138,2328,2377,3326,4078,4660,577,4835,6108};
    FILE *stills=NULL;unsigned shot=0;
    if(argc>1){
        assert(argc==2&&!strcmp(argv[1],"--stills"));
        stills=fopen("build/first.rgb","wb");assert(stills);
    }
#ifdef _WIN32
    assert(_setmode(_fileno(stdout),_O_BINARY)!=-1);
#endif
    empty_project();edit();for(const char *s=first;*s;s++)action(TYPE,*s);edit();
    float peak=0;unsigned sounded=0;double energy=0,side=0;
    for(int f=0;f<END;f++){
        perform(f);
        if(f>=START+BRIDGE&&f<5460+BRIDGE)assert(audio.run&&audio.frames==(unsigned)(f-START-BRIDGE)*1470);
        int16_t block[1470*2];
        for(int pos=0;pos<1470;){
            int n=1470-pos;if(n>FRAMES)n=FRAMES;
            float *s=render(n);
            if(f<KICK+BRIDGE)assert(!audio.kick&&!audio.snare&&!audio.hat&&!meters[1]);
            for(int j=0;j<n;j++){
                float l=s[j],r=second[j];assert(l<1&&l>-1&&r<1&&r>-1);
                float a=l<0?-l:l,b=r<0?-r:r;if(a>peak)peak=a;if(b>peak)peak=b;
                if(a>.001f||b>.001f)sounded++;
                energy+=l*l+r*r;side+=(l-r)*(l-r);
                block[2*(pos+j)]=l*32767;block[2*(pos+j)+1]=r*32767;
            }pos+=n;
        }
        if(f%120==119){
            if(!stills)fprintf(stderr,"%03ds energy %7.1f side %6.1f\n",f/30-3,energy,side);
            if(f>=480&&f<5460+BRIDGE)assert(energy>1);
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
            assert(fwrite(panel,sizeof panel,1,stdout)==1);
        }
    }
    assert(!strcmp(project.bank[0].text,first)&&!strcmp(project.bank[1].text,second_line));
    assert(!audio.run&&!preview_line()&&sounded>RATE*150&&peak>.1f);
    if(stills)assert(shot==sizeof shots/sizeof *shots&&!fclose(stills));
    fprintf(stderr,"%ds native performance, peak %.3f, %u active samples\n",END/30,peak,sounded);
}
