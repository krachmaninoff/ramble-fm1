/* One isolated kick every 2.5 seconds, then a completely empty bar.
   A silent gap must relax the scope, not replace the chart with a label. */
#include "core.h"
#include <stdio.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>
static int surrounding(const uint16_t *p){
    int coverage=0;
    for(int y=34;y<206;y++)for(int x=20;x<220;x++){
        int d=(x-120)*(x-120)+(y-119)*(y-119);
        if(d>40*40&&d<99*99&&(p[240*y+x]&0x7e0)>=0x180)coverage++;
    }
    return coverage;
}
int main(void){
    init();project.bpm=96;project.length=1;project.order[0]=REST;
    memset(project.drums,0,sizeof project.drums);project.drums[0][0]=2;
    action(SCOPE_VIEW,1);action(PLAY,1);
    FILE *screen=fopen("build/lens.rgb","wb"),*pcm=fopen("build/lens.pcm","wb");assert(screen&&pcm);
    int gaps=0,weakest=240*240;static uint16_t hit[240*176],quiet[240*176];
    for(int f=0;f<225;f++){
        if(f==140)project.drums[0][0]=0;
        for(int left=1470;left;){
            int n=left>256?256:left;float *s=render(n);
            for(int j=0;j<n;j++){int16_t v=s[j]*32767;fwrite(&v,2,1,pcm);}left-=n;
        }
        uint16_t *p=draw(8000+f*1000/30);fwrite(p,2,57600,screen);
        int lit=surrounding(p);if(lit<weakest)weakest=lit;if(lit<180)gaps++;
        if(f==2)memcpy(hit,p+240*31,sizeof hit);
        /* Compare each quiet exposure with the same LCD scan phase. The
           recording above still uses the actual 30 fps display clock. */
        if(f>=195){
            const uint16_t *ring=draw(8000+195*1000/30)+240*31;
            if(f==195)memcpy(quiet,ring,sizeof quiet);
            else assert(!memcmp(quiet,ring,sizeof quiet));
        }
    }
    fclose(screen);fclose(pcm);
    printf("Scope: %d/225 missing rings, minimum perimeter pixels %d\n",gaps,weakest);fflush(stdout);
    assert(!gaps&&memcmp(hit,quiet,sizeof hit));
}
