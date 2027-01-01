#include "core.h"
#include "scope.h"
#ifdef BOARD
#include "musical.h"
#endif
#ifdef RAMBLE_LINK
#include "duet.h"
#endif
typedef struct {uint16_t offset,advance;} Letter;
#include "type.h"

/* A single native RGB565 compositor. The LCD borrows one third at a time. */
#ifdef BOARD
enum { H=80 };
#else
enum { H=240 };
#endif
/* Quiet type and controls share a cool neutral ramp. Keep saturated blue
   in the signal, cyan on the current focus and live gestures. */
enum { BLACK=0, PAPER=0xefbf, ASH=0xadfa, DIM=0x8496, LINE=0x2968, SHADE=0x10e5,
       FIRE=0x577f, ALERT=0xfb28, ICE=0xb7bf, GLASS=0x34df, STEEL=0x2356,
       SMALL=0, BODY=1, TITLE=2 };
/* A single 224 px safe area. The four physical knobs share one baseline;
   auxiliary actions live above the rail, presses below it. */
enum { INSET=8, RIGHT=232, GAP=4, CELL=(RIGHT-INSET+GAP)/4, AUX=149, RAIL_Y=169,
       ACTION_RULE=213, KEY_H=16, ACTION_Y=ACTION_RULE+6+2,
       PAIR_W=(RIGHT-INSET-GAP)/2, ACTION_W=(RIGHT-INSET-2*GAP)/3 };
static const scope_view *scope;
static unsigned vowel;
static const TraceView *traces;
static POOL uint16_t pixels[H*240];
static int top,now;
static unsigned last;
static const char *names[]={"VOICE","DRUMS","A","B","C"};
static const char *engines[]={"CLIP","GRAIN","STRETCH","SUB","CHIME"};
static int low(int a,int b){return a<b?a:b;}
static int high(int a,int b){return a>b?a:b;}
static int bound(int n,int a,int b){return low(b,high(a,n));}
static int mag(int v){return v<0?-v:v;}
static int sinq(int x){return sine[x&511];}
static int color(unsigned a,unsigned b,int k){
    unsigned x=((a&0xf81f)*(16-k)+(b&0xf81f)*k)>>4;
    unsigned y=((a&0x7e0)*(16-k)+(b&0x7e0)*k)>>4;
    return (x&0xf81f)|(y&0x7e0);
}
static void dot(int x,int y,int c){if((unsigned)x<240&&(unsigned)(y-top)<H)pixels[(y-top)*240+x]=c;}
static void box(int x,int y,int w,int h,int c){
    int right=low(x+w,240);x=high(x,0);
    for(int r=high(top,y);r<low(y+h,top+H);r++)for(int j=x;j<right;j++)pixels[(r-top)*240+j]=c;
}
static void edge(int x,int y,int w,int h,int c){box(x,y,w,1,c);box(x,y+h-1,w,1,c);box(x,y,1,h,c);box(x+w-1,y,1,h,c);}
static unsigned dust(unsigned x){x^=x>>13;x*=0x85ebca6bu;x^=x>>16;return x;}
#include "decay.h"
static void rule(int y){box(INSET,y,RIGHT-INSET,1,LINE);}
static int idx(char ch){return ch>=32&&ch<96?ch-32:31;}
static const Letter *font(int s){return s==TITLE?type2:s==BODY?type1:type0;}
static int width(const char *s,int size){int w=0;while(*s)w+=font(size)[idx(*s++)].advance;return w;}
static int glyph(int x,int y,int size,char ch,int c){
    Letter l=font(size)[idx(ch)];int w=l.advance,h=size==TITLE?21:size==BODY?15:12;
    if(y>=top+H||y+h<=top||ch==' ')return w;
    const uint8_t *g=(size==TITLE?ink2:size==BODY?ink1:ink0)+l.offset;
    for(int r=high(0,top-y);r<low(h,top+H-y);r++)for(int j=0;j<w;j++){
        int k=g[r*w+j];if(!k||(unsigned)(x+j)>=240)continue;
        uint16_t *p=&pixels[(r+y-top)*240+x+j];*p=color(*p,c,k+1);
    }
    return w;
}
static int label(int x,int y,int size,const char *s,int c,int right){
    while(*s&&x+font(size)[idx(*s)].advance<=right){x+=glyph(x,y,size,*s++,c);}return x;
}
static int txt(int x,int y,const char *s,int c){return label(x,y,0,s,c,237);}
static void mid(int x,int y,int size,const char *s,int c){label(x-width(s,size)/2,y,size,s,c,240);}
static void end(int x,int y,const char *s,int c){
    if(ui.power&&y<=11&&x>=228)x-=24;
    txt(x-width(s,0),y,s,c);
}
static void battery(void){
    int n=ui.power-1;if(n<0||top)return;
    if(n==4){txt(215,6,"USB",FIRE);return;}
    int c=n?ASH:ALERT;edge(215,8,17,9,c);box(232,10,2,5,c);
    for(int j=0;j<n&&j<3;j++)box(217+j*5,10,3,5,FIRE);
    if(!n)box(217,10,1,5,ALERT);
}
static const char *number(int value,int digits,const char *unit){
    static char strings[16][32];static unsigned cursor;
    char *s=strings[cursor++&15]+12,*u=s;int n=mag(value);
    while(*unit&&u<s+19)*u++=*unit++;*u=0;
    do{*--s='0'+n%10;n/=10;digits--;}while(n||digits>0);
    if(value<0)*--s='-';return s;
}
static const char *num(int n){return number(n,1,"");}
static const char *id(int i){return i==REST?"REST":i<0?"END":number(i+1,2,"");}
/* Inverse video is a latched selection. Open brackets are momentary
   commands; a short inward sweep confirms a press without moving labels. */
static void cap(int x,int y,int w,int h,int fill,int pushed){
    int c=fill?fill:GLASS;
    if(fill){box(x,y+1,w,h-2,fill);box(x+1,y,w-2,h,fill);}
    else for(int j=0;j<2;j++){
        int at=x+(w-1)*j;
        box(at,y+1,1,h-2,c);box(at-j*3,y,4,1,c);box(at-j*3,y+h-1,4,1,c);
    }
    if(pushed){int len=low(w,(230-ui.flash)*w/100);box(x,y+h-1,len,1,PAPER);}
}
static int matches(const char *a,const char *b){
    while(*a&&*a==*b){a++;b++;}return *a==*b;
}
static int reaction(const char *k){
    if(ui.flash<102||ui.reduce)return 0;
    int cmd=matches(k,"PLAY")?PLAY:matches(k,"REC")?REC:matches(k,"EDIT")?EDIT:
            matches(k,"ENV")?(ui.changed==NEW_LINE?NEW_LINE:COPY):matches(k,"SEQ")?(ui.edit?LINE_BEAT:SONG):matches(k,"SEL")?ACCEPT:
            matches(k,"HOME")?HOME:matches(k,"LFO")?GRID:matches(k,"ARP")?(ui.edit?ADD_BAR:PHRASES):
            matches(k,"OCT-")?(ui.edit?ERASE:DETAIL):0;
    return cmd&&ui.changed==cmd;
}
static void tag(int x,int y,const char *s,int c){
    int w=width(s,0)+12;cap(x,y,w,17,c==PAPER?FIRE:c,0);txt(x+6,y+2,s,BLACK);
    contact(RAIL,phosphor.page,x,y,w,16);
}
static int encoder(const char *k){
    return matches(k,"SELECT")?SELECT:matches(k,"PRESET")||matches(k,"PRESETS")?(ui.edit?MOVE:TRACK):matches(k,"ALGO")?VOICE:
            matches(k,"K1")?KNOB:matches(k,"K2")?KNOB+1:matches(k,"K3")?KNOB+2:matches(k,"K4")?KNOB+3:0;
}
enum { KEY_PAD=3, KEY_SPACE=4*KEY_PAD+1 };
static int key_width(const char *k,const char *what){return width(k,SMALL)+width(what,SMALL)+KEY_SPACE;}
#ifdef CHECK_LAYOUT
void check_key(int x,int y,int w,const char *k,const char *what);
#endif
/* Inline hints, fixed action slots and map rows use the same two centered
   text cells. A closed hollow keycap means turn; a solid one means press. */
static void control(int x,int y,int w,int split,const char *k,const char *what){
    int cmd=encoder(k),hot=cmd?(ui.flash&&ui.changed==cmd):reaction(k);
    int ink=hot?FIRE:cmd?GLASS:ASH,top_y=y-(KEY_H-12)/2;
#ifdef CHECK_LAYOUT
    check_key(x,y,w,k,what);
#endif
    if(cmd)edge(x,top_y,split,KEY_H,ink);
    else {
        box(x,top_y,split,KEY_H,ink);
        edge(x+split-1,top_y,w-split+1,KEY_H,ink);
    }
    if(hot)contact(TRIGGER,ui.changed,x,top_y,cmd?split:w,KEY_H);
    mid(x+split/2,y,SMALL,k,cmd?(hot?FIRE:PAPER):BLACK);
    mid(x+split+(w-split-1)/2,y,SMALL,what,hot?FIRE:PAPER);
}
static void key(int x,int y,const char *k,const char *what){
    control(x,y,key_width(k,what),width(k,SMALL)+2*KEY_PAD,k,what);
}
static void right_key(int y,const char *k,const char *what){key(RIGHT-key_width(k,what),y,k,what);}
static void cell_at(int x,int y,int w,const char *k,const char *what){
    int split=bound(w*2/5,width(k,SMALL)+2*KEY_PAD,w-width(what,SMALL)-2*KEY_PAD-1);
    control(x,y,w,split,k,what);
}
static void pair_at(int y,const char *a,const char *b,const char *c,const char *d){
    cell_at(INSET,y,PAIR_W,a,b);cell_at(RIGHT-PAIR_W,y,PAIR_W,c,d);
}
/* Reserve space for the longest state on each page. Adjacent rows share
   column edges and every row reaches the same two LCD margins. */
