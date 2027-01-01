#pragma once
/* Compact source/filter voices. Tables contain acoustic parameters,
   never PCM. A phone follows six context-dependent targets in the speaker's
   own time, with a continuous excitation clock across word boundaries. */
typedef struct {int8_t angle[TRACT_ORDER];uint8_t level,periodic,upper;} TractFrame;
#include "tract.h"

typedef struct {
    const TractFrame *frames;
    const uint16_t (*paths)[TRACT_PHONES];
    const uint8_t (*timing)[7];
    const uint8_t (*pitch)[27];
    float fundamental,pace,center,reference,gain;
} Speaker;
static const Speaker speakers[]={
    {rms_frames,rms_paths,rms_timing,rms_pitch,112,.92f,101,184,.231f},
    {slt_frames,slt_paths,slt_timing,slt_pitch,178,1.04f,178,194,.20f},
    {awb_frames,awb_paths,awb_timing,awb_pitch,132,1.08f,132,190,.215f}
};
_Static_assert(sizeof speakers/sizeof *speakers==SPEECH_PROFILES-ROWAN,"missing speaker");

static const uint8_t natural_id[128]={
    ['A']=PH_AA,['E']=PH_EH,['I']=PH_IH,['O']=PH_AO,['U']=PH_UH,
    ['a']=PH_AE,['e']=PH_EY,['i']=PH_IY,['o']=PH_OW,['u']=PH_UW,
    ['@']=PH_AX,['V']=PH_AH,['R']=PH_ER,['r']=PH_R,['l']=PH_L,
    ['w']=PH_W,['y']=PH_Y,['m']=PH_M,['n']=PH_N,['N']=PH_NG,
    ['h']=PH_HH,['s']=PH_S,['z']=PH_Z,['S']=PH_SH,['Z']=PH_ZH,
    ['f']=PH_F,['v']=PH_V,['T']=PH_TH,['D']=PH_DH,['b']=PH_B,
    ['p']=PH_P,['d']=PH_D,['t']=PH_T,['g']=PH_G,['k']=PH_K
};
static unsigned natural_phone(const Phrase *p,unsigned i,unsigned *advance){
    *advance=1;
    if(i>=p->count)return PH_PAU;
    unsigned c=p->events[i].phone,n=i+1<p->count?p->events[i+1].phone:0;
    if(glide(c,n)){
        *advance=2;
        return c=='A'?(n=='I'?PH_AY:PH_AW):c=='O'?PH_OY:c=='e'?PH_EY:PH_OW;
    }
    if((c=='t'&&n=='S')||(c=='d'&&n=='Z')){*advance=2;return c=='t'?PH_CH:PH_JH;}
    return natural_id[c];
}
static int natural_vowel(unsigned id){return (id>=PH_AA&&id<=PH_ER)||(id>=PH_AY&&id<=PH_OY);}

/* Match whole words in the compiled phone stream. */
static int phone_word(const Phrase *p,unsigned at,const char *const forms[]){
    for(unsigned i=0;forms[i];i++){
        const char *v=forms[i];unsigned j=at;
        while(*v&&j<p->count&&p->events[j].phone==*v){++v;++j;}
        if(!*v&&(j==p->count||!natural_id[p->events[j].phone]))return 1;
    }
    return 0;
}

/* Interpolate the speaker's vowel entry, body and release frequencies
   between neighboring positions in the clause. */
