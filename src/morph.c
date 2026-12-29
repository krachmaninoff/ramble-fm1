#include "core.h"

_Static_assert(sizeof(Morph)==240 && RATE==44100,"V8 table and control clock");
enum { ENABLE=1,HOLD=2,SHAPE=4,STEP=147,HALF=15 }; /* 300 Hz, 15 ticks per 50 ms */
const char *const morph_names[]={"LEVEL","PAN","CUTOFF","DELAY","PLATE","POS","SIZE","DENS","SPREAD","FINE"};
const char *const morph_curves[]={"LINEAR","SMOOTH","IN","OUT"};
static const int low[]={0,-100,0,0,0,0,12,1,0,-600};
static const int high[]={100,100,100,100,100,100,200,64,100,600};
Morph morph;
static Mixer mix;
Mixer *morph_mix=&project.mix;
static uint16_t phase[MOR_ROUTES];
static volatile int editing,dirty;
static int active,left;

static int count(int t){return t<2?MOR_POS:MOR_PARAMS;}
static int index_of(int t,int p){return (t<2?t*MOR_POS:(t-1)*MOR_PARAMS)+p;}
static int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
static int wrap(int x,int n){
    /* Keep PI32's optimizer from replacing division by 5 with a wide multiply. */
    __asm__ volatile("":"+r"(n));
    int r=x%n;return r<0?r+n:r;
}
static int start(const MorphRoute *r){return r->a+256*(r->high&15);}
static int end(const MorphRoute *r){return r->b+256*(r->high>>4);}
int morph_custom(void){
    for(int i=0;i<MOR_ROUTES;i++)if(morph.route[i].time)return 1;
    return 0;
}
int morph_valid(const Morph *m){
    for(int t=0;t<5;t++)for(int p=0;p<count(t);p++){
        const MorphRoute *r=m->route+index_of(t,p);
        int span=high[p]-low[p];
        if(!r->time&&(r->a||r->b||r->high||r->position||r->flags))return 0;
        if(start(r)>span||end(r)>span||r->position>100||r->flags>=4*SHAPE)return 0;
    }
    return 1;
}
static uint8_t *field(Mixer *m,int t,int p){
    Strip *s=&m->channel[t];
    switch(p){
    case MOR_LEVEL:return &s->level;
    case MOR_PAN:return &s->pan;
    case MOR_CUT:return &s->cut;
    case MOR_SEND:return &s->delay;
    default:return &s->plate;
    }
}
static int base(int t,int p){
    if(p<MOR_POS)return *field(&project.mix,t,p)+low[p];
    const Patch *s=&project.patch[t-2];
    if(p==MOR_FINE)return s->cents_lo+256*s->cents_hi-600;
    return s->grain[p-MOR_POS];
}
static float position(const MorphRoute *r,int tick){
    if(r->flags&HOLD)return r->position*.01f;
    int half=r->time*HALF;
    return (float)(tick>half?2*half-tick:tick)/half;
}
static int value(const MorphRoute *r,float x){
    switch(r->flags/SHAPE){
    case MOR_SMOOTH:x=x*x*(3-2*x);break;
    case MOR_IN:x=x*x;break;
    case MOR_OUT:x=x*(2-x);break;
    }
    int a=start(r);
    return (int)(a+(end(r)-a)*x+.5f);
}
MorphView morph_view(int t,int p){
    if(t<0||t>=5||p<0||p>=count(t))return (MorphView){0};
    int j=index_of(t,p),b=base(t,p);
    const MorphRoute *r=&morph.route[j];
    MorphView v={.low=low[p],.high=high[p],.base=b,.a=b,.b=b,.value=b,.time=40};
    if(r->time){
        float x=position(r,phase[j]);
        v.a=start(r)+v.low;v.b=end(r)+v.low;v.time=r->time;
        v.curve=r->flags/SHAPE;v.hold=!!(r->flags&HOLD);v.enabled=r->flags&ENABLE;
        v.position=(int)(100*x+.5f);
        if(v.enabled)v.value=value(r,x)+v.low;
    }
    return v;
}
int morph_dial(int k){
    MorphView v=morph_view(ui.track,ui.param);
    switch(k){
    case 0:return v.a;
    case 1:return v.b;
    case 2:return ui.detail?v.position:v.time;
    case 3:return ui.detail?v.hold:v.curve;
    default:return 0;
    }
}

/* A control edit can be interrupted by audio. Leave the last effective
   values in place until the entire six-byte route and phase are published. */
