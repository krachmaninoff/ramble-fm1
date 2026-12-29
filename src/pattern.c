#include "core.h"

_Static_assert((int)PAT_SLOTS==(int)SLOTS && sizeof(Pattern)==111,"V7 pattern layout");
Pattern pattern;
PatternLive pattern_live;
const char *const pattern_scales[]={"CHROMATIC","MAJOR","MINOR","MAJOR PENT","MINOR PENT","DORIAN"};

static int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
static int wrap(int x,int n){return (x%n+n)%n;}

void pattern_default(Pattern *p){
    *p=(Pattern){.length=16};
    for(int j=0;j<PAT_LANES;j++)p->row[j]=(EuclidRow){16,4,0,100};
    for(int i=0;i<SLOTS;i++){
        p->pitch[i]=24;
        p->orbit[i]=(OrbitHead){PAT_NORMAL,PAT_FORWARD,24,0};
        p->env[i]=(PatternEnv){5,12,8,0};
        p->arp[i]=(ArpSettings){PAT_NORMAL,PAT_UP,70,0};
    }
}
int pattern_custom(void){
    Pattern d;pattern_default(&d);
    const uint8_t *a=(const uint8_t *)&d,*b=(const uint8_t *)&pattern;
    for(unsigned j=0;j<sizeof d;j++)if(a[j]!=b[j])return 1;
    return 0;
}
int pattern_valid(const Pattern *p){
    if((p->voice&&p->voice!=GATE&&p->voice!=EUCLID)||!p->length||p->length>PAT_STEPS||p->swing>50||
       p->euclid_scale>=PAT_SCALES||p->orbit_scale>=PAT_SCALES||p->arp_scale>=PAT_SCALES)return 0;
    for(int j=0;j<PAT_STEPS;j++)if(p->gate[j]>1||p->phrase[j]>PAT_KEYS)return 0;
    for(int j=0;j<PAT_LANES;j++){
        const EuclidRow *r=&p->row[j];
        if(!r->length||r->length>PAT_STEPS||r->pulses>r->length||r->rotation>=r->length||r->chance>100)return 0;
    }
    for(int i=0;i<SLOTS;i++){
        int m=p->mode[i];const OrbitHead *h=&p->orbit[i];
        const PatternEnv *e=&p->env[i];const ArpSettings *a=&p->arp[i];
        if((m&&m!=EUCLID&&m!=ORBIT&&m!=ARP&&m!=CONTINUOUS)||p->drum[i]>1||p->pitch[i]>48||
           h->speed>PAT_QUAD||h->direction>PAT_PARTICLE||h->transpose>48||h->start>=p->length||
           !e->duration||e->enabled>1||a->rate>PAT_QUAD||a->order>PAT_RANDOM||!a->gate||a->gate>100||a->hold>1)return 0;
    }
    return 1;
}

/* C rooted. Keep pitch within the sampler's range; ties go down. */
int pattern_quantize(int note,int scale){
    static const uint16_t masks[]={0xfff,0xab5,0x5ad,0x295,0x4a9,0x6ad};
    note=clamp(note,-24,24);
    if(scale<=0||scale>=PAT_SCALES)return note;
    int x=note+24,mask=masks[scale];
    for(int d=0;d<=2;d++){
        if(x>=d&&(mask&(1<<((x-d)%12))))return note-d;
        if(x+d<=48&&(mask&(1<<((x+d)%12))))return note+d;
    }
    return note;
}
int pattern_pulse(const EuclidRow *r,int step){
    if(!r||!r->length||step<0||step>=r->length)return 0;
    return wrap(step-r->rotation,r->length)*r->pulses%r->length<r->pulses;
}

/* Publish complete chords. The interrupt can preempt key handling, never
   the reverse. A transport stop invalidates even an in-progress edit. */
