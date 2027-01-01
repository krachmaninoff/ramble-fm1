#undef NDEBUG
#include "speech.h"
#include "suggest.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static unsigned render(const Phrase *phrase, int rate, int key, int scale, int breath, FILE *out) {
    int params[] = {rate,key,scale,breath};
    Speech s;
    speech_start(&s,phrase);
    float block[128], last=0;
    double power=0, sum=0;
    unsigned frames=0;
    while (s.playing) {
        assert(frames < 44100*20);
        unsigned cursor = s.cursor;
        speech_render(&s,params,block,128);
        assert(s.cursor>=cursor && s.cursor<=phrase->count);
        for (int j=0; j<128; ++j) {
            float value=block[j];
            assert(isfinite(value) && fabsf(value)<1);
            last=value;
            power+=value*value;
            sum+=value;
            if (out) {
                uint16_t pcm=(uint16_t)(int16_t)(value*32767);
                assert(fputc(pcm&255,out)!=EOF && fputc(pcm>>8,out)!=EOF);
            }
        }
        frames+=128;
    }
    assert(frames && power/frames > .00001 && fabs(sum/frames)<.01 && fabsf(last)<.01f);
    if (out) printf("Voice %u frames, RMS %.6f, DC %.7f\n",frames,sqrt(power/frames),sum/frames);
    return frames;
}

_Static_assert(DEADPAN==0 && WARM==1 && CLEAR==2 && HUSH==3 && GRAVEL==4 && CHOIR==7 && ROWAN==8 && MARA==9 && ELLIS==10 && SPEECH_PROFILES==11,"profile IDs");
_Static_assert(TEXT_LIMIT==64 && PHONE_LIMIT==448 && sizeof(PhoneEvent)==2,"compiled phrase format");

/* Measure the same vowel with the base frequencies matched within 1 Hz.
 * First-difference energy is a level-independent check on spectral contrast. */
static double vowel_texture(unsigned style) {
    static const int key[]={48,56,7,48,78,17,39,32};
    int params[]={64,key[style],64,15};
    Phrase p;
    Speech s;
    assert(phrase_compile(&p,"see",3));
    speech_start(&s,&p);
    s.profile=style;
    double vowel=0,fricative=0,diff=0;
    unsigned nv=0,nf=0;
    float last=0;
    while (s.playing) {
        unsigned c=p.events[s.cursor].phone;
        float sample;
        speech_render(&s,params,&sample,1);
        if (s.elapsed>900 && s.elapsed+200<s.duration) {
            if (c=='i') {
                diff+=(sample-last)*(sample-last);
                vowel+=sample*sample;
                ++nv;
            } else if (c=='s') {
                assert(fabs(s.pitch*44100-113.6)<1);
                fricative+=sample*sample;
                ++nf;
            }
        }
        last=sample;
    }
    assert(nv && nf && vowel>0 && fricative>0);
    printf("Profile %u vowel RMS %.4f, /s/ RMS %.4f, difference ratio %.4f\n",
           style,sqrt(vowel/nv),sqrt(fricative/nf),sqrt(diff/vowel));
    return sqrt(diff/vowel);
}

static float final_pitch(unsigned style,const char *line) {
    Phrase p;
    Speech s;
    int params[]={64,48,64,15};
    assert(phrase_compile(&p,line,strlen(line)));
    speech_start(&s,&p);
    s.profile=style;
    float block[32];
    while (s.playing && p.events[s.cursor].phone!='t') speech_render(&s,params,block,32);
    assert(s.playing && (!style || s.syllable==1));
    return s.pitch*44100;
}

