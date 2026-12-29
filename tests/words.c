#undef NDEBUG
#include "core.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Fixed synthetic tasks. Exercise the actual editor (including any reranking
   between suggest and SELECT). Start each task on a fresh factory project. */
typedef struct { const char *before,*target; unsigned typed; } Task;
static const Task prefixes[]={
    {"","HELLO",2},{"","THERE",2},{"","THANKS",2},{"","TONIGHT",2},
    {"","BECAUSE",2},{"","PLEASE",1},{"","BEAUTIFUL",3},{"","FRIENDS",2},
    {"","SOMETHING",2},{"","WHERE",2},{"","ALWAYS",2},{"","MAYBE",2},
    {"","TOMORROW",3},{"","REALLY",2},{"","TOGETHER",2},{"","DON'T",2},
    {"","SOUND",2},{"","VOICE",1},{"","RECORD",2},{"","RHYTHM",2},
    {"","SYNTH",2},{"","MICROPHONE",2},{"","ECHO",1},{"","SEQUENCE",2},
    {"","CHORUS",2},{"","SIGNAL",2},{"","FREQUENCY",2},{"","STRETCH",2},
    {"","HARMONY",2},{"","SPEAK",2},{"","VOLUME",2},{"","DANCE",1},
    {"I ","WANT",1},{"YOU ","KNOW",1},{"LET'S ","GO",1},{"GOOD ","EVENING",1},
    {"CAN YOU ","HEAR",1},{"I'M ","READY",1},{"TURN THE ","LIGHTS",1},{"IN THE ","MIDDLE",1},
    {"THE ","BEAT",1},{"PLAY THE ","BASS",1},{"TO THE ","RHYTHM",1},{"CHECK THE ","LEVELS",2},
    {"OPEN THE ","WINDOW",1},{"IS IT ","WORKING",1},{"MY ","FAVORITE",2},{"AT ","MIDNIGHT",1}
};
static const Task next[]={
    {"HELLO ","WORLD",0},{"GOOD ","MORNING",0},{"HOW ARE ","YOU",0},{"WHAT'S ","YOUR",0},
    {"I ","THINK",0},{"ARE YOU ","THERE",0},{"I DON'T ","KNOW",0},{"DO YOU ","REMEMBER",0},
    {"HAVE YOU ","EVER",0},{"I WANT ","TO",0},{"IT'S ","TIME",0},{"WE CAN ","MAKE",0},
    {"THANK YOU ","FOR",0},{"SEE YOU ","LATER",0},{"I LOVE ","YOU",0},{"LET ME ","KNOW",0},
    {"COME ","BACK",0},{"CALL ME ","WHEN",0},{"TAKE ME ","HOME",0},{"TO THE ","CITY",0},
    {"IN THE ","MORNING",0},{"OUT OF ","TIME",0},{"OUTSIDE THE ","WINDOW",0},{"ALL ","NIGHT",0},
    {"CAN YOU ","HEAR",0},{"HEAR ","ME",0},{"ONE MORE ","TIME",0},{"TWO THREE ","FOUR",0},
    {"SAY IT ","AGAIN",0},{"LISTEN TO ","THE",0},{"MAKE SOME ","NOISE",0},{"SING ","ALONG",0},
    {"TURN IT ","UP",0},{"TURN THE ","VOLUME",0},{"DROP THE ","BEAT",0},{"PLAY THE ","SONG",0},
    {"FEEL THE ","BASS",0},{"ON THE ","FLOOR",0},{"DANCE ","WITH",0},{"PRESS ","PLAY",0},
    {"MIC ","CHECK",0},{"SOUND ","CHECK",0},{"RECORD A ","SAMPLE",0},{"LOOP THE ","VOICE",0},
    {"THE SIGNAL ","RETURNS",0},{"SEND IT ","BACK",0},{"OVER AND ","OVER",0},{"FADE ","OUT",0}
};

static void measure(const Task *tasks,unsigned count){
    unsigned first=0,three=0,hits=0,manual=0,cost=0;
    for(unsigned i=0;i<count;i++){
        Task t=tasks[i];
        init();action(NEXT,2);
        for(const char *p=t.before;*p;p++)action(TYPE,*p);
        for(unsigned j=0;j<t.typed;j++)action(TYPE,t.target[j]);
        unsigned n=ui.choices.count,keys=(unsigned)strlen(t.target)-t.typed+1;
        manual+=keys;
        for(unsigned j=0;j<n;j++)if(!strcmp(ui.choices.word[j],t.target)){
            hits++;first+=j==0;three+=j<3;
            /* From this cursor: one gesture per remaining letter and space,
               or shortest wrapped SELECT detents plus one press. */
            unsigned turn=j<n-j?j:n-j;
            if(turn+1<keys)keys=turn+1;
            if(turn)action(SELECT,j==turn?(int)turn:-(int)turn);
            assert((unsigned)ui.choice==j);
            action(ACCEPT,1);
            const Line *l=&project.bank[ui.focus];
            size_t a=strlen(t.before),b=strlen(t.target);
            assert(l->n==a+b+1&&ui.caret[ui.focus]==l->n&&l->text[a+b]==' ');
            assert(!memcmp(l->text,t.before,a)&&!memcmp(l->text+a,t.target,b));
            break;
        }
        cost+=keys;
    }
    printf("%s: %u tasks, top1 %u, top3 %u, any %u, gestures %u/%u (saved %u)\n",
           tasks->typed?"prefix":"next",count,first,three,hits,cost,manual,manual-cost);
}
int main(void){
    measure(prefixes,sizeof prefixes/sizeof *prefixes);
    measure(next,sizeof next/sizeof *next);
}