static void publish(int j,MorphView v){
    int a=v.a-v.low,b=v.b-v.low;
    MorphRoute r={a,b,(a>>8)|((b>>8)<<4),v.time,v.hold?v.position:0,
                  v.enabled+HOLD*v.hold+SHAPE*v.curve};
    editing=1;
    __asm__ volatile("" ::: "memory");
    MorphRoute old=morph.route[j];
    int tick=phase[j];
    if(!v.enabled||!(old.flags&ENABLE))tick=0;
    else if(old.flags&HOLD){
        int descending=tick>old.time*HALF;
        tick=(int)(old.position*(HALF*.01f)*v.time+.5f);
        if(descending&&tick)tick=2*HALF*v.time-tick;
    }
    else if(old.time!=v.time)tick=tick*v.time/old.time;
    phase[j]=tick;morph.route[j]=r;
    __asm__ volatile("" ::: "memory");
    dirty=1;editing=0;
}
int morph_action(int key,int d){
    if(key==MORPH){
        ui.morph=!ui.morph;
        ui.pattern=ui.bus=ui.bank=ui.back=ui.song=ui.edit=ui.steps=ui.grid=ui.detail=0;
        if(ui.param>=count(ui.track))ui.param=0;
        return 1;
    }
    if(!ui.morph)return 0;
    if(key==TRACK){
        ui.track=wrap(ui.track+d,5);
        if(ui.param>=count(ui.track))ui.param=0;
        return 1;
    }
    if(key==SELECT||key==VOICE){ui.param=wrap(ui.param+d,count(ui.track));return 1;}
    if(key==MIX||key==FX||key==SONG||key==PHRASES||key==STEPS||key==GRID||key==TYPE||
       (key>=EUCLID&&key<=GATE)||((key==HOME||key==CANCEL)&&audio.record<0)){
        ui.morph=ui.detail=0;return 0;
    }
    if(key==COPY||key==CLEAR||key==UNDO||key==QUEUE||key==LOOP||key==ERASE||key==DELETE_AT||key==MOVE)return 1;
    if(key==EDIT)key=ui.detail?MORPH_B:MORPH_A;
    if(key==ACCEPT)key=ui.detail?MORPH_HOLD:ACTIVATE;
    MorphView v=morph_view(ui.track,ui.param);
    if(key==ACTIVATE)v.enabled^=1;
    else if(key==MORPH_A)v.a=v.value;
    else if(key==MORPH_B)v.b=v.value;
    else if(key==MORPH_HOLD)v.hold^=1;
    else if(key>=KNOB&&key<KNOB+4){
        int k=key-KNOB,lo=v.low,hi=v.high;
        int *x=k?&v.b:&v.a;
        if(k<2){if(ui.param==MOR_FINE&&!ui.detail)d*=10;}
        else if(ui.detail){
            x=k==2?&v.position:&v.hold;lo=0;hi=k==2?100:1;
            if(k==2)v.hold=1;
        }else {x=k==2?&v.time:&v.curve;lo=k==2;hi=k==2?255:MOR_OUT;}
        int n=clamp(*x+d,lo,hi);
        if(n==*x){notice(LIMIT);return 1;}
        *x=n;
    }else return 0;
    publish(index_of(ui.track,ui.param),v);return 1;
}

void morph_reset(const Morph *routes){
    static const int bypass[]={MOR_BASE,MOR_BASE,MOR_BASE,MOR_BASE,MOR_BASE};
    editing=1;
    __asm__ volatile("" ::: "memory");
    if(routes)morph=*routes;else morph=(Morph){0};
    for(int i=0;i<SLOTS;i++)sampler_morph(i,bypass);
    for(int j=0;j<MOR_ROUTES;j++)phase[j]=0;
    morph_mix=&project.mix;left=active=0;
    __asm__ volatile("" ::: "memory");
    dirty=1;editing=0;
}
static void update(int advance){
    mix=project.mix;active=0;
    for(int t=0;t<5;t++){
        int sample[]={MOR_BASE,MOR_BASE,MOR_BASE,MOR_BASE,MOR_BASE};
        for(int p=0;p<count(t);p++){
            int j=index_of(t,p);
            const MorphRoute *r=morph.route+j;
            if(!(r->flags&ENABLE))continue;
            active=1;
            if(advance&&!(r->flags&HOLD)){
                if(++phase[j]>=2*HALF*r->time)phase[j]=0;
            }
            int x=value(r,position(r,phase[j]));
            if(p<MOR_POS)*field(&mix,t,p)=x;
            else sample[p-MOR_POS]=x+low[p];
        }
        if(t>=2)sampler_morph(t-2,sample);
    }
    morph_mix=active?&mix:&project.mix;
}
int morph_span(int frames){
    if(editing||(!active&&!dirty))return frames;
    if(!left||dirty){
        update(!left&&active&&(audio.run||sounding()));
        dirty=0;
        if(!active){left=0;return frames;}
        if(!left)left=STEP;
    }
    int n=frames<left?frames:left;left-=n;
    return n;
}