typedef struct { PatternChord chord; unsigned epoch; } Keys;
static Keys keys[SLOTS][2];
static volatile unsigned current[SLOTS],epoch;
const PatternChord *pattern_chord(int i){
    static const PatternChord empty={0};
    if(i<0||i>=SLOTS)return &empty;
    const Keys *k=&keys[i][current[i]];
    return k->epoch==epoch?&k->chord:&empty;
}
enum { KEY_DOWN, KEY_UP, KEY_PURGE, KEY_CLEAR };
static void chord_edit(int i,int event,int note){
    unsigned next=1-current[i];Keys *k=&keys[i][next];k->epoch=epoch;
    PatternChord *c=&k->chord;*c=*pattern_chord(i);
    c->revision++;
    if(event==KEY_CLEAR||(event==KEY_DOWN&&!c->down)){c->count=c->down=0;c->id++;}
    int n=0,pos=-1;
    for(int j=0;j<c->count;j++){
        int down=c->pressed[j],x=c->note[j];
        if(x==note&&event==KEY_UP&&down){down=0;c->down--;}
        if(!down&&!pattern.arp[i].hold)continue;
        if(x==note)pos=n;
        c->note[n]=x;c->pressed[n++]=down;
    }
    if(event==KEY_DOWN){
        if(pos<0){pos=n++;c->note[pos]=note;c->pressed[pos]=0;}
        if(!c->pressed[pos]){c->pressed[pos]=1;c->down++;}
    }
    c->count=n;
    __asm__ volatile("" ::: "memory");
    current[i]=next;
}
void pattern_release(int i,int note){
    if(i>=0&&i<SLOTS&&pattern_chord(i)->down&&note>=-24&&note<=24)chord_edit(i,KEY_UP,note);
}

int pattern_lane(void){return !ui.track?PAT_VOICE:ui.track==1?PAT_KICK+ui.lane:PAT_A+ui.track-2;}
int pattern_active(void){
    if(!ui.pattern)return 0;
    if(!ui.track)return pattern.voice==ui.pattern;
    if(ui.track==1)return pattern.drum[ui.lane];
    int i=ui.track-2;
    return ui.pattern==ENV?pattern.env[i].enabled:pattern.mode[i]==ui.pattern;
}
void pattern_set_mode(int i,int mode){
    if((unsigned)i>=SLOTS||pattern.mode[i]==mode)return;
    chord_edit(i,KEY_CLEAR,0);
    pattern.mode[i]=mode;
}
static void activate(int on){
    int i=ui.track-2;
    if(!ui.track)pattern.voice=on?ui.pattern:0;
    else if(ui.track==1)pattern.drum[ui.lane]=on;
    else if(ui.pattern==ENV)pattern.env[i].enabled=on;
    else if(on||pattern_active())pattern_set_mode(i,on?ui.pattern:0);
}

/* Same binding for the encoder and its displayed value. */
typedef struct {uint8_t *value;int low,high,bias,unit;} Dial;
static Dial binding(int k){
    int i=ui.track-2;
    if(k<0||k>3)return (Dial){0};
    if(ui.pattern==EUCLID){
        EuclidRow *r=&pattern.row[pattern_lane()];
        if(!ui.detail){
            Dial row[]={{&r->length,1,16,0,1},{&r->pulses,0,r->length,0,1},
                        {&r->rotation,0,r->length-1,0,1},{&r->chance,0,100,0,1}};
            return row[k];
        }
        if(k==0)return (Dial){&project.bpm,50,180,0,1};
        if(k==1&&i>=0)return (Dial){&pattern.pitch[i],0,48,24,1};
        if(k==2&&i>=0)return (Dial){&pattern.euclid_scale,0,PAT_SCALES-1,0,1};
    }else if(ui.pattern==GATE){
        if(!k)return (Dial){&project.bpm,50,180,0,1};
    }else if(i>=0&&ui.pattern==ORBIT){
        OrbitHead *h=&pattern.orbit[i];
        Dial row[]={{&h->speed,0,PAT_QUAD,0,1},{&h->direction,0,PAT_PARTICLE,0,1},
                    {&h->transpose,0,48,24,1},{0},
                    {&pattern.length,1,16,0,1},{&project.bpm,50,180,0,1},
                    {&pattern.swing,0,50,0,1},{&h->start,0,pattern.length-1,-1,1}};
        return row[k+4*ui.detail];
    }else if(i>=0&&ui.pattern==ENV){
        PatternEnv *e=&pattern.env[i];
        Dial row[]={{&e->attack,0,255,0,1},{&e->duration,1,255,0,10},
                    {&e->release,0,255,0,5},{&e->enabled,0,1,0,1}};
        return row[k];
    }else if(i>=0&&ui.pattern==ARP){
        ArpSettings *a=&pattern.arp[i];
        Dial row[]={{&a->rate,0,PAT_QUAD,0,1},{&a->order,0,PAT_RANDOM,0,1},
                    {&a->gate,1,100,0,1},{&a->hold,0,1,0,1}};
        return row[k];
    }
    return (Dial){0};
}
int pattern_dial(int k){
    Dial d=binding(k);
    if(!d.value)return ui.pattern==ORBIT&&k==3?pattern_active():0;
    return (*d.value-d.bias)*d.unit;
}
static void turn(int k,int delta){
    Dial d=binding(k);
    if(!d.value){if(ui.pattern==ORBIT&&k==3&&delta)activate(delta>0);return;}
    int value=clamp(*d.value+delta,d.low,d.high);
    if(*d.value==value){notice(LIMIT);return;}
    if(d.value==&pattern.length){
        for(int i=0;i<SLOTS;i++)pattern.orbit[i].start%=value;
        ui.orbit%=value;
    }
    if(ui.pattern==EUCLID&&k==0&&!ui.detail){
        EuclidRow *r=&pattern.row[pattern_lane()];
        if(r->pulses>value)r->pulses=value;
        r->rotation%=value;
    }
    *d.value=value;
    if(ui.pattern==ARP&&k==3&&!value)chord_edit(ui.track-2,KEY_PURGE,0);
}

