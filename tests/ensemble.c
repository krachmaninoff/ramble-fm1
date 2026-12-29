/* Same native signal path as the keyboard. Four seconds per voice, dry
   and solo. Fade the end of the demo segment only, not the live patch. */
#include "core.h"
#include <stdio.h>
#include <math.h>
#undef NDEBUG
#include <assert.h>
int main(void){
    FILE *audiofile=fopen("build/ensemble.pcm","wb"),*frames=fopen("build/ensemble.rgb","wb");
    assert(audiofile&&frames);
    for(int id=DEEP_BASS;id<TIMBRES;id++){
        init();action(TRACK,2);action(SELECT,SUB);action(VOICE,id);
        assert(tone_dial(0,0,0)==id);
        int bass=id<=SLAB,arp=id==ARP_UP||id==ARP_DN;
        action(KNOB,26);action(KNOB+1,id==ONDES?-27:16);action(KNOB+2,id==ONDES?61:-34);
        action(DETAIL,1);
        if((id>=HALO&&id<=TIDAL)||id==BOWED||arp)action(KNOB+2,1);
        if(arp)action(KNOB+3,1);
        action(DETAIL,0);action(NOTE,0);
        double energy=0;float peak=0;
        for(int f=0;f<120;f++){
            if(bass&&(f==27||f==45||f==72||f==91))action(NOTE,f==27?12:f==45?7:f==72?3:0);
            if((arp||id==RHODES)&&f==54)action(NOTE,5);
            if(id==RHODES&&(f==21||f==37||f==86))action(NOTE,f==21?7:f==37?10:2);
            if(id==ONDES&&(f==28||f==77))action(NOTE,f==28?12:3);
            if(id==ONDES&&f>=84&&!(f%3))action(KNOB+3,-6);
            if((id==BOWED||id==HALO||id==TIDAL)&&f==65)action(NOTE,-5);
            for(int left=1470;left;){
                int n=left>256?256:left;float *pcm=render(n);
                for(int j=0;j<n;j++){
                    float v=pcm[j];assert(isfinite(v));if(fabsf(v)>peak)peak=fabsf(v);energy+=v*v;
                    if(f>=115)v*=((119-f)*1470+left-j)/7350.f;
                    int16_t sample=(int16_t)(v*32767);fwrite(&sample,2,1,audiofile);
                }
                left-=n;
            }
            if(!(f&1))fwrite(draw(8000+f*1000/30),2,57600,frames);
        }
        assert(energy>1&&peak<.85f);
        printf("%02ds %-8s peak %.3f RMS %.4f\n",(id-16)*4,timbres[id],peak,sqrt(energy/(4*RATE)));
    }
    fclose(audiofile);fclose(frames);
}
