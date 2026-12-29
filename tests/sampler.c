#undef NDEBUG
#include "core.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <time.h>
static Patch *fixture(int mode,int length,int amplitude){
    init();Take *t=&takes[slots[0]];t->n=length;
    for(int j=0;j<length;j++)t->pcm[j]=amplitude*sin(j*440*6.283185307/11025);
    Patch *p=&project.patch[0];p->mode=mode;p->trim[3]=64;return p;
}
static void weak_tone(void){
    /* A fixed search penalty can effectively turn phase matching off in
       quiet passages. Check short-time amplitude as well as mean pitch. */
    for(int amp=32;amp<=8192;amp*=256){
        Patch *p=fixture(STRETCH,11025,amp);p->ratio=2;trigger(0,0);
        float prev=0,worst=1,jump=0;int up=0;
        for(int block=0;block<256;block++){
            float energy=0;
            for(int j=0;j<256;j++){
                float v=sampler_tick(0)*32768/amp;
                if(v>0&&prev<=0)up++;
                if(fabsf(v-prev)>jump)jump=fabsf(v-prev);
                energy+=v*v;prev=v;
            }
            if(block&&energy/256<worst)worst=energy/256;
        }
        printf("stretch %d peak PCM: %.2f Hz, weakest 256-frame RMS %.3f, max step %.3f\n",amp,up*44100./65536,sqrt(worst),jump);
        assert(up>=651&&up<=656&&worst>.38f&&jump<.11f);
    }
}
/* A 73.5 Hz voiced source, exactly 150 source samples per cycle. Measure
   cycle-to-cycle error in the output, independent of absolute level/phase. */
