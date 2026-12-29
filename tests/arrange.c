#undef NDEBUG
#include "core.h"
#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

_Static_assert(PHRASES==37&&COPY==38&&UNDO==39&&CLEAR==40&&QUEUE==41,"panel ABI");
_Static_assert(VOICE_CLEAR==2&&LINES>=8&&BARS>=16,"voice and arrangement capacities");
enum { BAR=105840 }; /* 4/4, 100 BPM at 44.1 kHz */
static void press(int key){action(key,1);}
static void type(const char *s){while(*s)action(TYPE,*s++);}
static void advance(int frames){
    while(frames){
        int n=frames>FRAMES?FRAMES:frames;
        float *s=render(n);
        for(int j=0;j<n;j++)assert(isfinite(s[j])&&fabsf(s[j])<1&&isfinite(second[j])&&fabsf(second[j])<1);
        frames-=n;
    }
}
static void text_is(const char *s,int pos){
    const Line *l=&project.bank[ui.focus];
    assert(!strcmp(l->text,s)&&l->n==strlen(s)&&ui.caret[ui.focus]==pos);
}
static void editor(void){
    init();action(NEXT,2);press(GRID);
    assert(!strcmp(alphabet,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,?!'-:; "));
    action(KNOB,11);action(KNOB+1,3);assert(ui.pick==44&&alphabet[ui.pick]==' ');
    action(KNOB+1,127);assert(ui.pick==44);
    action(KNOB+1,-127);assert(ui.pick==8);
    action(KNOB,-127);
    for(int i=0;alphabet[i];i++){assert(ui.pick==i);press(ACCEPT);press(KNOB);}
    text_is(alphabet,45);press(GRID);press(PLAY);advance(256);
    assert(audio.speech.playing&&audio.current.phones.count);press(PLAY);
    press(NEXT);type("he");press(ACCEPT);text_is("HELLO ",6);
    type("w");press(ACCEPT);text_is("HELLO WORLD ",12);
    action(MOVE,-9);press(ACCEPT);text_is("HELLO WORLD ",6);
    press(ACCEPT);text_is("HELLO WORLD WORLD ",12);press(UNDO);text_is("HELLO WORLD ",6);
    press(DELETE_AT);text_is("HELLO ORLD ",6);press(UNDO);text_is("HELLO WORLD ",6);
    action(MOVE,-127);press(ERASE);text_is("HELLO WORLD ",0);
    press(NEXT);type("hel, there!");action(MOVE,-8);press(ACCEPT);text_is("HELLO, THERE!",5);
    press(NEXT);type("helworld");action(MOVE,-5);press(ACCEPT);text_is("HELLO WORLD",6);
    press(NEXT);for(int i=0;i<58;i++)type("x");type(" hel");press(ACCEPT);
    assert(project.bank[6].n==64&&ui.caret[6]==64&&!strcmp(project.bank[6].text+59,"HELLO"));
    Line full=project.bank[6];action(MOVE,-64);type("z");assert(ui.notice==FULL);
    press(ACCEPT);assert(!memcmp(&full,&project.bank[6],sizeof full)&&ui.caret[6]==0);
    action(MOVE,127);press(ERASE);type(";");assert(project.bank[6].text[63]==';');
    press(NEXT);type("'don't' stop: go;");type("@/");text_is("'DON'T' STOP: GO;",17);
    press(PLAY);advance(256);assert(audio.speech.playing&&audio.id==7);
}
static void draft(const char *text){init();action(NEXT,2);type(text);}
static void completions(void){
    draft("s");Suggestions page=ui.choices;
    assert(page.count==9&&!ui.choice);
    action(SELECT,-1);assert(ui.choice==8);press(SELECT);assert(!ui.choice);
    for(unsigned i=0;i<page.count;i++){
        if(i)action(SELECT,(int)i);
        assert((unsigned)ui.choice==i);
        press(ACCEPT);char expected[13];
        strcpy(expected,page.word[i]);strcat(expected," ");
        text_is(expected,(int)strlen(expected));
        press(UNDO);text_is("S",1);
        assert(!ui.choice&&!memcmp(&page,&ui.choices,sizeof page));
    }
    draft("can you he");press(ACCEPT);text_is("CAN YOU HEAR ",13);
    draft("hello,world!");action(MOVE,-6);press(ACCEPT);text_is("HELLO, WORLD WORLD!",13);
    press(UNDO);text_is("HELLO,WORLD!",6);
    draft("hel! now");action(MOVE,-5);press(ACCEPT);text_is("HELLO! NOW",5);
    draft("'hel' now");action(MOVE,-5);press(ACCEPT);text_is("'HELLO' NOW",6);
    draft("don'");press(ACCEPT);text_is("DON'T ",6);
    action(MOVE,-3);press(ACCEPT);text_is("DON'T ",6);
    press(UNDO);text_is("DON'",4); /* cursor travel must not consume undo */
    draft("cho-cho");action(MOVE,-4);press(ACCEPT);text_is("CHORUS-CHO",6);
    draft("do you knzz now");action(MOVE,-6);press(ACCEPT);text_is("DO YOU KNOW ZZ NOW",12);
    draft("whispering now");action(MOVE,-13);press(ACCEPT);text_is("WHISPERING NOW",11);
    draft("synizer! now");action(MOVE,-9);press(ACCEPT);text_is("SYNTHESIZER! NOW",11);
    draft("hel2");action(MOVE,-1);press(ACCEPT);text_is("HELLO 2",6);
    draft("qzxq");assert(!ui.choices.count);press(ACCEPT);text_is("QZXQ",4);
    draft("");for(int i=0;i<59;i++)type("x");type(" zozz");
    action(MOVE,-2);assert(!ui.choices.count);press(ACCEPT);
    assert(ui.notice==FULL&&ui.caret[2]==62&&!strcmp(project.bank[2].text+60,"ZOZZ"));
    draft("");for(int i=0;i<58;i++)type("x");type(" hello");
    assert(!ui.choices.count);action(MOVE,-4);press(ACCEPT);
    assert(ui.caret[2]==TEXT_LIMIT&&!strcmp(project.bank[2].text+59,"HELLO"));
    draft("");for(int i=0;i<61;i++)type("x");type(" a");
    action(MOVE,-1);assert(!ui.choices.count); /* word plus required separator */
    action(MOVE,1);press(ERASE);type(",");assert(!ui.choices.count);
    puts("Nine choices, wrap, suffix, spacing, undo and 64-character acceptance passed");
}
static void local_words(void){
    draft("blue sky zindle. green sky glayth! solo qwertyuiopas");
    press(NEXT);type("green sky ");
    assert(ui.choices.count>=2&&!strcmp(ui.choices.word[0],"GLAYTH")&&!strcmp(ui.choices.word[1],"ZINDLE"));
    press(ACCEPT);text_is("GREEN SKY GLAYTH ",17);
    press(NEXT);type("zin");press(ACCEPT);text_is("ZINDLE ",7);
    press(NEXT);type("qwer");assert(!ui.choices.count); /* never learn a truncated token */
    press(NEXT);type("tulvox. tu");press(ACCEPT);text_is("TULVOX. TULVOX ",15);
    draft("zind");assert(!ui.choices.count); /* new project has no prior history */
    puts("Local one- and two-word cues, earlier draft words and project isolation passed");
}
static void bank(void){
    init();press(PHRASES);assert(ui.bank&&!ui.song&&!ui.edit&&free_phrase()==2);
    press(SELECT);press(PLAY);advance(1);assert(audio.id==1&&audio.audition==2);
    press(COPY);assert(ui.focus==2&&ui.bank&&!memcmp(&project.bank[1],&project.bank[2],sizeof(Line)));
    press(VOICE);action(KNOB,-12);press(ACCEPT);type("!");press(EDIT);
    assert(ui.bank&&project.bank[1].profile==VOICE_CLEAR&&project.bank[1].k[0]==71);
    assert(project.bank[2].profile==HUSH&&project.bank[2].k[0]==59);
    press(QUEUE);assert(queued_line()==2&&queued_bar()==-1&&next_line()==2);
    action(SELECT,2);press(ACCEPT);type("my reply");action(MOVE,-3);
    advance(BAR-2);assert(audio.id==1&&audio.step==15);
    advance(2);assert(audio.id==2&&audio.current.line.n==13&&audio.speech.profile==HUSH);
    assert(ui.focus==4&&ui.edit&&ui.caret[4]==5&&queued_line()==-1);
    press(EDIT);action(SELECT,-2);press(CLEAR);assert(ui.clear==1&&ui.notice==CONFIRM);
    press(CANCEL);assert(ui.bank&&!ui.clear&&project.bank[2].n==13);
    press(CLEAR);ui.age=0;press(CLEAR);assert(project.bank[2].n==13&&ui.clear);
    press(CLEAR);assert(!project.bank[2].n&&audio.current.line.n==13);
    press(UNDO);text_is("SEND IT BACK!",13);assert(project.bank[2].profile==HUSH);
    press(PLAY);assert(!audio.run);press(SELECT);press(VOICE); /* blank but shaped */
    assert(free_phrase()==5);action(SELECT,-3);
    while(free_phrase()>=0)press(COPY);
    Project before=project;press(COPY);assert(ui.notice==FULL&&!memcmp(&before,&project,sizeof before));
    press(UNDO);assert(free_phrase()>=0);
}
static void arrange(void){
    init();press(SONG);assert(ui.song&&ui.bar==0);
    action(KNOB+1,2);press(KNOB+3);press(SELECT);action(KNOB,-1);
    assert(phrase_uses(0)==2);press(COPY);assert(project.order[0]==0&&project.order[1]==2);
    press(UNDO);assert(phrase_uses(0)==2&&free_phrase()==2);
    press(COPY);press(ACCEPT);type("!");press(EDIT);
    assert(ui.song&&ui.bar==1&&project.bank[0].n==15&&project.bank[2].n==16);
    press(CLEAR);press(HOME);assert(ui.song&&project.order[1]==2);
    press(CLEAR);press(CLEAR);assert(project.order[1]==REST&&project.bank[2].n==16);press(UNDO);
    press(SELECT);action(VOICE,2);assert(!strcmp(sections[project.section[2]],"BREAK"));
    assert(project.order[2]==REST);press(SELECT);action(VOICE,-2);action(KNOB,1-REST);
    assert(!strcmp(sections[project.section[3]],"END"));press(LOOP);
    int bytes=pack();init();assert(unpack(bytes)&&!project.loop&&project.length==4&&!audio.run);
    assert(!ui.undo&&project.section[2]==3&&project.section[3]==7&&project.repeats[0]==2);
    press(PLAY);advance(1);assert(audio.bar==0&&audio.repeat==1&&next_line()==0);
    advance(BAR);assert(audio.bar==0&&audio.repeat==2&&next_line()==2);
    advance(BAR);assert(audio.id==2&&audio.repeat==1&&next_line()==REST);
    advance(BAR);assert(audio.id==REST&&!audio.speech.playing&&audio.run&&next_line()==1);
    advance(BAR);assert(audio.id==1&&next_line()==-1);advance(BAR-1);assert(!audio.run&&audio.frames==5*BAR);
    press(SONG);press(LOOP);action(SELECT,3);press(PLAY);advance(BAR+1);assert(audio.id==0&&audio.bar==0);
    press(QUEUE);assert(queued_bar()==3&&next_line()==1);press(QUEUE);assert(queued_bar()==-1);
    press(QUEUE);action(SELECT,-2);press(ACCEPT);action(MOVE,-3);
    advance(BAR);assert(audio.id==1&&audio.bar==3&&audio.repeat==1&&queued_bar()==-1);
    assert(ui.focus==2&&ui.bar==1&&ui.caret[2]==13&&ui.edit);
    press(EDIT);press(SELECT);press(QUEUE);assert(queued_line()==REST);
    action(KNOB+1,-127);assert(queued_bar()==-1&&ui.bar==0);advance(BAR);assert(audio.bar==0);
    press(PANIC);press(UNDO);assert(project.length==4&&ui.bar==2);
    press(ACCEPT);assert(ui.focus==3&&ui.edit&&project.order[2]==3);
    type("go");press(EDIT);press(QUEUE);press(SELECT);assert(!audio.run);
    press(PLAY);advance(1);assert(audio.id==3&&audio.bar==2&&ui.bar==3);
    press(QUEUE);press(PANIC);assert(queued_bar()==-1&&!audio.run);
}
static void capture(void){
    init();press(PHRASES);press(PLAY);press(REC);advance(33000);press(REC);
    assert(!ui.bank&&ui.track==2&&audio.run);Take *t=&takes[slots[0]];
    assert(t->n==8250&&t->origin.n==15);int16_t sample=t->pcm[2000];
    press(PHRASES);press(ACCEPT);type("!");assert(project.bank[0].n==16&&t->origin.n==15);
    assert(audio.current.line.n==15&&t->pcm[2000]==sample);
    press(MIX);press(INCLUDE);press(REC);advance(24000);press(REC);
    assert(ui.track==3&&takes[slots[1]].n==6000&&t->origin.n==15&&project.bank[0].n==16);
    press(PANIC);press(SONG);press(LOOP);press(SELECT);press(PLAY);advance(BAR-1000);
    press(REC);advance(1000);assert(!audio.run&&audio.record<0);
    init();press(PLAY);press(REC);assert(!pack()&&ui.notice==BUSY);
    advance(4*CAP);assert(audio.record==-1&&takes[slots[0]].n==CAP&&audio.run);
    for(int i=1;i<SLOTS;i++)takes[slots[i]].n=512;
    press(REC);assert(ui.replace==0&&ui.notice==CONFIRM);press(CANCEL);
    assert(audio.record==-1&&takes[slots[0]].n==CAP);
}
static void live_edits(void){
    init();press(PLAY);press(SONG);action(KNOB+1,127);action(KNOB+3,127);
    assert(project.repeats[0]==MAX_REPEATS&&project.length==BARS);
    int saved=pack();assert(saved>0&&!unpack(saved)&&ui.notice==BUSY);press(PHRASES);
    for(int i=0;i<6000;i++){
        if(i%32==0){
            press(SONG);press(SELECT);action(KNOB,-1);action(VOICE,-1);press(QUEUE);
            if(i%64==0){action(KNOB+1,-1);press(UNDO);}
            press(PHRASES);
        }
        press(SELECT);press(ACCEPT);press(VOICE);action(TYPE,'a');press(ERASE);press(EDIT);
        int focus=ui.focus,bar=ui.bar;
        if(i%128==0)press(QUEUE);
        advance(FRAMES);
        assert(ui.focus==focus&&ui.bar==bar&&ui.bank&&audio.run&&audio.id>=0&&audio.id<=REST);
        assert(audio.repeat>=1&&audio.repeat<=MAX_REPEATS);
    }
    assert(audio.frames==6000*FRAMES);
}

/* Deliberately re-seal malformed fixtures to exercise bounds beyond CRC. */
static void seal(int n){
    unsigned crc=~0u;
    for(int i=0;i<n-4;i++){
        crc^=storage()[i];
        for(int j=0;j<8;j++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    for(int i=0;i<4;i++)storage()[n-4+i]=(uint8_t)(~crc>>(8*i));
}
static void bad(int n,int offset,uint8_t v){
    uint8_t prev=storage()[offset];storage()[offset]=v;seal(n);
    assert(!unpack(n)&&project.bpm==123&&takes[0].n==0);
    storage()[offset]=prev;
}
static void persistence(void){
    init();project.length=BARS;
    for(int i=0;i<BARS;i++){
        project.section[i]=i%SECTIONS;project.repeats[i]=MAX_REPEATS;project.order[i]=i%LINES;
    }
    for(int i=0;i<SLOTS;i++){
        takes[i].n=CAP;takes[i].origin=project.bank[i%2];
        for(int j=0;j<CAP;j++)takes[i].pcm[j]=(int16_t)(j*31+i);
    }
    int n=pack();assert(storage()[3]==6&&n==133992&&n<=134000);Project expected=project;
    init();project.bpm=123;assert(read_project(storage(),n,0)&&project.bpm==123&&!takes[0].n);
    assert(!unpack(n-1)&&!unpack(n+1)&&!read_project(NULL,n,1));
    bad(n,4+offsetof(Project,section)+BARS-1,SECTIONS);bad(n,4+offsetof(Project,loop),2);
    bad(n,4+offsetof(Project,repeats),0);bad(n,4+offsetof(Project,repeats),MAX_REPEATS+1);
    bad(n,4+offsetof(Project,order),REST+1);bad(n,4,'@');bad(n,4+offsetof(Line,n),65);
    for(int i=0;i<10;i++)bad(n,4+sizeof(Project)+i,255);
    bad(n,4+offsetof(Project,quality),3);
    bad(n,4+offsetof(Project,detail)+offsetof(Detail,autoplay),2);
    bad(n,4+offsetof(Project,detail)+offsetof(Detail,step)+15,1);
    int last=n-4-2*CAP-sizeof(Cuts);
    bad(n,last-sizeof(Line),'@');bad(n,last+offsetof(Cuts,count),SLICES+1);
    bad(n,last+offsetof(Cuts,labels)+LABEL_BYTES-1,'Z');seal(n);
    assert(unpack(n)&&!memcmp(&expected,&project,sizeof project));
    advance(256);assert(!audio.run&&!sounding()&&!samples[0]&&!second[255]);
    for(int i=0;i<SLOTS;i++)for(int j=0;j<CAP;j++)assert(takes[i].pcm[j]==(int16_t)(j*31+i));
    const int prefix[]={0,634,676,739,794,835};
    for(int v=5;v>=1;v--){
        /* Remove the new sampler settings, descriptor extension and each
           take's cuts without changing any old project or PCM bytes. */
        int src=4+sizeof(Project)+10,dst=4+prefix[v];
        if(v==5)memmove(storage()+4+827,storage()+4+sizeof(Project),8);
        for(int i=0;i<SLOTS;i++){
            memmove(storage()+dst,storage()+src,73);src+=73+sizeof(Cuts);dst+=73;
            memmove(storage()+dst,storage()+src,2*CAP);src+=2*CAP;dst+=2*CAP;
        }
        int size=dst+4;storage()[3]=v;storage()[4]='c';seal(size);init();
        assert(unpack(size)&&project.loop&&project.bank[0].text[0]=='C');
        assert(!memcmp(expected.order,project.order,BARS)&&takes[2].n==CAP&&takes[2].cuts.count==8);
        for(int i=0;i<BARS;i++)assert(project.repeats[i]==(v==5?MAX_REPEATS:1)&&project.section[i]<SECTIONS);
        for(int i=0;i<SLOTS;i++){
            assert(project.detail[i].mix==100&&project.detail[i].scan==110&&!project.detail[i].slice);
            for(int j=0;j<CAP;j++)assert(takes[i].pcm[j]==(int16_t)(j*31+i));
        }
        assert(pack()==n&&storage()[3]==6);
    }
    printf("V1-V5 -> V6; %d bytes with three full takes (%d spare), Project=%zu Panel=%zu Audio=%zu Take=%zu\n",
           n,134000-n,sizeof(Project),sizeof(Panel),sizeof(Audio),sizeof(Take));
}
int main(void){
    editor();completions();local_words();bank();arrange();capture();live_edits();persistence();
    puts("Picker, completions, live 02/05/03, variants, clear/undo, repeats, rest, loop/stop, cue, capture, mix, 6000 blocks and validation passed");
}
