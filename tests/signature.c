/* Derive the silent boot trace from RAMBLE's offline voice. */
#include "speech.h"
#include "signature.h"
#include <stdio.h>
#include <stdint.h>
#undef NDEBUG
#include <assert.h>
int main(void){
    Phrase phrase;Speech voice;int k[4]={64,48,64,15};
    assert(phrase_compile(&phrase,"RAMBLE",6));
    speech_start(&voice,&phrase);
    float bins[144]={0},peak=0;unsigned n=0,starts[7]={0};
    assert(phrase.count==7);
    while(voice.playing&&voice.cursor<6){
        if(!voice.elapsed)starts[voice.cursor]=n;
        float sample;speech_render(&voice,k,&sample,1);n++;if(sample<0)sample=-sample;
        unsigned b=(n-1)/192;assert(b<144);
        if(sample>bins[b])bins[b]=sample;
        if(sample>peak)peak=sample;
    }
    assert(n>0&&n<=192*144&&peak>0);starts[6]=n;
    assert((n+191)/192==sizeof imprint);
    for(int j=0;j<7;j++)assert(starts[j]==onset_at[j]);
    for(unsigned j=0;j<sizeof imprint;j++)assert(imprint[j]==(int)(bins[j]*63/peak+.5f));
    printf("Boot voiceprint: 6 phonemes, %u frames, %u matched peak bins\n",n,(unsigned)sizeof imprint);
}
