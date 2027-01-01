#include "core.h"
#include "scope.h"
#ifdef RAMBLE_LINK
#include "duet.h"
Session session;
#endif
#ifdef BOARD
#include "musical.h"
Musical musical;
#ifndef PLAT_HOST
/* The freestanding pi32 runtime provides memcpy but not memmove. */
void *memmove(void *dst,const void *src,__SIZE_TYPE__ n){
    volatile uint8_t *d=dst;const uint8_t *s=src;
    if((uintptr_t)d>(uintptr_t)s){while(n){--n;d[n]=s[n];}}
    else for(__SIZE_TYPE__ i=0;i<n;i++)d[i]=s[i];
    return dst;
}
#endif
#endif

Project project;
Panel ui;
Audio audio;
POOL Take takes[SLOTS+1];
int slots[SLOTS];
float samples[FRAMES];
const char *const voices[SPEECH_PROFILES]={"DEADPAN","WARM","CLEAR","HUSH","GRAVEL","GLASS","PULSE","CHOIR","ROWAN","MARA","ELLIS"};
const char *const sections[SECTIONS]={"INTRO","VERSE","CHORUS","BREAK","BRIDGE","DROP","OUTRO","END"};
const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,?!'-:; ";
_Static_assert(sizeof alphabet-2==SPACE_CELL && SPACE_CELL==GLYPH_COLS*GLYPH_ROWS-4,"wide space key");
static const Line blank={.k={76,48,64,12}};
static const Detail defaults={.scan=110,.mix=100,.fade=3}; /* scan biased by 100 */
static Program prepared[LINES][2];
static volatile unsigned published[LINES];
static volatile int spare;
int feed;
int16_t record_edges[220][2];
const Take *recording(void){return &takes[spare];}
static int limit(int x,int a,int b){ return x<a?a:x>b?b:x; }
static int wrap(int x,int n){return (x%n+n)%n;}
void notice(int code){
    if(code!=CONFIRM){ui.clear=0;ui.replace=-1;}
    ui.notice=code;ui.age=1000;
}

/* V9 is byte-only. Pattern zero lives in the V6 prefix, so the ordinary
   kit and step editors still edit exactly the same material as before. */
typedef struct { uint8_t refs,pause,offset[LANES]; } LaneRow;
typedef struct {
    LaneRow row[BARS];
    uint8_t kit[VARIATIONS-1][3][4]; /* four 2-bit velocities per byte */
    PatternNotes notes[SLOTS][VARIATIONS-1];
} Lanes;
static Lanes lanes;
Library library;
#include "beats.h"
static int nonzero(const void *p,unsigned n){
    const uint8_t *v=p;
    for(unsigned i=0;i<n;i++)if(v[i])return 1;
    return 0;
}
static int reference(LaneRow r,int t){return (r.refs>>(2*(t-1)))&3;}
static void assign(int row,int t,int id){
    int shift=2*(t-1);
    LaneRow *r=&lanes.row[row];r->refs=(r->refs&~(3<<shift))|(id<<shift);
}
int lane_ref(int row,int t){
    if((unsigned)row>=BARS||(unsigned)t>=LANES)return -1;
    return t?reference(lanes.row[row],t):project.order[row];
}
int lane_paused(int row,int t){
    return (unsigned)row<BARS&&(unsigned)t<LANES&&!!(lanes.row[row].pause&(1<<t));
}
int row_paused(int row){return (unsigned)row<BARS&&!!(lanes.row[row].pause&ROW_PAUSE);}
int lane_offset(int row,int t){
    return (unsigned)row<BARS&&(unsigned)t<LANES?lanes.row[row].offset[t]:0;
}
int lane_uses(int t,int id){
    if(!t)return phrase_uses(id);
    if((unsigned)t>=LANES||(unsigned)id>=VARIATIONS)return 0;
    int n=0;for(int j=0;j<project.length;j++)n+=lane_ref(j,t)==id;
    return n;
}
int lane_editor(void){return ui.back==SONG&&ui.track>0;}
int lane_edit_ref(void){return lane_editor()||ui.song?lane_ref(ui.bar,ui.track):0;}
int lane_position(int t){
    if((unsigned)t>=LANES||!audio.run||(audio.blocked&(1<<t))||audio.step<audio.offset[t])return -1;
    return audio.step-audio.offset[t];
}
static int drum_at(int id,int drum,int s){
    if(!id)return project.drums[drum][s];
    return (lanes.kit[id-1][drum][s/4]>>(2*(s%4)))&3;
}
static void drum_set(int id,int drum,int s,int value){
    if(!id){project.drums[drum][s]=value;return;}
    uint8_t *p=&lanes.kit[id-1][drum][s/4];int shift=2*(s%4);
    *p=(*p&~(3<<shift))|(value<<shift);
}
/* A view also covers the legacy split between Part and Detail. */
typedef struct {uint8_t *step,*slice,*enabled;} Notes;
static Notes notes(int i,int id){
    if(!id)return (Notes){project.part[i].step,project.detail[i].step,&project.part[i].enabled};
    PatternNotes *p=&lanes.notes[i][id-1];return (Notes){p->step,p->slice,&p->enabled};
}
int lane_step(int t,int id,int drum,int s){
    if(t<1||t>=LANES||(unsigned)id>=VARIATIONS||(unsigned)s>=PAT_STEPS)return 0;
    if(t==1)return (unsigned)drum<3?drum_at(id,drum,s):0;
    return notes(t-2,id).step[s];
}
int lane_slice(int t,int id,int s){
    if(t<2||t>=LANES||(unsigned)id>=VARIATIONS||(unsigned)s>=PAT_STEPS)return 0;
    return notes(t-2,id).slice[s];
}
int lane_enabled(int t,int id){
    if(t<1||t>=LANES||(unsigned)id>=VARIATIONS)return 0;
    return t==1||*notes(t-2,id).enabled;
}
static PatternNotes read_notes(int i,int id){
    Notes n=notes(i,id);PatternNotes p;
    __builtin_memcpy(p.step,n.step,PAT_STEPS);__builtin_memcpy(p.slice,n.slice,PAT_STEPS);
    p.enabled=*n.enabled;return p;
}
/* A note and its slice lock must reach the audio interrupt together. */
static PatternNotes prior_notes;
static volatile int changing_notes;
static void write_notes(int i,int id,const PatternNotes *p){
    Notes n=notes(i,id);
    prior_notes=read_notes(i,id);
    __asm__ volatile("" ::: "memory");changing_notes=1+i*VARIATIONS+id;
    __asm__ volatile("" ::: "memory");
    __builtin_memcpy(n.step,p->step,PAT_STEPS);__builtin_memcpy(n.slice,p->slice,PAT_STEPS);
    *n.enabled=p->enabled;
    __asm__ volatile("" ::: "memory");changing_notes=0;
}
#include "parts.h"
typedef struct { LaneRow lanes;uint8_t order,section,repeats; } SongRow;
static SongRow song_row(int i){
    return (SongRow){lanes.row[i],project.order[i],project.section[i],project.repeats[i]};
}
static void write_row(int i,SongRow r){
    lanes.row[i]=r.lanes;project.order[i]=r.order;project.section[i]=r.section;project.repeats[i]=r.repeats;
}
static int row_line(int i){return row_paused(i)||lane_paused(i,0)?REST:project.order[i];}

int phrase_uses(int id){
    if(id<0||id>=LINES)return 0;
    int n=0;
    for(int i=0;i<project.length;i++)n+=project.order[i]==id;
    return n;
}
int queued_bar(void){int q=audio.queued;return q>=0&&q<project.length?q:-1;}
int queued_line(void){
    int q=audio.queued;
    if(q>=BARS)return q-BARS;
    return q>=0&&q<project.length?row_line(q):-1;
}
static int unused(int id){
    const Line *l=&project.bank[id];
    if(l->n||l->profile)return 0;
    for(int i=0;i<4;i++)if(l->k[i]!=blank.k[i])return 0;
    return 1;
}
int free_phrase(void){
    /* A shortened arrangement retains its hidden tail. Don't accidentally
       change it or overwrite a blank but already shaped voice. */
    for(int i=0;i<LINES;i++){
        if(!unused(i)||queued_line()==i||(audio.run&&(audio.id==i||audio.ref[0]==i||audio.audition==i+1)))continue;
        int j=0;while(j<BARS&&project.order[j]!=i)j++;
        if(j==BARS)return i;
    }
    return -1;
}

/* Foreground is preemptible by audio, never the other way round. Publish
   only complete programs. The renderer owns a copy for the entire bar. */
static void prepare(int id){
    int i=1-published[id]; Program *p=&prepared[id][i];
    p->line=project.bank[id];
    char spoken[TEXT_LIMIT];
    for(int j=0;j<p->line.n;j++){
        char ch=p->line.text[j];
        /* Only an internal apostrophe is part of a speech token. */
        if(ch=='\''&&(!j||spoken[j-1]<'A'||spoken[j-1]>'Z'||
                       p->line.text[j+1]<'A'||p->line.text[j+1]>'Z'))ch=' ';
        spoken[j]=ch;
    }
    phrase_compile(&p->phones,spoken,p->line.n);
    __asm__ volatile("" ::: "memory");
    published[id]=i;
}
static void hints(void){
    Line *l=&project.bank[ui.focus];
    SuggestSpan bank[LINES];
    for(int i=0;i<LINES;i++)bank[i]=(SuggestSpan){project.bank[i].text,project.bank[i].n};
    ui.choices=suggest_rank(l->text,l->n,ui.caret[ui.focus],bank,LINES,1);
    ui.choice=0;
}
/* Only insertion and its inverse move multiple rows. An interrupt during
   the move still sees the complete old timeline, including its length. */
static SongRow frozen[BARS];
static int old_length,move_at,move_end,move_dir;
enum { STABLE, SHIFTING, PUBLISHED };
static volatile int moving;
static SongRow play_row(int i){return moving==SHIFTING?frozen[i]:song_row(i);}
static void commit_move(void){
    if(moving!=PUBLISHED)return;
    __asm__ volatile("" ::: "memory");
    int q=audio.queued;
    if(q>=move_at&&q<=move_end)audio.queued=move_dir<0&&q==move_at?-1:q+move_dir;
    if(!audio.audition&&audio.bar>=move_at&&audio.bar<old_length&&audio.bar<=move_end){
        /* Undo during the inserted silence: finish this bar, then play
           its successor. Never skip row zero or repeat a removed row. */
        if(move_dir<0&&audio.bar==move_at){
            if(audio.run&&audio.queued<0)audio.queued=move_at;
        }else audio.bar+=move_dir;
    }
    moving=STABLE;
}
static void shift_rows(int at,int end,int dir,SongRow replacement){
    for(int j=0;j<BARS;j++)frozen[j]=song_row(j);
    old_length=project.length;move_at=at;move_end=end;move_dir=dir;
    __asm__ volatile("" ::: "memory");moving=SHIFTING;
    __asm__ volatile("" ::: "memory");
    if(dir>0){
        for(int j=end;j>at;j--)write_row(j,frozen[j-1]);
        write_row(at,replacement);
    }else{
        for(int j=at;j<end;j++)write_row(j,frozen[j+1]);
        write_row(end,replacement);
    }
    project.length=old_length+dir;
    __asm__ volatile("" ::: "memory");moving=PUBLISHED;
#ifdef BOARD
    if(audio.run)return; /* ISR owns the running playhead */
#endif
    commit_move();
}
Browser browser;
static const Browser factory_browser={.length=2,.level=2,.pan=1};
static int print_samples;
static float print_sum;
static struct {
    Patch patch;uint8_t mode,scan,mix,gap,fade,send,delay,style;
} bed[SLOTS];
int print_length(void){return audio.record>=0&&feed==-1?print_samples:0;}
static void reset(const Morph *routes){
    __builtin_memset(bed,0,sizeof bed);
    __builtin_memset(&drums,0,sizeof drums);drum_bar(0);
    scope_reset();
    voice_scope_reset();
    moving=STABLE;
#ifdef BOARD
    musical=(Musical){0};
#endif
    mix_reset();
    pattern_reset();
    sampler_reset(0);feed=-1;
    morph_reset(routes);
    audio=(Audio){.id=-1,.seed=73,.record=-1,.queued=-1,.repeat=1};
    ui=(Panel){.changed=-1,.replace=-1};spare=SLOTS;
    takes[spare].n=0;print_samples=0;
    for(int i=0;i<SLOTS;i++){
        slots[i]=i;
        if(!takes[i].n){takes[i].origin=(Line){0};takes[i].cuts=(Cuts){0};takes[i].peak=takes[i].stride=0;}
    }
    for(int i=0;i<LINES;i++){prepare(i);ui.caret[i]=project.bank[i].n;}
    hints();
}
static void arrangement_defaults(Project *p){
    p->loop=1;
    for(int i=0;i<BARS;i++){
        p->repeats[i]=1;p->section[i]=i?1:0;
    }
}
void init(void){
    browser=factory_browser;
    library=(Library){0};
    lanes=(Lanes){0};
    project=(Project){.length=2,.order={0,1},.bpm=100,
        .drums={{2,0,0,0,0,0,1,0,2,0,0,1,0,0,0,0},
                {0,0,0,0,2,0,0,0,0,0,0,0,2,0,0,0},
                {0,0,2,0,0,1,2,0,0,0,2,0,0,0,2,1}}};
    arrangement_defaults(&project);
    pattern_default(&pattern);
    for(int i=2;i<BARS;i++)project.order[i]=REST;
    for(int i=0;i<LINES;i++)project.bank[i]=blank;
    project.bank[0]=(Line){"CATCH THE LIGHT",15,DEADPAN,{78,48,65,15}};
    project.bank[1]=(Line){"SEND IT BACK",12,VOICE_CLEAR,{71,55,61,23}};
    for(int i=0;i<=SLOTS;i++) takes[i].n=0;
    for(int i=0;i<SLOTS;i++)project.detail[i]=defaults;
    sampler_reset(1);mix_default(&project.mix);
    reset(0);
}
/* The example remains a deliberate load and a deterministic test fixture.
   New instruments open on an assigned but unwritten first line. */