static void trio(int y,int left,int right,const char *a,const char *b,const char *c,const char *d,const char *e,const char *f){
    cell_at(INSET,y,left,a,b);
    cell_at(INSET+left+GAP,y,RIGHT-INSET-left-right-2*GAP,c,d);
    cell_at(RIGHT-right,y,right,e,f);
}
static void footer(const char *a,const char *b,const char *c,const char *d){
    pair_at(ACTION_Y,a,b,c,d);
}
static void three_keys(const char *a,const char *b,const char *c,const char *d,const char *e,const char *f){
    trio(ACTION_Y,ACTION_W,ACTION_W,a,b,c,d,e,f);
}
#ifdef RAMBLE_LINK
static void one_key(const char *k,const char *what){
    cell_at(120-PAIR_W/2,ACTION_Y,PAIR_W,k,what);
}
#endif
static int step(void){return audio.step*14+(int)(audio.clock*14/(RATE*15));}
static void head(const char *title,const char *status){
    tag(INSET,5,title,PAPER);if(status)end(RIGHT,7,status,ASH);
    if(audio.run)box(INSET,27,step(),1,FIRE);
}
static void tracks(void){
    static const int full[]={8,62,116,156,196,236},compact[]={8,57,106,142,178,214};
    const int *x=ui.power?compact:full;
    for(int i=0;i<5;i++){
        int w=x[i+1]-x[i]-4,hot=ui.track==i;
        int push=hot&&ui.flash>130&&ui.changed==TRACK&&!ui.reduce;
        if(hot){cap(x[i],5,w,17,FIRE,push);contact(RAIL,i,x[i],5,w,17);}
        mid(x[i]+w/2,7,0,names[i],hot?BLACK:ASH);
        int level=low(w,(int)(meters[i]*w*5));
        if(level)box(x[i]+(w-level)/2,24,level,1,FIRE);
    }
}
static void workspace(const char *title,const char *detail){
    tag(8,5,title,FIRE);
    int x=24+width(title,SMALL);
    if(detail)txt(x,7,detail,ASH);
    int right=ui.power?208:RIGHT;
    key(right-key_width("PRESETS","TRACK"),7,"PRESETS","TRACK");
}
static void knob(int j,const char *name,const char *value,int pos,int max){
    int y=RAIL_Y,x=INSET+CELL*j,hot=ui.changed==KNOB+j&&ui.flash;
    if(!j)rule(y);
    char code[]={'K','1'+j,0};
    int w=CELL-GAP,center=x+w/2,tag_w=width(code,SMALL)+(width(name,SMALL)>30?2:4);
    int left=x+(w-width(name,SMALL)-tag_w)/2,caption=y+7;
    edge(x,y+4,w,36,hot?FIRE:LINE);
    txt(left,caption,code,hot?FIRE:ASH);txt(left+tag_w,caption,name,hot?FIRE:PAPER);
    int size=width(value,BODY)>48?SMALL:BODY;
    mid(center,y+23+(size==SMALL?2:0),size,value,hot?FIRE:PAPER);
    if(hot&&max){
        int span=w-2*KEY_PAD,n=bound(pos,0,max)*(span-2)/max;
        box(x+KEY_PAD,y,span,1,STEEL);box(x+KEY_PAD,y,n+2,1,FIRE);
        contact(VALUE,j,x+KEY_PAD+n,y,2,1);
    }
}
static void dial(int j,const char *s,int v,int max,const char *unit){knob(j,s,number(v,1,unit),v,max);}
static void ticks(int y){
    if(audio.run)box(8+step(),y,6,2,FIRE);
}
#include "projection.h"
static void sentence(const Line *l,int y,int caret,int active,int rows){
    int size=width(l->text,2)<=216&&caret<0?TITLE:BODY;
    int start=active?(int)audio.speech.character:-1,stop=start;
    if(start>=0&&start<l->n&&word_char(l->text[start])){
        while(start&&word_char(l->text[start-1]))start--;
        while(stop<l->n&&word_char(l->text[stop]))stop++;
    }
    int point=caret>=0?caret:active?(int)audio.speech.character:0,first=0;
    int lines[5]={0},row=0,len=0;
    for(int j=0;j<l->n;j++){
        int w=font(size)[idx(l->text[j])].advance;
        if(len+w>216){if(row<4)lines[++row]=j;len=0;}
        len+=w;
    }
    for(int j=rows;j<=row;j++)if(point>=lines[j])first=lines[j-rows+1];
    int x=8,base=y;
    if(!l->n&&caret>=0)label(x+5,y,BODY,"TYPE A LINE",DIM,RIGHT);
    if(first)box(2,y+2,2,6,ASH);
    for(int j=first;j<=l->n;j++){
        if(j<l->n&&x+font(size)[idx(l->text[j])].advance>224){x=8;base+=18;}
        if(base>=y+18*rows){box(235,base-8,2,6,ASH);break;}
        if(j==caret){box(x-1,base+15,7,2,FIRE);box(x-1,base+1,1,14,FIRE);contact(CURSOR,j,x-1,base,7,16);}
        if(j<l->n){int hot=active&&j>=start&&j<stop;
            int w=glyph(x,base,size,l->text[j],hot?(caret>=0?ICE:FIRE):PAPER);
            if(hot)box(x,base+(size==TITLE?22:14),w,1,caret>=0?ICE:FIRE);x+=w;}
    }
}
static void voice_controls(const Line *l){
    static const char *names_k[]={"RATE","PITCH","FORM","AIR"};
    for(int j=0;j<4;j++)dial(j,names_k[j],l->k[j],127,"");
}
static void suggestions(void){
    int n=low(SUGGEST_LIMIT,ui.choices.count);
    if(!n){txt(8,98,project.bank[ui.focus].n==TEXT_LIMIT?"TEXT FULL":"NO MATCH",ASH);return;}
    int first=ui.choice/3*3;
    for(int j=first;j<low(n,first+3);j++){
        int x=7+(j-first)*76,hot=j==ui.choice;
        if(hot)contact(FOCUS,j,x,96,74,18);
        if(hot)cap(x,96,74,18,FIRE,ui.flash>135&&ui.changed==SELECT&&!ui.reduce);
        mid(x+37,99,SMALL,ui.choices.word[j],hot?BLACK:PAPER);
    }
}
static const char *speak_label(void){
#ifdef RAMBLE_LINK
    if(session.sync.armed||session.sync.playing)return "STOP";
#endif
    return preview_line()==ui.focus+1?"STOP":"SPEAK";
}
static void letter_keys(void){
    /* Two rows in physical F-to-G order, not another alphabet to navigate. */
    static const unsigned char naturals[]={0,2,4,6,7,9,11,12,14,16,18,19,21,23,24,26};
    for(int i=0;i<16;i++){
        int j=naturals[i],x=8+i*14;
        if(i<15&&naturals[i+1]==j+2)glyph(x+10,64,SMALL,'A'+j+1,ASH);
        if(i==15){txt(x,77,"SP",FIRE);continue;}
        glyph(x+3,77,SMALL,'A'+j,PAPER);box(x,90,12,1,STEEL);
    }
}
static void voice_edit(const Line *l,int speaking){
    int same=speaking&&audio.id==ui.focus&&l->n==audio.current.line.n;
    for(int j=0;same&&j<l->n;j++)if(l->text[j]!=audio.current.line.text[j])same=0;
    tag(INSET,5,"TEXT",PAPER);txt(49,7,id(ui.focus),PAPER);key(71,7,"ALGO",voices[l->profile]);
    if(speaking&&!same)end(RIGHT,7,number(audio.id+1,2," LIVE"),FIRE);
    else end(RIGHT,7,number(l->n,1,"/64"),l->n==TEXT_LIMIT?ALERT:ASH);
    /* A fixed writing surface. Scroll the two text lines, never displace
       the keyboard, word strip or its actions, even during preview. */
    sentence(l,27,ui.caret[ui.focus],same,2);
    letter_keys();suggestions();
    char rank[]={'1'+ui.choice,'/','0'+ui.choices.count,0};
    const char *verb=ui.choices.count?"ADD":"-";
    trio(121,92,68,"SELECT",ui.choices.count?rank:"-","SEL",verb,"LFO","CHARS");
    trio(146,92,68,"PRESETS","CURSOR","OCT-","DEL","EDIT","DONE");
    voice_controls(l);
    three_keys("PLAY",speak_label(),"SEQ",audio.run?(audio.audition==ui.focus+1?"STOP":audio.queued==BARS+ui.focus?"DROP":"QUEUE"):"BEAT","REC","PRINT");
}
static void voice(void){
    Line *l=&project.bank[ui.focus];int playing=(audio.run||audio.preview)&&(unsigned)audio.id<LINES;
#ifdef RAMBLE_LINK
    int answering=audio.run&&session.sync.answer_live;
#else
    int answering=0;
#endif
    if(ui.edit){
        if(!ui.grid){voice_edit(l,playing&&audio.speech.playing);return;}
        tag(INSET,5,"CHARACTERS",PAPER);txt(100,7,"LINE",ASH);txt(130,7,id(ui.focus),PAPER);
        end(RIGHT,7,number(l->n,1," / 64"),ASH);
        sentence(l,29,ui.caret[ui.focus],audio.preview==ui.focus+1&&matches(l->text,audio.current.line.text),2);
        for(int i=0;i<=SPACE_CELL;i++){
            int x=6+i%GLYPH_COLS*19,y=73+i/GLYPH_COLS*24,w=i==SPACE_CELL?75:18;
            int selected=i==ui.pick;
            if(selected){cap(x,y,w,21,FIRE,ui.flash>160&&ui.changed==ACCEPT&&!ui.reduce);contact(FOCUS,i,x,y,w,21);}
            if(i==SPACE_CELL&&!selected)edge(x,y,w,21,DIM);
            char s[]={alphabet[i],0};mid(x+w/2,y+3,BODY,i==SPACE_CELL?"SPACE":s,selected?BLACK:PAPER);
            if(selected&&ui.flash>80&&!ui.reduce)box(x,y+21,w,1,color(0,FIRE,ui.flash/16));
        }
        rule(RAIL_Y);trio(175,68,92,"K1","CHAR","K2","ROW","PRESETS","CURSOR");
        trio(198,68,92,"SEL","INSERT","OCT-","DEL","EDIT","DONE");
        footer("LFO","BACK TO TEXT","PLAY",speak_label());return;
    }
    workspace("VOICE",ui.welcome?"START":"PHRASES");
    if(ui.welcome){
        label(8,39,TITLE,"WRITE A LINE",PAPER,233);box(156,40,2,21,FIRE);
        txt(8,72,"TYPE WITH THE KEYS OR PRESS EDIT",ASH);
        key(8,101,"PLAY","SPEAK WHILE TYPING");
        key(8,125,"REC","PRINT THE WHOLE LINE");
        txt(8,AUX,"THEN CHOP OR MAKE A DRONE",FIRE);
        voice_controls(l);footer("EDIT","WRITE","SEL","EXAMPLE");return;
    }
    key(INSET,34,"SELECT",number(ui.focus+1,2,"/8"));key(86,34,"ALGO",voices[l->profile]);
    if(audio.preview)end(RIGHT,34,"PREVIEW",FIRE);
    else if(answering)end(RIGHT,34,"ANSWER",FIRE);
    else if(playing){end(210,34,"PLAY",FIRE);end(232,34,id(audio.id),PAPER);}
    else if(!audio.run&&has_beat())right_key(34,"OCT-","BEAT");
    else end(232,34,phrase_uses(ui.focus)?"IN SONG":l->n?"NO BAR":"EMPTY",ASH);
    int same=playing&&!answering&&audio.id==ui.focus&&matches(l->text,audio.current.line.text);
    if(l->n)sentence(l,53,-1,same&&audio.speech.playing,2);else label(8,53,1,"EDIT TO WRITE A LINE",PAPER,233);
    int tall=width(l->text,2)>216;stratum(tall?108:102,tall?14:20);
    if(audio.run){if(audio.audition==REST+1&&queued_line()<0)txt(8,127,"CHOPS + DRUMS",FIRE);
        else {txt(8,127,queued_line()>=0?"QUEUED":"NEXT",ASH);txt(56,127,id(next_line()),queued_line()>=0?FIRE:PAPER);}
        end(RIGHT,127,number(project.bpm,1," BPM"),ASH);}
    else if(preview_line())pair_at(127,"REC","PRINT","OCT+","MAP");
    else trio(127,86,56,"HOME","NEW SONG","REC","PRINT","OCT+","MAP");
    trio(AUX,86,56,"ENV","NEW LINE","ARP","PHRASES","SEQ","SONG");
    voice_controls(l);
    if(audio.run)box(INSET,RAIL_Y,step(),1,GLASS);
    three_keys("EDIT","TYPE","SEL",preview_line()==ui.focus+1?"STOP":"SPEAK","PLAY",audio.run?"STOP":"SONG");
}
static void song_page(void){
    int row=ui.bar,track=ui.track,focus=lane_ref(row,track),q=queued_bar();
    int first=bound(row-1,0,high(0,project.length-4));
    label(7,4,BODY,"SONG",PAPER,59);
    txt(56,6,sections[project.section[row]],ASH);end(232,6,project.loop?"LOOP":"STOP AT END",ASH);
    if(q>=0)end(155,6,number(q+1,2," >"),FIRE);
    for(int k=0;k<LANES;k++)mid(44+42*k,29,0,names[k],k==track?FIRE:ASH);
    rule(45);
    for(int j=first;j<low(first+4,project.length);j++){
        int y=51+20*(j-first),all=row_paused(j),sound=audio.run&&!audio.audition&&j==audio.bar;
        if(sound){box(1,y+2,3,14,FIRE);box(25,y+17,step()*207/224,1,GLASS);}
        txt(6,y+3,number(j+1,2,""),sound?FIRE:ASH);
        for(int k=0;k<LANES;k++){
            int x=24+k*42,sel=j==row&&k==track,ref=lane_ref(j,k),off=lane_offset(j,k);
            int pause=all||lane_paused(j,k)||(!k&&ref==REST);
            int c=sel?BLACK:pause?DIM:j==row?PAPER:ASH;
            if(sel){cap(x,y,40,17,FIRE,0);contact(FOCUS,j*LANES+k,x,y,40,17);}
            if(pause){box(x+16,y+5,3,7,c);box(x+22,y+5,3,7,c);}
            else{
                char s[]={'P','1'+ref,0};
                mid(x+20,y+2,0,k?s:id(ref),c);
                if(off)box(x+2,y+14,off*2,1,sel?BLACK:FIRE);
            }
        }
        if(j==q)edge(4,y-1,231,20,FIRE);
    }
    int muted=lane_paused(row,track),whole=row_paused(row),delay=lane_offset(row,track);
    const char *description=whole?"ROW PAUSED":muted?"PART PAUSED":!track?(focus==REST?"REST":project.bank[focus].text):track==1?"DRUM PATTERN":engines[project.patch[track-2].mode];
    if(!whole&&!muted&&track==1){
        Beat b=library.drum[focus];int x=txt(7,132,styles[b.style],PAPER);txt(x+7,132,parts[b.part],ASH);
    }else{
        if(!whole&&!muted&&track>=2&&project.patch[track-2].mode==SUB)description=timbres[tone_dial(track-2,focus,0)];
        label(7,132,0,description,whole||muted?FIRE:PAPER,158);
    }
    int uses=lane_uses(track,focus);
    if(delay)end(232,132,number(delay,1,"/16 LATE"),ASH);
    else if(uses>1)end(232,132,number(uses,1," USES"),ASH);
    if(ui.detail)pair_at(AUX,"SEQ","INSERT PAUSE","ENV","UNDO");
    else pair_at(AUX,"ENV","VARIATION","OCT+",q==row?"UNQUEUE":"QUEUE");
    if(ui.detail)dial(0,"LATE",delay,15,"/16");
    else knob(0,track?"PART":"LINE",track?number(focus+1,2,""):id(focus),focus,track?3:8);
    dial(1,"BARS",project.length,16,"");dial(2,"BPM",project.bpm,180,"");dial(3,"TIMES",project.repeats[row],16,"X");
    if(ui.detail)footer("SEL",muted?"RESUME":"PAUSE","FX",whole?"ROW ON":"ROW OFF");
    else footer("SEL","EDIT","FX",muted?"RESUME":"PAUSE");
}
static void bank(void){
    int count=LINES,focus=ui.focus;
    int first=bound(focus-2,0,high(0,count-5));
    head("PHRASES",number(LINES,1," LINES"));
    int q=queued_line(),play=audio.id;
    for(int j=first;j<low(count,first+5);j++){
        int y=32+23*(j-first),hot=j==focus;
        int fg=hot?BLACK:PAPER;
        if(hot){cap(7,y,226,21,PAPER,ui.flash>150&&ui.changed==SELECT&&!ui.reduce);contact(FOCUS,j,7,y,226,21);}
        if(j==q)edge(5,y-1,230,22,FIRE);
        if(audio.run&&j==play){box(1,y,3,20,FIRE);box(7,y+19,step(),1,FIRE);}
        txt(10,y+4,number(j+1,2,""),hot?BLACK:ASH);
        Line *l=&project.bank[j];label(35,y+4,0,l->n?l->text:"EMPTY",fg,163);
        end(229,y+4,l->n?voices[l->profile]:"-",hot?BLACK:ASH);
    }
    if(ui.detail)pair_at(AUX,"ENV","UNDO","SEL","CLEAR");
    else pair_at(AUX,"ENV","COPY","OCT+",q==focus?"UNQUEUE":"QUEUE");
    {
        rule(RAIL_Y);Line *l=&project.bank[focus];
        int uses=phrase_uses(focus);
        txt(8,178,uses>1?"SHARED LINE":l->n?"VOICE":"NEW LINE",FIRE);
        end(232,178,number(uses,1," IN SONG"),ASH);
        if(l->n){
            for(int j=0;j<l->n;j++){
                int x=84+80*j/l->n;
                char ch=l->text[j];if(ch==' ')continue;
                int h=(ch=='A'||ch=='E'||ch=='I'||ch=='O'||ch=='U')?8:word_char(ch)?4:1;
                box(x,186-h,2,h,(unsigned)j==audio.speech.character&&focus==play&&audio.speech.playing?PAPER:GLASS);
            }
            label(8,194,1,l->text,PAPER,233);
        }else label(INSET,194,BODY,"SEL TO WRITE",ASH,RIGHT);
    }
    footer("SEL",ui.detail?"CLEAR":"EDIT","PLAY",!audio.run?"BEAT":audio.audition==focus+1?"STOP":"QUEUE");
}
static void morph_page(void){
    MorphView v=morph_view(ui.track,ui.param);int range=v.high-v.low;
    tracks();label(7,34,1,"MORPH",PAPER,85);txt(89,36,morph_names[ui.param],ASH);
    end(232,36,!v.enabled?"OFF":v.hold?"HOLD":"LOOP",FIRE);
    int a=136-68*(v.a-v.low)/range,b=136-68*(v.b-v.low)/range;
    for(int r=0;r<5;r++)for(int x=0;x<=220;x+=6)dot(10+x,136-r*17,STEEL);
    for(int x=0;x<=220;x++){
        int u=x*256/220;
        if(v.curve==MOR_SMOOTH)u=(u*u*(768-2*u))>>16;
        if(v.curve==MOR_IN)u=u*u>>8;
        if(v.curve==MOR_OUT)u=256-((256-u)*(256-u)>>8);
        int y=a+((b-a)*u>>8);
        int intensity=v.enabled?high(0,16-mag(x-220*v.position/100)/3):0;
        if(intensity){box(10+x,y-2,1,5,color(BLACK,GLASS,intensity/4));}
        dot(10+x,y,x*100<=220*v.position&&v.enabled?FIRE:PAPER);
    }
    box(9,a-2,4,5,ASH);box(228,b-2,4,5,ASH);
    if(v.enabled){int x=10+220*v.position/100;box(x,60,1,86,STEEL);box(x-2,134-68*(v.value-v.low)/range,5,5,FIRE);}
    contact(FOCUS,ui.param,86,34,width(morph_names[ui.param],0),14);
    key(8,151,"SELECT","TARGET");mid(119,151,SMALL,num(v.value),PAPER);right_key(151,"OCT-",ui.detail?"HELD":"MORE");
    knob(0,"A",num(v.a),v.a-v.low,range);knob(1,"B",num(v.b),v.b-v.low,range);
    if(ui.detail){dial(2,"POS",v.position,100,"%");knob(3,"MODE",v.hold?"HOLD":"LOOP",v.hold,1);}
    else {char time[]={'0'+v.time/100,'0'+v.time/10%10,'.','0'+v.time%10,'S',0};
        knob(2,"TIME",time+(v.time<100),v.time,255);knob(3,"CURVE",morph_curves[v.curve],v.curve,3);}
    footer("EDIT",ui.detail?"SET B":"SET A","SEL",ui.detail?(v.hold?"RELEASE":"HOLD"):(v.enabled?"BYPASS":"ENABLE"));
}
static void pattern_page(void){
    static const char *pages[]={"EUCLID","ORBIT","ENVELOPE","ARP","GATE"};
    static const char *rates[]={"1/4","1/2","1X","2X","4X"};
    static const char *dirs[]={"FWD","REV","BOUNCE","JUMP"};
    static const char *order[]={"UP","DOWN","UP/DN","AS KEY","RANDOM"};
    int mode=ui.pattern,part=ui.track-2,active=pattern_active();
    tracks();label(7,33,1,pages[mode-EUCLID],PAPER,110);end(232,35,active?"ACTIVE":"BROWSE",active?FIRE:ASH);
    int a=pattern_dial(0),b=pattern_dial(1),c=pattern_dial(2),d=pattern_dial(3);
    if(mode==EUCLID){
        int lane=pattern_lane();EuclidRow *r=&pattern.row[lane];PatternTrace *trace=pattern_live.row+lane;
        int focus=audio.run&&active?trace->position:-1;
        int sweep=focus<0?0:(focus*512+(int)(audio.clock*512/(RATE*15)))/r->length;
        for(int j=0;j<512;j++){
            int glow=focus<0||ui.reduce?0:high(0,16-((sweep-j)&511)/6);
            int radius=43;
            dot(120+(sinq(j)*radius>>10),104-(sinq(j+128)*radius>>10),color(DIM,ICE,glow));
            if(!(j&7))dot(120+(sinq(j)*36>>10),104-(sinq(j+128)*36>>10),GLASS);
            if(glow)dot(120+(sinq(j)*40>>10),104-(sinq(j+128)*40>>10),color(0,FIRE,glow));
        }
        txt(9,65,"HITS",ASH);label(9,80,1,num(r->pulses),ICE,59);
        end(230,65,"LENGTH",ASH);end(230,81,num(r->length),PAPER);
        for(int j=0;j<r->length;j++){
            int angle=j*512/r->length;
            int x=120+(sinq(angle)*43>>10),y=104-(sinq(angle+128)*43>>10);
            if(pattern_pulse(r,j))box(x-2,y-2,5,5,PAPER);else edge(x-2,y-2,5,5,DIM);
            if(j==focus)edge(x-5,y-5,11,11,FIRE);
        }
        mid(120,95,1,focus<0?"-":number(focus+1,2,""),FIRE);
        if(focus>=0&&trace->skipped)txt(8,93,"SKIP",ASH);
        if(ui.track==1){const char *drum[]={"KICK","SNARE","HAT"};key(8,151,"SELECT",drum[ui.lane]);}
        if(part>=0)key(8,151,"ALGO",pattern_scales[pattern.euclid_scale]);
        right_key(151,"OCT-",ui.detail?"HELD":"MORE");
        if(ui.detail){dial(0,"BPM",a,180,"");if(part>=0){knob(1,"PITCH",num(b),b+24,48);knob(2,"SCALE",num(c+1),c,5);}}
        else{dial(0,"STEPS",a,16,"");dial(1,"HITS",b,a,"");dial(2,"TURN",c,a,"");dial(3,"ODDS",d,100,"%");}
        footer("SEL",active?"DISABLE":"ENABLE","OCT- SEQ","ORBIT");return;
    }
    if(mode==GATE){
        for(int j=0;j<16;j++){
            int x=8+j*14;edge(x,78,11,49,LINE);
            if(pattern.gate[j])box(x+2,80,7,45,PAPER);
            if(audio.run&&audio.step==j)box(x,130,11,3,FIRE);
        }
        txt(8,150,pattern_live.open?"OPEN":"CLOSED",PAPER);
        dial(0,"BPM",a,180,"");key(76,188,"WHITE KEYS","TOGGLE");footer("SEL",active?"DISABLE":"ENABLE","EDIT","BACK");return;
    }
    if(mode==ORBIT){
        for(int j=0;j<pattern.length;j++){
            int x=8+j*14;box(x,60,1,52,j%4?SHADE:LINE);
            if(j==ui.orbit){edge(x,55,12,60,FIRE);contact(FOCUS,j,x,55,12,60);}
            if(pattern.phrase[j])box(x+2,109-pattern.phrase[j],8,3,PAPER);
        }
        for(int i=0;i<3;i++){
            int y=122+i*9;PatternTrace *tr=&pattern_live.player[i].trace;
            box(8,y,224,1,LINE);box(8+pattern.orbit[i].start*14,y-2,1,5,ASH);
            if(pattern.mode[i]!=ORBIT||!audio.run)continue;
            if(tr->previous>=0){box(8+14*tr->previous,y-1,10,3,DIM);
                if(!ui.reduce&&tr->position>=0){
                    int delta=14*(tr->position-tr->previous);
                    for(int j=0;j<mag(delta);j+=2)dot(13+14*tr->previous+(delta>0?j:-j),y-2,color(LINE,FIRE,16*j/high(1,mag(delta))));
                }}
            if(tr->position>=0)box(8+14*tr->position,y-2,10,5,i==part?FIRE:PAPER);
        }
        pair_at(151,"ALGO",pattern_scales[pattern.orbit_scale],"SELECT",number(ui.orbit+1,2,""));
        if(ui.detail){dial(0,"STEPS",a,16,"");dial(1,"BPM",b,180,"");dial(2,"SWING",c,50,"%");dial(3,"START",d,16,"");}
        else {knob(0,"RATE",rates[a],a,4);knob(1,"DIR",dirs[b],b,3);knob(2,"PITCH",num(c),c+24,48);knob(3,"HEAD",d?"ON":"OFF",d,1);}
        footer("SEL","CLEAR STEP","OCT- SEQ","GATE");return;
    }
    if(mode==ENV){
        int total=a+b+c+1;
        if(heads[part].running)strands(ui.track,8,223,105,29,1);
        for(int x=0;x<224;x++){
            int t=x*total/224;int v=t<a?t*72/high(a,1):t<a+b?72:high(0,(total-t)*72/high(c,1));
            dot(8+x,137-v,PAPER);
        }
        box(8,144,(int)(pattern_live.player[part].gain*224),2,FIRE);
        dial(0,"RISE",a,255,"MS");dial(1,"TIME",b,2550,"MS");dial(2,"TAIL",c,1275,"MS");knob(3,"ENV",d?"ON":"OFF",d,1);
        footer("SEL",active?"DISABLE":"ENABLE","EDIT","BACK");return;
    }
    const PatternChord *chord=pattern_chord(part);
    for(int j=0;j<25;j++){
        int x=8+j*9;edge(x,75,8,56,LINE);
        for(int i=0;i<chord->count;i++)if(chord->note[i]==j-12)box(x,75,8,56,PAPER);
        if(active&&pattern_live.player[part].gate&&pattern_live.player[part].trace.note==j-12)box(x,75,8,56,FIRE);
    }
    txt(8,151,pattern_scales[pattern.arp_scale],PAPER);end(232,151,number(chord->count,1," NOTES"),ASH);
    knob(0,"RATE",rates[a],a,4);knob(1,"ORDER",order[b],b,4);dial(2,"GATE",c,100,"%");knob(3,"HOLD",d?"ON":"OFF",d,1);
    footer("SEL","CLEAR","OCT+ SEL",active?"DISABLE":"ENABLE");
}
static void row(void){
    int part=ui.track-2,ref=lane_edit_ref(),playing=lane_position(ui.track);
    if(audio.ref[ui.track]!=ref)playing=-1;
    if(ui.steps)workspace("STEPS",names[ui.track]);
    else workspace("DRUMS","16 STEPS");
    if(!ui.steps){
        for(int j=0;j<4;j++){
            int x=57+44*j;
            txt(x,32,num(j+1),playing>=0&&playing/4==j?FIRE:ASH);
            box(x+10,38,28,1,playing>=0&&playing/4==j?FIRE:LINE);
        }
        txt(8,32,number(ref+1,2," PAT"),ASH);
    }else{
    txt(7,35,project.patch[part].mode<SUB?"CHOPS":"NOTES",PAPER);
    if(lane_editor())end(233,35,number(ref+1,2," / SONG"),ASH);
    else if(audio.run&&audio.ref[ui.track]!=ref){txt(113,35,"PLAY",FIRE);txt(142,35,id(audio.ref[ui.track]),PAPER);end(233,35,"EDIT 01",ASH);}
    else {txt(164,35,"PATTERN",ASH);end(233,35,id(ref),PAPER);}
    }
    if(ui.steps){
        int enabled=lane_enabled(ui.track,ref),cuts=project.patch[part].mode<SUB;
        for(int j=0;j<16;j++){
            int x=8+j*14;if(!(j%4))box(x,cuts?78:60,1,cuts?59:77,LINE);else box(x,134,1,3,STEEL);
            int note=lane_step(ui.track,ref,0,j);
            if(note){int y=cuts?109-note*28/49:132-note*70/49;box(x,y,11,4,playing==j?FIRE:PAPER);
                if(playing==j){box(x+5,y+5,1,high(0,137-y-5),GLASS);edge(x-1,y-2,13,8,GLASS);}}
            if(ui.changed==DRUM&&j==ui.step_key)contact(TRIGGER,j,x,122,11,12);
        }
        ticks(143);
        if(project.patch[part].mode<SUB){
            int cut=project.detail[part].slice;Slice sl=slice_info(part,cut);
            key(8,59,"ALGO","CUT");label(75,58,BODY,!cut?"WHOLE":sl.name?sl.name:"SLICE",FIRE,190);
            end(RIGHT,59,sl.syllable?number(sl.syllable,1," SYL"):num(cut>SLICES?cut-SLICES:cut),PAPER);
            for(int j=0;j<16;j++){
                int v=lane_slice(ui.track,ref,j),x=8+j*14;
                if(lane_step(ui.track,ref,0,j))mid(x+5,118,0,v?num(v>SLICES?v-SLICES:v):"*",playing==j?FIRE:PAPER);
            }
            txt(8,AUX,ui.detail?"WHITE KEYS  ERASE":"WHITE KEYS  SET CUT",ASH);
            if(ui.detail)right_key(AUX,"ENV","UNDO");
            else if(lane_editor())right_key(AUX,"EDIT","BACK");
            else right_key(AUX,"EDIT","NEW LINE");
        }else{txt(8,152,engines[project.patch[part].mode],PAPER);end(232,152,enabled?"ENABLED":"MUTED",ASH);}
        dial(0,"BPM",project.bpm,180,"");knob(1,"NOTE",num(ui.note),ui.note+24,48);
        if(cuts){
            int mode=project.patch[part].mode;
            knob(2,"WARP",engines[mode],mode,STRETCH);
            Strip *s=&project.mix.channel[ui.track];
            if(s->flags&BYPASS)knob(3,"SPACE","BYPASS",s->plate,100);
            else dial(3,"SPACE",s->plate,100,"%");
        }
        if(project.patch[part].mode==SUB){
            Sound v=library.synth[part][ref];int index=v.phrase&63;
            const char *role[]={"BASS","KEYS","BED"};
            box(6,149,150,17,BLACK);txt(8,152,index?styles[1+(index-1)/3]:"CUSTOM",FIRE);
            if(index)txt(76,152,role[(index-1)%3],PAPER);
            knob(2,"PART",index?num(index):"--",index,PART_LINES);knob(3,"VOICE",timbres[tone_id(v)],tone_id(v),TIMBRES-1);
        }
        if(cuts)three_keys("SEL",enabled?"MUTE":"ON","SEQ","BACK","PLAY",audio.run?"STOP":lane_editor()?"SONG":"BEAT");
        else footer("SEL",enabled?"MUTE":"ENABLE","SEQ","BACK");
    }else{
        const char *lanes[]={"KICK","SNARE","HAT"};
        for(int i=0;i<3;i++){
        int y=56+i*31;
            if(ui.lane==i){cap(7,y,44,16,FIRE,0);txt(11,y+2,lanes[i],BLACK);contact(FOCUS,i,7,y,44,16);}
            else txt(11,y+2,lanes[i],ASH);
            for(int j=0;j<16;j++){
                int x=57+(j/4)*44+(j%4)*10,on=lane_step(1,ref,i,j),hit=playing==j;
                edge(x,y,8,16,hit?FIRE:ui.lane==i?STEEL:LINE);
                if(on)box(x+1,y+1+(on==1?6:0),6,on==1?8:14,hit?FIRE:on==1?ASH:PAPER);
                if(hit)box(x,y,8,2,FIRE);
                if(ui.changed==DRUM&&j==ui.step_key&&ui.lane==i)contact(TRIGGER,j,x,y+3,8,11);
                int behind=(playing-j)&15;
                if(playing>=0&&on&&behind<=2&&!ui.reduce){
                    int a=behind*100+(int)(audio.clock*100/(RATE*15));
                    int pulse=high(0,16-a/(i==0?17:i==1?11:6));
                    if(pulse)for(int k=0;k<8;k++)box(x+k,y+17,1,1+(sinq(k*36)*pulse>>11),color(0,FIRE,pulse));
                }
            }
        }
        Beat b=library.drum[ref];int fill=fill_state();
        if(pattern.drum[ui.lane])txt(8,AUX,"EUCLID",FIRE);
        else txt(8,AUX,"WHITE KEYS  TOGGLE",ASH);
        if(fill){cap(150,AUX-2,82,16,fill==2?FIRE:BLACK,0);mid(191,AUX,0,fill==2?"FILL LIVE":"FILL QUEUED",fill==2?BLACK:FIRE);}
        else if(lane_editor())right_key(AUX,"EDIT","BACK");
        else if(ui.undo)right_key(AUX,"OCT- ENV","UNDO");
        dial(0,"BPM",project.bpm,180,"");knob(1,"STYLE",styles[b.style],b.style,STYLES);
        knob(2,"PART",parts[b.part],b.part,PARTS-1);knob(3,"KIT",kits[b.kit],b.kit,KITS-1);
        if(!lane_editor()&&empty_drums())footer("SELECT","LANE","SEL","ADD BEAT");
        else footer("SELECT","LANE",audio.run?"SEQ":"PLAY",fill?"CANCEL":audio.run?"FILL":"START");
    }
}
static void project_page(void){
    static const char *ops[]={"CLEAR TAKE","CLEAR STEPS","CLEAR ORBIT","RESET TRACK","NEW SONG","LOAD EXAMPLE","RELOAD SAVE"};
    static const char *effects[]={"KEEP NOTES AND SETTINGS","ONE STEP ROW","ALL THREE PLAYHEADS","ALL FOUR PATTERNS","START EMPTY","TWO VOICE LINES","LAST SAVED SONG"};
    int op=ui.operation;
    head("PROJECT",op>=NEW_SONG?"ALL":op==CLEAN_ORBIT?"A B C":names[ui.track]);
    mid(120,51,TITLE,ops[op],PAPER);mid(120,84,SMALL,effects[op],ASH);
    if(op==CLEAN_STEPS){
        static const char *lane[]={"KICK","SNARE","HAT"};
        if(ui.track){end(113,108,ui.track==1?lane[ui.lane]:"PATTERN",FIRE);txt(126,108,id(lane_edit_ref()),FIRE);}
        else mid(120,108,SMALL,"VOICE GATE",FIRE);
    }else if(op==CLEAN_TAKE)mid(120,108,SMALL,takes[slots[ui.track-2]].n?"REMOVE RECORDING":"NO RECORDING",FIRE);
    else if(op>=NEW_SONG)mid(120,108,SMALL,"REPLACES UNSAVED EDITS",ALERT);
    if(ui.confirming){
        cap(ui.agree?124:8,144,108,27,ui.agree?ALERT:PAPER,0);
        mid(62,150,BODY,"CANCEL",ui.agree?PAPER:BLACK);mid(178,150,BODY,"APPLY",ui.agree?BLACK:ALERT);
    }else mid(120,151,SMALL,"SAVED COPY UNCHANGED",ASH);
    key(8,185,"SELECT","CHOOSE");footer("HOME","BACK","SEL",ui.confirming?ui.agree?"APPLY":"CANCEL":"REVIEW");
}
static void sources_page(void){
    static const char *filters[]={"ALL","VOICE","TAKES","SYNTH","DRUMS","FAV"};
    static const char *modes[]={"STOP","LOOP","NEXT"},*times[]={"0.5S","1S","2S","4S"},*pan[]={"LEFT","MID","RIGHT"};
    Browser *b=&browser;int i=b->pick,found=source_available(i);
    head("SOURCES",filters[b->filter]);
    if(found){
        txt(8,38,i<SOURCE_TAKE?"VOICE":i<SOURCE_TONE?"TAKE":i<SOURCE_BEAT?"SYNTH":"DRUMS",ASH);
        txt(55,38,id(i<SOURCE_TAKE?i:i<SOURCE_TONE?i-SOURCE_TAKE:i<SOURCE_BEAT?i-SOURCE_TONE:i-SOURCE_BEAT),PAPER);
        right_key(37,"EDIT",source_star(i)?"UNSTAR":"STAR");
        cap(8,58,224,25,PAPER,0);label(14,62,BODY,source_name(i),BLACK,228);
    }else mid(120,63,BODY,b->filter==5?"NO FAVORITES":"NO SOURCES",ASH);
    if(b->playing){
        txt(8,98,b->mute?"MUTED":"HEAR",FIRE);label(55,96,SMALL,source_name(b->playing-1),PAPER,185);
        if(b->duration){end(232,98,number((b->duration-b->position)*10/441,1,"MS"),ASH);box(8,118,224*b->position/b->duration,2,FIRE);}
    }else mid(120,101,SMALL,"REC   CAPTURE TO FREE TAKE",ASH);
    key(8,130,"SELECT","BROWSE");right_key(130,"LFO","RANDOM");
    if(!ui.detail){
        knob(0,"TIME",times[b->length],b->length,3);knob(1,"BANK",filters[b->filter],b->filter,5);
        knob(2,"END",modes[b->mode],b->mode,2);dial(3,"FADE",35<<b->fade,140,"MS");
    }else{
        dial(0,"LEVEL",25*(1+b->level),100,"%");knob(1,"PAN",pan[b->pan],b->pan,2);
        dial(2,"PLATE",100*b->send/3,100,"%");knob(3,"MON",b->mute?"OFF":"ON",!b->mute,1);
    }
    footer("SEL",b->playing==i+1?"STOP":"HEAR","OCT-","MORE");
}
static void recording_page(void){
    int dst=audio.record;if(dst<0||dst>=SLOTS)return;
    const Take *t=recording();int length=print_length(),total=length?length:CAP,extent=low(220,t->n*220/total);
    head(length?"PRINT LINE":feed==-2?"RESAMPLE":feed==-1||feed==-3?"RECORD":"REBAKE","REC");box(ui.power?174:198,10,7,7,ALERT);
    const char *input=feed==SOURCE_FEED?"SOURCE":feed==-1?"VOICE CLEAN":feed==-2?"MIX + FX":feed==-3?"USB AUDIO":feed==GROUP_FEED?"SELECTED TRACKS":feed==DRUM_FEED?"DRUMS":names[feed+2];
    label(7,36,BODY,input,PAPER,165);end(208,38,"TO",ASH);tag(216,35,names[dst+2],FIRE);
    for(int x=0;x<=220;x+=11){
        box(10+x,61,1,x%55?2:6,x%55?LINE:STEEL);box(10+x,149-(x%55?2:6),1,x%55?2:6,x%55?LINE:STEEL);
    }
    box(10,105,220,1,LINE);
    /* Each column follows both signed extrema, compressed to retain detail
       in quiet syllables. Leave the last few milliseconds incandescent. */
    if(!top){
        expose(105,44);
        int prev[2]={44*256,44*256};
        for(int x=0;x<extent;x++)for(int k=0;k<2;k++){
            int peak=0;
            for(int n=-2;n<=2;n++)peak+=(3-mag(n))*mag(record_edges[bound(x+n,0,extent-1)][k]);
            peak/=9;
            int h=42*256*peak/(peak+3500),at=44*256+(k?h:-h);
            if(x)thread_line(10+x,prev[k],at,peak?12:3,extent-x<6);
            prev[k]=at;
        }
    }
    if(top<149)develop_wave();
    box(10+extent,61,1,88,ALERT);
    for(int j=0;j<4;j++)box(7+extent+j,61+j,7-j*2,1,ALERT);
    strands(TRACE_REC,10,220,171,18,1);
    if(feed==-2)txt(8,196,ui.include?"DRY VOICE IN":"DRY VOICE OUT",ASH);
    end(232,196,number(take_ms(t,high(0,total-(int)t->n)),1," MS"),PAPER);
    if(audio.level>.95f)end(232,53,"PEAK",ALERT);
    if(feed>=0||feed==GROUP_FEED||feed==DRUM_FEED){
        int x=8;
        for(int i=0;i<5;i++)if(audio.source_mask&(1<<i)){
            if(x>8)x=txt(x+4,196,"+",ASH)+4;
            x=txt(x,196,names[i],FIRE);
        }
    }else if(feed==-1||feed==SOURCE_FEED)label(8,196,0,t->origin.text,ASH,167);
    else if(feed==-3)txt(8,196,"USB IN",ASH);
    footer("HOME","CANCEL","REC","FINISH");
}
/* A finished take fills the ruler, even for a very short capture. The
   recording overview is CAP-relative and unsigned; don't stretch that
   thumbnail. Reduce the signed PCM once for all three LCD bands. */
