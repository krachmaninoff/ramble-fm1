#undef NDEBUG
#include "suggest.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check_offsets(const Phrase *p,unsigned length) {
    assert(p->count && p->count<=PHONE_LIMIT);
    for (unsigned j=0;j<p->count;++j) {
        assert(p->events[j].index<length);
        if (j) assert(p->events[j-1].index<=p->events[j].index);
    }
}

static void sounds(const char *text,const char *expected) {
    Phrase p;
    unsigned n=(unsigned)strlen(text);
    assert(phrase_compile(&p,text,n));
    check_offsets(&p,n);
    char got[PHONE_LIMIT+1];
    for (unsigned j=0;j<p.count;++j) got[j]=(char)p.events[j].phone;
    got[p.count]=0;
    assert(!strcmp(got,expected));
}

static void top(const char *text,const char *expected) {
    unsigned n=(unsigned)strlen(text);
    Suggestions s=suggest(text,n,n);
    assert(s.count && !strcmp(s.word[0],expected));
}

static void vocabulary(void) {
    const char *list=suggest_vocabulary();
    unsigned total=0;
    for (const char *w=list;*w;) {
        unsigned n=(unsigned)strcspn(w," ");
        Phrase p;
        assert(n && n<sizeof ((Suggestions *)0)->word[0]);
        assert(phrase_compile(&p,w,n));
        check_offsets(&p,n);
        for (const char *other=list;other<w;other+=strcspn(other," ")+1)
            assert(strncmp(w,other,n) || other[n]!=' ');
        for (unsigned i=1;i<=n;++i) {
            Suggestions s=suggest(w,n,i);
            assert(s.count && s.count<=9 && !s.start && s.end==n);
            if (i<n || n>=3) assert(strlen(s.word[0])==n && !strncmp(w,s.word[0],n));
            for (unsigned j=0;j<s.count;++j) {
                assert(!strncmp(w,s.word[j],i));
                assert(strlen(s.word[j])<sizeof s.word[0]);
                for (unsigned k=0;k<j;++k) assert(strcmp(s.word[j],s.word[k]));
            }
        }
        ++total;
        w+=n;
        if (*w) ++w;
    }
    assert(total>=2200);
    printf("%u distinct ranked words (%zu bytes): compile, offsets, prefix, suffix and duplicate checks passed\n",total,strlen(list)+1);
}

static void prediction(void) {
    _Static_assert(sizeof ((Suggestions *)0)->word==9*12,"selector capacity");
    top("he","HELLO");
    top("can you he","HEAR");
    top("I DON'T   k","KNOW");
    top("goOd, e","EVENING");
    top("what's your ","NAME");
    top("'hello',  ","WORLD");
    top("don'","DON'T");
    top("she's a syn","SYNTH");
    top("mic ","CHECK");
    top("make some ","NOISE");
    top("count; three two ","ONE");
    top("go! the ","SIGNAL");
    top("i\tcan h","HEAR");
    top("goodbye. ","I");
    top("synthesi","SYNTHESIZER");
    top("consonan","CONSONANT");
    top("arpeggiat","ARPEGGIATOR");
    Suggestions a=suggest("s",1,1),b=suggest("S",1,1);
    assert(a.count==9 && !memcmp(&a,&b,sizeof a));
    assert(!suggest("QZXQ",4,4).count && !suggest("",TEXT_LIMIT+1,0).count);
    /* A less frequent exact token must win even beyond the first nine
       prefix hits. A missing middle must respect both fragments. */
    a=suggest("wHISpering!",11,1);
    assert(a.start==0 && a.end==10 && !strcmp(a.word[0],"WHISPERING"));
    a=suggest("can you hEAR",12,9);
    assert(a.start==8 && a.end==12 && !strcmp(a.word[0],"HEAR"));
    a=suggest("SYNIZER",7,3);
    assert(a.start==0 && a.end==7 && !strcmp(a.word[0],"SYNTHESIZER"));
    for (unsigned i=0;i<a.count;i++) {
        size_t n=strlen(a.word[i]);
        assert(n>=7 && !strncmp(a.word[i],"SYN",3) && !strcmp(a.word[i]+n-4,"IZER"));
    }
}

int main(void) {
    sounds("You don't know why?","yu doUnt noU wAI?,");
    sounds("They're here!","DEr hIr!,");
    sounds("rough cough though through thought","rVf kOf DoU Tru TOt,");
    sounds("rhythm bass guitar choir","rID@m beIs gItAr kwAIr,");
    sounds("one two three 0","wVn tu Tri ziroU ,");
    sounds("dogs lamps boxes voices","dAgz lamps bAksIz vOIsIz,");
    sounds("hoped played faded moving","hoUpt pleId feIdId muvIN,");
    sounds("need feed babies cities","nid fid beIbiz sItiz,");
    sounds("night's waves","nAIts weIvz,");
    sounds("freeze frozen breathing spoken","friz froUz@n briDIN spoUk@n,");
    sounds("sliced slicing raging squeezed","slAIst slAIsIN reIdZIN skwizd,");
    sounds("cries tries replies replied","krAIz trAIz rIplAIz rIplAId,");
    sounds("clipped stretched chopped clicks","klIpt strEtSt tSApt klIks,");
    /* Invented words exercise spelling rules independently of the lexicon. */
    sounds("zindle knipe glayth flinks","zInd@l nAIp gleIT flINks,");
    sounds("xerble wright gnome","zRb@l rAIt noUm,");
    sounds("dration thruck chime","dreIS@n TrVk tSAIm,");
    Phrase p;
    const char *line="  knipe--voice 42?";
    assert(phrase_compile(&p,line,strlen(line)));
    check_offsets(&p,strlen(line));
    assert(p.events[0].index==2 && p.events[1].index==4 && p.events[3].index==5);
    assert(p.events[5].index==9 && p.events[p.count-2].index==17);
    top("hello, w","WORLD");
    top("the si","SIGNAL");
    top("can  YOU h","HEAR");
    top("do you ","KNOW");
    top("are you ","READY");
    top("turn the l","LIGHTS");
    top("RETURNS AT ","DAWN");
    top("I don't ","KNOW");
    top("play the ","BEAT");
    top("freeze the ","VOWEL");
    top("slice the ","VOICE");
    top("stretch the ","WORD");
    top("on the ","AIR");
    top("on. the ","SIGNAL");
    top("turn the si","SIGNAL");
    top("freq","FREQUENCY");
    top("xy","XYLOPHONE");
    top("rev","REVERB");
    Suggestions mid=suggest("Do you knzz now",15,9);
    assert(mid.start==7 && mid.end==11 && !strcmp(mid.word[0],"KNOW"));
    assert(!suggest("z",1,2).count && !suggest(NULL,1,1).count);
    char full[TEXT_LIMIT];
    memset(full,' ',sizeof full);
    full[TEXT_LIMIT-1]='z';
    assert(!suggest(full,TEXT_LIMIT,TEXT_LIMIT).count);
    memcpy(full+TEXT_LIMIT-4,"zozz",4);
    Suggestions small=suggest(full,TEXT_LIMIT,TEXT_LIMIT-2);
    assert(small.count==2 && small.end==TEXT_LIMIT && small.start==TEXT_LIMIT-4);
    for (char c='a';c<='z';++c) assert(suggest(&c,1,1).count>=2);
    prediction();vocabulary();
}
