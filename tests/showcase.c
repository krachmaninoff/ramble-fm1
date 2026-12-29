/* Continuous 120 BPM performance for the film and printed reference.
   Use the generated Deep House example, never the player's saved work. */
#include "core.h"
#include <stdio.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>

static void press(int key){action(key,1);}
static void focus(int track){action(TRACK,track-ui.track);assert(ui.track==track);}
static void capture_frame(FILE *v,FILE *a,int f,int audible){
    for(int left=1470;left;){
        int n=left>FRAMES?FRAMES:left;float *s=render(n);
        for(int j=0;j<n;j++){
            if(!audible)assert(!s[j]&&!second[j]);
            int16_t pair[2]={s[j]*32767,second[j]*32767};assert(fwrite(pair,2,2,a)==2);
        }
        left-=n;
    }
    assert(fwrite(draw(8000+f*1000/30),2,57600,v)==57600);
}
static void auditions(void){
    FILE *v=fopen("build/solo.rgb","wb"),*a=fopen("build/solo.pcm","wb");assert(v&&a);
    for(int i=0;i<4;i++){
        init();action(VOICE,i);press(MIX);press(SOLO);press(HOME);press(PLAY);
        for(int f=0;f<72;f++)capture_frame(v,a,f,1);
        assert(audio.current.line.profile==i);
    }
    const int style[]={1,4,7,11},kit[]={1,4,3,9};
    for(int i=0;i<4;i++){
        init();focus(1);action(KNOB,20);action(KNOB+1,style[i]);action(KNOB+3,kit[i]);
        press(MIX);press(SOLO);press(MIX);press(PLAY);
        for(int f=0;f<120;f++){
            if(f==65)press(FILL);
            if(f==100)assert(fill_state()==2);
            capture_frame(v,a,f,1);
        }
        assert(library.drum[0].kit==kit[i]&&project.bpm==120);
    }
    assert(!fclose(v)&&!fclose(a));
}
static void recall(void){
    int n=pack();assert(n>0&&!audio.run);
    FILE *disk=tmpfile();assert(disk&&fwrite(storage(),1,n,disk)==(unsigned)n);
    rewind(disk);init();memset(storage(),0,n);
    assert(fread(storage(),1,n,disk)==(unsigned)n);fclose(disk);
    assert(unpack(n)&&!audio.run&&!sounding()&&project.length==8);
    assert(pattern.mode[0]==ORBIT&&pattern.env[0].enabled&&morph_custom());
    assert(project.mix.sync==2&&project.mix.channel[2].type==1);
}
int main(void){
    auditions();
    init();FILE *seed=fopen("build/Example-07.rmb","rb");assert(seed);
    int size=(int)fread(storage(),1,4096,seed);fclose(seed);
    assert(unpack(size)&&project.bpm==120);
    FILE *v=fopen("build/showcase.rgb","wb"),*a=fopen("build/showcase.pcm","wb");assert(v&&a);
    for(int f=0;f<1620;f++){
        switch(f){
        case 0:press(PLAY);break;
        case 120:focus(2);press(EUCLID);action(KNOB+1,3);press(ACTIVATE);break;
        case 166:action(KNOB+2,3);break;
        case 205:action(KNOB+3,-16);break;
        case 240:press(ORBIT);break;
        case 300:press(ACTIVATE);break;
        case 330:focus(3);action(KNOB,-1);action(KNOB+1,1);press(ACTIVATE);break;
        case 360:focus(4);action(KNOB,-2);action(KNOB+1,2);press(ACTIVATE);break;
        case 405:press(DETAIL);action(KNOB+2,18);action(KNOB+3,4);break;
        case 480:
            for(int j=0;j<3;j++)assert(pattern_live.player[j].trace.fires);
            action(DETAIL,0);focus(2);press(ENV);press(ACTIVATE);break;
        case 521:action(KNOB,21);action(KNOB+1,-6);action(KNOB+2,10);break;
        case 600:focus(3);press(ARP);press(ACTIVATE);action(KNOB+1,2);break;
        case 608:action(NOTE,0);break;
        case 615:action(NOTE,3);break;
        case 622:action(NOTE,7);break;
        case 629:action(NOTE,10);break;
        case 665:action(KNOB,1);break;
        case 720:
            assert(pattern_chord(1)->count==4);press(LATCH_CLEAR);press(ACTIVATE);press(GATE);
            for(int j=0;j<16;j++)if(j%4!=3)action(DRUM,j);
            press(ACTIVATE);break;
        case 840:press(ACTIVATE);press(HOME);focus(2);press(FX);press(KNOB);break;
        case 960:press(FX);action(KNOB,46);action(KNOB+2,25);press(DETAIL);action(KNOB+1,2);break;
        case 1010:action(DETAIL,0);action(KNOB+1,-24);break;
        case 1080:press(FX);action(KNOB,50);break;
        case 1104:press(ACCEPT);assert(project.mix.hold);break;
        case 1180:press(ACCEPT);assert(!project.mix.hold);break;
        case 1200:press(MORPH);action(SELECT,MOR_PAN);action(KNOB,-70);action(KNOB+1,70);press(KNOB+3);press(ACCEPT);break;
        case 1320:press(DETAIL);action(KNOB+2,40);assert(morph_view(2,MOR_PAN).hold);break;
        case 1360:press(ACCEPT);action(DETAIL,0);break;
        case 1380:press(HOME);press(SONG);break;
        case 1425:press(PLAY);break;
        case 1440:recall();break;
        case 1500:press(PLAY);press(SCOPE_VIEW);break;
        case 1612:press(PANIC);break;
        }
        if(f>=240&&f<288&&!((f-240)%3)){
            static const int phrase[16]={0,7,3,10,5,0,7,12,0,3,10,5,-2,7,3,0};
            action(NOTE,phrase[(f-240)/3]);
        }
        if(f>=850&&f<946&&f%3==0)action(KNOB+1,f<900?-3:3);
        if(f>=1020&&f<1070&&!(f%3))press(KNOB+1);
        capture_frame(v,a,f,f<1440||f>=1500);
    }
    assert(!fclose(v)&&!fclose(a));
    puts("Showcase: three Orbit voices, held chord, filter, comb, plate, Morph and silent disk recall passed");
}
