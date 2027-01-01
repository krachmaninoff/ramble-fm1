#include "core.h"
#ifdef BOARD
#include "musical.h"
#endif
Head heads[SLOTS];
uint8_t stretch_quality[SLOTS]; /* K2, per track: 0 AUTO, 1 ECO, 2 HIGH */
/* Playback scratch only. Never serialized or stored in the take pool. */
enum { GRAINS=8, HOP=1024, PROBES=12, SEARCH=185 };
_Static_assert((SEARCH+1)*SLOTS<=HOP,"stagger stretch searches");
typedef struct {
    int key,lo,hi,first,end,auto_level;
    float tail,level,error,fade;
    union {
        struct {
            float inv[GRAINS],drift[GRAINS],offset,best;
            float dry,error,mix,wet,prior;
            int remainder,recent,half;
        } cloud;
        struct {
            float ref[PROBES],energy,best,anchor,choice,center,step;
            float old_error,new_error;
            uint8_t ready,probes,stride,trials;
        } match;
    };
} Playback;
static Playback playback[SLOTS];
Emission emissions[SLOTS][GRAIN_TRAILS];
static unsigned birth[SLOTS];
/* Only GRAIN reads the shadow patch. STRETCH accepts a rate update;
   CLIP, trim, mode selection and parameter edits always use the base. */
typedef struct { Patch patch; int grain,pos,density,fine; } Modulation;
static Modulation mod[SLOTS];
static const Patch *grain_patch(int i){return mod[i].grain?&mod[i].patch:&project.patch[i];}
static float smooth(float u){return u*u*(3-2*u);}
/* Preserve sub-sample motion even at the far end of a two second take. */
static void advance(float *pos,float speed,float *error){
    float d=speed+*error,next=*pos+d;
    *error=d-(next-*pos);*pos=next;
}
static void blend(Head *h,Playback *b,int ms){
    b->tail=h->last;h->gain=0;
    /* A short loop must have time to open before the next wrap. */
    b->fade=1.f/(ms?44*ms:64);
    if(h->mode==CLIP&&4*h->rate>b->fade*(b->hi-b->lo))b->fade=4*h->rate/(b->hi-b->lo);
    if(b->fade>1)b->fade=1;
}
static float key_ratio(int cents){
    /* Fractional octave, no libm on the device. */
    int octave=0;
    while(cents<0){cents+=1200;octave--;}
    while(cents>=1200){cents-=1200;octave++;}
    float t=cents*(.69314718f/1200);
    float f=1+t*(1+t*(.5f+t*(.16666667f+t*(.04166667f+t*(.00833333f+t*.00138889f)))));
    return octave<0?f/(1<<-octave):f*(1<<octave);
}
static int lim(int n,int a,int b){return n<a?a:n>b?b:n;}
static int tune(const Patch *p){return (p->pitch-24)*100+p->cents_lo+p->cents_hi*256-600;}
static int stretch_tune(int i){
    const Patch *p=&project.patch[i];
    return mod[i].fine==MOR_BASE?tune(p):(p->pitch-24)*100+mod[i].fine;
}
/* Avoid the PI32v2 wide-multiply scheduling erratum on constant divisions. */
static __attribute__((noinline)) int quotient(int a,int b){__asm__ volatile("":"+r"(b));return a/b;}
static void bounds(int i,const Take *t,int first,int end,int *lo,int *hi){
    const Detail *d=&project.detail[i];const uint8_t *trim=project.patch[i].trim;
    int base=end?t->cuts.at[first]:0,n=end?t->cuts.at[end]-base:(int)t->n;
    if(n<3){*lo=base;*hi=base+n;return;}
    int scale=t->stride?2:1;
    int a=quotient(n*trim[0],127)+(end?0:d->fine[0]*scale);
    int b=quotient(n*trim[1],127)-(end?0:d->fine[1]*scale);
    *lo=base+lim(a,0,n-3);*hi=lim(base+b,*lo+3,base+n);
}
Slice slice_info(int i,int selection){
    const Take *t=&takes[slots[i]];const Cuts *c=&t->cuts;
    Slice s={0};int j=selection-(selection>SLICES?SLICES:0)-1;
    if(j>=0&&j<c->count){
        int label=c->word[j];s.first=j;s.end=j+1;
        if(label!=UNNAMED){
            s.name=c->labels+label;
            if(selection>SLICES){while(s.end<c->count&&c->word[s.end]==label)s.end++;}
            else {
                int start=j;while(start&&c->word[start-1]==label)start--;
                if(start<j||(s.end<c->count&&c->word[s.end]==label))s.syllable=j-start+1;
            }
        }
    }
    bounds(i,t,s.first,s.end,&s.lo,&s.hi);return s;
}
void slice_turn(int i,int delta){
    const Cuts *c=&takes[slots[i]].cuts;Detail *d=&project.detail[i];
    if(!c->count){notice(EMPTY);return;}
    uint8_t list[2*SLICES+1]={0};int n=1;
    for(int j=0;j<c->count;j++){
        int label=c->word[j];
        if(label!=UNNAMED&&(!j||label!=c->word[j-1])&&j+1<c->count&&label==c->word[j+1])
            list[n++]=SLICES+j+1;
        list[n++]=j+1;
    }
    int k=0;while(k<n&&list[k]!=d->slice)k++;
    d->slice=list[(k+n+delta%n)%n];
}
static int auto_level(const Take *t){
    /* Target half-scale, boost limited to four times unity. */
    return t->peak?lim(1048576/t->peak,32,256):64;
}
int sampler_gain(int i){return project.detail[i].auto_gain?auto_level(&takes[slots[i]]):project.patch[i].trim[3];}
static void fine_turn(int i,int k,int delta){
    Detail *d=&project.detail[i];Take *t=&takes[slots[i]];Cuts *c=&t->cuts;
    if(t->n<3){notice(EMPTY);return;}
    Slice s=slice_info(i,d->slice);
    if(s.end){
        int j=k?s.end:s.first;
        int low=j?c->at[j-1]+3:0,high=j<c->count?c->at[j+1]-3:(int)t->n;
        c->at[j]=lim(c->at[j]+delta,low,high);
    }else{
        /* Inward residual from the coarse setting. Carry into the adjacent
           detent to keep a one-source-sample step in either direction. */
        uint8_t *trim=project.patch[i].trim;int n=t->n;
        int a=k?trim[0]+4:0,b=k?127:trim[1]-4;
        int scale=t->stride?2:1;
        int x=lim((k?s.hi:s.lo)+delta*scale,quotient(n*a,127),quotient(n*b,127));
        int coarse=k?(127*x+n-1)/n:((x+1)*127-1)/n;
        coarse=lim(coarse,a,b);trim[k]=coarse;
        d->fine[k]=(k?quotient(n*coarse,127)-x:x-quotient(n*coarse,127))/scale;
    }
}
/* A short pitch-aligned sustain window per voice. Only indices and the
   lock request cross the panel boundary. Playback never copies the ring. */