static void contour_targets(Speech *s,const Speaker *speaker,int stressed,int weak,int boundary,int kind){
    Tract *t=&s->tract;
    unsigned count=s->program->beats[s->character];
    float pos=count>1?8.f*s->syllable/(count-1):4;
    if(pos>8)pos=8;
    int bin=pos>=8?7:(int)pos;
    unsigned vowel=t->phone>=PH_AY?13+t->phone-PH_AY:t->phone-PH_AA;
    const uint8_t *row=speaker->pitch[2*vowel+stressed]+3*bin;
    float targets[3];
    for(int k=0;k<3;k++){
        float hz=row[k]+(pos-bin)*(row[k+3]-row[k]);
        float delta=1.35f*(hz-speaker->center)/speaker->center;
        targets[k]=delta/(1+2.5f*(delta<0?-delta:delta));
    }
    float accent=weak?-.052f:stressed?.072f:-.018f;
    t->body=.35f*targets[0]+.65f*targets[1]+accent;
    t->end=.55f*targets[1]+.45f*targets[2]+.42f*accent;
    if(kind==EMPHASIZE){
        /* Put the energy into the strong syllable, even when the word
           ends in an unstressed suffix. Resolve down rather than squeak. */
        t->body+=stressed?.112f:.033f;
        t->end+=stressed?.060f:.016f;
    }else if(kind==ASK&&!t->wh&&pos>=4){
        t->body-=.041f;t->end-=.055f;
    }
    if(boundary){
        float local=.25f*targets[2];
        if(kind==EMPHASIZE){
            t->body=.52f*t->body+.18f*t->start+.026f;
            t->end=local-.138f;
        }else if(kind==CONTINUE){
            t->body=.55f*t->body+.25f*t->start;
            t->end=local+.076f;
        }else if(kind==ASK&&!t->wh){
            t->body=.42f*t->body+.20f*t->start+.055f;
            t->end=local+.19f;
        }else{
            t->body=.44f*t->body+.20f*t->start-(boundary=='.'?.075f:.023f);
            t->end=local-(kind==ASK?.068f:boundary=='.'?.165f:.098f);
        }
    }
    /* A high model target and a strong accent can coincide. Compress just
       that excess, so emphatic words stay in the speaker's register. */
    if(t->body>.16f)t->body=.16f+(t->body-.16f)*.24f;
    if(t->end>.16f)t->end=.16f+(t->end-.16f)*.24f;
}

/* A space separates words but doesn't reset the speaker's pitch or tract.
   Look only as far as the next nucleus or punctuation, including a coda. */
static void natural_begin(Speech *s,int rate,const Speaker *speaker){
    Tract *t=&s->tract;const Phrase *p=s->program;
    unsigned i=s->cursor,c=p->events[i].phone,skip;
    unsigned prev=i?p->events[i-1].phone:' ';
    if(t->phone)t->left=t->phone;
    t->phone=natural_phone(p,i,&t->advance);
    unsigned at=i+t->advance,next=at<p->count?p->events[at].phone:' ';
    t->right=natural_phone(p,at+(next==' '),&skip);
    s->character=p->events[i].index;s->closure=0;
    unsigned unit=70-(((unsigned)rate*205u)>>9);
    t->position=0;t->start=t->body=t->end;
    if(!t->phone){
        int gap=c==' '&&t->left&&t->right;
        t->final=!gap;
        if(c==' ')s->duration=unit*(gap?6:1);
        else{
            s->duration=unit*(i+1==p->count?68:c==','?120:c=='!'?186:c=='?'?214:245);
            t->left=0;s->syllable=s->weak=0;t->end=0;
        }
        return;
    }
    if(!t->left){
        static const char *const wh[]={"wVt","wEr","wEn","wItS","wAI","hu","hAU","huz",0};
        t->wh=phone_word(p,i,wh);
    }
    const uint8_t *times=speaker->timing[t->phone-1];
    int boundary=0;
    for(unsigned j=at;j<p->count&&j<at+9;j++){
        int k=p->events[j].phone;
        if(k==' ')continue;
        if(!natural_id[k]){boundary=ending(p,j);break;}
        if(nucleus(k))break;
    }
    t->final=!t->right;
    unsigned x=s->character;
    int kind=(p->delivery[x>>2]>>(2*(x&3)))&3;
    float length=speaker->pace;
    if(natural_vowel(t->phone)){
        unsigned j=i;
        while(j&&i-j<5&&natural_id[p->events[j-1].phone]&&!nucleus(p->events[j-1].phone))--j;
        /* Reduce short grammatical words only in running speech, never
           when one is the final focus, or part of a longer word. */
        static const char *const pickup[]={"D@","and","Vv","frVm","wVz","wID","fOr","kUd","wUd","SUd","haz",0};
        int onset=!j||!natural_id[p->events[j-1].phone];
        int weak=c=='@'||(!boundary&&(weak_beat(prev,c,next)||(onset&&phone_word(p,j,pickup))));
        int stressed=!weak&&(onset||s->weak);
        contour_targets(s,speaker,stressed,weak,boundary,kind);
        if(boundary)length*=kind==CONTINUE?1.03f:kind==ASK?1.27f:kind==EMPHASIZE?1.09f:1.17f;
        else if(weak)length*=.83f;
        else if(!stressed)length*=.91f;
        else if(s->weak)length*=1.06f;
        if(t->right==PH_P||t->right==PH_K||t->right==PH_T||t->right==PH_S)length*=.86f;
        s->weak=weak;++s->syllable;
        t->amplitude=weak?.83f:stressed?1.12f:.96f;
        if(kind==EMPHASIZE){
            t->amplitude*=stressed?1.23f:1.08f;
            if(!boundary)length*=stressed?1.12f:.91f;
        }else if(kind==ASK&&!boundary&&!t->wh)length*=.96f;
    }else{
        t->amplitude=1;
        if(boundary)length*=1.04f;
        if(t->phone>=PH_B&&t->phone<=PH_K){
            /* The third acoustic state contains the stop release. */
            s->closure=(unsigned)(times[0]*unit*length*(times[4]+times[5])*(.5f/255));
        }
    }
    s->duration=(unsigned)(times[0]*unit*length);
    s->blend_step=32.f/s->duration;
}

