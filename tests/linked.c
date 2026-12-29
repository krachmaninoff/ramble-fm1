#include "core.h"
#include "duet.h"
static Pulse wire;
void setup(unsigned role){
    init();duet_open(&session.sync,role==HOST?HOST:GUEST,role==HOST?10003:3710+role);
    session.page=1;session.stage=CONNECT;ui.skip=1;
    const char name[]="RAMBLE-DEMO";
    __builtin_memcpy(session.name,name,sizeof name);
}
void approve(void){duet_confirm(&session.sync);duet_ready(&session.sync,1);}
void panel(int on){session.page=on;}
int cue(void){return duet_start(&session.sync,session.frames,project.bpm);}
Pulse *packet(void){return &wire;}
void ping(void){log_service();wire=duet_ping(&session.sync,session.frames);}
static int receive(unsigned ip){
    Duet *d=&session.sync;
    if(d->role==HOST){
        log_service();
        Pulse request=wire;
        if(!duet_reply(d,ip,&request,session.frames,&wire))return 0;
    }else if(!duet_receive(d,&wire,session.frames))return 0;
    session.stage=LINKED;
    return 1;
}
int recv_pulse(void){return receive(2);}
int status(int i){
    switch(i){
    case 0:return session.sync.events;
    case 1:return session.sync.locked;
    case 2:return session.sync.left;
    case 3:return audio.speech.playing;
    case 4:return sizeof wire;
    case 5:return log_count();
    case 6:return log_me();
    case 7:return log_peers();
    case 8:return log_shared();
    case 9:return project.order[1];
    case 10:return project.bank[1].n;
    case 11:return session.sync.playing;
    case 12:return session.sync.turn;
    case 13:return session.sync.live;
    case 14:return session.sync.join_at;
    case 15:return session.sync.reason;
    case 16:return session.sync.willing;
    case 17:return duet_ready_count(&session.sync);
    case 18:return session.sync.drop_at;
    case 19:return session.sync.armed;
    case 20:return session.sync.answer;
    case 21:return session.sync.answer_live;
    case 22:return session.sync.answer_voice;
    case 23:return session.sync.answer_shape;
    case 24:return log_next_turn();
    case 25:return session.sync.fill_at;
    case 26:return session.sync.fill_request;
    case 27:return fill_state();
    case 28:return audio.current.line.profile;
    case 29:return session.sync.floor;
    default:return -1;
    }
}
#ifdef __wasm__
__attribute__((export_name("answer"))) int answer(void){return log_answer();}
__attribute__((export_name("color_reply"))) void color_reply(int v,int s){log_color(v,s);}
__attribute__((export_name("band_fill"))) int band_fill(void){return duet_fill(&session.sync);}
__attribute__((export_name("message_ref"))) int message_ref(int index){const LogEntry *e=duet_line(&session.sync,index);return e?e->ref:0;}
__attribute__((export_name("recv_from"))) int recv_from(unsigned ip){return receive(ip);}
__attribute__((export_name("pair_only"))) void pair_only(void){duet_confirm(&session.sync);}
__attribute__((export_name("ready"))) int ready(int on){return duet_ready(&session.sync,on);}
__attribute__((export_name("join_live"))) int join_live(void){return duet_join(&session.sync);}
__attribute__((export_name("queue_drop"))) int queue_drop(void){return duet_drop(&session.sync);}
__attribute__((export_name("queue_tempo"))) int queue_tempo(unsigned bpm){return duet_tempo(&session.sync,bpm);}
__attribute__((export_name("roster"))) int roster(void){return roster_toggle();}
__attribute__((export_name("seat_turn"))) int seat_turn(int delta){roster_turn(delta);return session.seat;}
__attribute__((export_name("remove_prompt"))) int remove_prompt(void){return roster_remove()?session.kick:0;}
__attribute__((export_name("remove_cancel"))) void remove_cancel(void){roster_cancel();}
__attribute__((export_name("remove_confirm"))) int remove_confirm(void){return roster_confirm(&wire);}
__attribute__((export_name("goodbye"))) int goodbye(unsigned i){return duet_bye(&session.sync,i,&wire);}
__attribute__((export_name("peer"))) int peer(unsigned i,int field){
    Duet *d=&session.sync;
    if(!duet_state(d,i))return 0;
    switch(field){
    case 0:return d->clients[i].label;
    case 1:return duet_state(d,i);
    case 2:return duet_age(d,i,session.frames);
    case 3:return duet_rtt(d,i);
    case 4:return d->clients[i].skew;
    case 5:return !!(d->clients[i].flags&4);
    default:return -1;
    }
}
__attribute__((export_name("share"))) int share(void){return log_toggle();}
__attribute__((export_name("reuse"))) int reuse(void){return log_copy();}
__attribute__((export_name("verb"))) int verb(int i){return log_verb(i);}
__attribute__((export_name("creator"))) int creator(int i){return log_creator(i);}
__attribute__((export_name("performer"))) int performer(int i){return log_performer(i);}
__attribute__((export_name("row"))) int row(int i){return log_bar(i);}
__attribute__((export_name("line_text"))) const char *line_text(int i){return log_text(i);}
__attribute__((export_name("scroll"))) int scroll(int delta){log_turn(delta);return log_scroll();}
__attribute__((export_name("queue_break"))) int queue_break(void){return duet_break(&session.sync,session.turn);}
__attribute__((export_name("break_in"))) int break_in(void){
    unsigned at=session.sync.break_at;
    return session.sync.playing&&at>session.turn?(int)(at-session.turn-1):-1;
}
#endif