enum { RING_N=2048, SEAM=256 };
static POOL int16_t sustain[SLOTS][RING_N];
typedef struct { int write,valid,cursor,length,blend;volatile int lock; } Hold;
static Hold holds[SLOTS];
int synth_frozen(int i){return heads[i].running&&heads[i].mode==SUB&&holds[i].lock;}
void synth_freeze(int i){
    Hold *p=&holds[i];
    if(!heads[i].running||heads[i].mode!=SUB||p->valid<RING_N){notice(EMPTY);return;}
    p->lock=!p->lock;
}
static float sustain_tick(int i,float v){
    Hold *p=&holds[i];int16_t *ring=sustain[i];
    if(p->lock||p->blend){
        if(!p->blend){
            float pitch=heads[i].rate;
            int cycles=(int)((RING_N-SEAM)*pitch);
            p->length=cycles?lim((int)(cycles/pitch+.5f),SEAM,RING_N-SEAM):RING_N-SEAM;
            p->cursor=p->length-SEAM;
        }
        int at=(p->write-p->length+p->cursor)&(RING_N-1);
        float sample=ring[at];
        if(p->cursor>=p->length-SEAM){
            float u=(p->cursor+SEAM-p->length)*(1.f/SEAM);
            sample+=(ring[(at-p->length)&(RING_N-1)]-sample)*smooth(u);
        }
        if(++p->cursor>=p->length)p->cursor=0;
        if(p->lock){if(p->blend<SEAM)p->blend++;}else if(p->blend&&!--p->blend)p->valid=0;
        return v+(sample*(1.f/32768)-v)*smooth(p->blend*(1.f/SEAM));
    }
    ring[p->write]=(int16_t)lim((int)(v*32768),-32767,32767);
    p->write=(p->write+1)&(RING_N-1);if(p->valid<RING_N)p->valid++;
    return v;
}
void sampler_reset(int fresh){
    for(int i=0;i<SLOTS;i++){
        holds[i]=(Hold){0};
#ifdef BOARD
        musical_take(i+1);
#endif
        heads[i]=(Head){0};
        playback[i]=(Playback){0};
        if(fresh)stretch_quality[i]=0;
        if(fresh)project.part[i]=(Part){.macro={53,72,42,80}};
        if(fresh)project.patch[i]=(Patch){.trim={0,127,0,85},.grain={44,85,24,16},.ratio=0,.pitch=24,.cents_lo=88,.cents_hi=2};
    }
}
int sounding(void){for(int i=0;i<SLOTS;i++)if(heads[i].running)return i+1;return browser.playing||preview_line()?SLOTS+1:0;}
static float center(const Patch *p,int lo,int hi){return lo+(hi-lo-1)*(p->grain[0]*.01f);}
/* A control-rate tune change replaces the unbent base. Reapply any held
   bend here rather than polling for a new morph value per sample. */
