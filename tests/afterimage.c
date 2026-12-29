/* AFTERIMAGE — original 120 BPM cue. The project is the score. Render the
   first pass after a cold import, then a second, instrumental performance. */
#include "core.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#undef NDEBUG
#include <assert.h>

static void press(int key){action(key,1);}
static void track(int t){action(TRACK,t-ui.track);assert(ui.track==t);}
static void line(int id,const char *words,int profile,int pitch){
    action(SELECT,id-ui.focus);press(EDIT);
    while(project.bank[id].n)press(ERASE);
    for(const char *s=words;*s;s++)action(TYPE,*s);
    action(VOICE,profile-project.bank[id].profile);
    action(KNOB,86-project.bank[id].k[0]);action(KNOB+1,pitch-project.bank[id].k[1]);
    press(EDIT);assert(!strcmp(project.bank[id].text,words));
}
static void note(int step,int pitch){
    assert(ui.steps&&pitch>=-24&&pitch<=24);
    action(KNOB+1,pitch-ui.note);action(DRUM,step);
}
static void arrange(void){
    init();line(0,"AFTER IMAGE",DEADPAN,45);line(1,"CLOSE YOUR EYES",HUSH,52);
    line(2,"I CAN STILL SEE YOU",WARM,46);line(3,"IN THE STATIC",VOICE_CLEAR,58);
    line(4,"STAY",HUSH,43);line(5,"AFTER",VOICE_CLEAR,54);line(6,"IMAGE",DEADPAN,40);
    action(SELECT,-ui.focus);
    for(int t=2;t<=4;t++){track(t);action(SELECT,SUB);}
    project.bpm=120;
    project.part[0]=(Part){.macro={49,34,4,110}};
    project.part[1]=(Part){.macro={73,43,2,94}};
    project.part[2]=(Part){.macro={68,58,8,90}};
    Mixer *m=&project.mix;
    m->channel[0].level=84;m->channel[0].delay=25;m->channel[0].plate=32;
    m->channel[1].level=96;m->channel[1].plate=8;
    m->channel[2].level=92;
    m->channel[3]=(Strip){.level=88,.pan=129,.delay=56,.plate=35,.cut=82,.res=12};
    m->channel[4]=(Strip){.level=68,.pan=76,.delay=14,.plate=64,.cut=82,.res=12};
    m->time=53;m->sync=1;m->feedback=42;m->ping=1;m->width=100;m->echo=61;
    m->decay=81;m->pre=31;m->return_level=65;m->feed=18;
    /* F# minor, suspended E, D major, B minor. The upper figure anticipates
       the changes; rests leave space for the tuned eighth-note repeats. */
    static const int root[]={6,4,2,11},chord[]={1,3,2,1};
    static const int high[][8]={{18,21,13,16,9,13,11,16},{16,11,18,16,9,11,13,11},
                                  {14,9,13,18,21,18,16,13},{11,14,18,21,16,14,13,9}};
    static const int rhythm[][8]={{1,3,6,7,10,12,14,15},{0,3,5,8,9,11,14,15},
                                    {2,3,5,7,10,11,13,15},{0,2,5,6,9,11,12,15}};
    static const int order[]={0,1,2,3,0,1,2,3,2,1,3,1,0,1,2,3};
    static const int kit[]={2,3,0,1,0,1,0,3,2,2,1,3,0,1,0,3};
    static const int words[]={0,REST,REST,1,REST,REST,2,REST,3,REST,4,REST,0,REST,5,6};
    press(SONG);action(KNOB+1,14);
    for(int row=0;row<BARS;row++){
        int v=order[row],r=root[v];action(SELECT,row-ui.bar);track(0);
        action(KNOB,words[row]-project.order[row]);project.section[row]=row<2?0:row<8?1:row<12?3:row==15?6:5;
        if(row==3||row==10||row==15)action(OFFSET,4);
        track(1);action(KNOB,kit[row]);
        if(row<4){
            int drum=kit[row];press(LANE_EDIT);
            action(KNOB+1,drum==1?12:drum==2?16:7);
            action(KNOB+2,drum==3?3:drum==2?4:0);action(KNOB+3,drum==2?4:3);
            press(EDIT);
        }
        if(row==0||row==9)press(PAUSE_LANE);
        for(int t=2;t<=4;t++){
            track(t);action(KNOB,v);
            if(row<4){
                press(LANE_EDIT);
                if(t==2){
                    int steps[]={0,3,6,8,10,13,15};
                    int bass[]={r,r+12,r,r+7,r,r+12,r+(v==3?-5:2)};
                    for(int j=0;j<7;j++)if(j!=3||v%2)note(steps[j],bass[j]);
                }else if(t==3){
                    for(int j=0;j<8;j++)if(j!=4||v!=0)note(rhythm[v][j],high[v][j]);
                }else note(0,v==3?r-12:r);
                press(EDIT);
            }
            if((t==2&&(row==0||row==8||row==9))||(t==3&&(row==0||row==3||row==8||row==10))||
               (t==4&&(row==5||row==11)))press(PAUSE_LANE);
        }
        assert(lane_ref(row,1)==kit[row]&&lane_ref(row,2)==v);
    }
    for(int v=0;v<4;v++){
        library.synth[0][v]=(Sound){.sound=(v==1?DEEP_BASS:REESE)-16,.bank=1};
        library.synth[1][v]=(Sound){.sound=v==2?7:4};
        library.synth[2][v]=(Sound){.sound=((v==1?TIDAL:HALO)&15)|(PAD_MODE<<4),.bank=1,.phrase=chord[v]<<6};
    }
    press(HOME);int n=pack();assert(n>0);
    FILE *song=fopen("build/Afterimage.rmb","wb");assert(song);
    assert(fwrite(storage(),1,n,song)==(unsigned)n&&!fclose(song));
    init();assert(unpack(n)&&!audio.run&&!sounding());
}
int main(void){
    arrange();FILE *video=fopen("build/afterimage.rgb","wb"),*pcm=fopen("build/afterimage.pcm","wb");
    assert(video&&pcm);press(PLAY);
    double power[5]={0},side=0;
    for(int f=0;f<3840;f++){
        int bar=f/60;
        if(f%60==0){
            assert(audio.bar==bar%16);
            if(bar==16){
                project.mix.channel[0].flags=MUTED;
                for(int v=0;v<4;v++){
                    library.synth[1][v]=(Sound){.sound=RHODES-16,.bank=1};
                    library.synth[2][v].sound=(TAPE_AH&15)|(PAD_MODE<<4);
                }
            }
            if(bar==32){
                project.mix.channel[1].flags=MUTED;project.mix.channel[2].flags=MUTED;
                for(int v=0;v<4;v++)library.synth[1][v]=(Sound){.sound=13};
            }
            if(bar==48){
                project.mix.channel[1].flags=project.mix.channel[2].flags=0;
                for(int v=0;v<4;v++){
                    library.synth[1][v]=(Sound){.sound=7};
                    library.synth[2][v].sound=(HALO&15)|(LOOP_MODE<<4)|64;
                }
            }
        }
        if(f<960)switch(f){
            case 60:track(4);break;
            case 120:track(1);break;
            case 180:track(0);break;
            case 240:track(2);press(STEPS);break;
            case 300:press(EDIT);track(3);break;
            case 360:press(HOME);break;
            case 420:press(MIX);break;
            case 480:press(HOME);press(SONG);action(SELECT,8-ui.bar);break;
            case 540:press(HOME);track(4);break;
            case 600:press(HOME);break;
            case 660:press(SCOPE_VIEW);break;
            case 720:press(HOME);break;
            case 780:press(MIX);break;
            case 840:press(HOME);break;
        }
        int16_t block[2940];
        for(int pos=0;pos<1470;){
            int n=1470-pos;if(n>FRAMES)n=FRAMES;
            float *s=render(n);
            for(int j=0;j<n;j++){
                assert(isfinite(s[j])&&isfinite(second[j])&&fabsf(s[j])<1&&fabsf(second[j])<1);
                block[2*(pos+j)]=s[j]*32767;block[2*(pos+j)+1]=second[j]*32767;
                side+=(s[j]-second[j])*(s[j]-second[j]);
            }
            if(f<960)for(int j=0;j<5;j++)power[j]+=strip_pcm[j]*strip_pcm[j];
            pos+=n;
        }
        assert(fwrite(block,2,2940,pcm)==2940);
        if(f<960)assert(fwrite(draw(8000+f*1000/30),2,57600,video)==57600);
    }
    assert(!fclose(video)&&!fclose(pcm)&&side>1);
    for(int i=0;i<5;i++){assert(power[i]>.01);printf("Track %d energy %.2f\n",i,power[i]);}
    puts("Afterimage: cold project replay, 16 bars and three instrumental variations at 120 BPM");
}
