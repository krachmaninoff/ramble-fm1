#include "core.h"
#include <stdio.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>

/* A continuous, native-size capture. The very same letter, sampler and
   transport commands work in the player. No page is a painted mock. */
int main(void){
    init();
    FILE *screen=fopen("build/relay.rgb","wb"),*audiofile=fopen("build/relay.pcm","wb");
    assert(screen&&audiofile);
    static uint16_t old[240*100];int changes=0,frames=0;float anchor=0;
    /* Eight extra seconds before the original gesture timeline. Capture the
       complete transition, including a beat of real home before EDIT. */
    for(int f=-240;f<780;f++){
        unsigned ms=(f+240)*1000/30;
        switch(f){
        case 46: action(NEXT,2);action(EDIT,1);break;
        case 56: action(TYPE,'H');break;
        case 61: action(TYPE,'E');break;
        case 65: action(TYPE,'L');break;
        case 79: action(ACCEPT,1);break;
        case 86: action(ERASE,1);break;
        case 93: action(GRID,1);break;
        case 103:case 109:case 115: action(KNOB+1,1);break;
        case 120: action(KNOB,3);break;
        case 132: action(ACCEPT,1);break;
        case 144: action(GRID,1);assert(!strcmp(project.bank[2].text,"HELLO!"));break;
        case 152: action(VOICE,1);break;
        case 166: action(PLAY,1);break;
        case 196: assert(!audio.run&&!audio.preview);action(EDIT,1);action(PHRASES,1);break;
        case 238: action(PLAY,1);action(HOME,1);action(SCOPE_VIEW,1);break;
        case 282: action(HOME,1);break;
        case 310: action(REC,1);break;
        case 322: action(REC,1);break;
        case 345: action(PLAY,1);break;
        case 358: action(KNOB+2,1);action(ACCEPT,1);break;
        case 403: action(EDIT,1);break;
        case 430: action(KNOB,-30);break;
        case 455: action(ACCEPT,1);anchor=heads[0].pos;break;
        case 482: action(KNOB+2,27);break;
        case 505: action(KNOB+3,43);break;
        case 535: action(KNOB+1,65);break;
        case 562: action(EDIT,1);break;
        case 583: action(KNOB,2);break;
        case 607: action(KNOB+2,-7);break;
        case 647: action(SCOPE_VIEW,1);break;
        case 735: action(PANIC,1);break;
        }
        for(int left=1470;left;){
            int n=left>256?256:left;float *s=render(n);
            for(int j=0;j<n;j++){
                if(f<166)assert(!s[j]&&!second[j]);
                int16_t pair[2]={s[j]*32767,second[j]*32767};fwrite(pair,2,2,audiofile);
            }left-=n;
        }
        uint16_t *p=draw(ms);fwrite(p,2,57600,screen);
        if(f==-18)assert(ui.skip&&!ui.gesture&&!audio.run);
        if(f>=456&&f<560){
            assert(project.patch[0].freeze&&heads[0].running&&heads[0].pos==anchor);
            if(f>456){int changed=0;
                for(int j=0;j<240*100;j++)changed+=(old[j]!=p[240*46+j]);
                changes+=changed;frames++;
            }
            memcpy(old,p+240*46,sizeof old);
            assert(!memcmp(old,draw(ms)+240*46,sizeof old));
        }
    }
    assert(frames&&changes>frames*80);
    printf("Frozen grain: stable origin; %.1f changed pixels/frame in signal window (%d frames)\n",(double)changes/frames,frames);
    fclose(screen);fclose(audiofile);
    /* Compare against the settled lettering, not the total light in the
       frame: a burst can be very bright while erasing the actual name. */
    init();memcpy(old,draw(3450)+240*89,240*40*sizeof *old);
    int maximum=0,ink=0,fronts=0;
    for(int f=46;f<=106;f++){
        uint16_t *p=draw(f*1000/30)+240*89;int visible=0;ink=0;
        for(int j=0;j<240*40;j++)if((old[j]&31)>=26){
            ink++;visible+=(p[j]&31)>=20;
        }
        int front=0;
        for(int j=0;j<240*80;j++)front+=!!(p[j-240*89]&31);
        if(front>100)fronts++;
        if(visible>maximum)maximum=visible;
        assert(ink>2000&&visible+ink/25>=maximum);
        assert(visible*100>=ink*98);
    }
    assert(fronts>25);
    printf("Spoken mark: full name held through %d frames of pressure fronts\n",fronts);
    for(unsigned t=0;t<3920;t+=71){
        init();draw(t);int n=project.bank[0].n;
        action(TYPE,'X');draw(t+1);draw(7500);
        assert(ui.edit&&ui.skip&&ui.gesture==1&&project.bank[0].n==n+1);
        init();draw(t);action(TRACK,1);draw(t+1);assert(ui.skip&&ui.track==1);
        init();draw(t);action(PLAY,1);render(256);draw(t+1);assert(ui.skip&&audio.run);
    }
    init();ui.reduce=1;
    memcpy(old,draw(0)+240*60,sizeof old);
    assert(!memcmp(old,draw(3919)+240*60,sizeof old));
    assert(memcmp(old,draw(3920)+240*60,sizeof old));
    puts("Silent boot through home, reduced motion and first action at 56 offsets passed");
}