static inline void sample_rate(int i,float rate){
    heads[i].rate=rate;
#ifdef BOARD
    if(musical.gate[i+1].owner){musical.gate[i+1].applied=0;music_tune(i+1);}
#endif
}
void sampler_morph(int i,const int v[5]){
    Modulation *m=mod+i;Head *h=heads+i;Playback *b=playback+i;
    m->patch=project.patch[i];m->grain=0;
    for(int k=0;k<4;k++)if(v[k]!=MOR_BASE){m->grain=1;m->patch.grain[k]=v[k];}
    if(v[0]!=MOR_BASE)m->patch.freeze=1; /* position owns the scan while routed */
    if(h->running&&h->mode==GRAIN){
        if(v[0]!=m->pos){
            h->pos=center(&m->patch,b->lo,b->hi);b->error=b->cloud.offset=0;
        }
        if(v[2]!=m->density){
            h->wait=lim(h->wait,0,RATE/m->patch.grain[2]+quotient(project.detail[i].interval*RATE,1000));
            b->cloud.remainder=0;
        }
    }
    m->pos=v[0];m->density=v[2];
    if(m->fine!=v[4]){
        m->fine=v[4];
        if(h->running&&h->mode==STRETCH)sample_rate(i,key_ratio(b->key+stretch_tune(i))/take_stride(&takes[h->take]));
    }
}
static void start_sample(int i,int key,int keep,int selection){
    Patch *p=&project.patch[i];Head *h=&heads[i];Playback *b=&playback[i];
    int take=slots[i];Slice s=slice_info(i,selection);int lo=s.lo,hi=s.hi;
    if(hi-lo<3){h->running=0;return;}
    float pos=p->trim[2]==2?hi-1:lo;
    if(keep&&h->pos>=lo&&h->pos<hi)pos=h->pos;
    if(p->mode==GRAIN)pos=center(grain_patch(i),lo,hi);
    *b=(Playback){.key=key,.lo=lo,.hi=hi,.first=s.first,.end=s.end,.auto_level=auto_level(&takes[take]),
                  .level=sampler_gain(i)};
    if(p->mode==GRAIN){b->cloud.dry=lo;b->cloud.mix=project.detail[i].mix*.01f;}
    if(p->mode==GRAIN){
        for(int j=0;j<GRAIN_TRAILS;j++)emissions[i][j].life=0;
        birth[i]=0;
    }
    *h=(Head){.running=1,.mode=p->mode,.take=take,.slice=selection,.pos=pos,.newer=pos,.old=pos,
              .played=keep?h->played:0,.meter=h->meter,.last=h->last,
              .reverse=p->trim[2]==2,.rate=key_ratio(key+(p->mode==STRETCH?stretch_tune(i):tune(p)))/take_stride(&takes[take]),.seed=3187u+i};
    if(keep)sample_rate(i,h->rate);
    blend(h,b,project.detail[i].fade);
}
void trigger(int i,int note){trigger_slice(i,note,project.detail[i].slice);}
void trigger_slice(int i,int note,int selection){
    Patch *p=&project.patch[i];Head *h=&heads[i];Take *t=&takes[slots[i]];
#ifdef BOARD
    if(p->mode>=SUB||t->n||note==-100)musical_take(i+1);
#endif
    if(note==-100&&h->running&&h->mode==p->mode){h->running=0;return;}
    int key=note==-100?0:lim(note,-24,24)*100;
    if(!h->running||p->mode!=SUB||h->mode!=SUB)holds[i]=(Hold){0};
    if(p->mode>=SUB){
        const uint8_t *knobs=project.part[i].macro;
        int ref=audio.run&&audio.ref[i+2]<VARIATIONS?audio.ref[i+2]:0;
        Sound tone=p->mode==SUB?library.synth[i][ref]:(Sound){0};
        int id=tone_id(tone);
        float root=p->mode==CHIME?261.6256f:id<4?65.4064f:id>=DEEP_BASS&&id<=SLAB?32.7032f:
                   id==DRONE||id==DARK?65.4064f:id==BOWED||id==TAPE_STR||id==RHODES?130.8128f:261.6256f;
        float target=root*key_ratio(key)/RATE;
        int held=tone.sound&48;
        if(held&&h->running&&h->mode==SUB&&h->tone.bank==tone.bank&&h->tone.sound==tone.sound&&(h->tone.phrase>>6)==(tone.phrase>>6)){
            h->target=target;return; /* legato: do not restart envelope or phase */
        }
        playback[i]=(Playback){.level=knobs[3],.tail=h->last,.fade=1.f/128};
        if(!h->running||h->mode!=p->mode)*h=(Head){.rate=target,.last=h->last};
        h->tone=tone;h->attack=held?0:1;h->hammer=1;
        if(id>=TAPE_STR&&id<=TAPE_FL)h->attack=0;
        h->gain=0;
        h->mode=p->mode;h->target=target;h->env=1;h->played=0;
        h->slew=1.f/(1+knobs[2]*(id==ONDES?160:57));h->decay=1-1.f/(1000+knobs[1]*159);h->running=1;return;
    }
    if(!t->n){notice(EMPTY);return;}
    start_sample(i,key,0,selection);
}
void sampler_turn(int i,int k,int d){
    Patch *p=&project.patch[i];Head *h=&heads[i];
    Detail *opt=&project.detail[i];
    if(ui.detail&&p->mode==CLIP){
        if(k<2)fine_turn(i,k,d);
        if(k==2)opt->fade=lim(opt->fade+d,0,140);
        if(k==3)opt->autoplay=lim(opt->autoplay+d,0,1);
        return;
    }
    if(ui.detail&&p->mode==GRAIN){
        if(!k)opt->scan=lim(opt->scan+d,0,200);
        if(k==1)opt->mix=lim(opt->mix+d,0,100);
        if(k==2){
            opt->interval=lim(opt->interval+d,0,200);
            if(h->running&&h->mode==GRAIN)h->wait=lim(h->wait,0,RATE/grain_patch(i)->grain[2]+quotient(opt->interval*RATE,1000));
        }
        if(k==3)project.quality=lim(project.quality+d,GRAIN_AUTO,GRAIN_44);
        return;
    }
    if(p->mode>=SUB){
        uint8_t *v=project.part[i].macro+k;*v=lim(*v+d,0,127);
        if(k==1)h->decay=1-1.f/(1000+*v*159);
        if(k==2)h->slew=1.f/(1+*v*(tone_id(h->tone)==ONDES?160:57));
    }else if(p->mode==CLIP){
        int lo[]={0,p->trim[0]+4,0,0},hi[]={p->trim[1]-4,127,3,127};
        if(k<2)opt->fine[k]=0;
        if(k==3)opt->auto_gain=0;
        p->trim[k]=lim(p->trim[k]+d,lo[k],hi[k]);
        if(k==2&&h->mode==CLIP)h->reverse=p->trim[2]==2;
    }else if(p->mode==GRAIN){
        int lo[]={0,12,1,0},hi[]={100,200,64,100};
        p->grain[k]=lim(p->grain[k]+d,lo[k],hi[k]);
        if(h->running&&h->mode==GRAIN){
            Playback *b=&playback[i];
            if(!k&&mod[i].pos==MOR_BASE){h->pos=center(p,b->lo,b->hi);b->error=0;}
            b->cloud.offset=0;
            if(k==2&&mod[i].density==MOR_BASE){h->wait=lim(h->wait,0,RATE/p->grain[2]+quotient(opt->interval*RATE,1000));b->cloud.remainder=0;}
        }
    }else{
        if(k==0)p->ratio=lim(p->ratio+d,0,2);
        if(k==1)stretch_quality[i]=lim(stretch_quality[i]+d,0,2);
        if(k==2)p->pitch=lim(p->pitch+d,0,48);
        if(k==3){int v=lim(p->cents_lo+256*p->cents_hi+d,0,1200);p->cents_lo=v;p->cents_hi=v>>8;}
        if(h->running&&h->mode==STRETCH){
            Playback *b=&playback[i];
            if(k>=2)sample_rate(i,key_ratio(b->key+stretch_tune(i))/take_stride(&takes[h->take]));
            if(k!=1)b->match.ready=0;
        }
    }
}
static float sample(const Take *t,float pos,int lo,int hi){
    if(pos<=lo)return take_pcm(t,lo)*(1.f/32768);
    if(pos>=hi-1)return take_pcm(t,hi-1)*(1.f/32768);
    int j=(int)pos;
    int a=take_pcm(t,j),b=take_pcm(t,j+1);
    return (a+(b-a)*(pos-j))*(1.f/32768);
}
static unsigned random_step(Head *h){return h->seed=h->seed*1664525u+1013904223u;}
/* A short equal-time overlap across the end of the trim, also used when
   the entire source is shorter than one stretch window. */
