#include "core.h"
/* 22.05 kHz effect returns, full-rate stereo dry path. */
typedef struct {
    int16_t echo[2][8192], tank[4][1336],pre[1800];
    float low[5],band[5],gain[5],tone[2],verb[4],wet[2],input[3];
    unsigned tick,head[4],pred;
} Returns;
static POOL Returns fx;
float meters[5],second[FRAMES],plate_energy;
float *right_output(void){return second;}
void mix_default(Mixer *m){
    *m=(Mixer){.time=45,.feedback=35,.tone=65,.width=85,.echo=55,.decay=68,.damp=44,.pre=9,.return_level=56,.bright=62,.mod=12};
    for(int i=0;i<5;i++)m->channel[i]=(Strip){.level=100,.pan=100,.cut=82,.res=12};
}
/* Controls are constant until the next Morph boundary. The filter history,
   smoothed gains and wet returns still run at their original sample rates. */
static struct {
    float gain[LANES],left[LANES],right[LANES],cut[LANES],damping[LANES];
    unsigned delay;
    float frac,tone,feedback;
} plan;
static void prepare(const Mixer *m){
    int solos=0;
    for(int j=0;j<LANES;j++)solos|=m->channel[j].flags&SOLOED;
    for(int j=0;j<LANES;j++){
        const Strip *s=&m->channel[j];
        int heard=!(s->flags&MUTED)&&(!solos||(s->flags&SOLOED));
        plan.gain[j]=heard?s->level*.01f:0;
        plan.left[j]=s->pan<=100?1.f:(200-s->pan)*.01f;
        plan.right[j]=s->pan>=100?1.f:s->pan*.01f;
        plan.cut[j]=.008f+.000062f*s->cut*s->cut;
        plan.damping[j]=1.14f-.0104f*s->res;
    }
    float span=m->sync==2?22.05f+2.205f*m->time:m->sync==1?(330750.f/project.bpm)*(1+(m->time*3/101)):65+80*m->time;
    if(span>8190)span=8190;
    plan.delay=(unsigned)span;plan.frac=span-plan.delay;
    plan.tone=.06f+m->tone*.0093f;plan.feedback=m->feedback*.01f;
}
void mix_prepare(void){prepare(morph_mix);}
void mix_reset(void){
    fx=(Returns){0};plate_energy=0;prepare(&project.mix);
    for(int i=0;i<LANES;i++){meters[i]=0;fx.gain[i]=plan.gain[i];}
}
int mix_valid(const Mixer *m){
    for(int i=0;i<5;i++){
        const Strip *s=m->channel+i;
        if(s->level>100||s->pan>200||s->delay>100||s->plate>100||s->flags>7||s->type>3||s->cut>100||s->res>100)return 0;
    }
    return m->time<=100&&m->feedback<=90&&m->tone<=100&&m->ping<=1&&m->sync<=2&&m->width<=100&&m->echo<=100&&
           m->decay<=100&&m->damp<=100&&m->pre<=80&&m->return_level<=100&&m->bright<=100&&m->mod<=100&&m->feed<=100&&m->hold<=1;
}
void mix_turn(int k,int delta){
    Mixer *m=&project.mix;Strip *s=m->channel+ui.track;
    uint8_t *map[][4]={{&s->level,&s->pan,&s->delay,&s->plate},{&s->type,&s->cut,&s->res,0},
        {&s->delay,&m->time,&m->feedback,&m->tone},{&s->plate,&m->decay,&m->damp,&m->pre},
        {&m->ping,&m->sync,&m->width,&m->echo},{&m->return_level,&m->bright,&m->mod,&m->feed}};
    static const int cap[][4]={{100,200,100,100},{3,100,100,0},{100,100,90,100},{100,100,100,80},{1,2,100,100},{100,100,100,100}};
    int i=ui.bus-1+(ui.detail&&ui.bus>=3?2:0);uint8_t *v=map[i][k];if(!v)return;
    int n=*v+delta;*v=n<0?0:n>cap[i][k]?cap[i][k]:n;
}
static int16_t quantize(float x){return x>.9999f?32764:x<-.9999f?-32764:(int16_t)(x*32768);}
float return_pcm[2];
static void returns(Mixer *m){
    Returns *r=&fx;unsigned w=(r->tick>>1)&8191;
    unsigned j=(w-plan.delay)&8191;float part=plan.frac;
    for(int k=0;k<2;k++){
        float tap=(r->echo[k][j]*(1-part)+r->echo[k][(j-1)&8191]*part)*(1.f/32768);
        r->tone[k]+=(tap-r->tone[k])*plan.tone;
    }
    float e=(r->tone[0]+r->tone[1])*.5f;
    for(int k=0;k<2;k++){
        r->echo[k][w]=quantize(r->input[k]*.5f+r->tone[k^m->ping]*plan.feedback);
        r->wet[k]=(e+(r->tone[k]-e)*m->width*.01f)*m->echo*.01f;
        r->input[k]=0;
    }
    return_pcm[0]=(r->wet[0]+r->wet[1])*.5f;
    r->pre[r->pred]=quantize(r->input[2]*.5f+e*m->feed*.01f);r->input[2]=0;
    float input=r->pre[(r->pred+1800-22*m->pre)%1800]*(1.f/32768);
    if(++r->pred==1800)r->pred=0;
    /* Orthogonal four-line feedback tank. Freeze closes its input. */
    static const unsigned len[]={907,1013,1193,1327};float sum=0;
    for(int k=0;k<4;k++){
        float x=r->tank[k][r->head[k]]*(1.f/32768);
        r->verb[k]+=(x-r->verb[k])*(m->hold?1.f:.995f-.0095f*m->damp);sum+=r->verb[k];
    }
    for(int k=0;k<4;k++){
        float y=(sum*.5f-r->verb[k])*(m->hold?1.f:.28f+.00705f*m->decay);
        float energy=r->verb[k]<0?-r->verb[k]:r->verb[k];
        plate_energy+=.00045f*(energy-plate_energy);
        if(!m->hold)y+=input*(k==2?-.4f:.4f);
        r->tank[k][r->head[k]]=quantize(y);
        if(++r->head[k]>=len[k])r->head[k]=0;
        float weight=(k<2?1.f:-.68f)*m->return_level*.008f;
        float phase=(float)((r->tick+8192*k)&32767)/16384-1;
        r->wet[k&1]+=weight*r->verb[k]*(.5f+m->bright*.007f+m->mod*.001f*phase*phase);
    }
    return_pcm[1]=(r->wet[0]+r->wet[1])*.5f-return_pcm[0];
}
float strip_pcm[LANES];
void source_mix(float mono,float out[2]){
    if(browser.mute)return;
    float v=mono*(browser.level+1)*.25f;
    out[0]+=browser.pan==2?0:v;out[1]+=browser.pan==0?0:v;
    fx.input[2]+=v*browser.send*(1.f/3);
}
void mix_sample(const float in[5],float out[2],float *voice){
    Mixer *m=morph_mix;
    out[0]=out[1]=0;
    for(int j=0;j<5;j++){
        Strip *s=&m->channel[j];
        fx.gain[j]+=.016f*(plan.gain[j]-fx.gain[j]);float v=in[j]*fx.gain[j];
        if(s->type&&!(s->flags&BYPASS)){
            float f=plan.cut[j];
            fx.low[j]+=f*fx.band[j];float high=v-fx.low[j]-plan.damping[j]*fx.band[j];
            fx.band[j]+=f*high;v=s->type==1?fx.low[j]:s->type==2?high:fx.band[j];
        }
        float amp=v<0?-v:v;meters[j]+=(amp-meters[j])*(amp>meters[j]?.03f:.00045f);
        float l=v*plan.left[j],r=v*plan.right[j];
        strip_pcm[j]=(l+r)*.5f;
        out[0]+=l;out[1]+=r;
        if(!(s->flags&BYPASS)){
            fx.input[0]+=l*s->delay*.01f;fx.input[1]+=r*s->delay*.01f;fx.input[2]+=v*s->plate*.01f;
        }
    }
    *voice=strip_pcm[0];
    if(++fx.tick&1)returns(m);
    out[0]+=fx.wet[0];out[1]+=fx.wet[1];
}
void mix_frame(const float in[5],float out[2],float *voice){
    mix_prepare();mix_sample(in,out,voice);
}
