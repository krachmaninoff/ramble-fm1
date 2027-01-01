#undef NDEBUG
#include "core.h"
#include "pattern.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifndef FM1B_ERASE_SLICED
#define FM1B_ERASE_SLICED 1
#endif
static unsigned char nor[1<<20],pristine[1<<20];
static unsigned ms,held,pending,remaining;
static int cut=-1,writes,ops,programs,erases,resumes,silent,usb_rec;
static uint32_t plat_ms(void){return ms;}
static int plat_usb_audio_rec(void){return usb_rec;}
#if FM1B_ERASE_SLICED
static unsigned plat_flash_held(void){return held;}
#endif
static const uint8_t *plat_data(unsigned off){
    assert(!pending&&off>=0x97000&&off<0xd9000);return nor+off;
}
static int plat_data_write(unsigned off,const void *data,unsigned n){
    assert(!pending&&off>=0x97000&&off+n<=0xd9000&&n&&n<=256&&(off&255)+n<=256);
    assert(++ops==1);programs++;
    int fail=writes++==cut;
    for(unsigned i=0;i<(fail?n/2:n);i++)nor[off+i]&=((const uint8_t *)data)[i];
    return fail&&!silent?-1:0;
}
static int finish_erase(void){
    int fail=writes++==cut;
    memset(nor+pending,255,fail?117:4096);pending=0;
    return fail&&!silent?-1:0;
}
static int plat_data_erase_begin(unsigned off){
    assert(!pending&&!(off&4095)&&off>=0x97000&&off<0xd9000);
    assert(++ops==1);pending=off;erases++;
    if(FM1B_ERASE_SLICED&&!held){remaining=3;return 1;}
    assert(!audio.run&&!sounding()&&!usb_rec);
    return finish_erase();
}
static int plat_data_erase_more(void){
    assert(pending&&remaining&&++ops==1);resumes++;
    return --remaining?1:finish_erase();
}
#include "../board/journal.h"
static int tick(void){
    ms++;ops=0;
    int status=journal_poll();
    assert(ops<=1);
    if(status==SAVED)assert(!ops&&!pending&&!journal_busy());
    return status;
}
static int complete(void){
    for(int i=0;i<3000;i++){
        int r=tick();if(r==SAVED||r==ERROR)return r==SAVED;
    }
    assert(0);return 0;
}
static int journal_save(void){
    int before=writes;
    if(!journal_begin())return 0;
    assert(journal_busy()&&writes==before&&!journal_begin());
    return complete();
}
static void fresh_banks(void){
    /* Boot-test workload: a text save, then a short real capture. Budget
       one input pass per virtual ms and leave room for display work in
       the emulator's 510/590 ms SAVE-to-quit windows. */
    init();memset(nor,255,sizeof nor);erases=0;
    uint32_t start=ms;assert(journal_save()&&ms-start<250);
    action(PLAY,1);action(REC,1);assert(audio.record==0&&!journal_begin());
    for(int i=0;i<130;i++)render(FRAMES);
    action(REC,1);int take=slots[0];assert(takes[take].n==8320);
    start=ms;assert(journal_begin());
    int status=0;
    while(journal_busy()){
        assert(ms-start<350);
        if(!((ms-start)%6))render(FRAMES);
        status=tick();
    }
    assert(!erases&&status==SAVED&&audio.run);
    init();assert(journal_load()==1&&!audio.run&&takes[slots[0]].n==8320);
    render(FRAMES);
}
static void full(void){
    init();pattern.orbit_scale=PAT_DORIAN;stretch_quality[0]=1;
    for(int i=0;i<SLOTS;i++){
        takes[i].n=CAP;takes[i].origin=project.bank[i%2];
        for(int j=0;j<CAP;j++)takes[i].pcm[j]=(int16_t)(j*31+i);
    }
}
static void protect(void){
    for(int bank=0;bank<2;bank++){
        unsigned off=START+bank*BANK;
        unsigned positions[]={off,off+HEADER-1,off+HEADER+5,off+BANK-1};
        for(int j=0;j<4;j++){
            memcpy(nor,pristine,sizeof nor);nor[positions[j]]^=1;writes=0;
            assert(!journal_save()&&!writes);
        }
    }
    for(int i=0;i<2;i++){
        memcpy(nor,pristine,sizeof nor);Commit c;
        memcpy(&c,nor+START,sizeof c);c.seq=i?~0u:2;c.check=commit_check(c);
        memcpy(nor+START,&c,sizeof c);assert(!journal_save()&&!writes);
    }
    memcpy(nor,pristine,sizeof nor);
}
static void locked(int loaded){
    init();writes=0;assert(journal_load()==loaded&&!audio.run&&!sounding());
    assert(!journal_save()&&journal_warning==JOURNAL_READ_ONLY&&!writes);
}
static void legacy(unsigned base){
    Commit c;memcpy(&c,nor+base,sizeof c);
    c.magic=J_LEGACY;c.check=commit_check(c);
    memset(nor+base,255,HEADER);memcpy(nor+base,&c,sizeof c);
}
static void provenance(void){
    const unsigned a=START,b=START+BANK;
    /* No committed bank yet. A partial first prepare must not be used to
       infer ownership. A complete prepare followed by a cut may be retried. */
    memset(nor,255,sizeof nor);init();writes=0;cut=0;
    assert(!journal_save()&&writes==1&&erased(nor+a+HEADER,BANK-HEADER));
    cut=-1;locked(-1);
    memset(nor,255,sizeof nor);init();cut=1;
    assert(!journal_save()&&writes==2);cut=-1;init();
    assert(!journal_load()&&journal_warning==JOURNAL_INTERRUPTED&&writes==2);
    project.bpm=121;assert(journal_save());init();
    assert(journal_load()==1&&project.bpm==121&&journal_warning==JOURNAL_OK);

    /* Boot and migrate a real RMB2 project without modifying it. A legacy
       payload with absent/torn commit, even if parseable, is never ours to erase. */
    legacy(a);memcpy(pristine,nor,sizeof nor);init();
    assert(journal_load()==1&&project.bpm==121);project.bpm=122;
    assert(journal_save()&&!memcmp(nor+a,pristine+a,BANK));
    init();assert(journal_load()==1&&project.bpm==122&&journal_warning==JOURNAL_OK);
    legacy(b);init();assert(journal_load()==1&&project.bpm==122&&journal_warning==JOURNAL_OK);
    memset(nor+b+8,255,8);locked(1);assert(project.bpm==121);
    memset(nor+b,255,HEADER);locked(1);

    /* Stop after durable prepare plus a page. An otherwise authentic
       intent cannot excuse alien data inside a block, in a later block,
       in header padding or in the last byte of unused space. */
    memcpy(nor,pristine,sizeof nor);init();assert(journal_load()==1);
    project.bpm=125;writes=0;cut=2;assert(!journal_save()&&writes==3);cut=-1;
    memcpy(pristine,nor,sizeof nor);
    const unsigned offsets[]={0,15,16,24,32,40,175,176,255,HEADER+20,HEADER+300,
                              HEADER+384,HEADER+720,HEADER+1000,BANK-1};
    for(unsigned i=0;i<sizeof offsets/sizeof *offsets;i++){
        memcpy(nor,pristine,sizeof nor);nor[b+offsets[i]]^=1;locked(1);
        assert(project.bpm==121&&!memcmp(nor+a,pristine+a,BANK));
    }
    /* Re-seal structurally good but unrelated intents to exercise lineage,
       not merely the header checksum. */
    for(int i=0;i<4;i++){
        memcpy(nor,pristine,sizeof nor);JournalIntent d;
        memcpy(&d,nor+b+sizeof(Commit),sizeof d);
        if(!i)d.address=a;else if(i==1)d.seq++;else if(i==2)d.parent^=1;else d.blocks[J_BLOCKS-1]=1;
        d.check=intent_check(&d);memcpy(nor+b+sizeof(Commit),&d,sizeof d);locked(1);
    }
    memcpy(nor,pristine,sizeof nor);memset(nor+b+HEADER,255,BANK-HEADER);
    init();assert(journal_load()==1&&journal_warning==JOURNAL_INTERRUPTED&&journal_save());
    memcpy(nor,pristine,sizeof nor);init();assert(journal_load()==1&&journal_warning==JOURNAL_INTERRUPTED);
    project.bpm=126;assert(journal_save()&&!memcmp(nor+a,pristine+a,BANK));
    init();assert(journal_load()==1&&project.bpm==126&&journal_warning==JOURNAL_OK);
    /* A commit prefix only licenses a fully verified project. */
    memset(nor+b+8,255,8);nor[b+HEADER+5]^=1;locked(1);
    puts("First prepare, RMB2 migration, legacy tears, foreign bytes, intent lineage and changed retry passed");
}
static void deferred(void){
    /* No indication of suspend support yet. Wait for continuous silence,
       even across timer rollover, and don't trust an old scan after waiting. */
    held=1;ms=~500u;writes=0;audio.run=1;
    assert(journal_begin());
    for(int i=0;i<600;i++)tick();
    assert(!writes&&!pending&&journal_busy());
    audio.run=0;usb_rec=1;
    for(int i=0;i<500;i++)assert(tick()==BUSY);
    usb_rec=0;second[37]=-.01f;
    for(int i=0;i<500;i++)assert(tick()==BUSY);
    second[37]=0;
    for(int i=0;i<399;i++)assert(tick()==BUSY);
    nor[START+BANK-1]=0;
    assert(!complete()&&!writes);nor[START+BANK-1]=255;held=0;
}
static double micros(void){
    struct timespec t;assert(timespec_get(&t,TIME_UTC)==TIME_UTC);
    return (double)t.tv_sec*1e6+t.tv_nsec/1000.;
}
static void reuse(int n){
    /* Two complete banks: recycle all 33 sectors with audio interleaved.
       Clock the host snapshot and worst polling call separately; the
       deterministic latency limit is one flash API call per input pass. */
    memcpy(pristine,nor,sizeof nor);programs=erases=resumes=writes=0;
    project.bpm=123;int first=slots[0];slots[0]=slots[2];slots[2]=first;
    takes[slots[0]].origin=project.bank[1];
    assert(pack()==n); /* independent byte-for-byte reference at SAVE */
    double start=micros();assert(journal_begin()&&!writes);
    double snapshot=micros()-start,worst=0;
    project.bpm=77;project.bank[0].profile^=1;takes[slots[0]].origin.profile^=1;pattern.orbit_scale=PAT_MAJOR;
    takes[slots[1]].cuts.labels[0]='X';takes[slots[1]].n=5;
    slots[2]=slots[0];slots[0]=first;
    int polls=0,running=0;
    while(journal_busy()){
        assert(++polls<3000&&!journal_begin());
        if(!running&&((FM1B_ERASE_SLICED&&resumes>=3)||erases==33)){
            action(PLAY,1);running=1;
        }
        if(running)render(FRAMES);
        start=micros();int r=tick();double elapsed=micros()-start;
        if(elapsed>worst)worst=elapsed;
        assert(journal_busy()?(r==0||r==BUSY):r==SAVED);
    }
    assert(running&&audio.frames>FRAMES*100&&erases==33&&resumes==99*FM1B_ERASE_SLICED);
    assert(programs==(n+255)/256+2&&polls>=programs+erases+resumes);
    assert(!memcmp(storage(),nor+START+HEADER,n));
    assert(!memcmp(pristine+START+BANK,nor+START+BANK,BANK));
    init();assert(journal_load()==1&&!audio.run&&project.bpm==123&&takes[1].n==CAP);
    render(FRAMES); /* publish the first silent block after simulated reboot */
    printf("%d polls, %d programs, %d erases, %d resumes; host snapshot %.0f us, max poll %.0f us, writer %zu B\n",
           polls,programs,erases,resumes,snapshot,worst,sizeof writer);
}
static void replacement(int version){
    full();project.bpm=88;
    if(version==13){
        project.bank[0].profile=CHOIR;
        takes[slots[2]].origin.profile=GRAVEL;
    }
}
static void interrupted(int n,int version){
    /* Cut each sector erase, a page in every sector, the final partial
       page and the commit. The untouched full generation must still play. */
    int last=34+(n+255)/256,retries=0,blocked=0;
    for(cut=0;cut<=last;cut++){
        if(cut>34&&(cut-34)%16&&cut<last-1)continue;
        memcpy(nor,pristine,sizeof nor);writes=0;replacement(version);
        assert(!journal_save()&&writes==cut+1&&!pending);
        assert(!memcmp(pristine+START+BANK,nor+START+BANK,BANK));
        init();assert(journal_load()==1&&project.bpm!=88&&takes[1].n==CAP);
        assert(takes[1].pcm[CAP-1]==(int16_t)((CAP-1)*31+1));
        assert(!audio.run&&!sounding()&&writes==cut+1);
        assert(pack()==n&&storage()[3]==version&&!memcmp(storage(),pristine+START+BANK+HEADER,n));
        replacement(version);int saved_cut=cut;cut=-1;writes=0;
        if(saved_cut<=33){ /* interrupted erase with remnants, or torn intent */
            assert(journal_warning==JOURNAL_READ_ONLY&&!journal_save()&&!writes);blocked++;
        }else{
            assert(journal_warning==JOURNAL_INTERRUPTED);
            if(saved_cut==34){ /* A different suffix cannot authenticate half a write. */
                takes[0].pcm[1]^=1;
                assert(!journal_save()&&!writes&&journal_warning==JOURNAL_READ_ONLY);
                takes[0].pcm[1]^=1;
            }
            assert(journal_save());
            assert(journal_warning==JOURNAL_OK);init();
            assert(journal_load()==1&&project.bpm==88&&takes[1].n==CAP);
            assert(!audio.run&&!sounding());
            if(version==13)assert(project.bank[0].profile==CHOIR&&takes[slots[2]].origin.profile==GRAVEL);
            retries++;
        }
        assert(!memcmp(pristine+START+BANK,nor+START+BANK,BANK));cut=saved_cut;
    }
    printf("V%d interruptions: %d protected ambiguous cuts, %d retries saved and reopened\n",version,blocked,retries);
    /* A driver returning success on a short erase, page or commit must
       not produce SAVED. Nor may a post-commit readback mismatch. */
    silent=1;
    int faults[]={0,33,34,last};
    for(int i=0;i<4;i++){
        memcpy(nor,pristine,sizeof nor);writes=0;cut=faults[i];
        assert(!journal_save());
        if(cut==33)assert(writes==34&&erased(nor+START+HEADER,BANK-HEADER));
    }
    silent=0;cut=-1;memcpy(nor,pristine,sizeof nor);writes=0;
    assert(journal_begin());
    for(int i=0;writes<=last;i++){assert(i<3000&&journal_busy());tick();}
    nor[START+HEADER+n-5]^=1;assert(!complete());
    int before=writes;init();assert(journal_load()==1&&!journal_save()&&writes==before);
    memcpy(nor,pristine,sizeof nor);
    /* Reuse a large bank for a short song. Old audio must not survive in slack. */
    init();project.bpm=131;erases=0;assert(journal_save()&&erases==33);
    init();assert(journal_load()==1&&project.bpm==131&&!takes[0].n);
}
int main(int argc,char **argv){
    fresh_banks();provenance();
    memset(nor,255,sizeof nor);writes=0;init();nor[START+1029]=7;
    assert(!journal_save()&&writes==0);nor[START+1029]=255;
    assert(!journal_load()&&journal_save());project.bpm=117;assert(journal_save());
    memcpy(pristine,nor,sizeof nor);protect();deferred();
    for(cut=0;cut<11;cut++){
        memcpy(nor,pristine,sizeof nor);init();assert(journal_load()==1&&project.bpm==117);
        project.bpm=94;writes=0;int ok=journal_save();init();assert(journal_load()==1&&project.bpm==(ok?94:117));
    }
    cut=-1;memset(nor,255,sizeof nor);full();audio.record=0;assert(!journal_begin());audio.record=-1;
    assert(journal_save());int n=pack();assert(n==134791&&writer.used==2491&&writer.count==20);
    init();assert(journal_load()==1&&!audio.run);
    for(int i=0;i<3;i++){assert(takes[i].n==CAP);for(int j=0;j<CAP;j++)assert(takes[i].pcm[j]==(int16_t)(j*31+i));}
    assert(journal_save());reuse(n);interrupted(n,9);
    nor[START+HEADER+5]^=1;init();assert(journal_load()==1&&takes[1].n==CAP&&!journal_save());
    printf("A/B journal: %d bytes, three takes, foreign, interrupted and corrupt banks checked\n",n);
    /* Recycle a full legacy bank with a V13 predecessor. A torn replacement
       must preserve the previous phrase, take origins and all three PCM buffers. */
    memset(nor,255,sizeof nor);full();assert(journal_save());
    project.bank[0].profile=GLASS_VOICE;takes[slots[2]].origin.profile=PULSE_VOICE;
    assert(pack()==MAX_DATA&&storage()[3]==13&&journal_save());
    memcpy(pristine,nor,sizeof nor);interrupted(MAX_DATA,13);
    /* Three full compact prints occupy exactly the old payload budget.
       Exercise non-default sample rates, silent reopen and held layers. */
    memset(nor,255,sizeof nor);init();project.bank[0].profile=MARA;
    for(int i=0;i<3;i++){
        Take *t=&takes[i];t->n=2*CAP;t->stride=4+i;t->origin=project.bank[0];
        for(int j=0;j<CAP;j++)t->pcm[j]=(int16_t)(j*31+i);
        project.mix.channel[i+2].pan=35+i*65;
        action(TRACK,i?1:2);action(DRONE_VIEW,1);if(i)action(SELECT,i);
    }
    action(PANIC,1);assert(pack()==MAX_DATA&&storage()[3]==15&&journal_save());
    init();assert(journal_load()==1&&!audio.run&&!sounding());
    for(int i=0;i<3;i++){
        assert(atmosphere(i)==i+1&&takes[i].n==2*CAP&&takes[i].stride==4+i);
        for(int j=0;j<CAP;j++)assert(takes[i].pcm[j]==(int16_t)(j*31+i));
    }
    if(argc==2&&!strcmp(argv[1],"--audit"))return 0;
    FILE *drone=fopen("build/drones.nor","wb");assert(drone);
    assert(fwrite(nor+START,1,BANK,drone)==BANK);fclose(drone);
    const char *names[]={"build/mixed.nor","build/clouds.nor","build/long.nor","build/chords.nor",
                         "build/rowan.nor","build/mara.nor","build/ellis.nor"};
    for(int group=0;group<7;group++){
        memset(nor,255,sizeof nor);init();
        if(group>=4){
            project.bank[0]=(Line){"CAN YOU HEAR ME? THE SUN IS GOING DOWN.",39,
                                   ROWAN+group-4,{72,48,127,18}};
            assert(strlen(project.bank[0].text)==project.bank[0].n);
        }
        for(int i=0;i<3;i++){
            takes[i].n=CAP;takes[i].origin=project.bank[0];
            for(int j=0;j<CAP;j++)takes[i].pcm[j]=(int16_t)(190*(j%(61+i*4))-5900);
            project.patch[i].mode=group>=3?SUB:group?group:i;project.patch[i].ratio=2;project.patch[i].trim[2]=1;
            project.patch[i].grain[1]=170;project.patch[i].grain[2]=60;
            project.part[i].enabled=1;project.part[i].step[0]=25;
            project.mix.channel[i+2].pan=35+i*65;project.mix.channel[i+2].plate=40;project.mix.channel[i+2].delay=50;
        }
        if(group>=3){
            library.drum[0]=(Beat){3,0,9};
            for(int i=0;i<3;i++)library.synth[i][0]=(Sound){(4+i)|(LOOP_MODE<<4)|64,64,1};
        }
        assert(journal_save());FILE *f=fopen(names[group],"wb");assert(f);
        assert(fwrite(nor+START,1,BANK,f)==BANK);fclose(f);
    }
}