int pattern_action(int key,int d){
    int page=ui.pattern,i=ui.track-2;
    if(key==NOTE_OFF){for(int j=0;j<SLOTS;j++)pattern_release(j,d);return 1;}
    if(key>=EUCLID&&key<=GATE){
        ui.pattern=key==page?0:key;
        ui.bus=ui.steps=ui.edit=ui.song=ui.grid=ui.bank=ui.back=ui.detail=0;
        if(key==GATE)ui.track=0;
        else if(key!=EUCLID&&i<0)ui.track=2;
        return 1;
    }
    if(key==LATCH_CLEAR){if(i>=0)chord_edit(i,KEY_CLEAR,0);return 1;}
    if(key==CONTINUOUS){
        if(i>=0){
            if(pattern.mode[i]==CONTINUOUS)pattern_set_mode(i,0);
            else if(project.patch[i].mode==GRAIN)pattern_set_mode(i,CONTINUOUS);
            else notice(LIMIT);
        }
        return 1;
    }
    if(key==ACTIVATE){if(page)activate(!pattern_active());return 1;}
    if(key==NOTE&&page==ORBIT){
        if(d>=-24&&d<=24){pattern.phrase[ui.orbit]=d+PAT_ZERO;ui.orbit=(ui.orbit+1)%pattern.length;}
        return 1;
    }
    if(key==NOTE&&i>=0&&pattern.mode[i]==ARP){
        if(d>=-24&&d<=24)chord_edit(i,KEY_DOWN,d);
        return 1;
    }
    if(!page)return 0;
    if(key==TRACK){
        if(page==EUCLID)ui.track=wrap(ui.track+d,5);
        else if(page!=GATE)ui.track=2+wrap(i+d,SLOTS);
        return 1;
    }
    if(key>=KNOB&&key<KNOB+4){turn(key-KNOB,d);return 1;}
    if(key==SELECT||key==VOICE){
        if(page==ORBIT&&key==SELECT)ui.orbit=wrap(ui.orbit+d,pattern.length);
        else if(page==ORBIT)pattern.orbit_scale=wrap(pattern.orbit_scale+d,PAT_SCALES);
        else if(page==ARP)pattern.arp_scale=wrap(pattern.arp_scale+d,PAT_SCALES);
        else if(page==EUCLID&&ui.track==1)ui.lane=wrap(ui.lane+d,3);
        else if(page==EUCLID&&i>=0){
            if(key==VOICE)pattern.euclid_scale=wrap(pattern.euclid_scale+d,PAT_SCALES);
            else pattern.pitch[i]=clamp(pattern.pitch[i]+d,0,48);
        }
        return 1;
    }
    if(key==DRUM){if(page==GATE&&d>=0&&d<PAT_STEPS)pattern.gate[d]^=1;return 1;}
    if(key==ACCEPT){
        if(page==ORBIT)pattern.phrase[ui.orbit]=PAT_REST;
        else if(page==ARP)chord_edit(i,KEY_CLEAR,0);
        else activate(!pattern_active());
        return 1;
    }
    if(key==EDIT){ui.pattern=ui.detail=0;return 1;}
    if(key==SONG||key==PHRASES||key==MIX||key==FX||key==STEPS||key==GRID||key==TYPE||
       ((key==HOME||key==CANCEL)&&audio.record<0))ui.pattern=0;
    else if(key==ERASE||key==MOVE||key==DELETE_AT||key==CLEAR||key==COPY||key==UNDO||key==QUEUE||key==LOOP||key==NEXT)return 1;
    return 0;
}

