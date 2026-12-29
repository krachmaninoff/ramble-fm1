#include "core.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned hash(unsigned h,const void *data,int n){
    const uint8_t *p=data;
    for(int i=0;i<n;i++)h=(h^p[i])*16777619u;
    return h;
}
static void fixture(int version){
    init();
    for(int i=0;i<SLOTS;i++){
        Take *t=&takes[i];t->n=CAP;t->origin=project.bank[i];
        for(int j=0;j<CAP;j++)t->pcm[j]=(j*73%16384)-8192;
        project.patch[i].mode=i;project.patch[i].trim[2]=1;
        project.part[i].enabled=1;project.part[i].step[0]=25;
    }
    if(version>=7){pattern.mode[1]=EUCLID;pattern.row[PAT_B].pulses=7;}
}
static unsigned play(int frames,int chunk){
    unsigned pcm=0;
    action(PLAY,1);
    while(frames){
        int n=frames<chunk?frames:chunk;
        render(n);frames-=n;
        for(int i=0;i<n;i++){
            assert(samples[i]>-1&&samples[i]<1&&second[i]>-1&&second[i]<1);
            pcm=hash(pcm,&samples[i],sizeof(float));pcm=hash(pcm,&second[i],sizeof(float));
        }
    }
    return pcm;
}
static void run(int n){
    while(n>FRAMES){render(FRAMES);n-=FRAMES;}
    if(n)render(n);
}
static void select_param(int track,int param){
    if(!ui.morph)action(MORPH,1);
    action(TRACK,track-ui.track);action(SELECT,param-ui.param);
    assert(ui.track==track&&ui.param==param);
}
static void baseline(int version){
    fixture(version);
    int n=pack();unsigned data=hash(0,storage(),n),pcm=0;
    assert(storage()[3]==version&&n==(version==6?133992:134103));
    assert(data==(version==6?0x26efc5d0u:0x07adb0efu));
    action(PLAY,1);
    for(int i=0;i<180;i++){
        render(FRAMES);
        pcm=hash(pcm,samples,sizeof samples);pcm=hash(pcm,second,sizeof second);
    }
    printf("V%d %d bytes %08x stereo %08x\n",version,n,data,pcm);
    action(PANIC,1);select_param(1,MOR_LEVEL);action(KNOB,-100);action(ACCEPT,1);
    assert(morph_custom()&&unpack(n)&&!morph_custom()&&!ui.morph&&!audio.run);
    assert(pack()==n&&hash(0,storage(),n)==data);
    unsigned original=play(RATE,FRAMES);
    fixture(version);select_param(1,MOR_LEVEL);action(KNOB,-100);action(ACCEPT,1);action(ACCEPT,1);
    assert(morph_custom()&&!morph_view(1,MOR_LEVEL).enabled);
    assert(play(RATE,FRAMES)==original&&morph_mix==&project.mix);
}
static void controls(void){
    init();action(EUCLID,1);action(MORPH,1);assert(!ui.pattern&&ui.morph);
    action(SELECT,-1);assert(ui.param==MOR_PLATE);
    action(TRACK,2);action(SELECT,5);assert(ui.param==MOR_FINE);
    action(TRACK,-1);assert(ui.param==MOR_LEVEL&&!morph_custom());
    action(TRACK,-1);action(EDIT,1);assert(morph_dial(0)==100);
    action(MIX,1);assert(ui.bus==1&&!ui.morph);
    action(KNOB,-100);action(MORPH,1);assert(!ui.bus);
    action(DETAIL,1);action(EDIT,1);action(DETAIL,0);
    assert(morph_dial(1)==0&&morph_dial(0)==100);
    action(KNOB+2,-127);assert(morph_dial(2)==1);
    action(ACCEPT,1);action(PLAY,1);run(1);
    assert(morph_mix->channel[0].level==100&&project.mix.channel[0].level==0);
    run(2205);assert(morph_view(0,0).position==100&&morph_mix->channel[0].level==0);
    run(2205);assert(morph_view(0,0).position==0&&morph_mix->channel[0].level==100);
    action(DETAIL,1);action(KNOB+2,25);assert(morph_dial(3)&&morph_dial(2)==25);
    action(DETAIL,0);
    const int expected[]={75,84,94,56};
    for(int i=0;i<4;i++){
        if(i)action(KNOB+3,1);
        run(5000);MorphView v=morph_view(0,MOR_LEVEL);
        assert(v.enabled&&v.curve==i&&v.position==25&&v.value==expected[i]);
        assert(morph_mix->channel[0].level==v.value&&v.base==0);
    }
    action(MORPH_A,1);assert(morph_dial(0)==56); /* live capture */
    action(MORPH_HOLD,1);run(500);assert(morph_view(0,0).position!=25);
    action(ACTIVATE,1);run(1);assert(morph_mix==&project.mix&&morph_view(0,0).value==0);
    action(MORPH_B,1);assert(morph_dial(1)==0);
    action(HOME,1);assert(!ui.morph&&audio.run);
    puts("capture, bypass, loop, hold, curves and page focus OK");
}
static void constant(int t,int p,int delta){
    select_param(t,p);action(KNOB,delta);action(MORPH_HOLD,1);action(ACCEPT,1);
}
static void dormant(void){
    init();select_param(4,MOR_FINE);action(KNOB,-60);action(KNOB+1,60);
    action(DETAIL,1);action(KNOB,1);action(KNOB+2,25);
    int n=pack();assert(storage()[3]==8&&n==927+111+240);
    init();assert(unpack(n)&&!pattern_custom()&&!ui.morph);
    MorphView v=morph_view(4,MOR_FINE);
    assert(!v.enabled&&v.hold&&v.position==25&&v.a==-599&&v.b==600&&v.value==0);
    select_param(4,MOR_FINE);action(ACCEPT,1);assert(morph_view(4,MOR_FINE).value==-299);
    action(PLAY,1);action(MORPH,1);run(4410);
    assert(!ui.morph&&morph_view(4,MOR_FINE).value==-299);
}
static void sound(void){
    fixture(7);project.mix.channel[0].type=1;project.patch[1].freeze=1;
    Project before=project;
    constant(0,MOR_LEVEL,-30);constant(0,MOR_PAN,-70);constant(0,MOR_CUT,-30);
    constant(0,MOR_SEND,90);constant(0,MOR_PLATE,100);
    constant(3,MOR_POS,30);constant(3,MOR_SIZE,-20);constant(3,MOR_DENS,40);
    constant(3,MOR_SPREAD,64);constant(4,MOR_FINE,-60);
    assert(morph_dial(0)==-600);
    unsigned modulated=play(RATE,128);
    assert(!memcmp(&before,&project,sizeof project));
    assert(heads[2].rate>.176f&&heads[2].rate<.177f);
    assert(heads[1].pos>16315&&heads[1].pos<16317);
    int played=heads[2].played;
    action(ACCEPT,1);render(1);
    assert(heads[2].rate==.25f&&heads[2].played==played+1);
    select_param(3,MOR_POS);action(ACCEPT,1);render(1);
    assert(heads[1].pos>9700&&heads[1].pos<9703);
    fixture(7);project.mix.channel[0]=(Strip){.level=70,.pan=30,.cut=52,.type=1,.res=12,.delay=90,.plate=100};
    Patch *p=&project.patch[1];p->freeze=1;
    p->grain[0]=74;p->grain[1]=65;p->grain[2]=64;p->grain[3]=80;
    project.patch[2].cents_lo=project.patch[2].cents_hi=0;
    assert(play(RATE,FRAMES)==modulated);
    fixture(7);assert(play(RATE,FRAMES)!=modulated);
    printf("10 held destinations match direct edits: stereo %08x\n",modulated);
}
static void checksum(uint8_t *b,int n){
    unsigned c=~0u;
    for(int i=0;i<n-4;i++){
        c^=b[i];
        for(int j=0;j<8;j++)c=c&1?(c>>1)^0xedb88320u:c>>1;
    }
    c=~c;for(int j=0;j<4;j++)b[n-4+j]=c>>(j*8);
}
static void legacy(void){
    static const int sizes[]={0,634,676,739,794,827};
    for(int v=1;v<=5;v++){
        init();int n=pack();uint8_t *b=storage();assert(n==927);
        int off=4+sizes[v];b[3]=v;
        if(v==5){memmove(b+off,b+4+sizeof project,8);off+=8;}
        memset(b+off,0,6);n=off+10;checksum(b,n);
        select_param(4,MOR_FINE);action(ACCEPT,1);pattern.mode[0]=ARP;
        assert(unpack(n)&&!morph_custom()&&!pattern_custom()&&!audio.run&&!sounding());
    }
    puts("V1..V5 migration OK");
}
static int spans,meta;
static int collect(const uint8_t *p,unsigned n){
    spans++;
    for(int i=0;i<SLOTS;i++)if(p==(const uint8_t *)takes[i].pcm)return 1;
    meta+=n;return 1;
}
static void full(void){
    fixture(7);
    for(int t=0;t<5;t++)for(int p=0;p<(t<2?5:10);p++){
        select_param(t,p);
        for(int k=0;k<2;k++){action(KNOB,-127);action(KNOB+1,127);}
        action(KNOB+2,-32+t);action(KNOB+3,p%4);action(ACCEPT,1);
        MorphView v=morph_view(t,p);
        assert(v.enabled&&v.a==v.low&&v.b==v.high);
    }
    action(DETAIL,1);action(KNOB+1,-1);action(KNOB+2,100);
    assert(morph_view(4,MOR_FINE).value==599&&morph_valid(&morph));
    Morph expected=morph;Pattern runner=pattern;Project before=project;
    int n=pack();uint8_t *b=storage();assert(n==134343&&n<=134800&&b[3]==8);
    assert(stream_project(collect)&&meta==2043&&spans==18);
    unsigned data=hash(0,b,n),pcm=play(2*RATE,FRAMES);
    assert(pack()==n&&hash(0,b,n)==data&&!memcmp(&before,&project,sizeof project));
    assert(!unpack(n)&&ui.notice==BUSY);init();
    assert(read_project(b,n,0)&&!morph_custom()&&!pattern_custom()&&!takes[0].n);
    assert(unpack(n)&&!memcmp(&expected,&morph,sizeof morph)&&!memcmp(&runner,&pattern,sizeof pattern));
    assert(!ui.morph&&!sounding()&&!audio.run&&takes[2].n==CAP);
    assert(play(2*RATE,31)==pcm); /* same clock across callback partitions */
    init();project.bpm=135;select_param(1,MOR_PAN);action(MORPH_B,1);
    Morph saved=morph;
    enum { ROUTES=4+903+10+111 };
    const int bad[][2]={{3,9},{4+903,0},{ROUTES-1,255},{ROUTES,101},{ROUTES+2,16},
                        {ROUTES+3,0},{ROUTES+4,101},{ROUTES+5,16},{ROUTES+239,255},
                        {ROUTES+236,255},{ROUTES+240,255},{n-5,0}};
    for(unsigned i=0;i<sizeof bad/sizeof bad[0];i++){
        int j=bad[i][0];uint8_t old=b[j];b[j]=bad[i][1];
        if(j!=n-5)checksum(b,n); /* semantic errors with a valid CRC, then PCM damage */
        assert(!unpack(n)&&project.bpm==135&&!takes[0].n&&!memcmp(&saved,&morph,sizeof saved));
        b[j]=old;checksum(b,n);
    }
    assert(!unpack(n-1)&&!read_project(b,134801,0));
    checksum(b,ROUTES+100);assert(!unpack(ROUTES+100));
    printf("40 routes, V8 %d bytes, %d metadata, %d spans, chunk-invariant stereo %08x; corruption rejected\n",n,meta,spans,pcm);
}
int main(void){
    baseline(6);baseline(7);legacy();controls();dormant();sound();full();
    return 0;
}