/* Decode a quantized reflection angle and linearly interpolate on the unit
   circle. Every lattice section is passive even between acoustic targets. */
static void natural_control(Speech *s,const int k[4],const Speaker *speaker){
    Tract *t=&s->tract;
    if(!s->elapsed)natural_begin(s,k[0],speaker);
    float u=t->position;
    if(t->phone)t->position+=s->blend_step;
    /* Smooth pitch velocity across phonemes, including the consonants
       between two vowels. The pitch knob still moves the whole register. */
    float target=t->body+(u<.5f?(1-2*u)*(t->start-t->body):(2*u-1)*(t->end-t->body));
    if(!t->phone&&t->final)target=0;
    s->inflection+=.036f*(target-s->inflection);
    float f0=speaker->fundamental*(1+(k[1]-48)*.0069f)*(1+s->inflection);
    float scale=1+(k[2]-64)*.0033f;
    t->rate=scale*(16000.f/44100.f);
    if(!s->pitch)s->pitch=f0/44100.f;
    s->pitch+=.045f*(f0/44100.f-s->pitch);
    t->period=t->rate/s->pitch;
    if(!t->phone){
        s->level*=t->final?.72f:.97f;
        return;
    }
    const uint8_t *times=speaker->timing[t->phone-1]+1;
    const uint16_t (*paths)[TRACT_PHONES]=speaker->paths+6*(t->phone-1);
    const TractFrame *book=speaker->frames;
    float position=u*255.f;
    int a=0;while(a<4&&position>times[a+1])++a;
    const TractFrame *left=book+paths[a][a<3?t->left:t->right];
    const TractFrame *right=book+paths[a+1][a<2?t->left:t->right];
    float mix=(position-times[a])/(times[a+1]-times[a]);
    if(mix<0)mix=0;
    if(mix>1)mix=1;
    float follow=natural_vowel(t->phone)||t->phone<=PH_NG?.125f:.18f;
    if(s->closure&&s->elapsed>=s->closure)follow=.36f;
    if(!s->cursor&&!s->elapsed)follow=1;
    for(int j=0;j<TRACT_ORDER;j++){
        float angle=left->angle[j]+mix*(right->angle[j]-left->angle[j]);
        float abs_angle=angle<0?-angle:angle;
        int index=(int)abs_angle;float frac=abs_angle-index;
        float sn=tract_sin[index]+frac*(tract_sin[index+1]-tract_sin[index]);
        float cs=tract_sin[128-index]+frac*(tract_sin[127-index]-tract_sin[128-index]);
        if(angle<0)sn=-sn;
        t->reflection[j]+=follow*(sn-t->reflection[j]);
        t->transmission[j]+=follow*(cs-t->transmission[j]);
    }
    /* The model's log energy is in sixteenths of an octave. Compress the
       dynamic range gently before applying stress, breath and a soft end. */
    float log=left->level+mix*(right->level-left->level);
    float amp=1+(log-speaker->reference)*.0305f;
    amp=amp<1?1/(2-amp):amp;
    if(log<145)amp*=1/(1+(145-log)*.065f);
    amp*=t->amplitude;
    if(t->final&&u>.65f)amp*=(1-u)*2.857143f;
    s->level+=.16f*(amp-s->level);
    float voiced=(left->periodic+mix*(right->periodic-left->periodic))*(1.f/255);
    if(natural_vowel(t->phone)||(t->phone>=PH_R&&t->phone<=PH_NG))voiced=.76f+.24f*voiced;
    if(t->phone==PH_HH||t->phone==PH_S||t->phone==PH_SH||t->phone==PH_F||t->phone==PH_TH||
       t->phone==PH_P||t->phone==PH_T||t->phone==PH_K||t->phone==PH_CH)voiced=0;
    if(s->closure){
        if(s->elapsed<s->closure){
            s->level*=.65f;
            voiced=voiced>.3f?.85f:0;
        }else{
            unsigned age=s->elapsed-s->closure;
            /* A short turbulent burst distinguishes P/T/K from a soft
               fricative. Voiced stops close more gently and resume sooner. */
            float burst=age<350?.48f:age<650?.25f:.12f;
            if(t->phone==PH_B||t->phone==PH_D||t->phone==PH_G)burst*=.79f;
            s->level+=.48f*(burst-s->level);
            if(age<260)voiced*=.2f;
        }
    }
    t->air=k[3]*(.55f/127);
    float upper=(left->upper+mix*(right->upper-left->upper))*(1.f/255);
    t->periodicity+=.12f*(upper-t->periodicity);
    s->voice+=.19f*(voiced-s->voice);
    s->freq[1]=phones[s->program->events[s->cursor].phone].f[1]*scale;
}