static float loop_read(const Take *t,float pos,int lo,int hi,int cross){
    float v=sample(t,pos,lo,hi);
    if(pos>hi-cross){
        float u=pos-(hi-cross);
        v+=smooth(u/cross)*(sample(t,lo+u,lo,hi)-v);
    }
    return v;
}
static float wrap(float x,int len){
    x-=(int)(x/len)*len;return x<0?x+len:x;
}
static float fold(float x,int lo,int hi,int cross){
    if(x>=hi)return lo+cross+wrap(x-hi,hi-lo-cross);
    if(x<lo)return lo+wrap(x-lo,hi-lo-cross);
    return x;
}
/* A regular, zero-spread train otherwise comb-filters a frozen vowel nearly
   to silence. Align the next grain to the previous one, one trial per tick. */
static void align_grain(Head *h,Playback *b,const Take *t,int cross,int phase){
    Particle *g=h->particles+b->cloud.recent;
    if(!g->duration||g->duration<2*(g->age+h->wait))return;
    int lo=b->lo,hi=b->hi;
    float ref=g->pos+h->wait*g->rate,delta=2*(phase-33);
    float x=h->pos-lo+delta-h->rate*(g->duration*.5f);
    float start=lo+wrap(x,hi-lo-cross),cost=0,energy=0;
    for(int k=0;k<8;k++){
        float u=k*(k+3)*.875f;
        float a=loop_read(t,fold(ref+u,lo,hi,cross),lo,hi,cross);
        float d=a-loop_read(t,fold(start+u,lo,hi,cross),lo,hi,cross);
        cost+=d*d;energy+=a*a;
    }
    cost+=delta*delta*(energy+1e-12f)*.000001f;
    if(phase==65||cost<b->cloud.best){b->cloud.best=cost;b->cloud.offset=delta;}
}
static int busy_heads(void){
    int busy=0;
    for(int j=0;j<SLOTS;j++)if(heads[j].running&&(heads[j].mode==GRAIN||heads[j].mode==STRETCH))busy++;
    return busy;
}
int grain_quality(void){
    if(project.quality)return project.quality;
    return busy_heads()>=3?GRAIN_22:GRAIN_44;
}
/* A half-rate cloud advances in pairs of output frames. Interpolate between
   consecutive evaluations; the dry path and transport always run at 44.1k. */
