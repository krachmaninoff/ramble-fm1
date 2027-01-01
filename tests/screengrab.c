/* Two vocal takes, then a recording of the running mixer. The same
   commands drive the sound, the native screen and the diagram lights. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#include "core.h"

enum { START=22*30, DRUMS_IN=34*30, PRINT_MIX=74*30, RESTART=82*30, DROP=138*30, END=164*30 };
static const char first[]="HELLO?",second_line[]="CAN YOU HEAR ME";
static const char uplink[]="NO SIGNAL FROM EARTH",reply[]="WE ARE NOT ALONE";
enum { FX_KEY,SEL_KEY,ENV_KEY,LFO_KEY,EDIT_KEY,GLO_KEY,HOME_KEY,SAVE_KEY,
       ARP_KEY,SEQ_KEY,PLAY_KEY,REC_KEY,DOWN_KEY,UP_KEY };
enum { SELECT_DIAL,PRESETS_DIAL,ALGO_DIAL,DIAL1 };
static int32_t panel[22];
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
static void accept_word(const char *w){
    assert(ui.choices.count&&!strcmp(ui.choices.word[ui.choice],w));sel();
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
static int sweep(int frame,int start,int length,int amount){
    int n=frame-start;if(n<0||n>=length)return 0;
    int a=n*n*(3*length-2*n);++n;
    int b=n*n*(3*length-2*n),denom=length*length*length;
    return b*amount/denom-a*amount/denom;
}
/* Individual key contacts, including the rightmost space key. */
static void enter(int f,int start,const char *s){
    static const int pause[]={9,7,10,8,11,8,9,7};
    for(int j=0;s[j];j++){
        if(f==start){letter(s[j]);return;}
        start+=pause[j%8]+(s[j]==' '?4:0);
    }
}
static void voice_lesson(int f){
    enter(f,39,"HELLO");
    switch(f){
    case 12:assert(!project.bank[0].n&&empty_drums());edit();break;
    case 81:assert(!strcmp(project.bank[0].text,"HELLO"));play();break;
    case 102:case 387:tap(LFO_KEY,GRID,1);break;
    case 113:case 123:case 133:knob(2,1);break;
    /* Same word, same voice, same knobs. Only the written mark changes. */
    case 145:case 211:case 277:case 343:sel();break;
    case 158:case 224:case 290:case 356:
        assert(!preview_line()&&project.bank[0].profile==DEADPAN);
        assert(project.bank[0].n==6&&project.bank[0].text[5]==".,!?"[(f-158)/66]);play();break;
    case 187:case 253:case 319:tap(DOWN_KEY,ERASE,1);break;
    case 199:case 261:case 269:knob(1,1);break;
    case 331:knob(1,-1);break;
    case 398:case 408:algo(-1);break;
    case 417:case 468:case 520:case 566:
        assert(ui.edit&&project.bank[0].profile==MARA&&!preview_line());play();break;
    case 608:assert(!preview_line());print_line(0);break;
    case START:assert(can_chop()&&!audio.run);tap(SEQ_KEY,CHOP,1);break;
    case 776:tap(ENV_KEY,UNDO,1);panel[0]|=1<<DOWN_KEY;assert(!project.part[0].enabled);break;
    case 809:algo(1);check_cut(0,"HELLO",2);break;
    case 878:assert(ui.note==-19);step(3);break;
    case 896:step(7);break;
    case 914:step(11);break;
    case 933:step(15);break;
    case 947:tap(ENV_KEY,ENV,1);break;
    case 963:sel();break;
    case 979:edit();break;
    case 994:track(-1);assert(ui.track==1);break;
    case DRUMS_IN:
        assert(empty_drums()&&audio.run&&!audio.step&&!audio.clock);sel();assert(!empty_drums());break;
    case 1050:case 1060:case 1070:knob(4,1);break;
    case 1093:case 1103:case 1113:knob(2,1);break;
    case 1153:home();break;
    case 1193:tap(ENV_KEY,NEW_LINE,1);break;
    case 1231:letter('C');break;
    case 1246:letter('A');break;
    case 1277:accept_word("CAN");break;
    case 1306:accept_word("YOU");break;
    case 1335:accept_word("HEAR");break;
    case 1364:accept_word("ME");break;
    case 1390:tap(DOWN_KEY,ERASE,1);assert(!strcmp(project.bank[1].text,second_line));break;
    case 1411:case 1421:case 1431:algo(-1);break;
    case 1452:assert(project.bank[1].profile==ROWAN);play();break;
    case 1575:print_line(1);break;
    }
    knob(1,sweep(f,435,28,-35));
    knob(2,sweep(f,477,19,14)+sweep(f,573,15,-17));
    knob(3,sweep(f,498,18,-25)+sweep(f,588,15,25));
    knob(4,sweep(f,538,24,42));
    knob(2,sweep(f,831,39,-19));
    knob(1,sweep(f,1490,38,-25));knob(3,sweep(f,1533,30,12));
}
static void words(int f){
    /* Repeat HEAR at two pitches and let ME answer it.
       At 120 BPM one full bar fits the mix recorder exactly. */
    switch(f){
    case 1650:assert(can_chop()&&ui.track==3);tap(SEQ_KEY,CHOP,1);break;
    case 1736:case 1752:algo(1);break;
    case 1790:check_cut(1,"HEAR",0);step(1);break;
    case 1870:step(4);break;
    case 1904:algo(1);break;
    case 1945:check_cut(1,"ME",0);step(11);break;
    case 1992:mixer();assert(ui.track==3&&ui.bus==1);break;
    case 2153:track(1);assert(ui.track==4&&!takes[slots[2]].n);break;
    case PRINT_MIX:
        assert(!audio.step&&audio.clock==0);tap(REC_KEY,REC,1);
        assert(feed==-2&&audio.record==2);break;
    case 2280:{
        Take *c=&takes[slots[2]];
        assert(audio.record<0&&ui.track==4&&!ui.bus&&c->n==CAP&&c->peak>1000);
        assert(!strcmp(c->origin.text,"MIX")&&c->cuts.count==8);break;
    }
    case 2309:play();assert(!audio.run);break;
    case 2340:sel();assert(heads[2].running&&!heads[0].running&&!heads[1].running);break;
    case 2415:home();break;
    case RESTART:tap(DOWN_KEY,BEAT_RECALL,1);assert(audio.run);break;
    }
    knob(2,sweep(f,1820,32,7)+sweep(f,1910,30,-12));
    knob(1,sweep(f,2006,31,-31));knob(3,sweep(f,2040,33,33));knob(4,sweep(f,2088,42,41));
}
static void live_set(int f){
    switch(f){
    case 2493:case 2508:track(1);break;
    case 2550:assert(ui.track==2&&project.part[1].enabled);tap(UP_KEY,DRONE_VIEW,1);break;
    case 2610:key(7);break;
    case 2655:key(5);break;
    case 2700:tap(UP_KEY,DRONE_VIEW,1);assert(!atmosphere(0));break;
    case 2745:track(1);break;
    case 2780:steps();break;
    case 2820:sel();assert(!project.part[1].enabled);break;
    case 2860:track(1);assert(ui.track==4);break;
    case 2900:case 2910:algo(1);break;
    case 3000:case 3010:algo(1);break;
    }
    knob(4,sweep(f,2512,30,-32)+sweep(f,2704,34,32));
}
static void reprise(int f){
    /* Two new transmissions written on the panel over the running bass.
       Leave the clock up: dry previews never go through the mixer solo. */
    enter(f,3163,uplink);enter(f,3490,reply);
    switch(f){
    case 3093:home();break;
    case 3136:tap(ENV_KEY,NEW_LINE,1);assert(ui.focus==2);break;
    case 3375:assert(!strcmp(project.bank[2].text,uplink));play();break;
    case 3458:tap(ENV_KEY,NEW_LINE,1);assert(ui.focus==3);break;
    case 3660:case 3671:case 3682:algo(1);break;
    case 3706:assert(!strcmp(project.bank[3].text,reply));edit();break;
    case 3735:mixer();break;
    case 3750:case 3761:track(1);break;
    case 3780:assert(ui.track==2);tap(SEL_KEY,SOLO,1);panel[0]|=1<<UP_KEY;break;
    case 3807:home();break;
    case 3830:assert(project.bank[3].profile==HUSH);sel();break;
    case 3891:select_item(-1);break;
    case 3914:sel();break;
    case 3974:mixer();break;
    case 3989:case 4001:track(-1);break;
    case 4026:mixer();break;
    case 4054:steps();break;
    /* Write one high accent behind the solo. This also re-arms B. */
    case 4091:check_cut(1,"ME",0);step(15);assert(project.part[1].enabled);break;
    case 4110:mixer();break;
    case DROP:tap(SEL_KEY,SOLO,-1);panel[0]|=1<<DOWN_KEY;break;
    case 4185:mixer();break;
    case 4228:case 4236:algo(-1);break;
    case 4304:algo(1);break;
    case 4389:algo(1);break;
    case 4432:track(1);break;
    case 4445:case 4453:case 4461:select_item(1);break;
    case 4530:action(DETAIL,1);break;
    case 4542:knob(3,1);break;
    case 4556:action(DETAIL,0);assert(project.patch[2].mode==SUB&&tone_dial(2,0,0)==RHODES&&tone_dial(2,0,2)==1);break;
    case 4790:home();break;
    case 4800:play();break;
    case 4816:select_item(1);break;
    case 4837:sel();break;
    }
    if(ui.detail)panel[0]|=1<<DOWN_KEY;
    knob(1,sweep(f,3346,25,-20)+sweep(f,3650,41,-24));
    knob(2,sweep(f,4060,25,12));
    turn(ALGO_DIAL,VOICE,sweep(f,4482,34,-5));
    /* A sparse triplet pickup, pitched responses and a denser second drop. */
    static const struct {int frame,pitch;} riff[]={
        {2940,0},{2955,7},{2963,0},{2978,12},{2993,7},
        {3015,-5},{3030,0},{3045,7},{3053,0},{3060,-5},{3075,0},
        {4200,0},{4215,-12},{4245,0},{4268,7},{4283,0},{4313,0},{4328,7},
        {4343,0},{4350,-5},{4365,7},{4403,0},{4418,12},{4425,0},
        /* Answer the rising vocal fragments with syncopated minor stabs. */
        {4560,-2},{4583,-2},{4598,5},{4613,10},{4628,-9},{4643,3},
        {4665,-9},{4673,3},{4688,5},{4710,5},{4725,10},{4733,5},
        {4740,-2},{4755,10},{4763,5},{4778,-2}
    };
    for(unsigned i=0;i<sizeof riff/sizeof *riff;i++)if(f==riff[i].frame)key(riff[i].pitch);
}
static void perform(int f){
    memset(panel,0,sizeof panel);
    voice_lesson(f);words(f);live_set(f);reprise(f);
}
static void describe(void){
    int i=ui.track-2;
    int rhythm=!ui.bus&&(ui.track==1||ui.steps);
    panel[9]=rhythm?2:ui.edit&&!ui.grid?1:0;
    if(rhythm)for(int j=0;j<16;j++)if(lane_step(ui.track,0,ui.lane,j))panel[10]|=1<<j;
    panel[11]=rhythm?lane_position(ui.track):-1;
    panel[12]=audio.run|(audio.record>=0?2:0)|(audio.audition==ui.focus+1?4:0)|(empty_drums()?8:0);
    panel[13]=ui.track;
    panel[14]=audio.record>=0?1:ui.bus?2:ui.pattern==ENV?3:ui.grid?4:ui.edit?5:
        ui.steps?6:ui.track==1?7:i<0?8:atmosphere(i)?9:project.patch[i].mode==GRAIN?10:
        project.patch[i].mode==STRETCH?12:project.patch[i].mode==SUB?(ui.detail?14:13):11;
    panel[15]=!!preview_line();panel[16]=can_chop();
    panel[17]=i>=0?(heads[i].running|(project.part[i].enabled<<1)|(project.patch[i].freeze<<2)|(pattern.env[i].enabled<<3)):0;
    panel[18]=project.mix.channel[ui.track].flags;panel[19]=has_beat();panel[20]=fill_state();
    panel[21]=audio.record;
    if(audio.record<0)for(int j=0;j<SLOTS;j++)if(!takes[slots[j]].n){panel[21]=j;break;}
}
int main(int argc,char **argv){
    static const int shots[]={4,1254,351,478,1591,1638,1952,1150,2965,2620,2248,3842};
    FILE *stills=NULL;unsigned shot=0;
    if(argc>1){
        assert(argc==2&&!strcmp(argv[1],"--stills"));
        stills=fopen("build/first.rgb","wb");assert(stills);
    }
#ifdef _WIN32
    assert(_setmode(_fileno(stdout),_O_BINARY)!=-1);
#endif
    empty_project();track(1);knob(1,20);home();
    float peak=0;unsigned sounded=0,drone_frames=0;
    for(int f=0;f<END;f++){
        perform(f);
        if(atmosphere(0)){
            assert(audio.run&&project.part[1].enabled&&!empty_drums());drone_frames++;
        }
        if(f>=RESTART&&f<4800)assert(audio.run&&audio.frames==(unsigned)(2309-START+f-RESTART)*1470);
        int16_t block[1470*2];
        for(int pos=0;pos<1470;){
            int n=1470-pos;if(n>FRAMES)n=FRAMES;
            float *s=render(n);
            if(f<DRUMS_IN)assert(empty_drums()&&!audio.kick&&!audio.snare&&!audio.hat&&!meters[1]);
            if(f==DRUMS_IN&&!pos)assert(audio.kick>0&&meters[1]);
            for(int j=0;j<n;j++){
                float l=s[j],r=second[j];assert(l<1&&l>-1&&r<1&&r>-1);
                float a=l<0?-l:l,b=r<0?-r:r;if(a>peak)peak=a;if(b>peak)peak=b;
                if(a>.001f||b>.001f)sounded++;
                block[2*(pos+j)]=l*32767;block[2*(pos+j)+1]=r*32767;
            }pos+=n;
        }
        describe();uint16_t *lcd=draw(8000+f*1000/30);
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
    assert(!strcmp(project.bank[2].text,uplink)&&!strcmp(project.bank[3].text,reply));
    assert(drone_frames==150&&!audio.run&&!preview_line()&&sounded>RATE*90&&peak>.1f);
    if(stills)assert(shot==sizeof shots/sizeof *shots&&!fclose(stills));
    fprintf(stderr,"%ds, %u drone frames, peak %.3f, %u active samples\n",END/30,drone_frames,peak,sounded);
}