/* Audio clock. One sixteenth is RATE*15 units. Carry fractional overshoot
   into the next interval; even the shortest swung interval is >450 frames.
   No catch-up loops, no additional speech starts and no shared PRNG. */
static PatternTrace initial(int lane){
    return (PatternTrace){.position=-1,.previous=-1,.direction=1,.seed=3017u+7919u*lane};
}
static int random_index(PatternTrace *t,int n){
    t->seed=1664525u*t->seed+1013904223u;
    return (int)(((t->seed>>16)*(unsigned)n)>>16);
}
static void moved(PatternTrace *t,int pos){
    t->previous=t->position;t->position=pos;t->events++;
    t->hit=t->skipped=0;
}
static void close_gate(PatternPlayer *p){
    if(!p->owned||!p->gate)return;
    p->gate=p->attack=0;
    p->slope=p->release?p->gain/p->release:0;
}
void pattern_forget(int i){
    PatternPlayer *p=&pattern_live.player[i];
    p->owned=p->gate=0;p->gain=1;
}
/* No hidden loop, grain cloud or held sequencer gate may leak out of a
   rest. Keep the chord and event counters; restart on the local downbeat. */
void pattern_rest(int i){
    PatternPlayer *p=&pattern_live.player[i];
    pattern_forget(i);heads[i].running=0;heads[i].last=heads[i].meter=0;
    p->keys=p->wait=0;p->trace.position=-1;p->trace.hit=0;
    pattern_live.row[PAT_A+i].position=-1;
}
void pattern_manual(int i,int note){
    pattern_forget(i);trigger(i,note);
}
static void sync_mode(int i){
    PatternPlayer *p=&pattern_live.player[i];
    if(p->mode==pattern.mode[i])return;
    close_gate(p);
    p->mode=pattern.mode[i];p->trace=initial(i);
    p->keys=p->wait=0;
    pattern_live.row[PAT_A+i]=initial(PAT_A+i);
}
void pattern_start(void){
    for(int j=0;j<PAT_LANES;j++)pattern_live.row[j]=initial(j);
    for(int i=0;i<SLOTS;i++){
        PatternPlayer *p=&pattern_live.player[i];
        p->trace=initial(i);p->wait=p->keys=0;
    }
    pattern_live.open=1;pattern_live.voice_gain=1;pattern_live.started=0;
}
void pattern_reset(void){
    epoch++;
    pattern_live=(PatternLive){0};
    pattern_start();
}
static int frames(int ms){return (RATE*ms+500)/1000;}
static void fire(int i,PatternTrace *t,int note,int slice){
    PatternPlayer *p=&pattern_live.player[i];const PatternEnv *e=&pattern.env[i];
    if(project.patch[i].mode<SUB&&takes[slots[i]].n<3)return;
    int shaped=e->enabled&&p->mode!=CONTINUOUS;
    /* The sampler's crossfade starts from its last *unshaped* sample. */
    if(p->owned)heads[i].last*=p->gain;
    trigger_slice(i,note,slice);
    t->note=note;t->hit=1;t->fires++;
    p->owned=p->gate=1;
    p->attack=shaped?frames(e->attack):0;
    p->remaining=shaped?frames(10*e->duration):-1;
    p->release=shaped?frames(5*e->release):64;
    p->gain=p->attack?0:1;p->slope=p->attack?1.f/p->attack:0;
}
static int euclid(int lane){
    PatternTrace *t=&pattern_live.row[lane];const EuclidRow *r=&pattern.row[lane];
    moved(t,(t->position+1)%r->length);
    if(!pattern_pulse(r,t->position))return 0;
    if(random_index(t,100)>=r->chance){t->skipped=1;return 0;}
    return 1;
}
int pattern_drum(int lane,int step){
    if(audio.blocked&2)return 0;
    if(!pattern.drum[lane])return pattern_live.drums[lane][step-audio.offset[1]];
    PatternTrace *t=&pattern_live.row[PAT_KICK+lane];
    if(!euclid(PAT_KICK+lane))return 0;
    t->hit=1;t->fires++;return 1;
}
void pattern_step(int step){
    int s=step-audio.offset[0];
    int open=1;
    if(audio.blocked&1)open=0;
    else if(pattern.voice){
        PatternTrace *v=&pattern_live.row[PAT_VOICE];
        if(pattern.voice==EUCLID){
            open=euclid(PAT_VOICE);
            if(!pattern.row[PAT_VOICE].pulses)open=1;
            else v->hit=open;
        }else{
            moved(v,s);int any=0;
            for(int j=0;j<PAT_STEPS;j++)any|=pattern.gate[j];
            v->hit=pattern.gate[s];open=!any||v->hit;
        }
        v->fires+=v->hit;
    }
    pattern_live.open=open;
    if(!pattern_live.started){pattern_live.voice_gain=open;pattern_live.started=1;}
    for(int i=0;i<SLOTS;i++){
        if(audio.blocked&(4<<i))continue;
        s=step-audio.offset[i+2];
        sync_mode(i);
        PatternPlayer *p=&pattern_live.player[i];
        if(p->mode==EUCLID){
            if(euclid(PAT_A+i))fire(i,&pattern_live.row[PAT_A+i],
                pattern_quantize(pattern.pitch[i]-24,pattern.euclid_scale),project.detail[i].slice);
        }else if(!p->mode&&pattern_live.notes[i].enabled){
            int x=pattern_live.notes[i].step[s];moved(&p->trace,s);
            if(x)fire(i,&p->trace,x-PAT_ZERO,pattern_live.notes[i].slice[s]);
        }else if(p->mode==CONTINUOUS&&project.patch[i].mode==GRAIN&&(!p->owned||!p->gate)){
            moved(&p->trace,s);fire(i,&p->trace,0,project.detail[i].slice);
        }
    }
}
float pattern_voice(float sample){
    /* Only the performance bus is gated. The clean recording tap and speech
       cursor advance through rests. Empty masks are transparent. */
    float target=pattern_live.open?1.f:0.f,g=pattern_live.voice_gain;
    if(g!=target){
        g+=target?1.f/64:-1.f/64;
        pattern_live.voice_gain=g;
    }
    return sample*g;
}
static int bounce(PatternTrace *t,int length,int particle){
    if(length==1)return 0;
    int next=t->position+t->direction;
    if(next>=0&&next<length)return next;
    t->direction=-t->direction;
    if(particle&&length>2)return 1+random_index(t,length-2);
    return t->position+t->direction;
}
static int period(int rate){return (RATE*60)>>rate;}
static void orbit(int i){
    PatternPlayer *p=&pattern_live.player[i];PatternTrace *t=&p->trace;
    const OrbitHead *h=&pattern.orbit[i];int n=pattern.length;
    int pos=h->start;
    if(h->direction<=PAT_REVERSE)t->direction=h->direction==PAT_REVERSE?-1:1;
    if(t->position>=0&&t->position<n&&p->start==h->start){
        pos=h->direction>=PAT_BOUNCE?bounce(t,n,h->direction==PAT_PARTICLE):wrap(t->position+t->direction,n);
    }
    p->start=h->start;
    moved(t,pos);
    p->period=period(h->speed);
    /* Latch both halves of a pair: a live swing turn must not move the
       following downbeat. A speed change starts a fresh interval. */
    if(t->events&1)p->swing=p->period*pattern.swing/100;
    else if(p->swing>p->period/2)p->swing=p->period/2;
    p->period+=(t->events&1)?p->swing:-p->swing;p->wait+=p->period;
    int x=pattern.phrase[pos];
    if(x)fire(i,t,pattern_quantize(x-PAT_ZERO+h->transpose-24,pattern.orbit_scale),project.detail[i].slice);
}