static double periodic_error(int q,int busy){
    Patch *p=fixture(STRETCH,11025,0);p->ratio=2;
    for(int j=0;j<11025;j++){
        double x=j*6.283185307179586/150;
        takes[0].pcm[j]=10000*sin(x)+5100*sin(3*x)+2400*sin(11*x);
    }
    stretch_quality[0]=q;
    for(int i=1;i<busy;i++){
        takes[i].n=11025;project.patch[i].mode=GRAIN;trigger(i,0);
    }
    trigger(0,0);
    float cycle[600]={0};double energy=0,err=0;
    for(int j=0;j<96000;j++){
        float s=sampler_tick(0),diff=s-cycle[j%600];cycle[j%600]=s;
        if(j>=1200){err+=diff*diff;energy+=s*s;}
    }
    assert(energy>1000&&heads[0].pos==750);
    return sqrt(err/energy);
}
static void stretch_profiles(void){
    double eco=periodic_error(1,1),high=periodic_error(2,1),mid=periodic_error(0,2);
    printf("cycle error: ECO %.5f, AUTO (two heads) %.5f, HIGH %.5f\n",eco,mid,high);
    fflush(stdout);
    assert(high<mid&&mid<eco*.5&&periodic_error(0,1)==high&&periodic_error(0,3)==eco);
    assert(periodic_error(2,3)==high);
    Patch *p=fixture(STRETCH,11025,8192);
    project.quality=GRAIN_22;action(TRACK,2);
    for(int i=0;i<SLOTS;i++){
        assert(!stretch_quality[i]);
        project.patch[i]=*p;takes[i]=takes[0];project.detail[i].auto_gain=1;
        action(KNOB+1,i);assert(stretch_quality[i]==i);
        if(i+1<SLOTS)action(TRACK,1);
        trigger(i,0);
    }
    action(KNOB+1,20);assert(stretch_quality[2]==2);
    float prev[SLOTS]={0};int up[SLOTS]={0};
    for(int j=0;j<8*RATE;j++){
        if(j==1011)action(KNOB+1,-20);
        if(j==2041)action(KNOB+1,2);
        for(int i=0;i<SLOTS;i++){
            assert(heads[i].running&&heads[i].rate==.25f&&heads[i].pos==j*(1.f/32));
            float s=sampler_tick(i);assert(isfinite(s)&&fabsf(s-prev[i])<.03f);
            if(s>0&&prev[i]<=0)up[i]++;
            prev[i]=s;
        }
    }
    for(int i=0;i<SLOTS;i++)assert(!heads[i].running&&heads[i].played==8*RATE);
    sampler_reset(0);
    for(int i=0;i<SLOTS;i++){
        assert(up[i]>3500&&up[i]<3540&&stretch_quality[i]==i);
        assert(project.detail[i].auto_gain&&project.patch[i].trim[3]==64&&project.quality==GRAIN_22);
        assert(project.patch[i].grain[1]==85);
    }
}
static void browse(void){
    Patch *p=fixture(CLIP,11025,9000);Head *h=heads;
    action(TRACK,2);action(NOTE,7);render(256);float keyed=h->rate;
    action(SELECT,1);render(256);
    assert(h->mode==GRAIN&&h->played==512&&h->rate==keyed);
    action(ACCEPT,1);float pin=h->pos;render(256);assert(p->freeze&&pin==h->pos);
    action(EDIT,1);render(256);assert(h->mode==STRETCH&&h->rate==keyed&&h->pos>pin);
    action(KNOB+2,5);action(KNOB+3,100);assert(fabsf(h->rate-.529732f)<.00001f);
    action(KNOB+3,-100);assert(fabsf(h->rate-.5f)<.00001f);
    int up=0;float prev=0;
    for(int j=0;j<RATE;j++){
        float v=sampler_tick(0);if(v>0&&prev<=0)up++;prev=v;
    }
    printf("live +7 key +5 transpose: %d Hz\n",up);assert(up>875&&up<885);
    action(SELECT,1);render(256);assert(h->mode==STRETCH&&h->running);
    action(SELECT,-3);render(256);assert(h->mode==CLIP&&h->running&&h->played==RATE+1536);
}
static void grains(void){
    Patch *p=fixture(GRAIN,11025,8192);Head *h=heads;
    p->freeze=1;p->grain[0]=100;p->grain[1]=12;p->grain[2]=1;p->grain[3]=0;trigger(0,0);
    float pin=h->pos;int audible=0;
    for(int j=0;j<RATE;j++)if(sampler_tick(0)!=0)audible++;
    assert(pin==h->pos&&pin<11025&&pin>=11024&&audible>450&&audible<540);
    sampler_tick(0);sampler_turn(0,1,188);sampler_turn(0,2,63);sampler_turn(0,0,-50);
    pin=h->pos;int births=0,peak=0;float energy=0,prev=0,jump=0;
    for(int j=0;j<RATE;j++){
        float v=sampler_tick(0);int live=0;
        for(int k=0;k<8;k++)if(h->particles[k].duration){
            live++;if(h->particles[k].age==1)births++;
        }
        if(live>peak)peak=live;
        if(fabsf(v-prev)>jump)jump=fabsf(v-prev);
        prev=v;if(j>=8192)energy+=v*v;
        assert(isfinite(v)&&fabsf(v)<=.251f&&h->pos==pin);
    }
    printf("grain: %d sparse frames; %d dense births, peak %d live, RMS %.4f, max step %.4f\n",audible,births,peak,sqrt(energy/(RATE-8192)),jump);
    assert(births==64&&peak==8&&energy>1&&jump<.03f);
    p->freeze=0;sampler_tick(0);assert(h->pos>pin);
}
static void grain_detail(void){
    Patch *p=fixture(GRAIN,11025,8192);Detail *d=&project.detail[0];Head *h=heads;
    p->grain[0]=75;p->grain[1]=12;p->grain[2]=10;p->grain[3]=0;
    action(TRACK,2);action(DETAIL,1);action(KNOB,-60);action(KNOB+2,100);action(KNOB+3,1);
    assert(d->scan==50&&d->interval==100&&grain_quality()==GRAIN_22);
    action(NOTE,0);float from=h->pos;int audible=0;float wet[1024];
    for(int j=0;j<RATE;j++){
        float s=sampler_tick(0);if(fabsf(s)>.00001f)audible++;
        if(j<1024)wet[j]=s;
    }
    assert(audible>2500&&audible<2700&&fabsf(h->pos-from+5512.5f)<.01f);
    action(ACCEPT,1);from=h->pos;action(KNOB,100);render(256);assert(h->pos==from);
    action(ACCEPT,1);render(256);assert(h->pos>from);
    action(KNOB,-100);action(KNOB+3,1);sampler_reset(0);trigger(0,0);
    float diff=0;for(int j=0;j<1024;j++)diff+=fabsf(wet[j]-sampler_tick(0));
    assert(grain_quality()==GRAIN_44&&diff>.1f);
    action(KNOB+1,-100);sampler_reset(0);trigger(0,12);int up=0;float prev=0;
    for(int j=0;j<RATE/4;j++){
        float s=sampler_tick(0);if(s>0&&prev<=0)up++;prev=s;
    }
    assert(up==220&&d->mix==0&&p->grain[1]==12);
    for(int i=1;i<3;i++){
        takes[i].n=11025;project.patch[i].mode=GRAIN;trigger(i,0);
    }
    assert(grain_quality()==GRAIN_44);action(KNOB+3,-2);assert(grain_quality()==GRAIN_22);
    trigger(1,-100);assert(grain_quality()==GRAIN_44);
    action(KNOB+3,1);action(PANIC,1);int n=pack();init();assert(unpack(n));
    assert(d->scan==50&&d->interval==100&&d->mix==0&&project.quality==GRAIN_22);
    printf("grain detail: %d wet frames, %.3f quality delta, dry %d Hz\n",audible,diff,up*4);
}
static void clip_detail(void){
    Patch *p=fixture(CLIP,11025,0);Take *t=&takes[0];
    for(int j=0;j<11025;j++)t->pcm[j]=8192;
    int n=pack();init();assert(unpack(n)&&t->peak==8192);
    action(TRACK,2);action(DETAIL,1);action(EDIT,1);action(KNOB+2,97);
    assert(sampler_gain(0)==128&&sampler_gain(1)==85&&p->mode==CLIP);
    action(ACCEPT,1);float mid=0,full=0,end=0;
    for(int j=1;j<=RATE;j++){
        float v=sampler_tick(0);if(j==2200)mid=v;if(j==RATE/2)full=v;if(j==RATE)end=v;
    }
    assert(fabsf(mid-.25f)<.001f&&full==.5f&&end<.00001f&&!heads[0].running);
    action(DETAIL,0);action(KNOB+3,-32);assert(sampler_gain(0)==32);
    trigger(0,0);for(int j=0;j<5000;j++)full=sampler_tick(0);assert(full==.125f);
}
static void boundaries(void){
    /* A smooth ramp with a full-scale discontinuity if read as a raw loop. */
    float worst=0;
    for(int mode=CLIP;mode<=STRETCH;mode++)for(int dir=1;dir<=3;dir++){
        Patch *p=fixture(mode,254,0);Take *t=&takes[slots[0]];
        for(int j=0;j<254;j++)t->pcm[j]=(j-127)*220;
        p->trim[2]=dir;p->grain[0]=100;p->grain[2]=64;trigger(0,0);
        float prev=0;
        for(int j=0;j<20000;j++){
            if(j==9100)trigger(0,0);
            if(j==9400&&mode==CLIP)sampler_turn(0,0,85);
            if(j==9800&&mode==CLIP)sampler_turn(0,3,-64);
            if(j==10500&&mode==CLIP)sampler_turn(0,3,64);
            float v=sampler_tick(0),d=fabsf(v-prev);prev=v;
            if(d>worst)worst=d;
            assert(heads[0].running&&isfinite(v)&&fabsf(v)<=.86f);
        }
        trigger(0,-100);assert(!heads[0].running);
        for(int j=0;j<1024;j++){float v=sampler_tick(0);assert(fabsf(v-prev)<.02f);prev=v;}
        assert(prev==0);
    }
    printf("trim, retrigger, loop, gain: max ramp step %.5f\n",worst);assert(worst<.04f);
}
static void dense_chord(void){
    fixture(GRAIN,11025,8192);
    for(int i=0;i<3;i++){
        Patch *p=&project.patch[i];p->mode=GRAIN;p->trim[3]=64;
        p->freeze=1;p->grain[1]=200;p->grain[2]=64;p->grain[3]=0;
        takes[slots[i]].n=11025;
        for(int j=0;j<11025;j++)takes[slots[i]].pcm[j]=8192*sin(j*440*6.283185307/11025);
        trigger(i,(i-1)*12);
    }
    float energy[3]={0};
    for(int j=0;j<40960;j++)for(int i=0;i<3;i++){
        float v=sampler_tick(i);if(j>=8192)energy[i]+=v*v;
    }
    for(int i=0;i<3;i++)printf("%d Hz frozen RMS %.5f\n",220<<i,sqrt(energy[i]/32768));
    fflush(stdout);for(int i=0;i<3;i++)assert(energy[i]>12);
}
static void short_loop(void){
    Patch *p=fixture(CLIP,25,12000);p->trim[2]=1;trigger(0,12);
    float energy=0,prev=0,jump=0;
    for(int j=0;j<8192;j++){
        float v=sampler_tick(0);if(j>=1024)energy+=v*v;
        if(fabsf(v-prev)>jump)jump=fabsf(v-prev);
        prev=v;
    }
    printf("50-frame CLIP RMS %.4f, max step %.4f\n",sqrt(energy/7168),jump);
    fflush(stdout);assert(energy>80&&jump<.09f);
}
static void trim_limits(void){
    for(int mode=CLIP;mode<=STRETCH;mode++){
        Patch *p=fixture(mode,127,0);Take *t=&takes[slots[0]];
        /* Any leaking interpolation tap, phase probe or wrap would admit
           a much louder value of opposite polarity from outside the trim. */
        for(int j=0;j<127;j++)t->pcm[j]=j>=123?1024:-32768;
        p->trim[0]=123;p->trim[2]=2;p->grain[0]=100;p->freeze=1;
        p->pitch=48;p->cents_lo=176;p->cents_hi=4;trigger(0,24);
        for(int j=0;j<8192;j++){
            float v=sampler_tick(0);assert(v>=0&&v<.032f&&heads[0].running);
        }
    }
    for(int mode=CLIP;mode<=STRETCH;mode+=2){
        Patch *p=fixture(mode,11025,4000);p->trim[0]=7;p->trim[1]=27;
        int frames=(11025*27/127-11025*7/127)*4*(mode==CLIP?1:8);
        trigger(0,0);
        for(int j=0;j<frames;j++){assert(heads[0].running);sampler_tick(0);}
        assert(!heads[0].running);
    }
}
static int run(int i,int expected){
    int up=0,n=0;float prev=0;
    while(heads[i].running){float v=sampler_tick(i);assert(isfinite(v));if(v>0&&prev<=0)up++;prev=v;assert(++n<=expected+4);}
    printf("%d frames, %.2f Hz\n",n,up*44100./n);fflush(stdout);assert(n==expected);return up;
}
static void stretch_cost(void){
    /* Same take, live key and duration for every profile. Host timings are
       observations, never a portable threshold or a board deadline test. */
    static const char *names[]={"AUTO","ECO","HIGH"};
    for(int q=0;q<3;q++){
        Patch *p=fixture(STRETCH,11025,8192);p->ratio=1;
        stretch_quality[0]=q;trigger(0,12);
        int cycles=0;float prev=0;
        clock_t start=clock();
        for(int j=0;j<16*RATE;j++){
            assert(heads[0].running);
            float s=sampler_tick(0);
            if(s>0&&prev<=0)cycles++;
            prev=s;
        }
        clock_t ticks=clock()-start;
        assert(!heads[0].running&&cycles>875*16&&cycles<885*16);
        printf("%s 16x +12: %.2f Hz, %.2f ms host for 16 s\n",names[q],cycles/16.,1000.*ticks/CLOCKS_PER_SEC);
    }
}
int main(void){
    stretch_profiles();stretch_cost();
    weak_tone();browse();grains();grain_detail();clip_detail();boundaries();dense_chord();short_loop();trim_limits();
    init();
    for(int i=0;i<3;i++){
        takes[i].n=11025;
        for(int j=0;j<11025;j++)takes[i].pcm[j]=8000*sin(j*440*6.283185307/11025);
    }
    Patch *p=&project.patch[0];p->mode=STRETCH;
    for(int k=0;k<3;k++){
        p->ratio=k;trigger(0,0);int mul=8<<k;
        int cycles=run(0,44100*mul);assert(cycles>435*mul&&cycles<445*mul);
    }
    trigger(0,0);sampler_turn(0,2,12);int up=run(0,44100*32);assert(up>860*32&&up<900*32);
    for(int i=0;i<3;i++){project.patch[i].mode=i;project.patch[i].trim[2]=1;trigger(i,0);}
    action(PLAY,1);action(TRACK,3);action(ACCEPT,1);float frozen=heads[1].pos;
    for(int j=0;j<700;j++)render(256);
    assert(frozen==heads[1].pos&&audio.run);
    for(int i=0;i<3;i++)assert(heads[i].played==700*256&&heads[i].meter>0);
    for(int mode=1;mode<=2;mode++){
        for(int i=0;i<3;i++){project.patch[i].mode=mode;trigger(i,0);}
        for(int j=0;j<1024;j++)render(256);
        for(int i=0;i<3;i++)assert(heads[i].played==1024*256);
    }
    init();action(PLAY,1);action(REC,1);for(int j=0;j<128;j++)render(256);action(REC,1);
    action(EDIT,1);action(ACCEPT,1);action(ACCEPT,1);action(BAKE,1);
    for(int j=0;j<256;j++)render(256);action(REC,1);
    assert(ui.track==3&&takes[slots[1]].n==16384&&takes[slots[0]].n==8192);
    action(PANIC,1);action(TRACK,1);action(SELECT,3);action(STEPS,1);action(DRUM,0);action(KNOB+1,12);action(DRUM,1);
    action(PLAY,1);render(256);assert(heads[2].running&&heads[2].mode==SUB);float before=heads[2].rate;
    for(int j=0;j<27;j++)render(256);assert(heads[2].rate>before&&heads[2].rate<before*1.95f);
    action(PANIC,1);int size=pack();init();assert(unpack(size)&&project.part[2].step[1]==37);
    for(int i=0;i<3;i++){project.patch[i].mode=i==2?CHIME:SUB;trigger(i,3*i);}
    render(256);assert(heads[0].meter>0&&heads[1].meter>0&&heads[2].meter>0);
}