void empty_project(void){
    init();project.length=1;project.order[1]=REST;
    __builtin_memset(project.drums,0,sizeof project.drums);
    for(int j=0;j<2;j++){project.bank[j]=blank;prepare(j);ui.caret[j]=0;}
    hints();ui.welcome=1;
}
int empty_drums(void){return !nonzero(project.drums,sizeof project.drums)&&!nonzero(pattern.drum,sizeof pattern.drum);}
/* One edit touches at most one bank entry and one occurrence. Insertion
   stores only its displaced blank; undo shifts the intact tail back. */
enum { HISTORY=8 };
typedef struct {
    union { Line line; PatternNotes notes; uint8_t kit[3][16]; };
#ifdef RAMBLE_LINK
    Credit credit;
#endif
    SongRow row;
    Beat beat;
    Sound tone;
    uint8_t id,caret,focus,bar,length,loop,bpm,track,variation,insert_end,mode;
} Change;
static Change history[HISTORY];
static unsigned head;
static Change *remember(int id,int song){
    Change *c=&history[head];
    head=(head+1)%HISTORY;
    if(ui.undo<HISTORY)ui.undo++;
    c->mode=c->track=c->insert_end=0;c->id=id;c->focus=ui.focus;c->bar=song?ui.bar:BARS;
    if(id<LINES){c->line=project.bank[id];c->caret=ui.caret[id];}
#ifdef RAMBLE_LINK
    if(id<LINES)c->credit=log_credit(id);
#endif
    if(song){
        c->row=song_row(ui.bar);
        c->length=project.length;c->loop=project.loop;c->bpm=ui.changed==KNOB+2?project.bpm:0;
    }
    return c;
}
static void remember_pattern(int t,int id,int song){
    Change *c=remember(LINES,song);c->track=t;c->variation=id;
    if(t==1){
        c->beat=library.drum[id];
        for(int j=0;j<3;j++)for(int s=0;s<16;s++)c->kit[j][s]=drum_at(id,j,s);
    }else{
        c->notes=read_notes(t-2,id);c->tone=library.synth[t-2][id];
        if(ui.changed==ACCEPT)c->mode=pattern.mode[t-2];
    }
}
static void add_pulse(void){
    if(!empty_drums())return;
    remember_pattern(1,0,0);
    project.drums[0][0]=2;project.drums[0][10]=1;
    project.drums[1][8]=1;
    project.drums[2][3]=project.drums[2][7]=project.drums[2][13]=1;
}
static void insert_pause(void){
    int end=project.length;
    for(;end<BARS;end++){
        if(project.order[end]==REST&&project.section[end]==1&&project.repeats[end]==1&&
           !nonzero(&lanes.row[end],sizeof(LaneRow)))break;
    }
    if(end==BARS){notice(FULL);return;}
    Change *c=remember(LINES,1);c->insert_end=end;c->row=song_row(end);
    shift_rows(ui.bar,end,1,(SongRow){.lanes.pause=ROW_PAUSE,.order=REST,.section=3,.repeats=1});
}
static void resize_song(int n){
    project.length=n;
    if(ui.bar>=n)ui.bar=n-1;
    int q=audio.queued;
    if(q>=n&&q<BARS)audio.queued=-1;
}
static void undo(void){
    if(!ui.undo){notice(LIMIT);return;}
    ui.undo--;head=(head+HISTORY-1)%HISTORY;
    const Change *c=&history[head];
    if(c->insert_end){ui.bar=c->bar;shift_rows(c->bar,c->insert_end,-1,c->row);return;}
    if(c->bar<BARS){
        int i=c->bar;
        write_row(i,c->row);
        if(c->bpm)project.bpm=c->bpm;
        project.loop=c->loop;ui.bar=i;resize_song(c->length);
    }
    if(c->track==1){
        library.drum[c->variation]=c->beat;
        for(int j=0;j<3;j++)for(int s=0;s<16;s++)drum_set(c->variation,j,s,c->kit[j][s]);
    }else if(c->track){
        write_notes(c->track-2,c->variation,&c->notes);
        library.synth[c->track-2][c->variation]=c->tone;
    }
    if(c->mode&&!pattern.mode[c->track-2])pattern_set_mode(c->track-2,c->mode);
    if(c->id<LINES){
        project.bank[c->id]=c->line;ui.caret[c->id]=c->caret;
#ifdef RAMBLE_LINK
        log_restore(c->id,c->credit);
#endif
        prepare(c->id);ui.focus=c->focus;hints();
    }
}
static void duplicate_pattern(void){
    int t=ui.track,src=lane_ref(ui.bar,t);
    for(int dst=1;dst<VARIATIONS;dst++){
        /* Never recycle an unassigned but edited pattern, a hidden tail
           reference or the legacy pattern, which also serves auditions. */
        int j=0;while(j<BARS&&lane_ref(j,t)!=dst)j++;
        if(j<BARS)continue;
        if(t==1){
            if(nonzero(lanes.kit[dst-1],sizeof lanes.kit[0])||nonzero(&library.drum[dst],sizeof(Beat)))continue;
            remember_pattern(t,dst,1);
            library.drum[dst]=library.drum[src];
            for(int d=0;d<3;d++)for(int s=0;s<16;s++)drum_set(dst,d,s,drum_at(src,d,s));
        }else{
            if(nonzero(&lanes.notes[t-2][dst-1],sizeof(PatternNotes))||nonzero(&library.synth[t-2][dst],sizeof(Sound)))continue;
            remember_pattern(t,dst,1);lanes.notes[t-2][dst-1]=read_notes(t-2,src);
            library.synth[t-2][dst]=library.synth[t-2][src];
        }
        __asm__ volatile("" ::: "memory");assign(ui.bar,t,dst);return;
    }
    notice(FULL);
}
static void duplicate(void){
    int src=ui.song?project.order[ui.bar]:ui.focus;
    if(src==REST||!project.bank[src].n){notice(LIMIT);return;}
    int dst=free_phrase();if(dst<0){notice(FULL);return;}
    remember(dst,ui.song);
    project.bank[dst]=project.bank[src];ui.caret[dst]=project.bank[dst].n;prepare(dst);
#ifdef RAMBLE_LINK
    log_restore(dst,log_credit(src));
#endif
    if(ui.song)project.order[ui.bar]=dst;
    ui.focus=dst;hints();
}
#ifdef RAMBLE_LINK
void log_import(int id,const LogEntry *line){
    remember(id,0);notice(READY);action(HOME,1);
    project.bank[id]=blank;project.bank[id].n=line->n;
    __builtin_memcpy(project.bank[id].text,line->text,line->n);
    ui.focus=id;ui.caret[id]=line->n;prepare(id);hints();
}
#endif
static void clear_selection(int confirmed){
    if(ui.song?project.order[ui.bar]==REST:unused(ui.focus)){notice(LIMIT);return;}
    int target=ui.song?2:1;
    if(confirmed!=target){ui.clear=target;notice(CONFIRM);ui.age=3200;return;}
    if(ui.song){remember(LINES,1);project.order[ui.bar]=REST;}
    else {
        remember(ui.focus,0);project.bank[ui.focus]=blank;ui.caret[ui.focus]=0;
        prepare(ui.focus);hints();
    }
}
static void edit_selection(void){
    if(ui.song&&ui.track){
        ui.song=ui.detail=0;ui.back=SONG;ui.steps=ui.track>=2;return;
    }
    if(ui.song){
        int id=project.order[ui.bar];
        if(id==REST){
            id=free_phrase();if(id<0){notice(FULL);return;}
            remember(LINES,1);project.order[ui.bar]=id;
        }
        ui.focus=id;
    }
    ui.back=ui.song?SONG:ui.bank?PHRASES:0;
    ui.track=ui.bank=ui.song=ui.grid=0;ui.edit=1;hints();
}
static void song_turn(int k,int d){
    int i=ui.bar;
    if(!k&&ui.track){
        int id=lane_ref(i,ui.track),n=limit(id+d,0,VARIATIONS-1);
        if(n==id){notice(LIMIT);return;}
        remember(LINES,1);assign(i,ui.track,n);return;
    }
    uint8_t *v=k==0?&project.order[i]:k==1?&project.length:k==2?&project.bpm:&project.repeats[i];
    const int low[]={0,1,50,1},high[]={REST,BARS,180,MAX_REPEATS};
    int n=limit(*v+d,low[k],high[k]);
    if(n==*v){notice(LIMIT);return;}
    remember(LINES,1);
    if(k==1)resize_song(n);else *v=n;
}
static void insert(const char *s,int n,int a,int b){
    Line *l=&project.bank[ui.focus];int end=l->n+n-(b-a);
    if(end>TEXT_LIMIT){notice(FULL);return;}
    remember(ui.focus,0);
    if(a+n>b)for(int j=l->n;j>=b;j--)l->text[j+a+n-b]=l->text[j];
    else for(int j=b;j<=l->n;j++)l->text[j+a+n-b]=l->text[j];
    for(int j=0;j<n;j++)l->text[a+j]=s[j];
    l->n=end;ui.caret[ui.focus]=a+n;
    for(int j=end;j<=TEXT_LIMIT;j++)l->text[j]=0;
    prepare(ui.focus);hints();
}
/* Mark the actual rendered phone transitions, not predicted durations. The
   exception dictionary often maps a whole word to one character index. Group
   vowel pairs like AI and oU, moving the preceding consonant into the onset
   of the next syllable. No text compilation or sample scans in the callback. */