static float cloud(int i,Head *h,Playback *b,const Patch *p,const Take *t,int cross,int stride){
    int lo=b->lo,hi=b->hi,n=hi-lo;
    int lock=p->freeze&&!p->grain[3];
    if(h->wait<=0){
        for(int j=0;j<GRAINS;j++){
            Particle *g=h->particles+j;if(g->duration)continue;
            /* Keep requested births/sec under saturation without stealing
               a sounding grain. Bound the window by eight birth intervals. */
            int gap=quotient(project.detail[i].interval*RATE+500,1000);
            int density=p->grain[2],period=RATE/density+gap;
            int ticks=RATE+b->cloud.remainder;
            h->wait=lim(h->wait,-1,0)+ticks/density+gap;b->cloud.remainder=ticks%density;
            int duration=lim(quotient(RATE*p->grain[1]+500,1000),1,GRAINS*period-(stride-1));
            float delta=((int)(random_step(h)>>16)-32768)*(1.f/65536)*p->grain[3]*.01f*n;
            if(lock)delta+=b->cloud.offset;
            b->cloud.offset=0;b->cloud.best=1e30f;b->cloud.recent=j;
            float rate=h->rate;
            int bed=atmosphere(i);
            if(bed){
                /* Drift at birth only. Each fragment keeps its own pitch
                   until its window ends; the underlying sample stays dry. */
                static const float octave[][8]={
                    {.5f,1,1.003f,1.5f,.501f,.997f,2,1.002f},
                    {1,.501f,.995f,1.005f,.5f,.751f,1,.998f},
                    {.49f,1.04f,1.96f,.71f,.97f,1.52f,.52f,1.03f}};
                rate*=octave[bed-1][birth[i]&7]*(1+((int)(h->seed&255)-128)*.000025f);
            }
            float x=h->pos-lo+delta-rate*(duration*.5f);
            *g=(Particle){.pos=lo+wrap(x,n-cross),.rate=rate,.duration=duration};
            Emission *e=&emissions[i][birth[i]++&(GRAIN_TRAILS-1)];
            e->born=h->played;e->start=(uint16_t)g->pos;e->seed=(uint16_t)(h->seed>>12);
            e->span=(uint16_t)lim((int)(g->rate*duration),1,65535);e->life=(uint16_t)duration;
            b->cloud.inv[j]=1.f/duration;b->cloud.drift[j]=0;break;
        }
    }else if(lock){
        int phase=h->wait-i*65;
        if(phase>0&&phase<=65)align_grain(h,b,t,cross,phase);
    }
    h->wait-=stride;
    float total=0,weight=0;
    for(int j=0;j<GRAINS;j++){
        Particle *g=h->particles+j;if(!g->duration)continue;
        float u=g->age*b->cloud.inv[j],w=4*u*(1-u);w*=w;
        total+=loop_read(t,g->pos,lo,hi,cross)*w;weight+=w;
        advance(&g->pos,g->rate*stride,&b->cloud.drift[j]);
        if(g->pos>=hi)g->pos=lo+cross+wrap(g->pos-hi,n-cross);
        g->age+=stride;if(g->age>=g->duration)g->duration=0;
    }
    return total/(weight>1?weight:1);
}
static float grain(int i,Head *h,Playback *b,const Patch *p,const Take *t){
    const Detail *d=&project.detail[i];int lo=b->lo,hi=b->hi,n=hi-lo,cross=lim(n/4,1,32);
    float wet;
    if(b->cloud.half){wet=b->cloud.wet;b->cloud.half=0;}
    else {
        int half=grain_quality()==GRAIN_22;
        b->cloud.prior=b->cloud.wet;
        b->cloud.wet=cloud(i,h,b,p,t,cross,1+half);b->cloud.half=half;
        wet=half?.5f*(b->cloud.prior+b->cloud.wet):b->cloud.wet;
    }
    if(!p->freeze){
        advance(&h->pos,(d->scan-100)*.01f/take_stride(t),&b->error);
        if(h->pos>=hi)h->pos-=n;
        if(h->pos<lo)h->pos+=n;
    }
    float dry=d->mix==100&&b->cloud.mix>.99999f?0:loop_read(t,b->cloud.dry,lo,hi,cross);
    advance(&b->cloud.dry,h->rate,&b->cloud.error);
    if(b->cloud.dry>=hi)b->cloud.dry=lo+cross+wrap(b->cloud.dry-hi,n-cross);
    b->cloud.mix+=(d->mix*.01f-b->cloud.mix)*.015625f;
    return dry+(wet-dry)*b->cloud.mix;
}
static float window_read(const Take *t,float x,int lo,int hi,int cross,int reverse){
    if(!reverse)return loop_read(t,x,lo,hi,cross);
    float v=sample(t,x,lo,hi);
    if(x<lo+cross){
        float u=lo+cross-x;
        v+=smooth(u/cross)*(sample(t,hi-u,lo,hi)-v);
    }
    return v;
}
/* One candidate per tick. Interleave early and late taps so even the ECO
   subset hears beyond the first cycle. Latch the budget for a complete hop:
   changing K2 or starting a neighbour never splices two different searches.
   AUTO backs off from HIGH to intermediate to ECO as sample DSP fills up. */