/* Sort only at chord events. The key domain is dense and bounded, so the
   cost is linear even if every key is held. Quantize after choosing a key:
   two physical keys mapping to one pitch still release independently. */
static int ordered_note(const PatternChord *c,int order,int pos){
    if(order==PAT_PLAYED||order==PAT_RANDOM)return c->note[pos];
    uint8_t present[PAT_KEYS]={0};
    for(int j=0;j<c->count;j++)present[c->note[j]+24]=1;
    for(int j=0;j<PAT_KEYS;j++)if(present[j]&&!pos--)return j-24;
    return 0;
}
static void arpeggiate(int i,int tick){
    PatternPlayer *p=&pattern_live.player[i];PatternTrace *t=&p->trace;
    const PatternChord *c=pattern_chord(i);const ArpSettings *a=&pattern.arp[i];
    int n=c->count;
    if(!n){
        /* A transport launch can reset the clock between key-up and this
           sample. Release by ownership, independently of the clock. */
        if(p->gate)close_gate(p);
        if(p->keys){t->position=-1;t->hit=0;p->keys=p->wait=0;}
        return;
    }
    if(p->chord_id!=c->id){
        /* Even a re-press of the same key between blocks is a new onset. */
        p->chord_id=c->id;p->keys=p->wait=0;t->position=-1;t->direction=1;
    }
    if(p->revision!=c->revision){
        p->revision=c->revision;
        if(n>1&&p->keys>1&&p->gate){
            int j=0;while(j<n&&c->note[j]!=p->start)j++;
            if(j==n)close_gate(p);
        }
    }
    if(n==1){
        if(p->keys!=1||p->start!=c->note[0]){
            moved(t,0);p->start=c->note[0];
            fire(i,t,pattern_quantize(p->start,pattern.arp_scale),project.detail[i].slice);
            p->period=p->wait=period(a->rate);
        }
        p->keys=1;
        if(p->wait>0)p->wait-=tick;
        return;
    }
    if(p->keys==1){
        /* Don't double-strike the initial key when the second arrives a
           few frames later. Pick its successor at the next subdivision. */
        p->closing=p->wait-p->period*(100-a->gate)/100;
        if(a->order!=PAT_PLAYED&&a->order!=PAT_RANDOM){
            t->position=0;
            for(int j=0;j<n;j++)t->position+=c->note[j]<p->start;
        }
    }
    if(p->wait<=0){
        int pos;
        if(a->order!=PAT_UP_DOWN)t->direction=a->order==PAT_DOWN?-1:1;
        if(a->order==PAT_RANDOM)pos=random_index(t,n);
        else if(t->position<0||t->position>=n)pos=a->order==PAT_DOWN?n-1:0;
        else if(a->order==PAT_UP_DOWN)pos=bounce(t,n,0);
        else pos=wrap(t->position+t->direction,n);
        moved(t,pos);
        p->start=ordered_note(c,a->order,pos);
        fire(i,t,pattern_quantize(p->start,pattern.arp_scale),project.detail[i].slice);
        p->period=period(a->rate);p->closing=p->wait+p->period*a->gate/100;p->wait+=p->period;
    }
    if(p->closing<=0)close_gate(p);
    else p->closing-=tick;
    p->wait-=tick;p->keys=n;
}
float pattern_sample(int i,unsigned tick){
    if(audio.run&&(audio.blocked&(4<<i))){
        if(heads[i].running)pattern_rest(i);
        return 0;
    }
    PatternPlayer *p=&pattern_live.player[i];
    if(p->mode!=pattern.mode[i])sync_mode(i);
    if(p->mode==ORBIT&&audio.run){
        if(p->wait<=0)orbit(i);
        p->wait-=(int)tick;
    }else if(p->mode==ARP)arpeggiate(i,(int)tick);
    if(!p->owned)return sampler_tick(i);
    if(p->gate){
        if(!p->remaining)close_gate(p);
        else{
            if(p->remaining>0)p->remaining--;
            if(p->attack){p->gain+=p->slope;if(!--p->attack)p->gain=1;}
        }
    }
    if(!p->gate){
        if(!p->release||!--p->release){
            heads[i].running=0;heads[i].last=0;heads[i].meter=0;
            p->owned=0;p->gain=0;return 0;
        }
        p->gain-=p->slope;
    }
    float v=sampler_tick(i)*p->gain;
    if(!heads[i].running&&!heads[i].last){p->owned=p->gate=0;}
    return v;
}