static struct { int used,label,open,nucleus,onset,previous; } marking;
static int letter(char c){return c>='A'&&c<='Z';}
static int token(const Line *l,int j){
    return letter(l->text[j])||(j&&l->text[j]=='\''&&letter(l->text[j-1])&&letter(l->text[j+1]));
}
static int store_label(Cuts *c,const Line *l,int j){
    int start=j,end=j+1;
    if(letter(l->text[j])){
        while(start&&token(l,start-1))start--;
        while(end<l->n&&token(l,end))end++;
    }
    int at=marking.used,n=end-start;
    if(at+n>=LABEL_BYTES){c->truncated=1;return UNNAMED;}
    __builtin_memcpy(c->labels+at,l->text+start,n);marking.used+=n+1;return at;
}
static void mark_phone(Take *t,const Audio *a){
    const Speech *s=&a->speech;
    PhoneEvent e=a->current.phones.events[s->cursor];
    int ch=e.phone,n=t->n;Cuts *c=&t->cuts;
    if(marking.open<0)return; /* full: leave the rest available in ALL */
    if(ch==' '||ch=='.'||ch==','||ch=='?'||ch=='!'){
        if(marking.open)c->at[c->count]=n;
        marking.open=0;return;
    }
    int digit=a->current.line.text[e.index]>='0'&&a->current.line.text[e.index]<='9';
    int first=!marking.open||!s->cursor||(digit&&a->current.phones.events[s->cursor-1].index!=e.index);
    if(first){
        marking.open=1;marking.nucleus=marking.previous=0;marking.onset=-1;
        marking.label=store_label(c,&a->current.line,e.index);
        if(!c->count)t->origin=a->current.line;
    }
    int vowel=0,prev=marking.previous,cut=first?n:-1;
    for(const char *v="AEIOUaeiou@VR";*v;v++)if(ch==*v)vowel=1;
    if(vowel){
        int pair=(ch=='I'&&(prev=='A'||prev=='e'||prev=='O'))||(ch=='U'&&(prev=='A'||prev=='o'));
        if(marking.nucleus&&!pair)cut=marking.onset<0?n:marking.onset;
        marking.nucleus=1;marking.onset=-1;
    }else if(marking.nucleus)marking.onset=n;
    marking.previous=ch;
    if(cut<0)return;
    if(c->count==SLICES){c->truncated=1;c->at[SLICES]=cut;marking.open=-1;return;}
    if(c->count&&cut<c->at[c->count-1]+3)return;
    c->at[c->count]=cut;c->word[c->count++]=marking.label;
}
static void divisions(Cuts *c,int n){
    if(n<3)return;
    c->count=limit(n/16,1,8);
    for(int j=0;j<c->count;j++){c->at[j]=n*j/c->count;c->word[j]=UNNAMED;}
    c->at[c->count]=n;
}
static void finish(void){
    /* A full take can have just auto-committed while REC was releasing. */
    int take=spare,dst=audio.record;audio.record=-1;
    if(dst<0||dst>=SLOTS||take!=spare)return;
    if(feed==SOURCE_FEED)browser.playing=browser.open=0;
    Take *t=&takes[take];
    if(t->n<100 || audio.level<.003f){notice(QUIET);return;}
    Cuts *c=&t->cuts;
    if(c->count){
        if(marking.open>0)c->at[c->count]=t->n;
        if(c->at[c->count]<c->at[c->count-1]+3){--c->count;c->at[c->count]=t->n;}
    }
    if(!c->count)divisions(c,t->n);
    texture_off(dst);pattern_forget(dst);heads[dst].running=0;project.patch[dst].mode=CLIP;
    Detail *d=&project.detail[dst];d->slice=d->fine[0]=d->fine[1]=0;
    /* A replacement invalidates cut numbers even in dormant patterns,
       the running snapshot and pending undo entries. Keep their pitches. */
    for(int id=0;id<VARIATIONS;id++)__builtin_memset(notes(dst,id).slice,0,PAT_STEPS);
    __builtin_memset(pattern_live.notes[dst].slice,0,PAT_STEPS);
    for(int j=0;j<HISTORY;j++)if(history[j].track==dst+2)
        __builtin_memset(history[j].notes.slice,0,PAT_STEPS);
    int old=slots[dst];slots[dst]=take;spare=old;
    if(d->autoplay)trigger(dst,0);
    ui.track=dst+2;ui.routing=ui.morph=ui.pattern=ui.bank=ui.back=ui.edit=ui.grid=ui.song=ui.steps=ui.bus=ui.detail=0;notice(READY);
}
#ifdef BOARD
const int32_t *record_usb;
#endif
static int occupied(int i){
    /* A synth track doesn't become a free destination when its tail ends. */
    return takes[slots[i]].n||heads[i].running||project.patch[i].mode>=SUB;
}
static void choose_destination(void){
    int fallback=-1;
    for(int i=0;i<SLOTS;i++)if(!(ui.sources&(4<<i))){
        if(fallback<0)fallback=i;
        if(!occupied(i)){ui.destination=i;return;}
    }
    ui.destination=fallback;
}
static void source_start(int i);
int preview_line(void){int request=audio.request;return request>0?request:audio.preview;}
int voice_page(void){
    return !ui.track&&!ui.bus&&!ui.bank&&!ui.song&&!ui.steps&&!ui.morph&&!ui.pattern&&
           !ui.scope&&!ui.manage&&!browser.open;
}
static int preview_key(int key){
    return key==(ui.edit?PLAY:ACCEPT)&&voice_page()&&audio.record<0;
}
static void preview_toggle(void){
    int id=ui.focus;
    if(preview_line()==id+1){audio.request=-1;return;}
    if(!prepared[id][published[id]].phones.count){notice(NO_WORDS);return;}
    audio.request=id+1;
}
/* Use the existing speech voice, never an extra synth on the audio thread.
   A preview can cross a bar, but cannot move the transport or publish a cue. */
static void preview_block(void){
    int request=audio.request;
    if(!request)return;
    audio.request=0;
    if(request<0){if(audio.preview)audio.speech.stopping=1;return;}
    int id=request-1;
#ifdef BOARD
    musical_take(0);
#endif
#ifdef RAMBLE_LINK
    session.listen=session.sync.answer_live=0;
#endif
    audio.current=prepared[id][published[id]];audio.id=id;
    speech_start(&audio.speech,&audio.current.phones);
    audio.speech.profile=audio.current.line.profile;
    audio.preview=audio.speech.playing?request:0;
}
static uint8_t compact_sample(int v){
    unsigned sign=v<0?128:0,mag=(v<0?-v:v)+132,e=0;
    if(mag>32767)mag=32767;
    while(mag>=256){mag>>=1;++e;}
    return sign|(e<<4)|((mag>>3)&15);
}
static void capture_route(int source,int whole){
    if(audio.record>=0){finish();return;}
    int from_start=source==-1&&(whole>0||(!whole&&voice_page()&&(ui.edit||(!audio.run&&!preview_line())||audio.audition==REST+1)));
    if(from_start&&!prepared[ui.focus][published[ui.focus]].phones.count){notice(NO_WORDS);return;}
    if((source==-1&&!audio.run&&!preview_line()&&!from_start)||(source==DRUM_FEED&&!audio.run)||(source==-2&&!audio.run&&!sounding())||(source>=0&&!heads[source].running)){notice(EMPTY);return;}
    int dst=ui.track>=2?ui.track-2:0;
    /* A confirmation must keep both ends of the route, even when a head
       has stopped in the meantime. Never reinterpret BAKE as clean speech. */
    if(ui.replace>=0&&source==ui.replace_source){
        dst=ui.replace;
        if(source==GROUP_FEED&&(!ui.sources||(ui.sources&(4<<dst))||(!audio.run&&!sounding()))){notice(EMPTY);return;}
    }else if(source==SOURCE_FEED){
        int src=browser.pick-SOURCE_TAKE;
        dst=-1;
        for(int i=0;i<SLOTS;i++)if(i!=src){
            if(dst<0)dst=i;
            if(!occupied(i)){dst=i;break;}
        }
    }else if(source==GROUP_FEED){
        if(!ui.sources||(!audio.run&&!sounding())){notice(EMPTY);return;}
        dst=ui.destination;
        if((unsigned)dst>=SLOTS||(ui.sources&(4<<dst))){notice(FULL);return;}
    }else if(ui.track<2||source>=0||(source==-2&&occupied(dst))){
        if(source>=0)dst=(source+1)%SLOTS;
        for(int i=0;i<SLOTS;i++)if(i!=source&&!occupied(i)){dst=i;break;}
    }
    if((unsigned)dst>=SLOTS||source==dst){notice(FULL);return;}
    if(occupied(dst)&&(ui.replace!=dst||ui.replace_source!=source)){
        ui.replace=dst;ui.replace_source=source;notice(CONFIRM);ui.age=3200;return;
    }
    ui.replace=-1;feed=source;Take *t=&takes[spare];t->n=0;
    t->cuts=(Cuts){0};t->peak=t->stride=0;print_samples=0;print_sum=0;
    if(from_start){
        const Program *p=&prepared[ui.focus][published[ui.focus]];
        unsigned frames=speech_frames(&p->phones,p->line.profile,p->line.k[0]);
        if(frames>4*CAP){
            unsigned stride=(frames+2*CAP-1)/(2*CAP);
            if(stride>127){notice(LONG);return;}
            t->stride=stride<4?4:stride;
        }
        print_samples=frames/take_stride(t);
    }
    marking.used=marking.open=0;
    t->origin=source==-2?(Line){"MIX",3,0,{0}}:source<0?audio.current.line:heads[source].mode>=SUB?(Line){0}:takes[slots[source]].origin;
    if(source==-3)t->origin=(Line){"USB AUDIO",9,0,{0}};
    if(source==DRUM_FEED)t->origin=(Line){"DRUMS",5,0,{0}};
    if(source==SOURCE_FEED){
        const char *name=source_name(browser.pick);t->origin=blank;
        while(*name&&t->origin.n<TEXT_LIMIT){
            char ch=*name++;int j=0;while(alphabet[j]&&alphabet[j]!=ch)j++;
            t->origin.text[t->origin.n++]=alphabet[j]?ch:' ';
        }
    }
    audio.source_mask=source==GROUP_FEED?ui.sources:source==DRUM_FEED?2:source==-1?1:source>=0?4<<source:0;
    if(source==GROUP_FEED)t->origin=(Line){"REBAKE",6,0,{0}};
    if(source>=0&&heads[source].mode>=SUB){
        const char *name=heads[source].mode==SUB?timbres[tone_id(heads[source].tone)]:"CHIME";
        while(*name)t->origin.text[t->origin.n++]=*name++;
    }
    for(int j=0;j<220;j++)t->wave[j]=0;
    __builtin_memset(record_edges,0,sizeof record_edges);
    audio.level=0;audio.read=0;ui.notice=0;
    if(source==SOURCE_FEED)source_start(browser.pick);
    __asm__ volatile("" ::: "memory");
    if(from_start)t->origin=project.bank[ui.focus];
#ifdef BOARD
    uint32_t lock=plat_lock();
#endif
    audio.record=dst;if(from_start)audio.request=ui.focus+1;
#ifdef BOARD
    plat_unlock(lock);
#endif
}
static void capture(int source){capture_route(source,0);}
#include "sources.h"
#include "projects.h"
/* A held layer made from a real take. The baked result is ordinary PCM;
   leaving the layer restores the previous engine and runner. */