static float natural_sample(Speech *s){
    Tract *t=&s->tract;
    s->seed=s->seed*1664525u+1013904223u;
    float noise=(s->seed>>9)*(1.f/4194304)-1;
    float pulse=t->carry;t->carry=0;
    if(t->remaining<1){
        /* Fractional closure timing, small correlated pitch and pressure
           changes. No periodic LFO and no phase reset at word boundaries. */
        t->jitter=.72f*t->jitter+.010f*noise;
        t->shimmer=.58f*t->shimmer+.075f*s->breath_noise;
        t->opening=0;t->open_step=1.f/t->period;
        t->pressure=.55f+.17f*t->periodicity+.07f*noise;
        float power=(6.f+.04f*t->period)*(1+t->shimmer);
        pulse+=power*(1-t->remaining);t->carry=power*t->remaining;
        t->remaining+=t->period*(1+t->jitter);
    }
    t->remaining-=1;
    float voiced=s->voice;
    /* Two short all-pass sections disperse the closure in time without
       changing the learned spectrum. Modulate aspiration by glottal phase:
       air escapes through the open part of each cycle, not a flat hiss. */
    float released=t->dispersion[0]-t->pressure*pulse;
    t->dispersion[0]=pulse+t->pressure*released;
    float closure=t->dispersion[1]-.46f*released;
    t->dispersion[1]=released+.46f*closure;
    t->opening+=t->open_step;
    float u=t->opening;
    float aperture=u<1?4*u*(1-u):0;
    t->flow+=.43f*(closure-t->flow);
    s->breath_noise+=.42f*(noise-s->breath_noise);
    float breath=(noise-s->breath_noise)*(1.16f-t->periodicity+t->air)*(.36f+aperture);
    /* A finite closure edge softens the harmonic comb high in the vowel.
       Frication and stop bursts bypass it, keeping consonants distinct. */
    float source=t->flow+.54f*t->periodicity*(closure-t->flow)+breath;
    float f=voiced*source+(1-voiced)*1.73f*noise;
    t->envelope+=.055f*(s->level-t->envelope);
    for(int j=TRACT_ORDER-1;j>=0;j--){
        float b=t->memory[j],sn=t->reflection[j],cs=t->transmission[j];
        t->memory[j+1]=sn*f+cs*b;
        f=cs*f-sn*b;
    }
    t->memory[0]=f;
    s->dc+=.022f*(f-s->dc);
    return (f-s->dc)*t->envelope;
}

static void natural_render(Speech *s,const int k[4],float *out,unsigned frames){
    Tract *t=&s->tract;
    const Speaker *speaker=&speakers[s->profile-ROWAN];
    for(unsigned i=0;i<frames;i++){
        out[i]=0;
        if(!s->playing)continue;
        if(!(s->elapsed&31))natural_control(s,k,speaker);
        t->time+=t->rate;
        if(t->time>=1){t->time-=1;t->older=t->newer;t->newer=natural_sample(s);}
        float x=speaker->gain*(t->older+(t->newer-t->older)*t->time);
        s->fade+=s->stopping?-.005f:.005f;
        if(s->fade>1)s->fade=1;
        if(s->fade<=0){s->playing=0;continue;}
        /* Linear through quiet speech. A continuous soft knee catches
           peaks without wave-shaping every sample around zero. */
        float v=.83f*x,peak=v<0?-v:v;
        if(peak>.21f){float over=peak-.21f;v=(v<0?-1.f:1.f)*(.21f+over/(1+over*2.7f));}
        out[i]=s->fade*v;
        if(++s->elapsed>=s->duration){
            s->elapsed=0;s->cursor+=t->advance;
            if(s->cursor>=s->program->count)s->playing=0;
        }
    }
}