static void continuous(unsigned style,int setting) {
    const char *line="Zindle, flayth? Knipe through the fog!";
    int params[]={setting,48,setting,setting};
    Phrase p;
    Speech a,b;
    assert(phrase_compile(&p,line,strlen(line)));
    speech_start(&a,&p);
    speech_start(&b,&p);
    a.profile=b.profile=style;
    float x[251],y[251];
    unsigned frames=0;
    while (a.playing) {
        speech_render(&a,params,x,251);
        speech_render(&b,params,y,13);
        speech_render(&b,params,y+13,238);
        assert(!memcmp(x,y,sizeof x) && a.character==b.character && a.character<strlen(line));
        for (unsigned j=0;j<251;++j) assert(isfinite(x[j]) && fabsf(x[j])<1);
        frames+=251;
        assert(frames<44100*20);
    }
    assert(!b.playing && !x[250]);
}

/* Fixed reference drive and seed. Compare the first 8 ms of a release or
 * the centre of a fricative against the steady part of the same /i/. */
static double attack(unsigned style,unsigned code) {
    Phrase p={.events={{code,0},{'i',1},{',',2}},.count=3};
    int params[]={64,48,64,15};
    Speech s; speech_start(&s,&p); s.profile=style;
    double edge=0,vowel=0;unsigned ne=0,nv=0;
    while (s.cursor<2) {
        unsigned j=s.cursor,t=s.elapsed;
        float sample; speech_render(&s,params,&sample,1);
        unsigned first=s.closure ? s.closure : 900;
        if (!j && t>=first && t<first+352) { edge+=sample*sample; ++ne; }
        if (j && t>=1000 && t<3000) { vowel+=sample*sample; ++nv; }
    }
    assert(ne==352 && nv==2000 && vowel>0);
    return sqrt(edge*nv/(ne*vowel));
}

static unsigned cadence(unsigned style) {
    const char *text="Can you hear me? Play the beat!";
    Phrase p; Speech s;
    int params[]={64,48,64,15};
    assert(phrase_compile(&p,text,strlen(text)));
    speech_start(&s,&p); s.profile=style;
    unsigned n=0,hash=2166136261u;double energy=0;
    float weak=0,strong=0;
    while(s.playing){
        PhoneEvent ev=p.events[s.cursor];
        float x; speech_render(&s,params,&x,1);
        if (ev.phone=='u' && s.pitch>weak) weak=s.pitch;
        if (ev.index==8 && ev.phone=='I' && s.pitch>strong) strong=s.pitch;
        hash=(hash^(uint16_t)(int16_t)(x*32767))*16777619u;
        energy+=x*x;++n;
    }
    printf("profile %u: %u frames, RMS %.4f, PCM %08x\n",style,n,sqrt(energy/n),hash);
    /* Deadpan is byte-stable. The seven expressive profiles now anticipate
       the question and stress the clause before its exclamation. */
    static const unsigned cadence_pcm[]={0xa95f08f2,0x979186c8,0x40788c21,0xae0afc4e,0xcb572053,0x6d2e6a70,0x44f0998d,0xded4aa23};
    assert(style<ROWAN&&hash==cadence_pcm[style]);
    /* 'you' is a pickup into 'hear'. DEADPAN stays on the grid. */
    if (style) assert(strong>weak*1.07f);
    else assert(strong==weak && n==120960);
    return n;
}

static void release_contrast(void) {
    int params[]={64,48,64,15};
    for (const char *c="ptkbdg"; *c; ++c) {
        Phrase p={.events={{*c,0},{'i',1},{',',2}},.count=3};
        Speech s; speech_start(&s,&p); s.profile=WARM;
        double shut=0,burst=0,tail=0;
        while (!s.cursor) {
            unsigned t=s.elapsed;
            float x; speech_render(&s,params,&x,1);
            if (t<s.closure) shut+=x*x;
            else if (t<s.closure+256) burst+=x*x;
            else if (t>=s.duration-256) tail+=x*x;
        }
        if (strchr("ptk",*c)) assert(!shut && burst>tail*3);
        else assert(shut>0 && shut/s.closure<burst/256);
    }
}