enum { WAVE_X=10,WAVE_W=220,WAVE_MID=96 };
static int source_x(int pos,int n){return WAVE_X+bound(pos,0,n)*WAVE_W/n;}
#include "relay.h"
static void source_wave(int i,const Take *t,const Head *h,Slice sl,int active){
    if(top>=146)return;
    const Patch *p=&project.patch[i];
    int n=t->n,lo=source_x(sl.lo,n),hi=source_x(sl.hi,n);
    if(!top)read_print(t);
    int pos=active?(int)h->pos:sl.lo+(sl.hi-sl.lo-1)*p->grain[0]/100;
    int at=source_x(pos,n),a=0,b=0;
    if(p->mode==GRAIN){
        int half=(int)((active?h->rate:1.f/take_stride(t))*p->grain[1]*(RATE/2000.f));
        Slice playing=active?slice_info(i,h->slice):sl;
        int spread=(playing.hi-playing.lo)*p->grain[3]/200;
        a=source_x(high(playing.lo,pos-half),n);b=source_x(low(playing.hi,pos+half),n);
        int left=source_x(high(playing.lo,pos-spread),n),right=source_x(low(playing.hi,pos+spread),n);
        box(left,49,right-left+1,2,STEEL);
    }else if(active&&p->mode==STRETCH){
        /* Two overlap readers ride independently of the transport. */
        int old=source_x((int)h->old,n),next=source_x((int)h->newer,n);
        a=low(old,next);b=high(old,next);
        box(old-1,49,3,4,ASH);box(next-1,49,3,4,ICE);
    }
    graticule(47,98);
    scanned_print(h,p->mode,at,a,b,lo,hi,active);
    if(active&&p->mode==GRAIN)vapor(i,h,n,p->grain[3]);
    if(active&&p->mode==STRETCH)dilation(h,t,at,8<<p->ratio);
    for(int j=1;j<t->cuts.count;j++){
        int x=source_x(t->cuts.at[j],n),word=t->cuts.word[j]!=t->cuts.word[j-1];
        box(x,word?130:135,1,word?10:5,word?ICE:ASH);
    }
    for(int j=0;j<2;j++){
        int x=j?hi:lo,hot=p->mode==CLIP&&ui.flash&&ui.changed==KNOB+j;
        box(x,50,1+hot,92,FIRE);box(x-(j?5:0),50,6,2+hot,FIRE);box(x-(j?5:0),140,6,2,FIRE);
    }
    if(active||p->mode==GRAIN){
        int c=active?PAPER:ICE;
        box(at-1,54,3,85,BLACK);box(at,52,1,89,c);
        for(int j=0;j<4;j++)box(at-3+j,49+j,7-j*2,1,c);
        if(p->mode==GRAIN&&p->freeze)box(at-2,137,5,5,FIRE);
    }
}
static void instrument(void){
    /* Latch head and counters together for a complete LCD refresh. */
    static Head snapshot;
    int i=ui.track-2;Patch *p=project.patch+i;Detail *d=project.detail+i;
    if(!top)snapshot=heads[i];
    const Head *h=&snapshot;
    int active=h->running&&h->mode==p->mode;
    const Take *t=takes+slots[i];int n=t->n;
    if(p->mode<SUB&&n){
        int changed=ui.flash&&(ui.changed==SELECT||ui.changed==EDIT)&&!ui.detail;
        tag(INSET,5,names[ui.track],changed?ICE:FIRE);label(35,5,BODY,engines[p->mode],PAPER,106);
        for(int q=0;q<3;q++)box(111+q*12,10,9,6,q==i?FIRE:takes[slots[q]].n?ASH:LINE);
        end(RIGHT,7,active?(p->mode==GRAIN&&p->freeze?"FROZEN":"PLAYING"):"STOPPED",active?FIRE:ASH);
    }else{
        tracks();label(7,34,1,engines[p->mode],PAPER,119);
        if(active)end(233,36,"PLAYING",FIRE);
        else end(233,36,h->running?engines[h->mode]:"STOPPED",ASH);
    }
    if(p->mode>=SUB){
        strands(ui.track,8,223,99,43,0);ticks(145);
        if(p->mode==SUB){
            int a=tone_dial(i,0,0),b=tone_dial(i,0,1),c=tone_dial(i,0,2),d=tone_dial(i,0,3);
            box(7,32,226,19,BLACK);
            const char *status=synth_frozen(i)?"FROZEN":active?"PLAYING":"STOPPED";
            label(7,34,1,ui.detail?"SYNTH":timbres[a],PAPER,95);
            if(!ui.detail){txt(95,36,gates[b],FIRE);if(c)txt(130,36,voicings[c],ASH);}
            end(233,36,active&&tone_id(h->tone)!=a&&!synth_frozen(i)?timbres[tone_id(h->tone)]:status,active?FIRE:ASH);
            if(ui.detail){
                knob(0,"VOICE",timbres[a],a,TIMBRES-1);knob(1,"PLAY",gates[b],b,2);
                knob(2,"CHORD",voicings[c],c,3);knob(3,"CYCLE",periods[d],d,3);
                footer("SEL",synth_frozen(i)?"THAW":"FREEZE","OCT+ REC","BAKE");return;
            }
            pair_at(AUX,"ALGO","VOICE","OCT-","MORE");
        }
        int voice=p->mode==SUB?tone_dial(i,0,0):-1;
        const char *k[]={"TONE",voice==ONDES?"VIB":voice>=TAPE_STR?"WEAR":voice>=0&&tone_dial(i,0,1)?"RISE":"DECAY","GLIDE",voice==ONDES?"EXPR":"GAIN"};
        for(int j=0;j<4;j++)dial(j,k[j],project.part[i].macro[j],127,"");
        footer("SEL",active?"STOP":"HEAR","SEQ","STEPS");return;
    }
    if(!n){
        box(0,0,240,240,BLACK);workspace("SAMPLER",names[ui.track]);
        for(int j=0;j<3;j++){
            int x=8+76*j;const Take *slot=&takes[slots[j]];
            edge(x,32,72,48,i==j?FIRE:LINE);mid(x+36,36,BODY,names[2+j],i==j?FIRE:PAPER);
            mid(x+36,59,SMALL,slot->n?number(take_ms(slot,slot->n),1," MS"):"EMPTY",ASH);
        }
        txt(8,92,"LINE",ASH);txt(40,92,id(ui.focus),PAPER);
        const Line *l=&project.bank[ui.focus];
        label(8,110,BODY,l->n?l->text:"WRITE ON VOICE FIRST",PAPER,RIGHT);
        key(8,143,"SELECT","CHOOSE ENGINE");
#ifdef BOARD
        key(8,171,"OCT- REC","USB AUDIO");
#endif
        if(!l->n&&!audio.run)footer("HOME","VOICE","SELECT","MODE");
        else footer("HOME","VOICE","REC",audio.run?"LIVE":"PRINT LINE");return;}
    Slice sl=slice_info(i,d->slice);
    int x=label(8,27,BODY,d->slice?(sl.name?sl.name:"SLICE"):t->origin.n?t->origin.text:"TAKE",PAPER,146);
    if(sl.syllable)txt(x+4,30,num(sl.syllable),FIRE);
    else if(d->slice&&!sl.name)txt(x+4,30,num(d->slice),FIRE);
    end(RIGHT,29,number(take_ms(t,n),1," MS"),ASH);
    source_wave(i,t,h,sl,active);
    if(atmosphere(i)){
        static const char *names_bed[]={"","AURA","HOLLOW","STATIC"};
        box(7,3,226,21,BLACK);tag(8,5,"DRONE",FIRE);txt(60,7,names[ui.track],PAPER);
        key(77,7,"SELECT",names_bed[atmosphere(i)]);
        end(RIGHT,7,active?"HELD":"OFF",active?FIRE:ASH);
        pair_at(AUX,"ALGO","SLICE","OCT+ REC","BAKE");
        dial(0,"POS",p->grain[0],100,"%");knob(1,"PITCH",number(p->pitch-24,1," ST"),p->pitch,48);
        dial(2,"WIDTH",p->grain[3],100,"%");dial(3,"SPACE",project.mix.channel[ui.track].plate,100,"%");
        footer("SEL",active?"STOP":"HEAR","OCT+","DRY CLIP");return;
    }
    if(p->mode==CLIP){
        if(!ui.detail)trio(AUX,74,68,"ALGO","SLICES","OCT+","DRONE","SEQ",can_chop()?"CHOP":"STEPS");
        else {key(INSET,AUX,"SELECT","SLICES");end(RIGHT,AUX,d->auto_gain?"AUTO GAIN":"MANUAL GAIN",ASH);}
        if(ui.detail){
            dial(0,"IN",sl.lo,n,"");dial(1,"OUT",sl.hi,n,"");dial(2,"FADE",d->fade,140,"MS");knob(3,"AUTO",d->autoplay?"PLAY":"OFF",d->autoplay,1);
            footer("EDIT",d->auto_gain?"MANUAL":"AUTO GAIN","SEL","HEAR");return;
        }
        const char *loop[]={"ONCE","LOOP","REV","BOUNCE"};
        dial(0,"IN",take_ms(t,sl.lo),take_ms(t,n),"MS");dial(1,"OUT",take_ms(t,sl.hi),take_ms(t,n),"MS");
        knob(2,"LOOP",loop[p->trim[2]],p->trim[2],3);dial(3,"GAIN",sampler_gain(i),127,"");
    }else{
        if(p->mode==GRAIN){
            if(ui.detail){txt(7,151,"SHARED QUALITY",ASH);end(232,151,grain_quality()==GRAIN_22?"22 KHZ":"44 KHZ",PAPER);
                knob(0,"SCAN",number(d->scan-100,1,"%"),d->scan,200);dial(1,"MIX",d->mix,100,"%");dial(2,"GAP",d->interval,200,"MS");
                knob(3,"QUAL",project.quality==0?"AUTO":project.quality==1?"22K":"44K",project.quality,2);
                footer("SEL",pattern.mode[i]==CONTINUOUS?"END HOLD":"CONTINUOUS","OCT-","HELD");return;
            }else{
                key(8,AUX,"ALGO","SLICE");end(190,AUX,"SCAN",ASH);end(RIGHT,AUX,number(d->scan-100,1,"%"),PAPER);
                dial(0,"POS",p->grain[0],100,"%");dial(1,"SIZE",p->grain[1],200,"MS");dial(2,"DENS",p->grain[2],64,"/S");dial(3,"SPREAD",p->grain[3],100,"%");
            }
        }else{
            int q=stretch_quality[i];
            int source=active?bound((int)h->pos,0,n):p->trim[2]==2?sl.hi:sl.lo;
            txt(8,AUX,"SRC",ASH);txt(35,AUX,number(take_ms(t,source),1," MS"),ICE);
            txt(143,AUX,"OUT",ASH);end(RIGHT,AUX,number(active?h->played/441*10:0,1," MS"),PAPER);
            knob(0,"RATIO",number(8<<p->ratio,1,"X"),p->ratio,2);knob(1,"QUAL",q==0?"AUTO":q==1?"ECO":"HIGH",q,2);
            knob(2,"PITCH",number(p->pitch-24,1," ST"),p->pitch,48);
            int ct=p->cents_lo+p->cents_hi*256;knob(3,"FINE",number(ct-600,1," CT"),ct,1200);
        }
    }
    const char *verb=active?(p->mode==GRAIN?(p->freeze?"RELEASE":"FREEZE"):"STOP"):"HEAR";
    const char *right=p->mode==STRETCH?"OCT+ REC":"OCT-",*what=p->mode==STRETCH?"BAKE":"MORE";
    trio(ACTION_Y,p->mode==STRETCH?56:74,p->mode==STRETCH?86:68,"SEL",verb,"SELECT","MODE",right,what);
}
static void mixer(void){
    Mixer *m=&project.mix;Strip *s=&m->channel[ui.track];
    head(ui.routing?"REBAKE":"MIX",ui.routing?"BEFORE FX":ui.include?"REC + DRY VOICE":"REC - DRY VOICE");
    for(int i=0;i<5;i++){
        int x=8+46*i;Strip *strip=&m->channel[i];int hot=ui.track==i;
        if(hot){box(x,34,40,17,PAPER);contact(FOCUS,i,x,34,40,17);}mid(x+20,36,0,names[i],hot?BLACK:ASH);
        int height=low(22,(int)(meters[i]*74));
        box(x+20,56,1,68,LINE);
        if(height)box(x+20,123-height*3,1,height*3,height>20?ALERT:hot?FIRE:GLASS);
        int tip=120-strip->level*63/100;box(x+37,tip,3,2,hot?ICE:ASH);
        if(ui.routing){
            if(ui.sources&(1<<i))mid(x+20,129,0,strip->flags&MUTED?"MUTED":"IN",strip->flags&MUTED?ALERT:FIRE);
            else if(ui.destination>=0&&ui.destination+2==i){edge(x,127,40,16,STEEL);mid(x+20,129,0,"TO",PAPER);}
        }else if(strip->flags)mid(x+20,129,0,strip->flags&MUTED?"MUTE":strip->flags&SOLOED?"SOLO":"DRY",PAPER);
    }
    mixer_traces();
    if(ui.routing){
        pair_at(AUX,"SELECT","TRACK","EDIT","DONE");
        knob(0,"TO",ui.destination<0?"NONE":names[ui.destination+2],ui.destination,2);
        dial(1,"LEVEL",s->level,100,"%");
        if(ui.destination<0)txt(130,190,"FREE A DESTINATION",ALERT);
        else if(!ui.sources)txt(130,190,"ADD A SOURCE",ASH);
        else txt(130,190,"SELECTED ONLY",ASH);
        footer("SEL",ui.sources&(1<<ui.track)?"REMOVE":"ADD","REC","BAKE");return;
    }
    pair_at(AUX,"EDIT","SOURCES","OCT+ REC",ui.include?"NO VOICE":"+ VOICE");
    dial(0,"LEVEL",s->level,100,"%");knob(1,"PAN",s->pan==100?"MID":number(mag(s->pan-100),1,s->pan<100?"L":"R"),s->pan,200);
    dial(2,"DELAY",s->delay,100,"%");dial(3,"PLATE",s->plate,100,"%");
    if(ui.detail)footer("SEL","CLEAR SOLO","OCT-","HELD");
    else footer("SEL",s->flags&MUTED?"UNMUTE":"MUTE","OCT+ SEL",s->flags&SOLOED?"UNSOLO":"SOLO");
}
static void effects(void){
    Mixer *m=&project.mix;Strip *s=m->channel+ui.track;
    tracks();label(7,34,1,ui.bus==2?"FILTER":ui.bus==3?"DELAY":"PLATE",PAPER,120);
    if(ui.bus==4&&m->hold)end(233,36,"FROZEN",FIRE);
    else if(s->flags&BYPASS)end(233,36,"FX OFF",ASH);
    box(8,142,224,1,LINE);
    if(ui.bus==2){
        const char *kind[]={"OFF","LOW","HIGH","BAND"};
        if(meters[ui.track]>.0001f)strands(ui.track,8,223,96,39,1);
        for(int j=0;j<224;j++){
            int d=j-s->cut*22/10,a=mag(d),drop=!s->type?0:s->type==1?high(0,d):s->type==2?high(0,-d):a;
            int y=89+low(53,drop/2)-(s->type?s->res*high(0,20-a)/95:0);dot(8+j,y,PAPER);
        }
        if(s->type)box(8+s->cut*22/10,65,1,78,FIRE);
        knob(0,"TYPE",kind[s->type],s->type,3);dial(1,"CUT",s->cut,100,"%");dial(2,"RES",s->res,100,"%");
    }else if(ui.bus==3){
        strands(TRACE_REC,8,223,99,39,1);
        float level=74;
        for(int x=13;x<230;x+=10+m->time/2){box(x,142-(int)level,1,(int)level,x==13?FIRE:PAPER);level*=m->feedback*.01f;}
        const char *mode[]={"FREE","CLOCK","COMB"};txt(8,151,mode[m->sync],FIRE);end(232,151,m->ping?"PING PONG":"STEREO",ASH);
        if(ui.detail){knob(0,"ROUTE",m->ping?"PING":"STEREO",m->ping,1);knob(1,"MODE",mode[m->sync],m->sync,2);dial(2,"WIDTH",m->width,100,"%");dial(3,"RTN",m->echo,100,"%");}
        else{
            dial(0,"SEND",s->delay,100,"%");
            char ms[]={'0'+(10+m->time)/100,'0'+(1+m->time/10)%10,'.','0'+m->time%10,'M','S',0};
            knob(1,"TIME",m->sync==2?ms+(ms[0]=='0'):num(m->time),m->time,100);
            dial(2,"FB",m->feedback,90,"%");dial(3,"TONE",m->tone,100,"%");
        }
    }else{
        strands(TRACE_REC,8,223,99,39,0);
        if(ui.detail){dial(0,"RTN",m->return_level,100,"%");dial(1,"TONE",m->bright,100,"%");dial(2,"MOD",m->mod,100,"%");dial(3,"FEED",m->feed,100,"%");}
        else{dial(0,"SEND",s->plate,100,"%");dial(1,"DECAY",m->decay,100,"%");dial(2,"DAMP",m->damp,100,"%");dial(3,"PRE",m->pre,80,"MS");}
    }
    footer("SEL",ui.bus==4?(m->hold?"RELEASE":"FREEZE"):s->flags&BYPASS?"FX ON":"FX OFF",ui.bus==2?"FX":"OCT-",ui.bus==2?"NEXT":"MORE");
}
#ifdef RAMBLE_LINK
static const char *person(int i){return i?number(i,2,""):"HOST";}
static int free_seats(const Duet *d){
    int n=0;
    for(int i=0;i<DUET_CLIENTS;i++)n+=duet_state(d,i)==PEER_EMPTY;
    return n;
}
static void roster_page(const Session *r){
    const Duet *d=&r->sync;
    static const char *state[]={"OPEN","PENDING","SYNCING","LOCKED","JOINING","LIVE"};
    head("ROSTER",number(free_seats(d),1," FREE"));
    txt(11,34,"ID",ASH);txt(47,34,"GUEST",ASH);end(164,34,"AGE MS",ASH);end(227,34,"RTT MS",ASH);
    for(unsigned i=0;i<DUET_CLIENTS;i++){
        const DuetClient *c=d->clients+i;
        int y=50+29*i,hot=i==r->seat,fg=hot?BLACK:PAPER,s=duet_state(d,i);
        if(hot){box(7,y,226,26,PAPER);contact(FOCUS,i,7,y,226,26);}
        int age=duet_age(d,i,r->frames),rtt=duet_rtt(d,i);
        txt(11,y+7,s?person(c->label):"--",fg);
        txt(47,y+7,s==PEER_LOCKED&&(c->flags&4)?"READY":state[s],hot?BLACK:s==PEER_PENDING?FIRE:s?PAPER:DIM);
        end(164,y+7,age<0?"-":num(age),age>400?ALERT:fg);
        end(227,y+7,rtt<0?"-":num(rtt),fg);
    }
    rule(169);
    int s=duet_state(d,r->seat);
    if(s){
        const DuetClient *c=d->clients+r->seat;
        if(s==PEER_PENDING)txt(8,175,"EXIT TO APPROVE",FIRE);
        else if(s==PEER_SYNC)txt(8,175,c->ready?"ACQUIRING CLOCK":"WAIT FOR GUEST",ICE);
        else{txt(8,175,"DRIFT",ASH);txt(46,175,number(c->skew,1," FRAMES"),ICE);}
        right_key(175,"ENV","REMOVE");
    }else txt(8,175,"AVAILABLE SEAT",ASH);
    pair_at(198,"SELECT","SEAT","OCT+","KEY");
    footer("ARP","LOG","HOME","BACK");
}
static void session_confirm(const Session *r){
    int kick=!!r->kick;
    head("SESSION","HOST");
    mid(120,58,BODY,kick?"REMOVE GUEST?":"END SESSION?",PAPER);
    if(kick)mid(120,88,TITLE,person(r->kick),FIRE);
    else mid(120,90,SMALL,"ALL GUESTS DISCONNECT",FIRE);
    mid(120,137,SMALL,"LOCAL PROJECTS STAY INTACT",ASH);
    int remaining=bound((int32_t)(r->confirm_until-r->frames),0,4*RATE);
    rule(181);box(7,181,226*remaining/(4*RATE),1,FIRE);
    footer("HOME","CANCEL","SEL",kick?"REMOVE":"END SESSION");
}
static void approval_page(const Duet *d){
    int host=d->role==HOST,approve=host?!!d->pending:!d->consent;
    int guest=host?d->pending:d->me;
    if(host&&!guest)for(int i=0;i<DUET_CLIENTS;i++)if(duet_state(d,i)==PEER_SYNC){guest=d->clients[i].label;break;}
    head("PAIR",host?"HOST":"GUEST");
    txt(8,37,"GUEST",ASH);txt(51,37,guest?person(guest):"-",PAPER);
    if(host)right_key(37,"ARP","ROSTER");
    mid(120,72,SMALL,"MATCH BOTH SCREENS",ASH);
    mid(120,94,TITLE,number((d->self^d->peer)&4095u,4,""),PAPER);
    mid(120,136,BODY,approve?"APPROVE PLAYER?":host?"WAIT FOR GUEST":"WAIT FOR HOST",FIRE);
    if(!approve)mid(120,163,SMALL,"SYNCING CLOCK",ASH);
    key(8,194,"EDIT",host?"END":"LEAVE");
    if(approve)footer("HOME","BACK","SEL","APPROVE");
    else one_key("HOME","BACK");
}
static void cue_cell(int x,int w,const char *name,int bars){
    if(bars<0)return;
    if(!bars){box(x,51,w,17,FIRE);mid(x+w/2,53,SMALL,name,BLACK);return;}
    edge(x,51,w,17,STEEL);txt(x+4,53,name,ICE);end(x+w-4,53,number(bars,1,"B"),PAPER);
}
static void session_clock(const Session *r){
    const Duet *d=&r->sync;int host=d->role==HOST;
    if(d->armed){
        int ahead=bound((int32_t)(d->deadline-r->frames),0,10*RATE);
        txt(8,34,d->request?"JOIN QUEUED":"START QUEUED",FIRE);
        end(232,34,number(ahead*10/441,1," MS"),PAPER);
        txt(8,53,number(d->bpm,1," BPM"),ASH);end(205,53,"BAR",ASH);end(232,53,number(d->turn+1,2,""),ICE);
    }else if(d->playing){
        int bar=d->turn+1;
        if(host)key(8,33,"K1",number(d->bpm,1," BPM"));else txt(8,33,number(d->bpm,1," BPM"),PAPER);
        txt(93,33,"BAR",ASH);txt(119,33,number(bar,2,""),PAPER);
        end(232,33,d->break_at==d->turn+1?"VOICE REST":duet_speaks(d,d->turn)?"YOUR TURN":"THEIR TURN",FIRE);
        int brk=(int)d->break_at-bar,drop=(int)d->drop_at-bar;
        cue_cell(7,72,"BREAK",brk);cue_cell(83,68,"DROP",drop);
        if(d->tempo_at)cue_cell(155,78,number(d->next_bpm,1," BPM"),(int)d->tempo_at-bar);
        else if(d->join_at)cue_cell(155,78,"JOIN",(int)d->join_at-bar);
        else if(d->fill_request)cue_cell(155,78,"ASK FILL",0);
        else if(d->fill_at)cue_cell(155,78,"FILL",(int)d->fill_at-bar);
        else if(brk<0&&drop<0){
            int ahead=log_next_turn();
            txt(8,53,"NEXT TURN",ASH);txt(70,53,number(ahead,1,ahead==1?" BAR":" BARS"),ICE);
            end(232,53,number(log_peers(),1," LINKED"),ASH);
        }
    }else if(host){
        int n=duet_ready_count(d);
        txt(8,34,number(n,1," READY"),n?FIRE:ASH);end(232,34,number(log_peers(),1," LINKED"),PAPER);
        txt(8,53,number(project.bpm,1," BPM"),PAPER);end(232,53,n?"2 SEC COUNT-IN":"WAIT FOR READY",ASH);
    }else{
        txt(8,34,d->request?"JOIN REQUESTED":d->live?"SESSION LIVE":d->willing?"READY":"LOCKED",FIRE);
        end(232,34,number(d->rtt*10/441,1," MS RTT"),ASH);
        txt(8,53,d->request?"WAIT FOR DOWNBEAT":d->live?"JOIN ON A BAR":d->willing?"WAIT FOR START":"PRESS PLAY WHEN READY",PAPER);
    }
}
static void share_row(int host,int copy){
    const char *verb=log_shared()?"UNSHARE":"SHARE";
    const char *button=host?"ARP":"EDIT",*target=host?"ROSTER":"LEAVE";
    if(copy)trio(197,74,72,"REC",verb,"SEL","COPY",button,target);
    else pair_at(197,"REC",verb,button,target);
}
static void session_page(void){
    Session *r=&session;Duet *d=&r->sync;
    int host=d->role==HOST;
    if(r->ending||r->kick){session_confirm(r);return;}
    if(r->roster&&!d->left){roster_page(r);return;}
    if(!r->error&&!d->left&&r->stage==LINKED&&!r->show_key&&(d->pending||!d->locked)){
        approval_page(d);return;
    }
    head(d->locked&&!r->show_key?"SESSION LOG":"SESSION",!d->role?"LOCAL":d->left?"OFFLINE":host?"HOST":"GUEST");
    if(!d->role){
        for(int i=0;i<2;i++){
            int y=50+54*i,focus=(int)r->choice==i;
            if(focus){box(7,y,226,41,PAPER);contact(FOCUS,i,7,y,226,41);}
            label(15,y+11,1,i?"JOIN":"HOST",focus?BLACK:PAPER,100);
            end(223,y+14,i?"FIND A PLAYER":"START A GROUP",focus?BLACK:ASH);
        }
        mid(120,176,0,"DIRECT WI-FI",ASH);footer("SELECT","CHOOSE","SEL","OPEN");return;
    }
    if(r->error||d->left){
        const char *why=r->error==NET_KEY?"CHECK PAIR KEY":r->error==NET_TIMEOUT?"NO RESPONSE":r->error==NET_WRONG_ROOM?"HOST CHANGED":r->error==NET_PORT?"PORT BUSY":"WI-FI FAILED";
        mid(120,83,BODY,r->error?why:d->reason==LINK_REMOVED?"REMOVED BY HOST":d->reason==LINK_ENDED?"SESSION ENDED":"LINK LOST",FIRE);
        mid(120,122,SMALL,audio.run?"PLAYING LOCALLY":"LOCAL CLOCK",PAPER);
        footer("EDIT","RESET","SEL",host?"NEW HOST":"RESCAN");return;
    }
    if(r->stage==FIND){
        mid(120,58,SMALL,"NEARBY HOSTS",ASH);
        if(r->found){
            cap(20,88,200,30,PAPER,0);mid(120,94,BODY,r->name,BLACK);
            end(105,134,num(r->selected+1),FIRE);mid(120,134,SMALL,"/",ASH);txt(135,134,num(r->found),ASH);
            key(8,181,"SELECT","BROWSE");footer("PLAY","RESCAN","SEL","ENTER KEY");
        }else{
            mid(120,98,BODY,r->scanning?"SCANNING":"NO HOST FOUND",PAPER);
            if(r->scanning)one_key("EDIT","CANCEL");else footer("EDIT","CANCEL","SEL","RESCAN");
        }return;
    }
    if(r->stage==KEY||r->stage==CONNECT||r->show_key){
        mid(120,54,1,r->name,PAPER);
        if(r->stage==KEY||d->role==HOST){
            mid(120,85,SMALL,host&&!r->show_key?(r->bound?"HOLD OCT+ FOR KEY":"STARTING WI-FI"):"PAIR KEY",ASH);
            if(!host||r->show_key)for(unsigned j=0;j<12;j++){
                int x=13+76*(j/4)+15*(j%4),focus=!host&&j/4==r->group;
                if(focus&&!(j%4))box(x-5,106,65,27,PAPER);
                glyph(x,111,BODY,r->pass[j]?upper_ascii(r->pass[j]):'_',focus?BLACK:FIRE);
                if(!host&&j==r->typed)box(x,135,10,2,FIRE);
            }
            if(!host){
                mid(120,155,SMALL,"K1-K4   SET CHARACTERS",ASH);
                pair_at(181,"SELECT","GROUP","OCT-","DEL");
                footer("HOME","BACK","SEL",r->group==2?"JOIN":"NEXT");return;
            }
            mid(120,173,0,number(free_seats(d),1," SLOTS FREE"),ASH);
        }else mid(120,132,0,"CONNECTING",FIRE);
        footer("EDIT",host?"END":"LEAVE","HOME","BACK");return;
    }
    if(r->preview){
        txt(9,43,"SHARE LINE",PAPER);txt(89,43,id((int)r->preview-1),FIRE);
        end(233,43,number(log_peers(),1," PEERS"),ASH);
        const char *s=r->outgoing.text;int x=8,y=82;
        for(unsigned j=0;j<r->outgoing.n;j++){
            if(x+type1[idx(s[j])].advance>232){x=8;y+=19;}
            x+=glyph(x,y,1,s[j],PAPER);
        }
        txt(8,178,"SHARE THIS VERSION AND LOG PLAYS?",ASH);
        footer("HOME","CANCEL","SEL","CONFIRM");return;
    }
    int total=log_count(),scroll=log_scroll();
    if(host)key(107,7,"EDIT","END");else{txt(105,7,"YOU",ASH);txt(133,7,person(log_me()),PAPER);}
    session_clock(r);
    if(d->playing){
        /* Pin the queued reference: subsequently arriving entries must not
           make the display promise a different answer. */
        const LogEntry *line=d->answer?&d->rights[LOG_BANK].line:duet_line(d,scroll);
        if(line){
            int x=txt(8,74,d->answer?"QUEUED":line->verb==LOG_PLAY?"PLAY":"NEW",d->answer?FIRE:ASH);
            txt(x+6,74,person(line->performer),PAPER);txt(111,74,"BY",ASH);txt(130,74,person(line->creator),PAPER);
            if(!d->answer)end(232,74,number(scroll+1,2,""),ASH);
            if(d->answer)edge(8,92,224,25,FIRE);else cap(8,92,224,25,FIRE,0);
            label(13,96,BODY,line->text,d->answer?FIRE:BLACK,227);
        }else mid(120,94,BODY,"REC TO SHARE A LINE",PAPER);
        strands(0,8,223,131,12,1);
        pair_at(AUX,"K2",voices[d->answer_voice],"K3",answer_shapes[d->answer_shape]);
        rule(166);
        if(d->answer||(line&&line->creator!=d->me&&line->ref>d->floor))cell_at(INSET,175,PAIR_W,"LFO",d->answer?"CANCEL":"ANSWER");
        else if(d->answer_live)txt(8,175,"ANSWER LIVE",FIRE);
        else if(total>1)cell_at(INSET,175,PAIR_W,"SELECT","LOG");
        else if(line&&line->ref<=d->floor)txt(8,175,"RESHARE FIRST",ASH);
        cell_at(RIGHT-PAIR_W,175,PAIR_W,"ENV","FILL");
        share_row(host,!d->answer&&line&&line->creator!=d->me);
        if(host)three_keys("SEQ","BREAK","FX","DROP","PLAY","STOP");
        else footer("HOME","BACK","PLAY","STOP");
        return;
    }
    if(!total){mid(120,88,BODY,"NO SHARED LINES",PAPER);mid(120,116,SMALL,"REC PREVIEWS YOUR LINE",ASH);}
    if(total&&scroll<total){
        int who=log_creator(scroll),play=log_performer(scroll);
        int x=txt(8,76,play<0?"CREATED BY":"PLAY",ASH);txt(x+5,76,person(play<0?who:play),PAPER);
        if(play>=0){txt(88,76,"AUTHOR",ASH);txt(130,76,person(who),PAPER);end(208,76,"BAR",ASH);end(232,76,number(log_bar(scroll)+1,2,""),PAPER);}
        box(7,94,226,25,FIRE);contact(FOCUS,scroll,7,94,226,25);
        label(11,98,BODY,log_text(scroll),BLACK,229);
        if(total>1){key(8,126,"SELECT","LOG");end(204,126,number(scroll+1,2," /"),ASH);end(232,126,number(total,2,""),ASH);}
    }
    rule(148);txt(8,153,"LINE",ASH);txt(41,153,id(ui.focus),PAPER);
    end(232,153,d->failed?"REFUSED":d->out.verb?"PENDING":log_shared()?"SHARED":r->copied?"COPIED / PRIVATE":"PRIVATE",FIRE);
    label(8,169,SMALL,project.bank[ui.focus].text,PAPER,230);
    share_row(host,total&&log_creator(scroll)!=log_me());
    const char *play=d->armed?"STOP":host?"START":d->request?0:d->live?"JOIN LIVE":d->willing?"UNREADY":"READY";
    const char *button=host?"OCT+":"HOME",*verb=host?"KEY":"BACK";
    if(play&&(!host||d->armed||duet_ready_count(d)))footer(button,verb,"PLAY",play);
    else one_key(button,verb);
}
#endif
static void status_line(const char *text,int ink){
    box(0,ACTION_RULE+1,240,240-ACTION_RULE-1,BLACK);rule(ACTION_RULE);
    mid(120,ACTION_Y,SMALL,text,ink);
}
static void message(void){
#ifdef BOARD
    if(ui.notice>=SAVE_INTERRUPTED&&ui.notice<=SAVE_QUIET){
        const char *status[]={"SAVE INTERRUPTED","READ ONLY / SAVE BLOCKED","SAVING PROJECT","SAVE WAITING FOR QUIET"};
        status_line(status[ui.notice-SAVE_INTERRUPTED],ui.notice<=SAVE_PROTECTED?ALERT:FIRE);
        return;
    }
    const char *midi_text=musical_message();
    if(midi_text){
        if(ui.notice==MUSIC_TO_HOST||ui.notice==MUSIC_TO_DEVICE){
            box(0,149,240,91,BLACK);rule(149);
            txt(7,161,ui.notice==MUSIC_TO_HOST?"USB HOST / EXTERNAL POWER":"USB DEVICE",FIRE);
            txt(7,185,"CURRENT USB CONNECTION ENDS",PAPER);footer("HOME","CANCEL","SEL","CONFIRM");
        }else status_line(midi_text,FIRE);return;
    }
#endif
    if(ui.notice==CONFIRM){
        box(6,153,228,86,BLACK);rule(154);
        if(ui.replace>=0){
            int src=ui.replace_source;
            txt(8,162,"REPLACE TRACK",FIRE);txt(117,162,names[ui.replace+2],PAPER);
            end(232,162,src>=0?names[src+2]:src==-3?"USB":src==GROUP_FEED?"GROUP":src==DRUM_FEED?"DRUMS":src==SOURCE_FEED?"SOURCE":src==-2?"MIX":"VOICE",ASH);
            int i=ui.replace;
            label(8,185,1,takes[slots[i]].n?takes[slots[i]].origin.text:project.patch[i].mode==SUB?timbres[tone_dial(i,0,0)]:engines[project.patch[i].mode],PAPER,232);
            footer("HOME","CANCEL","REC","REPLACE");
        }else{
            txt(8,164,ui.clear==1?"CLEAR SHARED PHRASE?":"MAKE THIS BAR A REST?",FIRE);
            footer("HOME","CANCEL","OCT- SEL","CONFIRM");
        }return;
    }
    if(ui.notice==READY&&ui.track>=2){
        box(138,4,96,19,BLACK);end(RIGHT,7,"TAKE READY",FIRE);return;
    }
    const char *words[]={"","PROJECT SAVED","SAVE FAILED","PROJECT LOADED","FULL","NO SIGNAL","TAKE READY","BUSY","PLAY FIRST","LIMIT","LINE CUT","","TYPE A LINE"};
    if(ui.notice>0&&ui.notice<=NO_WORDS)status_line(words[ui.notice],FIRE);
}
/* A momentary reference, not a second selection cursor. The first card
   follows the current task; the others cover routes off that page. */