int sample_page(void){
    int i=ui.track-2;
    return (unsigned)i<SLOTS&&!ui.bus&&!ui.steps&&!ui.pattern&&!ui.morph&&!ui.song&&!ui.scope&&
        !ui.manage&&!browser.open&&audio.record<0&&project.patch[i].mode<SUB&&takes[slots[i]].n;
}
int atmosphere(int i){return (unsigned)i<SLOTS?bed[i].style:0;}
void texture_off(int i){
    if(!atmosphere(i))return;
    Detail *d=&project.detail[i];Strip *s=&project.mix.channel[i+2];
    project.patch[i]=bed[i].patch;d->scan=bed[i].scan;d->mix=bed[i].mix;
    d->interval=bed[i].gap;d->fade=bed[i].fade;s->plate=bed[i].send;s->delay=bed[i].delay;
    bed[i].style=0;heads[i].running=0;pattern_set_mode(i,bed[i].mode);
}
static void texture_on(int i,int style){
    Patch *p=&project.patch[i];Detail *d=&project.detail[i];Strip *s=&project.mix.channel[i+2];
    if(!atmosphere(i)){
        bed[i].patch=*p;bed[i].mode=pattern.mode[i];bed[i].scan=d->scan;bed[i].mix=d->mix;
        bed[i].gap=d->interval;bed[i].fade=d->fade;bed[i].send=s->plate;bed[i].delay=s->delay;
    }
    /* Seek the strongest sustained region in the selected word or line,
       rather than freezing initial silence. Only executed on a gesture. */
    const Take *t=&takes[slots[i]];Slice sl=slice_info(i,d->slice);
    int n=sl.hi-sl.lo,best=-1,position=50;
    for(int u=3;u<=97;u++){
        int power=0;
        for(int j=0;j<24;j++){
            int v=take_pcm(t,sl.lo+n*((u-2)*24+j*4)/2400);
            power+=v<0?-v:v;
        }
        if(power>best){best=power;position=u;}
    }
    bed[i].style=style;p->mode=GRAIN;p->freeze=1;p->grain[0]=position;
    p->grain[1]=style==3?43:style==2?198:168;p->grain[2]=style==3?58:38;
    p->grain[3]=style==3?62:style==2?12:5;
    p->pitch=style==1?24:style==2?12:17;p->cents_lo=88;p->cents_hi=2;
    d->scan=100;d->mix=100;d->interval=0;d->fade=130;
    s->plate=style==1?94:style==2?74:61;s->delay=style==1?32:style==2?18:53;
    pattern_set_mode(i,CONTINUOUS);pattern_manual(i,0);
}
/* A single published cue names a row or a bank loop. It is consumed by
   the sample clock, never by a redraw and never via the edit cursors. */
static int destination(void){
    int q=audio.queued,n=moving==SHIFTING?old_length:project.length;
    if(q>=BARS||(q>=0&&q<n))return q;
    if(!audio.run)return -1;
#ifdef RAMBLE_LINK
    if(session.sync.playing&&session.sync.drop_at==session.turn+2&&!audio.audition)
        for(int j=0;j<n;j++)if(play_row(j).section==5)return j;
#endif
    if(audio.audition)return BARS+audio.audition-1;
    int i=audio.bar;
    if(i<n&&audio.repeat<play_row(i).repeats)return i;
    if(i+1<n)return i+1;
    return project.loop?0:-1;
}
int next_line(void){
    int q=destination();return q<0?-1:q>=BARS?q-BARS:row_line(q);
}
static void launch(int q){
    audio.queued=-1;audio.repeat=1;
    audio.audition=q>=BARS?q-BARS+1:0;audio.bar=q>=BARS?0:q;
}
static void stop(void){
    audio.preview=audio.request=0;
#ifdef RAMBLE_LINK
    session.sync.answer=session.sync.answer_live=session.listen=0;
#endif
    drums.cue=drums.playing=0;
#ifdef BOARD
    musical_take(0);musical_kit(1,1,1);
    audio.kick=audio.snare=audio.hat=0;
#endif
    audio.run=0;audio.queued=-1;audio.audition=0;audio.speech.playing=0;
    if(audio.record>=0)finish();
    for(int i=0;i<SLOTS;i++)heads[i].running=0;
    pattern_reset();
}
static void advance_bar(void){
    int q=destination();
    if(q<0){stop();return;}
    if(audio.queued<0&&q==audio.bar&&audio.repeat<play_row(q).repeats)audio.repeat++;
    else launch(q);
}
void transport_stop(void){
    stop();audio.tail=audio.last;sampler_reset(0);
}
static void play(void){
    if(preview_line()){
        audio.preview=audio.request=0;audio.speech.playing=0;
        if(audio.record>=0&&feed==-1){finish();return;}
    }
    if(audio.run){
        if(ui.bank&&!ui.scope&&audio.audition!=ui.focus+1&&audio.record<0){
            audio.queued=BARS+ui.focus;return;
        }
        transport_stop();return;
    }
    int q=audio.queued;
    if(q<0){
        q=ui.song||lane_editor()?ui.bar:0;
        if(ui.bank)q=BARS+ui.focus;
    }
    launch(q);pattern_start();audio.step=0;audio.first=1;audio.clock=0;audio.run=1;
}
/* A fresh recording gets one explicit way to become an editable beat.
   Don't overwrite even muted notes or change a generative runner. */