/* Measure pitch on the final voiced segment, not the silence that follows
   punctuation. A gentle question lift must not turn into a pitch scoop. */
static float landing(unsigned style,const char *line){
    Phrase p;Speech s;int k[]={64,48,64,15};
    assert(phrase_compile(&p,line,strlen(line)));speech_start(&s,&p);s.profile=style;
    float last=0,start=0;double energy=0;unsigned samples=0;
    while(s.playing){
        unsigned ch=p.events[s.cursor].phone;float x;
        speech_render(&s,k,&x,1);assert(isfinite(x)&&fabsf(x)<1);
        if(!start)start=s.pitch;
        if(strchr("AEIOUaeiou@VR",ch))last=s.pitch;
        assert(s.pitch>.78f*start&&s.pitch<1.24f*start);
        energy+=x*x;assert(++samples<44100*8);
    }
    assert(energy/samples>.0004&&energy/samples<.09);
    return last/start;
}
static void conversation(unsigned style){
    float ask=landing(style,"Can you hear me?"),tell=landing(style,"Can you hear me.");
    float wh=landing(style,"Where are you going?");
    printf("profile %u: final ratios statement %.3f, question %.3f, wh %.3f\n",style,tell,ask,wh);
    assert(tell<1&&ask>tell&&ask<1.16f*tell+0.03f&&wh<1);
    assert(landing(style,"Good night!")<1.02f);
    assert(landing(style,"The sun is going down")<1);
    continuous(style,0);continuous(style,127);
    Phrase p;Speech s;float x[256];
    const char *line="Why? A choice, a shout. Seven voices speaking at once!";
    assert(phrase_compile(&p,line,strlen(line)));
    for(unsigned mode=0;mode<16;mode++){
        int k[]={mode&1?127:0,mode&2?127:0,mode&4?127:0,mode&8?127:0};
        speech_start(&s,&p);s.profile=style;
        for(int j=0;j<3200&&s.playing;j++){
            speech_render(&s,k,x,256);
            for(int i=0;i<256;i++)assert(isfinite(x[i])&&fabsf(x[i])<1);
        }
        assert(!s.playing);
        speech_start(&s,&p);s.profile=style;speech_render(&s,k,x,256);
        s.stopping=1;speech_render(&s,k,x,256);assert(!s.playing&&x[255]==0);
    }
}

/* Compare normalized pitch at equal fractions of each phone. Speaker speed
   and base pitch alone must not make identical delivery pass this test. */