static void match(int i,Head *h,Playback *b,const Take *t,int cross,float speed,float scan,int phase){
    static const uint16_t offsets[PROBES]={0,13,43,97,213,421,5,29,71,153,307,613};
    int lo=b->lo,hi=b->hi;
    if(!phase){
        int q=stretch_quality[i];
        int load=q==2?1:q==1?3:busy_heads();
        b->match.stride=load==1?1:load==2?2:4;
        b->match.trials=load==1?SEARCH-8:load==2?81:33;
        b->match.probes=load==1?PROBES:load==2?9:6;
        int radius=(b->match.trials/2)*b->match.stride;
        int ahead=HOP-h->hop;
        float anchor=h->pos+ahead*scan,span=2*HOP*h->rate+cross+radius;
        if(hi-lo>span+radius){
            if(!h->reverse&&anchor>hi-span)anchor=hi-span;
            if(h->reverse&&anchor<lo+span)anchor=lo+span;
        }
        b->match.anchor=b->match.choice=anchor;
        b->match.energy=0;b->match.best=1e30f;b->match.ready=1;
        for(int k=0;k<b->match.probes;k++){
            float x=h->newer+(ahead+offsets[k])*speed;
            float v=window_read(t,fold(x,lo,hi,cross),lo,hi,cross,h->reverse);
            b->match.ref[k]=v;b->match.energy+=v*v;
        }
        return;
    }
    float candidate;
    int refine=phase-b->match.trials-1;
    if(refine<0)candidate=b->match.anchor+b->match.stride*(phase-(b->match.trials+1)/2);
    else {
        if(!(refine&1)){
            b->match.center=b->match.choice;
            b->match.step=b->match.stride*(1.f/2)/(1<<(refine/2));
        }
        candidate=b->match.center+((refine&1)?b->match.step:-b->match.step);
    }
    if(candidate<lo||candidate>=hi)return;
    /* Scale the distance penalty with local signal energy: a quiet vowel
       must have the same chance to phase-lock as a full-scale one. */
    float d=candidate-b->match.anchor,cost=d*d*(b->match.energy+1e-12f)*.000001f;
    for(int k=0;k<b->match.probes;k++){
        float x=candidate+offsets[k]*speed;
        float diff=b->match.ref[k]-window_read(t,fold(x,lo,hi,cross),lo,hi,cross,h->reverse);
        cost+=diff*diff;
        if(cost>=b->match.best)return;
    }
    b->match.best=cost;b->match.choice=candidate;
}
static float stretch(int i,Head *h,Playback *b,const Take *t,float scan){
    int lo=b->lo,hi=b->hi,cross=lim((hi-lo)/4,1,32);
    float speed=h->reverse?-h->rate:h->rate;
    if(h->hop==HOP){
        h->hop=0;h->old=h->newer;b->match.old_error=b->match.new_error;
        if(b->match.ready){h->newer=b->match.choice;b->match.new_error=0;}
        b->match.ready=0;
    }
    int phase=h->hop-HOP+1+(SEARCH+1)*(i+1);
    if(!phase||(phase>0&&b->match.ready&&phase<=b->match.trials+8))
        match(i,h,b,t,cross,speed,scan,phase);
    float v=smooth(h->hop++*(1.f/HOP));
    float a=window_read(t,h->old,lo,hi,cross,h->reverse);
    float c=window_read(t,h->newer,lo,hi,cross,h->reverse);
    advance(&h->old,speed,&b->match.old_error);advance(&h->newer,speed,&b->match.new_error);
    h->old=fold(h->old,lo,hi,cross);h->newer=fold(h->newer,lo,hi,cross);
    return a+(c-a)*v;
}
static float wave(float phase){float x=2*phase-1;float y=4*x*(1-(x<0?-x:x));return y*(.775f+.225f*(y<0?-y:y));}
static float phase_wrap(float x){return x>=1?x-1:x<0?x+1:x;}
static float oscillator(Head *h,int id,float color,float env,float drift){
    float ph=h->osc,m=h->mod,base=wave(ph),overtone=wave(m);
    float saw=ph*2-1,tri=1-2*(saw<0?-saw:saw);
    switch(id){
    case 0:h->filter+=(.015f+color*env*.48f)*(m*2-1-h->filter);return base*.78f+h->filter*color;
    case 1:return (base+.42f*wave(phase_wrap(m+ph)))*(1-.18f*color)+tri*color*.32f;
    case 2:{float f=.035f+.56f*env*color;
        h->filter+=f*(saw-h->filter-1.6f*(h->filter-h->shade));h->shade+=f*(h->filter-h->shade);
        return h->filter*1.3f;}
    case 3:return wave(phase_wrap(ph+.19f*color*env*overtone))*.91f+tri*.2f;
    case 4:return .8f*wave(phase_wrap(ph+color*env*env*.23f*overtone))+.24f*overtone*env;
    case 5:return base*.68f+overtone*color*.47f+wave(phase_wrap(ph+m))*.22f;
    case 6:return base*.62f+overtone*env*env*.8f*color;
    case 7:h->filter+=(.025f+env*color*.44f)*((ph<.36f?.64f:-.36f)-h->filter);return h->filter*1.5f+tri*.32f;
    case 8:return .55f*base+.56f*wave(phase_wrap(m+.07f*color*drift));
    case 9:return wave(phase_wrap(ph+.13f*overtone*(color+.14f*drift)))*.68f+.34f*tri;
    case 10:h->filter+=(.04f+.29f*color)*(saw+m-0.5f-h->filter);return .88f*h->filter+.27f*base;
    case 11:{float wall=(saw+2*m-1)*(.5f+color);return wall/(.6f+(wall<0?-wall:wall))+.3f*base;}
    case 12:return .57f*base+.65f*(ph<.5f+color*.19f*drift?.8f:-.8f);
    case 13:return wave(phase_wrap(ph+overtone*.38f*color*env));
    case 14:return .86f*wave(phase_wrap(ph+.016f*drift))+.15f*color*overtone;
    default:return base*.66f+(m<ph?.42f:-.42f)*color+tri*.23f;
    }
}
#include "ensemble.h"
static float synth(Head *h,const uint8_t *knobs){
    h->rate+=h->slew*(h->target-h->rate);
    if(h->tone.bank)return ensemble(h,knobs);
    h->osc+=h->rate;if(h->osc>=1)h->osc-=1;
    static const float ratios[]={2.004f,2,1.005f,1.999f,3.012f,2,3.91f,2,1.003f,3.006f,.994f,1.008f,1,2.707f,2,1.497f};
    int id=h->tone.sound&15,gate=(h->tone.sound>>4)&3;
    h->mod=phase_wrap(h->mod+h->rate*(h->mode==CHIME?3.012f:ratios[id]));
    float color=knobs[0]*(1.f/127),env=h->env;
    float v;
    if(h->mode==SUB){
        float drift=0;
        if(gate){
            h->motion=phase_wrap(h->motion+project.bpm*(1<<(h->tone.sound>>6))*(1.f/(RATE*480)));
            drift=wave(h->motion);
            h->attack+=(1-h->attack)*(1-h->decay)*(gate==PAD_MODE?1.6f:8.f);
            env=h->attack*(gate==LOOP_MODE?.58f+.42f*drift:1);
            color*=.81f+.18f*drift;
        }
        v=oscillator(h,id,color,env,drift);
        int chord=h->tone.phrase>>6;
        if(chord){
            h->lower=phase_wrap(h->lower+h->rate*(chord==1?1.189207f:chord==2?1.259921f:1.33484f));
            h->upper=phase_wrap(h->upper+h->rate*1.498307f);
            v=.58f*v+.36f*(wave(h->lower)+wave(h->upper));
        }
    }else{
        float phase=h->osc+wave(h->mod)*env*env*color*.74f;
        if(phase<0)phase+=1;if(phase>=1)phase-=1;
        v=wave(phase);
    }
    if(!gate)h->env*=h->decay;
    if(h->env<.0005f)h->env=0;
    return v*env*(.18f/127);
}
float source_tone(Head *h,int id,int start){
    static const uint8_t knobs[]={53,72,42,80};
    if(start){
        float rate=(id<4||id==DRONE||id==DARK?65.4064f:id>=DEEP_BASS&&id<=SLAB?32.7032f:
            id==BOWED||id==TAPE_STR||id==RHODES?130.8128f:261.6256f)/RATE;
        *h=(Head){.mode=SUB,.tone={id&15,0,id>>4},.rate=rate,.target=rate,.env=1,
                  .hammer=1,.attack=!(id>=TAPE_STR&&id<=TAPE_FL),.decay=1-1.f/(1000+72*159)};
    }
    h->played++;return synth(h,knobs)*knobs[3];
}
static float release(Head *h){
    h->meter=0;h->last*=.98f;
    if(h->last<1e-7f&&h->last>-1e-7f)h->last=0;
    return h->last;
}
static float transport(int i,Head *h,Playback *b,const Take *t,const Patch *p){
    int lo=b->lo,hi=b->hi;
    if(h->mode==GRAIN)return grain(i,h,b,grain_patch(i),t);
    float step=h->mode==CLIP?h->rate:1.f/(take_stride(t)*(8<<p->ratio));
    if(h->reverse)step=-step;
    float s=h->mode==CLIP?sample(t,h->pos,lo,hi):stretch(i,h,b,t,step);
    int fade=project.detail[i].fade;
    if(p->trim[2]!=3&&(!p->trim[2]||fade>3)){
        float width=(fade?44*fade:64)*(step<0?-step:step);
        if(width>(hi-lo)*.25f)width=(hi-lo)*.25f;
        float left=h->reverse?h->pos-lo+1:hi-h->pos;
        if(left<width)s*=smooth(left/width);
    }
    advance(&h->pos,step,&b->error);
    if(h->reverse?h->pos<=lo-1:h->pos>=hi){
        if(!p->trim[2])h->running=0;
        else {
            float over=h->reverse?lo-1-h->pos:h->pos-hi;
            if(over>=hi-lo)over=wrap(over,hi-lo);
            if(p->trim[2]==3)h->reverse=!h->reverse;
            h->pos=h->reverse?hi-1-over:lo+over;
            h->newer=h->old=h->pos;h->hop=0;
            b->match.ready=0;b->match.old_error=b->match.new_error=b->error=0;
            if(p->trim[2]!=3||h->mode==STRETCH)blend(h,b,fade);
        }
    }
    return s;
}
float sampler_tick(int i){
    Head *h=&heads[i];Playback *b=&playback[i];
    if(!h->running)return release(h);
    const Patch *p=&project.patch[i];
    float s,level;
    if(h->mode>=SUB){
        const uint8_t *knobs=project.part[i].macro;
        s=synth(h,knobs);level=knobs[3];
    }else{
        /* CLIP/GRAIN/STRETCH are live views of this same take. Browsing
           past a synth is not a request to fire a new instrument. */
        const Take *t=&takes[h->take];
        /* Bound checks at control rate; mode changes remain immediate. */
        if(!(h->played&31)||p->mode!=h->mode){
            int lo,hi;bounds(i,t,b->first,b->end,&lo,&hi);
            if(hi-lo<3){h->running=0;return release(h);}
            if(p->mode<SUB&&(h->mode!=p->mode||lo!=b->lo||hi!=b->hi))start_sample(i,b->key,1,h->slice);
        }
        s=transport(i,h,b,t,p)*(1.f/64);level=project.detail[i].auto_gain?b->auto_level:p->trim[3];
    }
    b->level+=(level-b->level)*.015625f;
    s*=b->level;
    if(h->gain<1){
        h->gain+=b->fade;if(h->gain>1)h->gain=1;
        s=b->tail+smooth(h->gain)*(s-b->tail);
    }
    if(h->played<2147483647)h->played++;
    if(h->mode==SUB)s=sustain_tick(i,s);
    if(h->mode>=SUB&&!h->env&&!holds[i].lock&&!holds[i].blend)h->running=0;
    h->last=s;
    h->meter+=.003f*((h->last<0?-h->last:h->last)-h->meter);
    return h->last;
}