int has_beat(void){
    for(int i=0;i<SLOTS;i++)if(project.patch[i].mode<SUB&&takes[slots[i]].n&&
        project.part[i].enabled&&!pattern.mode[i]&&nonzero(project.part[i].step,PAT_STEPS))return 1;
    return 0;
}
int can_chop(void){
    int i=ui.track-2;
    if((unsigned)i>=SLOTS||ui.steps||ui.bus||ui.song||ui.morph||ui.pattern||ui.scope||
       ui.manage||browser.open||audio.record>=0||project.patch[i].mode!=CLIP||pattern.mode[i])return 0;
#ifdef RAMBLE_LINK
    if(session.sync.armed||session.sync.playing)return 0;
#endif
    return takes[slots[i]].cuts.count&&!nonzero(project.part[i].step,PAT_STEPS);
}
static void chop(void){
    if(!can_chop()||moving){notice(BUSY);return;}
    int i=ui.track-2,n=takes[slots[i]].cuts.count;
    /* Interlock the three voices rather than stacking the same downbeat.
       A catch on the last sixteenth repeats a fragment at lower pitch. */
    static const uint8_t pulse[3][6]={{0,3,6,10,12,15},{2,5,8,11,13,14},{1,4,7,9,12,14}};
    PatternNotes p={.enabled=1};
    for(int j=0;j<6;j++){
        int s=pulse[i][j],cut=n<=5?j%n:j*n/6;
        p.step[s]=PAT_ZERO-(j==5?12:0);p.slice[s]=1+cut;
    }
    remember_pattern(ui.track,0,0);write_notes(i,0,&p);
    project.detail[i].slice=1;ui.note=0;ui.steps=1;ui.detail=0;
    /* Audition base patterns with the dry sentence resting, not muted in
       the project. A running take joins at the next bar without a restart. */
    if(audio.audition!=REST+1)audio.queued=BARS+REST;
    if(!audio.run){
#ifdef BOARD
        musical_follow(MUSIC_LOCAL);
#endif
        play();
    }
}
#ifdef BOARD
static void panel_action(int key,int d);
void action(int key,int d){
    /* Audio keeps rendering; defer only its packet drain, and only around
       actions which may mutate the transport, recording or a playback head. */
    int guard=key==PLAY||key==LINE_BEAT||key==CHOP||key==BEAT_RECALL||key==DRONE_VIEW||key==PANIC||key==REC||key==BAKE||key==NOTE||
              (ui.track>=2&&(key==ACCEPT||(key>=KNOB&&key<KNOB+4)));
    if(guard)musical_hold(1);
    if(key==PANIC)musical_panic();
    int transport=key==PLAY&&!preview_key(key);
    if(transport&&!audio.run)musical_follow(MUSIC_LOCAL);
    panel_action(key,d);
    if(transport&&!audio.run)musical_follow(MUSIC_LOCAL);
    if(guard)musical_hold(0);
}
static void panel_action(int key,int d){
#else
void action(int key,int d){
#endif
    if(key==NOTE_OFF){pattern_action(key,d);return;}
    if(print_length()&&key!=PANIC&&key!=REC&&key!=BAKE){
        if(key==HOME||key==CANCEL){audio.record=-1;audio.request=-1;}
        return;
    }
    if(key==CONTROL_MAP){
        if(!ui.manage&&audio.record<0&&ui.notice!=CONFIRM){ui.map=limit(d,0,4);ui.skip=1;}
        return;
    }
    if(ui.map){
        if(key==SELECT){ui.map=1+wrap(ui.map-1+d,4);return;}
        ui.map=0;if(key==HOME||key==CANCEL)return;
    }
    if(ui.welcome&&key==ACCEPT&&voice_page()&&!ui.edit&&!audio.run&&!sounding()){
        int reduce=ui.reduce;init();ui.reduce=reduce;ui.skip=1;return;
    }
    if(key!=REDUCE&&key!=DETAIL)ui.welcome=0;
    if((ui.manage||key==MANAGE)&&manage_action(key,d))return;
    ui.gesture++;ui.direction=d<0?-1:1;
    if(key==DRUM)ui.step_key=d;
    if(key==DETAIL){ui.skip=1;ui.flash=230;ui.changed=key;ui.detail=!!d;return;}
    int confirm=ui.notice==CONFIRM&&ui.age?ui.clear:0;
    int abort_replace=ui.notice==CONFIRM&&ui.age&&ui.replace>=0&&(key==CANCEL||key==HOME);
    if((key!=REC&&key!=BAKE)||ui.notice!=CONFIRM||!ui.age)ui.replace=-1;
    ui.clear=0;
    ui.skip=1;ui.flash=230;ui.changed=key;ui.notice=0;
    if(key==DRONE_VIEW){
        if(!sample_page()){notice(EMPTY);return;}
        int i=ui.track-2;
        if(atmosphere(i))texture_off(i);else texture_on(i,1);
        return;
    }
    if(sample_page()&&atmosphere(ui.track-2)){
        int i=ui.track-2;Patch *p=&project.patch[i];
        if(key==SELECT){texture_on(i,1+wrap(atmosphere(i)-1+d,3));return;}
        if(key==VOICE){slice_turn(i,d);texture_on(i,atmosphere(i));return;}
        if(key==EDIT){texture_off(i);return;}
        if(key==ACCEPT){
            if(heads[i].running){pattern_set_mode(i,0);pattern_forget(i);heads[i].running=0;}
            else {pattern_set_mode(i,CONTINUOUS);pattern_manual(i,0);}return;
        }
        if(key==KNOB+1){p->pitch=limit(p->pitch+d,0,48);if(heads[i].running)pattern_manual(i,0);return;}
        if(key==KNOB+2){sampler_turn(i,3,d);return;}
        if(key==KNOB+3){Strip *s=&project.mix.channel[i+2];s->plate=limit(s->plate+d,0,100);return;}
        if(key==STEPS||key==ENV||key==ARP||key==EUCLID||key==ORBIT)texture_off(i);
    }
    if(key==BEAT_RECALL){
#ifdef RAMBLE_LINK
        if(session.sync.armed||session.sync.playing){notice(BUSY);return;}
#endif
        if(!voice_page()||audio.record>=0||!has_beat()||audio.run){notice(BUSY);return;}
#ifdef BOARD
        musical_follow(MUSIC_LOCAL);
#endif
        audio.queued=BARS+REST;play();return;
    }
    if(key==CHOP){chop();return;}
    if(key==NEW_LINE||key==LINE_BEAT||key==ADD_BAR){
        int layer=key==NEW_LINE&&ui.steps&&!lane_editor()&&ui.track>=2&&project.patch[ui.track-2].mode<SUB&&!ui.scope;
        if((!voice_page()&&!layer)||audio.record>=0||moving){notice(BUSY);return;}
        if(key==NEW_LINE){
            int i=free_phrase();if(i<0){notice(FULL);return;}
            if(preview_line())audio.request=-1;
            ui.focus=i;ui.edit=1;ui.track=ui.steps=ui.detail=ui.back=ui.grid=0;hints();return;
        }
        if(key==LINE_BEAT&&audio.run&&audio.audition==ui.focus+1){play();return;}
        if(!prepared[ui.focus][published[ui.focus]].phones.count){notice(NO_WORDS);return;}
        if(key==ADD_BAR){
            /* Don't consume a row hidden by shortening an existing song. */
            int i=project.length;
            if(i>=BARS||project.order[i]!=REST||project.repeats[i]!=1||project.section[i]!=1||
               nonzero(&lanes.row[i],sizeof(LaneRow))){notice(FULL);return;}
            ui.bar=i;remember(LINES,1);project.order[i]=ui.focus;resize_song(i+1);
            ui.edit=ui.grid=ui.back=0;ui.song=1;return;
        }
#ifdef RAMBLE_LINK
        if(session.sync.armed||session.sync.playing){notice(BUSY);return;}
#endif
        int q=BARS+ui.focus;
        if(audio.run&&audio.audition!=ui.focus+1){audio.queued=audio.queued==q?-1:q;return;}
        if(!audio.run){
#ifdef BOARD
            musical_follow(MUSIC_LOCAL);
#endif
            add_pulse();
            audio.queued=q;
        }
        play();return;
    }
    if(key==REC&&ui.replace>=0&&d!=2&&ui.replace_source>=0){capture(ui.replace_source);return;}
    if(preview_key(key)){preview_toggle();return;}
    if(preview_line()&&audio.record<0&&(key==HOME||key==CANCEL||key==SOURCES||key==TRACK||key==NEXT||key==MIX||
        (key==SELECT&&!ui.edit&&voice_page())))audio.request=-1;
    if(key==SCOPE_VIEW){
        if(audio.record>=0)notice(BUSY);else ui.scope^=1;
        return;
    }
    if(ui.scope){
        /* HOME peels off just the projection. Notes, knobs and transport
           keep their original targets, including held-key releases. */
        if(key==HOME||key==CANCEL){ui.scope=0;return;}
        if(key==EDIT||key==GRID||key==TYPE||key==TRACK||key==SONG||key==PHRASES||
           key==STEPS||key==MIX||key==FX||key==MORPH||(key>=EUCLID&&key<=GATE)||
           key==LANE_EDIT||key==REC||key==BAKE||(key==ACCEPT&&(ui.bank||ui.song||(!ui.track&&!ui.bus&&!ui.pattern&&!ui.morph))))ui.scope=0;
    }
    if(abort_replace||(confirm&&(key==CANCEL||key==HOME)))return;
    d=limit(d,-127,127);
    if((browser.open||key==SOURCES)&&source_action(key,d))return;
    if(ui.bus==1&&key==EDIT){
        if(audio.record>=0){notice(BUSY);return;}
        ui.routing=!ui.routing;ui.detail=0;
        if(ui.routing){ui.sources=1<<ui.track;choose_destination();}
        return;
    }
    if(ui.routing){
        if(key==REC){capture(GROUP_FEED);return;}
        if(key==HOME||key==CANCEL){if(audio.record>=0)audio.record=-1;else ui.routing=0;return;}
        if(audio.record>=0&&key!=PLAY&&key!=PANIC)return;
        if(key==TRACK||key==SELECT){ui.track=wrap(ui.track+d,LANES);return;}
        if(key==ACCEPT){
            ui.sources^=1<<ui.track;
            if(ui.destination<0||(ui.sources&(4<<ui.destination)))choose_destination();
            return;
        }
        if(key==KNOB){
            int i=ui.destination;
            for(int j=0;j<SLOTS;j++){
                i=wrap(i+(d<0?-1:1),SLOTS);
                if(!(ui.sources&(4<<i))){ui.destination=i;break;}
            }
            return;
        }
        if(key>=KNOB+1&&key<=KNOB+3){if(key==KNOB+1)mix_turn(0,d);return;}
        if(key==INCLUDE||key==SOLO)return;
        if(key!=PLAY&&key!=PANIC&&key!=REDUCE)ui.routing=0;
    }
    if((ui.morph||key==MORPH)&&morph_action(key,d))return;
    if(pattern_action(key,d))return;
    if(key==FILL){if(ui.track==1&&!ui.bus&&!ui.song)cue_fill();return;}
    if(lane_editor()&&(key==EDIT||key==SONG||key==LANE_EDIT||key==STEPS||
                      (key==CANCEL&&audio.record<0)||(ui.track==1&&key==ACCEPT))){
        ui.steps=ui.back=ui.detail=0;ui.song=1;return;
    }
    if(key==LANE_EDIT&&ui.back==SONG&&ui.edit)key=EDIT;
    if(key==LANE_EDIT){if(ui.song)edit_selection();return;}
    if(key>=PAUSE_LANE&&key<=OFFSET){
        if(!ui.song||moving||audio.record>=0){notice(BUSY);return;}
        if(key==INSERT_PAUSE){insert_pause();return;}
        LaneRow *r=&lanes.row[ui.bar];
        if(key==OFFSET){
            int n=limit(r->offset[ui.track]+d,0,15);
            if(n==r->offset[ui.track]){notice(LIMIT);return;}
            remember(LINES,1);r->offset[ui.track]=n;
        }else{
            remember(LINES,1);r->pause^=key==PAUSE_ROW?ROW_PAUSE:1<<ui.track;
        }
        return;
    }
    if(key==PHRASES||key==SONG){
        ui.bank=key==PHRASES&&!ui.bank;ui.song=key==SONG&&!ui.song;
        ui.track=ui.edit=ui.grid=ui.bus=ui.steps=ui.detail=ui.back=0;return;
    }
    if(key==COPY||key==CLEAR||key==UNDO||key==QUEUE||key==LOOP){
        if(ui.bus||moving||audio.record>=0||(ui.track&&!ui.song&&
           !(key==UNDO&&(lane_editor()||ui.steps||ui.track==1)))){notice(BUSY);return;}
        if(ui.track&&key==CLEAR){notice(LIMIT);return;}
        if(key==COPY){if(ui.track)duplicate_pattern();else duplicate();}
        if(key==CLEAR)clear_selection(confirm);
        if(key==UNDO)undo();
        if(key==LOOP){remember(LINES,1);project.loop^=1;}
        if(key==QUEUE){int q=ui.song?ui.bar:BARS+ui.focus;audio.queued=audio.queued==q?-1:q;}
        return;
    }
    if((key==ERASE||key==DELETE_AT||key==MOVE)&&(ui.bus||ui.track||ui.song||ui.bank))return;
    if((ui.song||lane_editor())&&ui.track&&(key==TYPE||key==GRID))return;
    if(key==MIX||key==FX){
        ui.bus=key==MIX?(ui.bus==1?0:1):ui.bus<2||ui.bus==4?2:ui.bus+1;
        ui.bank=ui.back=ui.song=ui.edit=ui.steps=ui.grid=ui.detail=0;return;
    }
    if(ui.bus){
        Strip *strip=&project.mix.channel[ui.track];
        if(key>=KNOB&&key<KNOB+4){mix_turn(key-KNOB,d);return;}
        if(key==ACCEPT){if(ui.bus==4)project.mix.hold^=1;else strip->flags^=ui.bus==1?MUTED:BYPASS;return;}
        if(key==SOLO){if(d>0)strip->flags^=SOLOED;else for(int i=0;i<5;i++)project.mix.channel[i].flags&=~SOLOED;return;}
        if(key==INCLUDE){ui.include^=1;return;}
        if(key==SELECT){
            if(ui.bus==1)ui.track=wrap(ui.track+d,LANES);
            else ui.bus=2+wrap(ui.bus-2+d,3);
            ui.detail=0;return;
        }
        if(key==EDIT||key==GRID||key==SONG||key==STEPS||key==TYPE)ui.bus=0;
    }
    Line *l=&project.bank[ui.focus];int pos=ui.caret[ui.focus];
    if(ui.track>=2&&!ui.song&&!ui.bus&&!ui.pattern&&!ui.morph&&project.patch[ui.track-2].mode==SUB){
        int i=ui.track-2,id=lane_edit_ref();
        if(key==ICE_HOLD||(!ui.steps&&ui.detail&&key==ACCEPT)){synth_freeze(i);return;}
        int k=key-KNOB;
        if(key==VOICE||(k>=0&&k<4&&(ui.steps?k>=2:ui.detail))){
            if(audio.record==i){notice(BUSY);return;}
            remember_pattern(ui.track,id,0);
            if(ui.steps&&k==2)load_part(i,id,d);
            else shape_tone(i,id,ui.steps||key==VOICE?0:k,d);
            return;
        }
    }
    if(key>=KNOB && key<KNOB+4){
        int k=key-KNOB;
        if(ui.steps){
            if(k==0)project.bpm=limit(project.bpm+d,50,180);
            if(k==1)ui.note=limit(ui.note+d,-24,24);
            if(ui.track>=2&&project.patch[ui.track-2].mode<SUB){
                Patch *p=&project.patch[ui.track-2];Strip *strip=&project.mix.channel[ui.track];
                if(k==2)p->mode=limit(p->mode+d,CLIP,STRETCH);
                if(k==3)strip->plate=limit(strip->plate+d,0,100);
            }
            return;
        }
        if(ui.grid){
            if(k==0)ui.pick=limit(ui.pick+d,0,sizeof alphabet-2);
            if(k==1)ui.pick=limit(limit(ui.pick/GLYPH_COLS+d,0,GLYPH_ROWS-1)*GLYPH_COLS+ui.pick%GLYPH_COLS,0,SPACE_CELL);
            return;
        }
        if(ui.song&&moving)notice(BUSY);
        else if(ui.song)song_turn(k,d);
        else if(!ui.track){
            int v=limit(l->k[k]+d,0,127);
            if(v!=l->k[k]){remember(ui.focus,0);l->k[k]=v;prepare(ui.focus);}
        }else if(ui.track==1){
            if(!k){project.bpm=limit(project.bpm+d,50,180);return;}
            int id=lane_edit_ref();Beat b=library.drum[id];
            if(k==3)b.kit=wrap(b.kit+d,KITS);
            else if(k==1)b.style=1+wrap((b.style?b.style:d<0?1:0)-1+d,STYLES);
            else {b.part=wrap(b.part+d,PARTS);if(!b.style)b.style=1;}
            remember_pattern(1,id,0);library.drum[id]=b;
            if(k!=3)for(int j=0;j<3;j++)for(int s=0;s<16;s++)drum_set(id,j,s,beat_hit(b,j,s));
        }
        else sampler_turn(ui.track-2,k,d);
        return;
    }
    switch(key){
    case PANIC: audio.record=-1;stop();sampler_reset(0);mix_reset();audio.last=0;audio.tail=0;break;
    case PLAY:
        if(!audio.run&&audio.queued<0&&ui.steps&&!lane_editor()&&ui.track>=2&&project.patch[ui.track-2].mode<SUB)
            audio.queued=BARS+REST;
        play();break;
    case EDIT:
        if(ui.bank||ui.song){edit_selection();break;}
        if(ui.steps){ui.steps=0;break;}
        if(ui.track==1)break;
        if(ui.track>=2){int i=ui.track-2;
            if(ui.detail&&project.patch[i].mode==CLIP)project.detail[i].auto_gain^=1;
            else project.patch[i].mode=wrap(project.patch[i].mode+1,ENGINES);
            break;}
        ui.edit=!ui.edit;ui.grid=0;
        if(!ui.edit){ui.song=ui.back==SONG;ui.bank=ui.back==PHRASES;ui.back=0;}
        break;
    case HOME:case CANCEL:
        if(audio.record>=0){audio.record=-1;break;}
        ui.bank=ui.back=ui.song=ui.grid=ui.edit=ui.steps=ui.bus=ui.detail=0;ui.track=0;break;
    case GRID:
        if(ui.song||ui.bank){edit_selection();if(!ui.edit)break;}
        ui.track=ui.steps=0;ui.edit=1;ui.grid=!ui.grid;break;
    case TRACK:
        if(lane_editor()){ui.song=1;ui.back=ui.steps=ui.detail=0;}
        ui.track=wrap(ui.track+d,LANES);ui.back=ui.bank=ui.edit=ui.grid=ui.steps=0;break;
    case STEPS:
        if(ui.song&&ui.track)edit_selection();
        else if(ui.track>=2){ui.song=ui.edit=ui.grid=0;ui.steps=!ui.steps;}
        break;
    case VOICE:
        if(ui.song){remember(LINES,1);project.section[ui.bar]=wrap(project.section[ui.bar]+d,SECTIONS);}
        else if(ui.track>=2&&!ui.bus&&project.patch[ui.track-2].mode<SUB)slice_turn(ui.track-2,d);
        else if(!ui.track&&!ui.bus){remember(ui.focus,0);l->profile=wrap(l->profile+d,SPEECH_PROFILES);prepare(ui.focus);}
        break;
    case SELECT:
        if(ui.song){ui.bar=wrap(ui.bar+d,project.length);break;}
        if(ui.track==1){ui.lane=wrap(ui.lane+d,3);break;}
        if(ui.steps){ui.note=limit(ui.note+d,-24,24);break;}
        if(ui.track>=2){int i=ui.track-2;
            if(ui.detail&&project.patch[i].mode==CLIP)slice_turn(i,d);
            else project.patch[i].mode=wrap(project.patch[i].mode+d,ENGINES);
            break;}
        if(ui.grid){ui.pick=wrap(ui.pick+d,sizeof alphabet-1);break;}
        if(ui.edit){if(ui.choices.count)ui.choice=wrap(ui.choice+d,ui.choices.count);break;}
        /* fall through */
    case NEXT:ui.focus=wrap(ui.focus+d,LINES);hints();break;
    case ACCEPT:
        if(ui.song||ui.bank){edit_selection();break;}
        if(ui.track==1){if(!lane_editor()&&empty_drums())add_pulse();else cue_fill();break;}
        if(ui.steps){
            int id=lane_edit_ref(),i=ui.track-2;
            remember_pattern(ui.track,id,0);
            uint8_t *enabled=notes(i,id).enabled;
            if(pattern.mode[i]){pattern_set_mode(i,0);*enabled=1;}else *enabled^=1;
            break;
        }
        if(ui.track>=2){int i=ui.track-2;Patch *p=&project.patch[i];
            if(ui.detail&&p->mode==CLIP)pattern_manual(i,0);
            else if(p->mode==GRAIN&&heads[i].mode==GRAIN&&heads[i].running)p->freeze^=1;
            else pattern_manual(i,-100);
            break;}
        if(ui.grid){insert(alphabet+ui.pick,1,pos,pos);break;}
        if(!ui.edit){ui.edit=1;break;}
        if(ui.choices.count){
            const Suggestions *c=&ui.choices;
            const char *w=c->word[ui.choice];char s[14];unsigned n=0;
            if(suggest_left_gap(l->text,c->start))s[n++]=' ';
            while(*w)s[n++]=*w++;
            if((c->end==l->n&&c->start+n<TEXT_LIMIT)||suggest_right_gap(l->text,l->n,c->end))s[n++]=' ';
            /* A complete word may just advance the caret. Preserve undo. */
            unsigned end=c->end;
            if(n==end-c->start){
                ui.caret[ui.focus]=end+(l->text[end]==' ');hints();
            }else{
                if(l->text[end]==' '){s[n++]=' ';end++;}
                insert(s,n,c->start,end);
            }
        }else notice(l->n==TEXT_LIMIT?FULL:LIMIT);
        break;
    case MOVE:ui.caret[ui.focus]=limit(pos+d,0,l->n);hints();break;
    case ERASE:if(pos)insert("",0,pos-1,pos);else notice(LIMIT);break;
    case DELETE_AT:if(pos<l->n)insert("",0,pos,pos+1);else notice(LIMIT);break;
    case TYPE:{char ch=upper_ascii((char)d);for(int j=0;alphabet[j];j++)if(ch==alphabet[j]){
        if(ui.song||ui.bank){edit_selection();if(!ui.edit)break;pos=ui.caret[ui.focus];}
        ui.track=ui.steps=0;ui.edit=1;insert(&ch,1,pos,pos);break;}}break;
    case DRUM:if(!ui.song&&d>=0&&d<16){
        int id=lane_edit_ref();
        if(ui.steps){int i=ui.track-2;
            if(audio.record==i){notice(BUSY);break;}
            PatternNotes n=read_notes(i,id);
            int sel=project.patch[i].mode<SUB?project.detail[i].slice:0;
                int erase=(ui.detail&&project.patch[i].mode<SUB)||
                    (n.step[d]==ui.note+25&&(project.patch[i].mode>=SUB||n.slice[d]==sel));
            remember_pattern(ui.track,id,0);
            n.step[d]=erase?0:ui.note+25;n.slice[d]=erase?0:sel;n.enabled=1;
            write_notes(i,id,&n);}
        else {remember_pattern(1,id,0);drum_set(id,ui.lane,d,!drum_at(id,ui.lane,d));}
    }break;
    case NOTE:if(ui.track>=2)pattern_manual(ui.track-2,d);break;
    case REC:
#ifdef BOARD
        if(d==2){capture(-3);break;}
#endif
        if(d==3&&(voice_page()||(ui.track>=2&&!ui.bus&&!ui.song&&!ui.pattern&&!ui.morph)))capture_route(-1,1);
        else if(d==4&&voice_page()){
            if(audio.run||preview_line()||audio.record>=0)capture_route(-1,-1);
            else notice(EMPTY);
        }
        else capture(ui.bus==1?-2:ui.track==1&&!ui.song&&!ui.bus?DRUM_FEED:-1);
        break;
    case BAKE:if(ui.track>=2)capture(ui.track-2);else if(ui.track==1)capture(DRUM_FEED);break;
    case REDUCE:ui.reduce=!ui.reduce;break;
    }
}
/* Taper dry feeds just before a known cut. Use transport units (about
   3.6 ms at 100 BPM); the shared returns continue through the rest. */
static int closing_mask(void){
    int q=destination();if(q<0)return 0;
    LaneRow r=q>=BARS?(LaneRow){0}:play_row(q).lanes;
    int mask=r.pause&ROW_PAUSE?ROW_PAUSE-1:r.pause;
    for(int t=1;t<LANES;t++){
        if(r.offset[t]||(t>=2&&!pattern.mode[t-2]&&pattern_live.player[t-2].owned&&
                        reference(r,t)!=audio.ref[t]))mask|=1<<t;
    }
    return mask&~1; /* speech already tapers at every boundary */
}
/* One immutable pass. Audition loops intentionally use the base patterns
   and do not inherit pauses or offsets from row zero. */
static void latch_row(Audio *a){
    SongRow row=a->audition?(SongRow){.order=a->audition-1}:play_row(a->bar);
    LaneRow r=row.lanes;
    a->paused=r.pause&ROW_PAUSE?ROW_PAUSE-1:r.pause;
    a->ref[0]=row.order;
    __builtin_memcpy(a->offset,r.offset,LANES);
    a->closing=0;
    int kit=a->ref[1]=reference(r,1);
    drum_bar(kit);
    if(!kit)__builtin_memcpy(pattern_live.drums,project.drums,sizeof project.drums);
    else for(int j=0;j<3;j++)for(int s=0;s<16;s++)pattern_live.drums[j][s]=drum_at(kit,j,s);
    if((a->paused&2)||r.offset[1]){
        a->kick=a->snare=a->hat=0;
        for(int j=0;j<3;j++)pattern_live.row[PAT_KICK+j].position=-1;
#ifdef BOARD
        musical_kit(1,1,1);
#endif
    }
    if((a->paused&1)||r.offset[0])pattern_live.row[PAT_VOICE].position=-1;
    for(int i=0;i<SLOTS;i++){
        int t=i+2,id=reference(r,t);
        PatternPlayer *p=&pattern_live.player[i];
        if((a->paused&(1<<t))||r.offset[t]||(p->owned&&!p->mode&&id!=a->ref[t])){
            pattern_rest(i);
#ifdef BOARD
            musical_take(i+1);
#endif
        }
        a->ref[t]=id;
        pattern_live.notes[i]=changing_notes==1+i*VARIATIONS+id?prior_notes:read_notes(i,id);
    }
}
static void onset(void){
    Audio *a=&audio;
    if(!a->step){
        latch_row(a);
#ifdef BOARD
        if(musical_voice()){musical_take(0);a->speech.playing=0;}
#endif
        if(!a->preview){
            if(a->speech.playing)notice(LONG);
            a->id=REST;a->speech.playing=0;
        }
#ifdef RAMBLE_LINK
        session.listen=session.sync.answer_live=0;
#endif
    }
    a->blocked=a->paused;
    for(int t=0;t<LANES;t++)if(a->step<a->offset[t])a->blocked|=1<<t;
    if(!a->preview&&a->step==a->offset[0]&&!(a->paused&1)){
#ifdef BOARD
        musical_take(0);
#endif
        int id=a->ref[0];a->id=id;
#ifdef RAMBLE_LINK
        if(!duet_speaks(&session.sync,session.turn)){id=LINES;a->id=id;}
        if(id>=LINES||!log_take_answer())
#endif
        {a->current=id<LINES?prepared[id][published[id]]:(Program){0};}
        speech_start(&a->speech,&a->current.phones);a->speech.profile=a->current.line.profile;
#ifdef RAMBLE_LINK
        log_listen();
#endif
    }
    int s=a->step;
    pattern_step(s);
    if(s==15)a->closing=closing_mask();
#ifdef RAMBLE_LINK
    if(s==8&&session.sync.playing&&session.sync.locked&&session.sync.fill_at==session.sync.turn+1&&
       !(a->blocked&2)){drums.playing=1;drums.cue=0;}
#endif
    if(s>=8&&drums.cue==1&&!(a->blocked&2)){drums.playing=1;drums.cue=0;}
    int kick=drum_hit(0,s),snare=drum_hit(1,s),hat=drum_hit(2,s);
#ifdef BOARD
    musical_kit(kick,snare,hat);
#endif
    if(kick){a->kick=kick*.115f;a->phase=0;a->sweep=voices_drum[drums.live.kit].sweep;}
    if(snare){a->snare=.10f*snare;drums.ring=0;}
    if(hat)a->hat=.041f*hat;
}
#ifdef BOARD
static float keyed_speech(Audio *a){
    const uint8_t *v=a->current.line.k;
    int k[]={v[0],v[1],v[2],v[3]};float s=0,gain=musical_expression(k);
    speech_render(&a->speech,k,&s,1);return s*gain;
}
/* Two constant specializations: no MIDI branches, multiplies or clock reads
   in the ordinary sample loop. Selection happens once per morph span. */
static inline __attribute__((always_inline)) void render_span(int i,int end,int midi){
#else
static void render_span(int i,int end){
#endif
    Audio *a=&audio;
    for(;i<end;i++){
        float s=0,b=0;
        unsigned tick=project.bpm;
#ifdef RAMBLE_LINK
        Duet *link=&session.sync;
        uint32_t now=++session.frames;
        if(link->role&&duet_poll(link,now)){
            a->preview=0;a->speech.playing=0;
            session.turn=link->turn;
            launch(session.turn%project.length);pattern_start();a->run=1;a->step=a->clock=0;a->first=1;
        }
#endif
        if(a->run){
            if(a->first){a->first=0;onset();}
            if(!a->preview&&a->speech.playing&&!(a->blocked&1)){
                const Line *l=&a->current.line;
                if(a->id<LINES)l=&prepared[a->id][published[a->id]].line;
                int k[]={l->k[0],l->k[1],l->k[2],l->k[3]};
#ifdef RAMBLE_LINK
                if(link->answer_live>1){
                    int amount=limit((a->step-(int)a->offset[0])*5,0,40);
                    int bend=link->answer_live==2?amount:link->answer_live==3?-amount:(a->step&2?20:-8);
                    k[1]=limit(k[1]+bend,0,127);
                }
#endif
                if(a->record>=0&&feed==-1&&(!a->speech.elapsed||(!a->read&&!takes[spare].n)))
                    mark_phone(&takes[spare],a);
#ifdef BOARD
                if(midi&&musical_voice())s=keyed_speech(a);
                else {
#endif
                speech_render(&a->speech,k,&s,1);
                if(a->step==15 && a->clock>RATE*15-40000)s*=(RATE*15-a->clock)/40000.f;
#ifdef BOARD
                }
#endif
            }
            if(!(a->blocked&2))b=percussion(a);
#ifdef BOARD
            if(midi)tick=musical_tick(tick);
#endif
#ifdef RAMBLE_LINK
            if(link->playing)tick=duet_clock(link,now);
#endif
            a->clock+=tick;
            a->frames++;
            if(a->clock>=RATE*15){a->clock-=RATE*15;a->first=1;
                if(++a->step==16)a->step=0;}
        }
#ifdef BOARD
        else if(midi){
            if(musical_voice()&&a->speech.playing)s=keyed_speech(a);
            if(musical_drums())b=percussion(a);
        }
#endif
        float source=s;
#ifdef BOARD
        if(!midi||!musical_voice())s=pattern_voice(s);
#else
        s=pattern_voice(s);
#endif
        float channels[5]={s*1.65f,b,0,0,0};
        for(int k=0;k<SLOTS;k++){
            float v=pattern_sample(k,tick);
#ifdef BOARD
            if(midi)v*=musical_gain(k);
#endif
            channels[k+2]=v;if(feed==k)source=v/(1+(v<0?-v:v));
        }
        if(a->closing&&a->run&&(a->clock>RATE*15-16000||!a->step)){
            float gain=a->step?(RATE*15-a->clock)*(1.f/16000):0;
            for(int t=1;t<LANES;t++)if(a->closing&(1<<t))channels[t]*=gain;
        }
        float mix[2],direct=0;mix_sample(channels,mix,&direct);
        if(a->preview){
            const uint8_t *v=a->record>=0&&print_samples?a->current.line.k:prepared[a->id][published[a->id]].line.k;
            int k[]={v[0],v[1],v[2],v[3]};
            if(a->record>=0&&feed==-1&&(!a->speech.elapsed||(!a->read&&!takes[spare].n)))mark_phone(&takes[spare],a);
            speech_render(&a->speech,k,&s,1);
            /* A dry monitor, independent of saved mute, solo, gate and sends. */
            direct=strip_pcm[0]=s*1.65f;mix[0]+=direct;mix[1]+=direct;
            if(feed==-1)source=s;
            if(!a->speech.playing){
                a->preview=0;a->id=REST;
                if(a->record>=0&&feed==-1)finish();
            }
        }else if(browser.playing){
            float cue=source_tick();source_mix(cue,mix);
            if(feed==SOURCE_FEED)source=cue;
        }
        if(feed==DRUM_FEED)source=channels[1];
        if(a->record>=0&&feed==GROUP_FEED){
            float v=0;
            for(int j=0;j<LANES;j++)if(a->source_mask&(1<<j))v+=strip_pcm[j];
            source=v/(1+(v<0?-v:v));
        }
#ifdef RAMBLE_LINK
        if(session.listen&&s!=0&&direct!=0)log_audible();
#endif
        if(feed==-2){float v=(mix[0]+mix[1])*.5f-(ui.include?0:direct);source=v/(1+(v<0?-v:v));}
        if(a->record>=0&&feed==SOURCE_FEED&&!browser.playing)finish();
        if(a->record>=0 && (a->run||a->preview||feed!=-1)){
#ifdef BOARD
            if(feed==-3&&record_usb)source=(record_usb[2*i]+record_usb[2*i+1])*(1.f/16777216);
#endif
            Take *t=&takes[spare];
            if(t->stride)print_sum+=source;
            if(++a->read>=take_stride(t)){
                if(t->stride){source=print_sum/t->stride;print_sum=0;}
                a->read=0;
                unsigned j=t->n;
                source=source>1?1:source< -1?-1:source;
                trace_sample(strip_pcm,source);
                float amp=source<0?-source:source;
                if(!j&&feed==-1)t->origin=a->current.line;
                if(amp>a->level)a->level=amp;
                unsigned capacity=t->stride?2*CAP:CAP;
                unsigned x=j*220/capacity;if(amp*32767>t->wave[x])t->wave[x]=amp*32767;
                int sample=(int)(source*32767);
                if(t->stride){((uint8_t*)t->pcm)[j]=compact_sample(sample);sample=take_pcm(t,j);}
                else t->pcm[j]=sample;
                if(print_samples)x=j*220/(unsigned)print_samples;
                if(x>219)x=219;
                if(sample>record_edges[x][0])record_edges[x][0]=sample;
                if(sample<record_edges[x][1])record_edges[x][1]=sample;
                int peak=sample<0?-sample:sample;if(peak>t->peak)t->peak=peak;
                if(++t->n==capacity)finish();
            }
        }else if(!(++a->display_phase&3)){
            int bus=ui.bus;
            trace_sample(strip_pcm,bus==3?return_pcm[0]:bus==4?return_pcm[1]:0);
        }
        a->energy+=.002f*((s<0?-s:s)-a->energy);a->drum+=.002f*((b<0?-b:b)-a->drum);
        float y=mix[0]+a->tail,z=mix[1]+a->tail;a->tail*=.98f;
        a->last=s*1.65f+b;samples[i]=y/(1+(y<0?-y:y));second[i]=z/(1+(z<0?-z:z));
        if(a->run&&a->first&&!a->step){
            advance_bar();
#ifdef RAMBLE_LINK
            session.turn++;duet_bar(link);
#endif
        }
    }
}
#ifdef BOARD
static __attribute__((noinline)) void render_musical(int i,int end){render_span(i,end,1);}
#endif
float *render(int n){
    if(n<1||n>FRAMES)return samples;
    commit_move();
    preview_block();
#ifdef BOARD
    int wireless=0;
#ifdef RAMBLE_LINK
    wireless=session.sync.armed||session.sync.playing||session.sync.role;
#endif
    int id=ui.focus;
    musical_block(wireless,&prepared[id][published[id]]);
    int midi=musical_active();
#endif
    for(int i=0;i<n;){
        int end=i+morph_span(n-i);
        mix_prepare();
#ifdef BOARD
        if(midi)render_musical(i,end);else render_span(i,end,0);
#else
        render_span(i,end);
#endif
        i=end;
    }
    scope_push(samples,second,(unsigned)n);
    voice_scope_push(&audio.speech);
    return samples;
}

/* V6 extends the byte-only V5 prefix and capacity descriptor. Cut offsets
   follow the same little-endian 16-bit convention as the PCM payload. */
static const uint8_t dimensions[]={LINES,BARS,SECTIONS,MAX_REPEATS,TEXT_LIMIT,SLOTS,CAP&255,CAP>>8,SLICES,LABEL_BYTES};
/* V9 follows the V8 route table with rows, variation banks and one
   stretch quality byte per track (AUTO, ECO, HIGH). Keep
   writing the oldest compatible V6/V7/V8 prefix for untouched projects. */
enum { PROJECT_CAP=134800, V5_PREFIX=827+8, V6_PREFIX=sizeof(Project)+sizeof dimensions,
       V7_PREFIX=V6_PREFIX+sizeof(Pattern), V8_PREFIX=V7_PREFIX+sizeof(Morph),
       V9_PREFIX=V8_PREFIX+sizeof(Lanes)+sizeof stretch_quality,V12_PREFIX=V9_PREFIX+9 };
_Static_assert(sizeof(Project)==903 && sizeof(Line)==71 && sizeof(Cuts)==184 &&
               __builtin_offsetof(Project,section)==794 && __builtin_offsetof(Project,detail)==827,"wire format drift");
_Static_assert(sizeof(LaneRow)==7&&sizeof(Lanes)==445,"V9 lane layout");
_Static_assert(8+V9_PREFIX+SLOTS*(2+sizeof(Line)+sizeof(Cuts))<=2560,"journal metadata budget");
_Static_assert(8+V12_PREFIX+SLOTS*(2+sizeof(Line)+sizeof(Cuts)+2*CAP)<=PROJECT_CAP,"full project exceeds journal");
_Static_assert((sizeof(Take)-44616)*(SLOTS+1)<1024,"take pool growth");
#ifdef BOARD
#define SAVE_MAX 4096
#else
#define SAVE_MAX PROJECT_CAP
#endif
static uint8_t bytes[SAVE_MAX];
uint8_t *storage(void){return bytes;}
static unsigned update_crc(unsigned c,const uint8_t *bytes,int n){
    for(int i=0;i<n;i++){
        c^=bytes[i];for(int j=0;j<8;j++)c=(c>>1)^((0u-(c&1))&0xedb88320u);
    }
    return c;
}
static int good(Line *l,int version){
    int profiles=version>=14?SPEECH_PROFILES:version>=13?ROWAN:GRAVEL;
    /* A short-lived V14 prototype packed delivery in the upper nibble.
       Discard it on import, but never accept a malformed classic ID. */
    if(version==14&&(l->profile&15)>=ROWAN)l->profile&=15;
    if(l->n>TEXT_LIMIT||l->text[l->n]||l->profile>=profiles)return 0;
    for(int i=0;i<4;i++)if(l->k[i]>127)return 0;
    for(int i=0;i<l->n;i++){
        l->text[i]=upper_ascii(l->text[i]);
        int j=0;while(alphabet[j]&&alphabet[j]!=l->text[i])j++;
        if(!alphabet[j])return 0;
    }
    for(int i=l->n+1;i<=TEXT_LIMIT;i++)l->text[i]=0;
    return 1;
}
static int send_block(Sink sink,const void *ptr,unsigned len,unsigned *sum){
    *sum=update_crc(*sum,ptr,len);return sink(ptr,len);
}
/* V10 reclaims the original unpacked drum grid. Keep the same prefix
   length, three full takes and all existing V1..V9 readers. */
/* V11 stores one high voice bit per synth in the spare high bits of the
   corresponding drum kit byte. The banks are independent in working RAM. */
typedef struct { uint8_t hits[3][4];Beat drum[VARIATIONS];uint8_t tone[SLOTS][VARIATIONS][2]; } PackedKit;
_Static_assert(sizeof(PackedKit)==sizeof project.drums,"V10 kit layout");
static int send_project(Sink sink,int bank,unsigned *sum){
    if(!bank)return send_block(sink,&project,sizeof project,sum);
    PackedKit packed={0};__builtin_memcpy(packed.drum,library.drum,sizeof packed.drum);
    for(int id=0;id<VARIATIONS;id++)for(int i=0;i<SLOTS;i++){
        Sound v=library.synth[i][id];packed.drum[id].kit|=v.bank<<(4+i);
        packed.tone[i][id][0]=v.sound;packed.tone[i][id][1]=v.phrase;
    }
    for(int j=0;j<3;j++)for(int s=0;s<16;s++)packed.hits[j][s/4]|=project.drums[j][s]<<(2*(s%4));
    unsigned at=__builtin_offsetof(Project,drums),tail=at+sizeof packed;
    return send_block(sink,&project,at,sum)&&send_block(sink,&packed,sizeof packed,sum)&&
           send_block(sink,(const uint8_t *)&project+tail,sizeof project-tail,sum);
}
int stream_project(Sink sink){
    if(audio.record>=0){notice(BUSY);return 0;}
    uint8_t prefs[9];source_pack(prefs);
    /* V13 and V14 keep the V12 byte layout. Only require a newer reader
       if a phrase or a saved take actually uses one of its voices. */
    int highest=0,compact=0;
    for(int i=0;i<LINES;i++)if(project.bank[i].profile>highest)highest=project.bank[i].profile;
    for(int i=0;i<SLOTS;i++){
        Take *t=&takes[slots[i]];if(t->n&&t->origin.profile>highest)highest=t->origin.profile;
        if(t->n&&(t->stride||atmosphere(i)))compact=1;
    }
    int saved=compact||highest>=GRAVEL||nonzero(prefs,sizeof prefs);
    int bank=saved||nonzero(&library,sizeof library);
    int arranged=bank||nonzero(&lanes,sizeof lanes)||nonzero(stretch_quality,sizeof stretch_quality);
    int routes=arranged||morph_custom(),custom=routes||pattern_custom();
    int extra=0;for(int i=0;i<SLOTS;i++)for(int id=0;id<VARIATIONS;id++)extra|=library.synth[i][id].bank;
    const uint8_t magic[]={'R','M','B',compact?15:highest>=ROWAN?14:highest>=GRAVEL?13:saved?12:extra?11:bank?10:arranged?9:routes?8:custom?7:6};unsigned sum=~0u;
    if(!sink||!send_block(sink,magic,4,&sum)||!send_project(sink,bank,&sum)||
       !send_block(sink,dimensions,sizeof dimensions,&sum)||
       (custom&&!send_block(sink,&pattern,sizeof pattern,&sum))||
       (routes&&!send_block(sink,&morph,sizeof morph,&sum))||
       (arranged&&(!send_block(sink,&lanes,sizeof lanes,&sum)||
                   !send_block(sink,stretch_quality,sizeof stretch_quality,&sum)))||
       (saved&&!send_block(sink,prefs,sizeof prefs,&sum)))return 0;
    for(int i=0;i<SLOTS;i++){
        Take *t=&takes[slots[i]];unsigned n=t->n;
        uint8_t size[2]={n,n>>8};
        if(take_bytes(t)>sizeof t->pcm||!send_block(sink,size,2,&sum))return 0;
        /* V15 stores the decimation in the seven spare flag bits. The
           journal's maximum footprint and number of spans stay fixed. */
        Cuts c=t->cuts;c.truncated|=t->stride<<1;
        Line origin=t->origin;
        if(project.patch[i].mode==GRAIN)origin.profile|=atmosphere(i)<<4;
        if(n&&(!send_block(sink,&origin,71,&sum)||!send_block(sink,&c,sizeof c,&sum)||
               !send_block(sink,t->pcm,take_bytes(t),&sum)))return 0;
    }
    sum=~sum;uint8_t check[4]={sum,sum>>8,sum>>16,sum>>24};return sink(check,4);
}
static unsigned cursor;
static int buffer_sink(const uint8_t *data,unsigned len){
    if(len>SAVE_MAX-cursor){notice(FULL);return 0;}
    __builtin_memcpy(bytes+cursor,data,len);cursor+=len;return 1;
}
int pack(void){cursor=0;return stream_project(buffer_sink)?(int)cursor:0;}
int unpack(int size){return size<=SAVE_MAX&&read_project(bytes,size,1);}
static int valid_pick(const Cuts *c,int s){
    if(s<=c->count)return 1;
    int j=s-SLICES-1;
    return j>=0&&j<c->count&&c->word[j]!=UNNAMED&&(!j||c->word[j]!=c->word[j-1]);
}
static int valid_cuts(const Cuts *c,int n,const Detail *d){
    if(c->count>SLICES||c->at[c->count]>n||c->truncated>1||c->labels[LABEL_BYTES-1])return 0;
    for(int j=0;j<LABEL_BYTES;j++){
        char ch=c->labels[j];
        if(ch&&!letter(ch)&&ch!='\''&&(ch<'0'||ch>'9'))return 0;
    }
    for(int j=0;j<c->count;j++){
        int k=c->word[j];
        if(c->at[j]+3>c->at[j+1])return 0;
        if(k!=UNNAMED&&(k>=LABEL_BYTES||!c->labels[k]||(k&&c->labels[k-1])))return 0;
    }
    if(!valid_pick(c,d->slice))return 0;
    for(int j=0;j<16;j++)if(!valid_pick(c,d->step[j]))return 0;
    return 1;
}
static int valid_lanes(const Lanes *v){
    for(int j=0;j<BARS;j++){
        if(v->row[j].pause>=2*ROW_PAUSE)return 0;
        for(int t=0;t<LANES;t++)if(v->row[j].offset[t]>=PAT_STEPS)return 0;
    }
    for(int id=0;id<VARIATIONS-1;id++)for(int d=0;d<3;d++)for(int j=0;j<4;j++){
        unsigned b=v->kit[id][d][j];if(b&(b>>1)&0x55)return 0;
    }
    return 1;
}
static int valid_notes(const Lanes *v,int i,const Cuts *c){
    for(int id=0;id<VARIATIONS-1;id++){
        const PatternNotes *p=&v->notes[i][id];if(p->enabled>1)return 0;
        for(int s=0;s<PAT_STEPS;s++)if(p->step[s]>PAT_KEYS||!valid_pick(c,p->slice[s]))return 0;
    }
    return 1;
}
int read_project(const uint8_t *bytes,int size,int apply){
    if(apply&&(audio.run||audio.record>=0||sounding())){notice(BUSY);return 0;}
    if(!bytes||size<648||size>PROJECT_CAP||bytes[0]!='R'||bytes[1]!='M'||bytes[2]!='B'||bytes[3]<1||bytes[3]>15)return 0;
    int end=size-4;unsigned sum=~update_crc(~0u,bytes,end);
    for(int j=0;j<4;j++)if(bytes[end+j]!=(uint8_t)(sum>>(j*8)))return 0;
    static const int prefixes[]={0,634,676,739,794,V5_PREFIX,V6_PREFIX,V7_PREFIX,V8_PREFIX,V9_PREFIX,V9_PREFIX,V9_PREFIX,V12_PREFIX,V12_PREFIX,V12_PREFIX,V12_PREFIX};
    int version=bytes[3],prefix=prefixes[version];if(size<prefix+14)return 0;
    Browser restored=factory_browser;
    if(version>=12&&!source_unpack(&restored,bytes+4+V9_PREFIX))return 0;
    int descriptor=version>=6?sizeof dimensions:version==5?8:0;
    int base=version>=7?V6_PREFIX:prefix;
    for(int j=0;j<descriptor;j++){
        if(bytes[4+base-descriptor+j]!=dimensions[j])return 0;
    }
    Pattern extension;
    if(version>=7){
        __builtin_memcpy(&extension,bytes+4+base,sizeof extension);
        if(!pattern_valid(&extension))return 0;
    }else pattern_default(&extension);
    Morph routes;
    if(version>=8){
        __builtin_memcpy(&routes,bytes+4+V7_PREFIX,sizeof routes);
        if(!morph_valid(&routes))return 0;
    }
    Lanes arrangement={0};uint8_t quality[SLOTS]={0};
    if(version>=9){
        __builtin_memcpy(&arrangement,bytes+4+V8_PREFIX,sizeof arrangement);
        if(!valid_lanes(&arrangement))return 0;
        __builtin_memcpy(quality,bytes+4+V8_PREFIX+sizeof arrangement,sizeof quality);
        for(int i=0;i<SLOTS;i++)if(quality[i]>2)return 0;
    }
    Project q={0};mix_default(&q.mix);arrangement_defaults(&q);
    for(int i=0;i<SLOTS;i++){
        q.patch[i]=(Patch){.trim={0,127,0,85},.grain={44,85,24,16},.pitch=24,.cents_lo=88,.cents_hi=2};
        q.part[i]=(Part){.macro={53,72,42,80}};
        q.detail[i]=defaults;
    }
    __builtin_memcpy(&q,bytes+4,base-descriptor);
    Library sounds={0};
    if(version>=10){
        PackedKit packed;__builtin_memcpy(&packed,q.drums,sizeof packed);
        for(int j=0;j<3;j++)for(int s=0;s<16;s++)q.drums[j][s]=(packed.hits[j][s/4]>>(2*(s%4)))&3;
        for(int id=0;id<VARIATIONS;id++){
            Beat b=packed.drum[id];if(b.kit>=(version>=11?128:16))return 0;
            for(int i=0;i<SLOTS;i++){
                Sound v={packed.tone[i][id][0],packed.tone[i][id][1],(b.kit>>(4+i))&1};
                if(((v.sound>>4)&3)>LOOP_MODE||(v.phrase&63)>PART_LINES)return 0;
                sounds.synth[i][id]=v;
            }
            b.kit&=15;if(b.style>STYLES||b.part>=PARTS||b.kit>=KITS)return 0;
            sounds.drum[id]=b;
        }
    }
    if(!mix_valid(&q.mix)||q.quality>GRAIN_44)return 0;
    for(int i=0;i<SLOTS;i++){
        Patch *p=&q.patch[i];
        const Detail *d=&q.detail[i];
        if(d->fade>140||d->autoplay>1||d->auto_gain>1||d->scan>200||d->mix>100||d->interval>200||
           d->fine[0]>174||d->fine[1]>174)return 0;
        if(q.part[i].enabled>1)return 0;
        for(int j=0;j<16;j++)if(q.part[i].step[j]>49)return 0;
        for(int j=0;j<4;j++)if(q.part[i].macro[j]>127)return 0;
        if(p->mode>=ENGINES||p->trim[0]+4>p->trim[1]||p->trim[1]>127||p->trim[2]>3||p->trim[3]>127||
           p->grain[0]>100||p->grain[1]<12||p->grain[1]>200||!p->grain[2]||p->grain[2]>64||
           p->grain[3]>100||p->freeze>1||p->ratio>2||p->pitch>48||p->cents_lo+256*p->cents_hi>1200)return 0;
    }
    if(q.length<1||q.length>BARS||q.bpm<50||q.bpm>180||q.loop>1)return 0;
    for(int i=0;i<LINES;i++)if(!good(&q.bank[i],version))return 0;
    for(int i=0;i<BARS;i++)if(q.order[i]>REST||q.section[i]>=SECTIONS||
                            !q.repeats[i]||q.repeats[i]>MAX_REPEATS)return 0;
    for(int i=0;i<3;i++)for(int j=0;j<16;j++)if(q.drums[i][j]>2)return 0;
    uint8_t styles_saved[SLOTS]={0};
    for(int pass=0;pass<2;pass++){
        int p=4+prefix;
        for(int i=0;i<SLOTS;i++){
            if(p+2>end)return 0;
            int n=bytes[p]+256*bytes[p+1];p+=2;
            Cuts c={0};
            if(pass){takes[i].n=n;takes[i].peak=0;}
            if(!n){if(!valid_cuts(&c,0,&q.detail[i])||!valid_notes(&arrangement,i,&c))return 0;continue;}
            int extra=version>=6?sizeof(Cuts):0;
            if(n>2*CAP||p+71+extra+n>end)return 0;
            Line l;__builtin_memcpy(&l,bytes+p,71);p+=71;
            if(version==15){
                styles_saved[i]=l.profile>>4;l.profile&=15;
                if(styles_saved[i]>3||(styles_saved[i]&&q.patch[i].mode!=GRAIN))return 0;
            }
            if(!good(&l,version))return 0;
            if(extra){__builtin_memcpy(&c,bytes+p,extra);p+=extra;}
            else divisions(&c,n);
            int stride=version==15?c.truncated>>1:0;
            if(stride){if(stride<4)return 0;c.truncated&=1;}
            int len=stride?n:2*n;if(len>2*CAP||p+len>end)return 0;
            if(!valid_cuts(&c,n,&q.detail[i])||!valid_notes(&arrangement,i,&c))return 0;
            if(pass){Take *t=&takes[i];t->origin=l;t->cuts=c;t->stride=stride;
                __builtin_memcpy(t->pcm,bytes+p,len);
                for(int j=0;j<220;j++)t->wave[j]=0;
                for(int j=0;j<n;j++){
                    int v=take_pcm(t,j);
                    int x=j*220/(stride?2*CAP:CAP);if(v<0)v=-v;if(v>t->wave[x])t->wave[x]=v;
                    if(v>t->peak)t->peak=v;
                }}
            p+=len;
        }
        if(p!=end)return 0;
        if(!apply)return 1;
    }
    __builtin_memcpy(stretch_quality,quality,sizeof quality);
    browser=restored;project=q;pattern=extension;lanes=arrangement;library=sounds;reset(version>=8?&routes:0);
    for(int i=0;i<SLOTS;i++)if(styles_saved[i]){
        /* Reopen silently. DRY after recall returns to a neutral clip of
           this same recording; the take and cut positions are intact. */
        bed[i].style=styles_saved[i];bed[i].patch=q.patch[i];bed[i].patch.mode=CLIP;
        bed[i].patch.freeze=0;bed[i].patch.pitch=24;bed[i].mix=100;bed[i].scan=100;bed[i].fade=defaults.fade;
    }
    notice(LOADED);return 1;
}