static void phrasing(void){
    const char *line="WE CAN TAKE IT SLOW. CAN YOU HEAR ME?";
    Phrase p;assert(phrase_compile(&p,line,strlen(line)));
    assert(p.beats[0]==5&&p.beats[15]==5&&p.beats[21]==4);
    float shape[3][PHONE_LIMIT]={0};int k[]={64,48,64,15};
    for(unsigned v=0;v<3;v++){
        Speech s;speech_start(&s,&p);s.profile=ROWAN+v;
        float base=0,last=0;
        while(s.playing){
            unsigned cursor=s.cursor;float x;
            speech_render(&s,k,&x,1);
            if(!base)base=s.pitch;
            if(last)assert(fabsf(s.pitch-last)<.006f*base);
            if(cursor==s.cursor&&s.elapsed==s.duration/2)shape[v][cursor]=s.pitch/base;
            last=s.pitch;
        }
        for(unsigned j=0;j<v;j++){
            float delta=0;
            for(unsigned i=0;i<p.count;i++)delta+=fabsf(shape[v][i]-shape[j][i]);
            assert(delta>.15f);
        }
    }
}
int main(int argc,char **argv) {
    Suggestions choices1=suggest("HELLO W",7,7);
    assert(choices1.count && !strcmp(choices1.word[0],"WORLD"));
    Suggestions choices2=suggest("the si",6,6);
    assert(choices2.count && !strcmp(choices2.word[0],"SIGNAL"));
    Phrase p;
    char text[TEXT_LIMIT+1];
    memset(text,'7',sizeof text);
    assert(!phrase_compile(&p,text,sizeof text));
    assert(phrase_compile(&p,text,TEXT_LIMIT));
    assert(!phrase_compile(&p,"",0));
    assert(!phrase_compile(&p,"...",3));
    assert(!phrase_compile(&p,"\xff",1));
    assert(!phrase_compile(&p,"a@b",3));
    assert(!phrase_compile(&p,"z\0x",3));
    for (unsigned c=0; c<256; ++c) {
        text[0]=(char)c;
        if (phrase_compile(&p,text,1)) assert(p.count && p.count <= PHONE_LIMIT);
        else assert(!p.count);
    }
    const char *test="Five blue lamps. 8 clocks!";
    assert(phrase_compile(&p,test,strlen(test)));
    unsigned slow=render(&p,0,0,0,0,NULL);
    unsigned fast=render(&p,127,127,127,127,NULL);
    assert(slow > 2*fast);
    Speech s;
    float scratch[256];
    int controls[]={64,48,64,15};
    speech_start(&s,&p);
    speech_render(&s,controls,scratch,256);
    assert(fabsf(s.pitch*44100-113.6f)<.01f);
    speech_render(&s,controls,scratch,1);
    float held=s.held_sample;
    speech_render(&s,controls,scratch,3);
    assert(s.held_sample==held && held*2048==(int)(held*2048));
    s.stopping=1;
    speech_render(&s,controls,scratch,256);
    assert(!s.playing && scratch[255]==0);
    double texture[ROWAN];unsigned length[ROWAN];
    for (unsigned style=0;style<ROWAN;++style) {
        length[style]=cadence(style);
        printf("consonant/vowel:");
        for(const char *c="ptkbdgfThsS";*c;c++) {
            double ratio=attack(style,*c);
            printf(" %c %.3f",*c,ratio);
            if(style>=GRAVEL)assert(ratio>.13 && ratio<1.6);
            if (style==WARM) {
                double floor=strchr("ptksS",*c) ? .50 : *c=='h' ? .20 : .30;
                assert(ratio>floor && ratio<.90);
            }
        }
        puts("");
        texture[style]=vowel_texture(style);
        float question=final_pitch(style,"lights?");
        float statement=final_pitch(style,"lights.");
        assert(style ? question>statement*1.2f : question==statement);
        if (style) assert(final_pitch(style,"8?")>final_pitch(style,"8.")*1.2f);
        continuous(style,0);
        continuous(style,127);
    }
    release_contrast();
    conversation(ROWAN);conversation(MARA);conversation(ELLIS);
    phrasing();
    assert(length[CLEAR]+1500<length[WARM] && length[WARM]+1000<length[HUSH]);
    assert(texture[HUSH]>texture[WARM]*1.3 && texture[CLEAR]>texture[WARM]);
    test="The signal returns at dawn.";
    assert(phrase_compile(&p,test,strlen(test)));
    for (unsigned style=WARM;style<SPEECH_PROFILES;++style) {
        speech_start(&s,&p); s.profile=style;
        float lo=1, hi=0;
        double energy=0;
        for (int j=0;j<1000 && s.playing;++j) {
            speech_render(&s,controls,scratch,256);
            lo=fminf(s.pitch,lo); hi=fmaxf(s.pitch,hi);
            for (int i=0;i<256;++i) {
                assert(isfinite(scratch[i]) && fabsf(scratch[i])<1);
                energy+=scratch[i]*scratch[i];
            }
        }
        assert(!s.playing && hi>1.09f*lo && energy>10);
    }
    if (argc>1 && !strcmp(argv[1],"--audit")) return 0;
    FILE *f=fopen("build/voice.pcm","wb");
    assert(f);
    render(&p,64,48,64,15,f);
    assert(!fclose(f));
}