static void control_map(void){
    static const char *const cards[][7]={
        {"SPEECH","SELECT    CHOOSE LINE","ALGO      CHANGE VOICE","ENV       WRITE NEW LINE","EDIT      CHANGE WORDS","SEL       SPEAK ONCE","REC       CAPTURE TO CLIP"},
        {"FIND A PAGE","PRESET    TRACK FROM HOME","ARP       PHRASES ON VOICE","SEQ       SONG ON VOICE","GLO       MIXER","FX        FILTER / DELAY / PLATE","LFO       MORPH ON TRACK"},
        {"MAKE A BEAT","EDIT      WRITE ON VOICE","SEQ       LOOP DRAFT WITH BEAT","ARP       ADD DRAFT AS NEW BAR","PRESET    DRUMS FROM HOME","SELECT    KICK / SNARE / HAT","WHITE     TOGGLE STEPS"},
        {"TOOLS","OCT+ ARP     SOURCES","OCT+ EDIT    SCOPE","OCT+ SAVE    PROJECTS","OCT- GLO     SESSION","OCT+ FX      CLOCK","OCT+ HOME    USB ROLE"},
        {"WRITE","KEYS      A-Z THEN SPACE","PRESETS   MOVE CURSOR","ALGO      CHANGE VOICE","OCT- ENV  UNDO","ARP       ADD LINE TO SONG","SEQ       LOOP WITH BEAT"},
        {"ARRANGE","SELECT    ROW   PRESET  TRACK","K1        CHOOSE LINE OR PART","ALGO      SECTION NAME","LFO       LOOP SONG","OCT- FX   PAUSE ROW","OCT- ENV  UNDO"},
        {"PHRASES","SELECT    CHOOSE LINE","SEL       WRITE OR EDIT","PLAY      LOOP WITH BEAT","ENV       COPY TO FREE LINE","OCT- SEL  CLEAR WITH REVIEW","OCT- ENV  UNDO"},
        {"RHYTHM","SELECT    DRUM LANE","WHITE     TOGGLE STEPS","K2 K3     REPLACE PATTERN","K4        CHANGE KIT ONLY","OCT- ENV  UNDO","OCT- SEQ  EUCLID"},
        {"PLAY A TAKE","SELECT    CLIP / GRAIN / STRETCH","ALGO      WORD OR SYLLABLE","SEL       PLAY / FREEZE GRAIN","OCT-      MORE CONTROLS","SEQ       WRITE STEPS","OCT+ REC  BAKE TO NEXT TAKE"},
        {"SYNTH","SELECT    ENGINE","ALGO      SYNTH VOICE","OCT-      MORE CONTROLS","SEQ       WRITE STEPS","ENV       ENVELOPE","ARP       ARPEGGIATOR"},
        {"SEQUENCE","PRESET    TRACK","OCT- SEQ  EUCLID / ORBIT / GATE","OCT+ SEL  ACTIVATE RUNNER","ENV       ENVELOPE ON A B C","ARP       ARPEGGIATE ON A B C","EDIT      BACK"},
        {"MIX","SELECT    CHANNEL","SEL       MUTE OR UNMUTE","OCT+ SEL  SOLO","OCT- SEL  CLEAR ALL SOLOS","REC       MIX WITH EFFECTS","EDIT      PRINT CHOSEN TRACKS"},
        {"EFFECTS","PRESET    CHANNEL","SELECT    EFFECT","OCT-      DELAY OR PLATE DETAIL","SEL       BYPASS OR FREEZE PLATE","GLO       MIXER","HOME      VOICE"},
        {"MORPH","PRESET    CHANNEL","SELECT    TARGET","EDIT      SET A","OCT- EDIT  SET B","OCT- SEL  HOLD OR RELEASE","LFO       BACK"},
        {"SOURCES","SELECT    BROWSE","SEL       AUDITION","EDIT      FAVOURITE","OCT-      MONITOR CONTROLS","REC       RECORD DRY SOURCE","HOME      BACK"},
        {"PRINT PARTS","SELECT    CHANNEL","SEL       INCLUDE OR REMOVE","K1        DESTINATION","K2        LEVEL","REC       PRINT BEFORE RETURNS","HOME      CANCEL"},
        {"STEPS","WHITE     SET OR TOGGLE STEP","OCT- KEY  ERASE A CLIP STEP","ALGO      SLICE OR SYNTH VOICE","SEL       ENABLE OR MUTE","OCT- ENV  UNDO","SEQ       BACK"}
    };
    int i=ui.map-1;
    if(!i)i=browser.open?14:ui.routing?15:ui.morph?13:ui.pattern?10:ui.bus==1?11:ui.bus?12:
        ui.song?5:ui.bank?6:ui.steps?16:ui.track==1?7:ui.track>=2?(project.patch[ui.track-2].mode<SUB?8:9):ui.edit?4:0;
    head(cards[i][0],number(ui.map,1," / 4"));
    for(int j=1;j<=6;j++){
        const char *s=cards[i][j];char k[12];int n=0,y=15+25*j;
        while(n<11&&s[n]&&!(s[n]==' '&&s[n+1]==' ')){k[n]=s[n];n++;}
        k[n]=0;s+=n;while(*s==' ')s++;
        control(INSET,y,RIGHT-INSET,64,k,s);
    }
    rule(190);mid(120,196,SMALL,"BOTH OCTAVES   PANIC",ASH);
    footer("SELECT","PAGE","OCT+",
#ifdef BOARD
        "RELEASE"
#else
        "BACK"
#endif
    );
}
static uint16_t *compose_band(unsigned ms,int offset){
    top=offset;now=ms&0x7fffffffu;
    if(!offset){
        unsigned page=audio.record>=0?100:ui.scope?101:ui.morph?102:ui.pattern?ui.pattern:
            ui.bus?110+ui.bus:ui.song?121:ui.bank?122:ui.grid?123:ui.edit?124:ui.steps?125:
            ui.track<2?ui.track:10+project.patch[ui.track-2].mode;
#ifdef RAMBLE_LINK
        if(session.page)page=140+session.stage+session.roster*8;
#endif
        begin_exposure(ms,page);
        traces=trace_snapshot();
        if(traces)for(int lane=0;lane<TRACE_LANES;lane++)register_trace(lane);
        vowel=voice_formant();
        /* Text and sampler views only read their own source/transport. */
        scope=ui.scope&&audio.record<0?scope_snapshot():0;
        unsigned dt=ms-last;last=ms;if(dt>150)dt=16;
        ui.age=high(0,ui.age-(int)dt);ui.flash=high(0,ui.flash-(int)dt);if(!ui.age)ui.notice=0;}
    box(0,0,240,240,0);
    if(ms>=STARTUP_MS)ui.skip=1;
    if(!ui.skip&&(ui.reduce||ms<HANDOFF_MS)){boot(now);return pixels;}
    if(ui.map&&audio.record<0){control_map();return pixels;}
#ifdef RAMBLE_LINK
    if(session.page){session_page();residue();return pixels;}
    if(session.sync.role){box(0,0,240,1,LINE);box(0,0,session.sync.locked?step():9,2,session.sync.left?ALERT:FIRE);}
#endif
    if(audio.record>=0)recording_page();
    else if(ui.manage)project_page();
    else if(browser.open)sources_page();
    else if(ui.scope)scope_page();
    else if(ui.morph)morph_page();
    else if(ui.pattern)pattern_page();
    else if(ui.bus==1)mixer();
    else if(ui.bus)effects();
    else if(ui.song)song_page();
    else if(ui.bank)bank();
    else if(ui.steps||ui.track==1)row();
    else if(ui.track>=2)instrument();
    else voice();
    if(!ui.scope)residue();
    if(ui.notice)message();
    if(!ui.skip)boot(now);
    return pixels;
}
/* Filter the beam across the LCD pixels. These quadratic weights add to
   256 across a five-row period, with continuous slope at the handoff. */
