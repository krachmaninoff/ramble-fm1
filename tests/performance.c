#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "core.h"
static void advance(int frames,FILE *out){
    while(frames){int n=frames>256?256:frames;float *s=render(n);
        for(int i=0;i<n;i++){
            assert(isfinite(s[i])&&fabsf(s[i])<1);
            if(out){short v=s[i]*32767;assert(fwrite(&v,2,1,out)==1);}
        }frames-=n;
    }
}
int main(void){
    init();advance(256,NULL);assert(samples[0]==0&&!audio.run);
    FILE *f=fopen("build/loop.pcm","wb");assert(f);
    action(PLAY,1);advance(1,f);assert(audio.id==0);
    action(REC,1);advance(33000,f);action(REC,1);
    assert(slots[0]==3&&takes[3].n==8250);
    action(HOME,1);action(NEXT,1);action(EDIT,1);action(TYPE,'!');
    assert(audio.run&&audio.id==0&&project.bank[1].n==13);
    advance(105840-33001,f);assert(audio.bar==1&&audio.step==0);
    advance(1,f);assert(audio.id==1&&audio.current.line.text[12]=='!');
    action(ERASE,1);assert(audio.current.line.text[12]=='!');
    advance(105839+2*105840,f);fclose(f);
    action(EDIT,1);action(PLAY,1);action(NEXT,-1);action(TYPE,'s');assert(project.bank[0].text[15]=='S');
    assert(takes[3].origin.n==15);int sample=takes[3].pcm[2251];
    int n=pack();assert(n>16000);init();
    for(int j=0;j<n;j+=331){storage()[j]^=1;assert(!unpack(n));storage()[j]^=1;}
    assert(!unpack(n-1)&&!unpack(n+1)&&unpack(n));advance(256,NULL);
    assert(!audio.run&&samples[120]==0&&project.bank[0].n==16);
    assert(takes[0].pcm[2251]==sample&&takes[0].origin.n==15);
    action(TRACK,2);action(ACCEPT,1);advance(4096,NULL);assert(sounding()==1&&audio.last==0);
    action(PANIC,1);action(HOME,1);action(NEXT,2);action(TYPE,'h');action(TYPE,'e');action(TYPE,'l');action(ACCEPT,1);
    assert(!strcmp(project.bank[2].text,"HELLO "));
    action(TYPE,'w');action(ACCEPT,1);assert(!strcmp(project.bank[2].text,"HELLO WORLD "));
    action(MOVE,-8);action(ERASE,1);action(TYPE,'l');assert(!strcmp(project.bank[2].text,"HELLO WORLD "));
    for(int j=0;j<70;j++)action(TYPE,'z');assert(project.bank[2].n==64);
    action(PLAY,1);advance(256,NULL);assert(audio.id==2&&audio.speech.playing);
    init();action(PLAY,1);
    for(int j=0;j<6000;j++){
        action(NEXT,1);action(VOICE,1);action(MOVE,1);action(TYPE,'a');action(ERASE,1);
        if(j%400==10)action(REC,1);
        if(j%400==20)action(CANCEL,1);
        advance(256,NULL);
    }
    assert(audio.frames==6000*256);
    printf("performance: %d bytes saved incl take; %zu state, %zu take; 6000 blocks\n",n,sizeof(Audio),sizeof(Take));
}
