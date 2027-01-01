#include "core.h"
#include "duet.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>

/* Measure the rendered key groups, including encoder legends, rather than
   checking the length of a list of example strings. */
static struct {int x,y,w;} keys[20];
static int count,views,total;
void check_key(int x,int y,int w,const char *k,const char *what){
    if(w<6*(int)(strlen(k)+strlen(what))+13)fprintf(stderr,"Narrow: %s %s w=%d\n",k,what,w);
    assert(w>=6*(int)(strlen(k)+strlen(what))+13);
    if(x<8||x+w>232||y<2||y+14>238)fprintf(stderr,"Outside inset: %s %s [%d,%d] y%d\n",k,what,x,x+w,y);
    assert(x>=8&&x+w<=232&&y>=2&&y+14<=238&&count<20);
    for(int j=0;j<count;j++){
        int dy=y-keys[j].y;
        if(dy<=-16||dy>=16)continue;
        int gap=x<keys[j].x?keys[j].x-x-w:x-keys[j].x-keys[j].w;
        if(gap<4)fprintf(stderr,"Crowded: %s %s y%d gap%d\n",k,what,y,gap);
        assert(gap>=4);
    }
    keys[count].x=x;keys[count].y=y;keys[count++].w=w;total++;
}
static void rail(void){
    init();ui.reduce=1;
    for(int preview=0;preview<2;preview++){
        if(preview){action(ACCEPT,1);render(256);}
        count=0;uint16_t *p=draw(8100+preview*33);
        /* One divider before the knobs. Leave the gutter above the outlined
           actions clear, even during preview. */
        for(int x=0;x<240;x++){
            int inside=x>=8&&x<232;
            assert(!!p[169*240+x]==inside&&!p[213*240+x]);
            int button=inside&&(x-8)%76<72;
            for(int y=214;y<240;y++){
                /* Ignore the horizontal blue fringe of a lit pixel. */
                if(y<219||y>=235||!button)assert((p[y*240+x]&0x7e0)<=3*32);
                else if(y==219||y==234||(x-8)%76==71){
                    /* Compare on the same scanline so CRT shading cancels. */
                    uint16_t fill=p[y*240+x-(x-8)%76];
                    assert(fill&&p[y*240+x]==fill);
                }
            }
        }
        for(int j=0;j<4;j++){
            int x=8+j*57,first=213,last=169;
            for(int y=170;y<213;y++)for(int k=x;k<x+53;k++)if(p[y*240+k]){
                if(y<first)first=y;if(y>last)last=y;
            }
            assert(first<last&&abs((first-170)-(212-last))<=1);
            for(int y=first;y<=last;y++)assert(p[y*240+x]&&p[y*240+x+52]);
        }
    }
}
/* A preview must leave the entire input surface in place, even at 64
   characters. The sounding word and the transport can change. */
static void draft(void){
    static uint16_t before[240*240];
    init();ui.reduce=1;count=0;
    memcpy(before,draw(8200),sizeof before);
    action(EDIT,1);count=0;
    uint16_t *p=draw(8240);
    assert(!memcmp(before+169*240,p+169*240,44*240*sizeof *p));
    while(project.bank[0].n)action(ERASE,1);
    for(int grid=0;grid<2;grid++){
        count=0;p=draw(8300+grid*33);int ink=0;
        for(int y=grid?29:27;y<(grid?44:42);y++)for(int x=18;x<110;x++)ink+=!!p[y*240+x];
        assert(ink>60&&!project.bank[0].n&&!ui.caret[0]);
        action(GRID,1);
    }
    for(int i=0;i<TEXT_LIMIT;i++)action(TYPE,"HELLO WORLD "[i%12]);
    count=0;memcpy(before,draw(8400),sizeof before);
    action(PLAY,1);for(int i=0;i<32;i++)render(256);
    count=0;p=draw(8600);
    assert(preview_line()==1&&!audio.run&&ui.caret[0]==TEXT_LIMIT);
    assert(!memcmp(before,p,23*240*sizeof *p));
    assert(!memcmp(before+64*240,p+64*240,149*240*sizeof *p));
    assert(memcmp(before+219*240,p+219*240,16*240*sizeof *p));
}
static void view(void){
    for(int detail=0;detail<=1;detail++)for(int power=0;power<=5;power++){
        ui.detail=detail;ui.power=power;count=0;draw(8000+33*views++);assert(count);
    }
    ui.detail=0;
}
static void snapshot(FILE *f){
    count=0;uint16_t *p=draw(9000+33*views++);
    assert(fwrite(p,2,240*240,f)==240*240);
}
int main(void){
    rail();draft();
    init();action(NEW_LINE,1);action(TYPE,'A');view();action(LINE_BEAT,1);action(NEW_LINE,1);action(TYPE,'B');action(LINE_BEAT,1);view();
    action(PANIC,1);action(REC,1);for(int j=0;j<350;j++)render(256);action(CHOP,1);assert(ui.steps);view();
    init();view();action(ACCEPT,1);render(256);view();action(EDIT,1);view();action(GRID,1);view();action(HOME,1);render(256);
    action(SONG,1);view();action(QUEUE,1);view();action(PHRASES,1);view();
    action(HOME,1);action(TRACK,1);view();action(TRACK,1);
    takes[0].n=CAP;
    for(int i=0;i<ENGINES;i++){
        project.patch[0].mode=i;view();heads[0].mode=i;heads[0].running=1;view();
        if(i==GRAIN){project.patch[0].freeze=1;view();}
        heads[0].running=0;
    }
    for(int m=EUCLID;m<=GATE;m++){action(m,1);view();action(m,1);}
    for(int b=1;b<=4;b++){ui.bus=b;view();}ui.bus=0;
    action(SCOPE_VIEW,1);view();action(HOME,1);
    action(SOURCES,1);view();action(ACCEPT,1);view();action(HOME,1);
    session.page=1;view();
    duet_open(&session.sync,GUEST,111);session.stage=FIND;view();session.found=2;view();
    session.stage=KEY;view();session.group=2;view();session.stage=CONNECT;view();
    session.error=NET_KEY;view();session.error=0;session.stage=LINKED;
    for(int role=HOST;role<=GUEST;role++){
        duet_open(&session.sync,role,111);session.sync.locked=1;session.sync.members=1;
        view();session.sync.playing=1;session.sync.players=1;session.sync.me=role==GUEST;view();
    }
    session=(Session){0};init();action(TRACK,2);action(MANAGE,1);
    for(int i=0;i<6;i++){
        view();action(ACCEPT,1);view();action(ACCEPT,1);action(SELECT,1);
    }
    action(HOME,1);init();FILE *f=fopen("build/workflow.rgb","wb");assert(f);
    action(SOURCES,1);action(FAVORITE,1);action(ACCEPT,1);
    for(int i=0;i<55;i++)render(256);
    action(SELECT,1);snapshot(f);action(DETAIL,1);snapshot(f);
    action(HOME,1);action(MANAGE,1);action(SELECT,1);action(SELECT,1);action(ACCEPT,1);snapshot(f);
    action(HOME,1);session.page=1;session.stage=KEY;session.group=1;
    duet_open(&session.sync,GUEST,111);
    __builtin_memcpy(session.name,"RAMBLE-1234",12);__builtin_memcpy(session.pass,"abcd2",6);session.typed=5;
    snapshot(f);assert(!fclose(f));
    printf("Native layout: %d states, %d control groups, minimum 4 px horizontal gap\n",views,total);
}