static int beam_weight(int sweep,int line){
    int d=mag(sweep-512*(line%5));
    d=low(d,2560-d);
    if(d<=256)return 192-((d*d+512)>>10);
    int tail=high(0,768-d);
    return (tail*tail+1024)>>11;
}
uint16_t *draw_band(unsigned ms,int offset){
    uint16_t *p=compose_band(ms,offset);
    if(ui.skip)battery();
    /* Absolute screen phase keeps all three LCD strips in registration. */
    int sweep=ms%2560u;
    for(int y=0;y<H;y++){
        uint16_t *row=p+y*240;unsigned prev=0;
        int line=offset+y,light=ui.reduce?0:beam_weight(sweep,line);
        for(int x=0;x<240;x++){
            unsigned v=row[x],next=x<239?row[x+1]:0;
            if(!v){
                unsigned energy=((prev|next)&0x7e0)>>5;
                if(energy>40){unsigned fringe=energy>>4;row[x]=((fringe>>1)<<5)|fringe;}
            }else if(light){
                /* Add cyan only. Scale the sweep to each gun's headroom
                   before rounding so pale glyphs don't clip and hold.
                   Fixed spatial thresholds spread small changes over strokes. */
                int g=(v>>5)&63,b=v&31;
                /* Treat both edges of an action as one column. Offset the
                   two guns so they do not jump to the next level together. */
                int edge=line>=ACTION_Y-2&&(v==ASH||v==FIRE)&&(prev!=v||next!=v);
                int col=edge?0:x;
                int q=(col*97+line*53)&255;
                int dg=(low(8,low(g>>1,63-g))*light+q)>>8;
                int db=(low(4,low(b>>1,31-b))*light+((col*71+line*109)&255))>>8;
                row[x]=v+(dg<<5)+db;
            }
            prev=v;
        }
    }
    return p;
}
uint16_t *draw(unsigned ms){return draw_band(ms,0);}
