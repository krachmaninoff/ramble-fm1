#include "core.h"
#include <stdio.h>
#include <assert.h>
int main(void){
    init();FILE *video=fopen("build/demo.rgb","wb"),*pcm=fopen("build/demo.pcm","wb");assert(video&&pcm);
    for(int f=0;f<1260;f++){
        if(f==45)action(PLAY,1);
        if(f==72)action(SCOPE_VIEW,1);
        if(f==83){action(HOME,1);action(NEXT,1);action(EDIT,1);}
        if(f==91)action(GRID,1);
        if(f==98)action(KNOB+1,3);
        if(f==106)action(KNOB,3);
        if(f==115)action(ACCEPT,1);
        if(f==125)action(GRID,1);
        if(f==133)action(EDIT,1);
        if(f==139)action(SCOPE_VIEW,1);
        if(f==169)action(PHRASES,1);
        if(f==181)action(HOME,1);
        if(f==183)action(NEXT,-1);
        if(f==189)action(REC,1);
        if(f==242)action(REC,1);
        if(f==265)action(ACCEPT,1);
        if(f==275){action(DETAIL,1);action(SELECT,1);}
        if(f==283)action(SELECT,1);
        if(f==295){action(SELECT,-2);action(DETAIL,0);}
        if(f==300)action(EDIT,1);
        if(f==309)action(ACCEPT,1);
        if(f==333&&!project.patch[0].freeze)action(ACCEPT,1);
        if(f==360)action(KNOB+2,29);
        if(f==393)action(BAKE,1);
        if(f==435)action(REC,1);
        if(f==449)action(SELECT,2);
        if(f==458){action(KNOB,2);action(ACCEPT,1);}
        if(f==490)action(KNOB+2,-7);
        if(f==520)action(HOME,1);
        if(f==550)action(TRACK,1);
        if(f==577){action(TRACK,3);action(SELECT,-2);action(ACCEPT,1);}
        if(f==604){action(STEPS,1);action(DRUM,0);action(DRUM,6);}
        if(f==620){action(KNOB+1,7);action(DRUM,10);}
        if(f==636){action(KNOB+1,-2);action(DRUM,13);}
        if(f==667)action(STEPS,1);
        if(f==704)action(HOME,1);
        if(f==731){action(MIX,1);action(TRACK,2);action(KNOB+1,-48);action(KNOB+2,56);action(KNOB+3,65);}
        if(f==772){action(FX,1);action(FX,1);action(DETAIL,1);action(KNOB+1,2);}
        if(f==791){action(DETAIL,0);action(KNOB+1,-25);action(KNOB+2,23);}
        if(f==820){action(FX,1);action(ACCEPT,1);}
        if(f==854){action(ACCEPT,1);action(HOME,1);}
        if(f==870)action(SONG,1);
        if(f==891)action(KNOB+1,2);
        if(f==918)action(KNOB+3,1);
        if(f==941){action(SELECT,1);action(VOICE,1);}
        if(f==973){action(SELECT,1);action(VOICE,3);action(KNOB,8);}
        if(f==991){action(SELECT,1);action(VOICE,6);action(KNOB,-7);}
        if(f==1009)action(QUEUE,1);
        if(f==1060)action(PHRASES,1);
        if(f==1074)action(COPY,1);
        if(f==1101)action(HOME,1);
        if(f==1110){action(MIX,1);action(INCLUDE,1);action(TRACK,4);}
        if(f==1145)action(REC,1);
        if(f==1151&&audio.record<0)action(REC,1);
        if(f==1196)action(REC,1);
        if(f==1224)action(PLAY,1);
        for(int left=1470;left>0;){int n=left>256?256:left;float *s=render(n);
            for(int i=0;i<n;i++){short v[2]={s[i]*32767,second[i]*32767};fwrite(v,2,2,pcm);}left-=n;}
        fwrite(draw(f*1000/30),2,57600,video);
    }
    fclose(video);fclose(pcm);
    FILE *comp=fopen("build/compare.pcm","wb");assert(comp);
    for(int v=0;v<4;v++){
        Phrase p;Speech s;int k[]={72,48,64,15};phrase_compile(&p,"CATCH THE LIGHT",15);
        speech_start(&s,&p);s.profile=v;
        for(int i=0;i<380;i++){
            float buf[256];speech_render(&s,k,buf,256);
            for(int j=0;j<256;j++){short y=buf[j]*32767;fwrite(&y,2,1,comp);}
        }
    }fclose(comp);
    return 0;
}
