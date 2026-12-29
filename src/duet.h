#pragma once
#include <stdint.h>
enum { LOCAL, HOST, GUEST };
enum { DUET_CLIENTS=4, LOG_LINES=16, LOG_LIMIT=64, LOG_BANK=8, LOG_BOOK=64, LOG_QUEUE=4 };
enum { LOG_CREATE=1, LOG_PLAY };
enum { PEER_EMPTY, PEER_PENDING, PEER_SYNC, PEER_LOCKED, PEER_JOINING, PEER_LIVE };
enum { LINK_TIMEOUT, LINK_REMOVED, LINK_ENDED, LINK_LEAVE };
typedef struct {
    char text[LOG_LIMIT+1];
    uint8_t n,creator,performer,verb,bar;
    uint16_t ref;
} LogEntry;
/* Guest CREATE carries approved text only. PLAY requests contain only the
   host's phrase reference and the actual arrangement row at speech onset. */
typedef struct {
    uint32_t magic,from,to,serial,sent,echo,start,tempo,cue,epoch,base,ack,break_at;
    uint8_t ready,slot,members,players;
    uint16_t grant,floor;
    uint32_t turn,tempo_at,next_bpm;
    uint32_t live,join_at,join_stamp,drop_at;
    uint16_t rtt;
    int16_t skew;
    uint8_t joining,flags,bye,reserved;
    LogEntry line;
    uint32_t fill_at; /* one-based bar: guest request, host confirmation */
} Pulse;
typedef struct {
    uint32_t id,ip,seen,last_rx,samples,read,accepted;
    uint32_t known[2],epoch;
    uint16_t grant,floor;
    uint8_t ready,inflight,label,flags;
    uint16_t rtt; /* guest-reported last round trip, in samples */
    int16_t skew;
    uint8_t mac[6]; /* AP association only, never on the wire */
} DuetClient;
typedef struct { LogEntry line; unsigned enabled,revision; } Permission;
typedef struct { uint32_t revision; uint8_t index,bar; } Onset;
typedef struct {
    uint32_t role,self,peer,serial,seen,last_rx,deadline,roundtrip,events;
    int32_t offset;
    uint32_t scan_at,watch,applied,turn,tempo_at,next_bpm;
    int32_t phase,trim; /* remaining guest phase error (frames), sub-frame clock units */
    uint32_t samples,consent,armed,locked,bpm,cue,received,left,playing;
    /* Host confirms one pending slot at a time; peer is its pairing nonce.
       members and players use bit (slot-1); host always has label 0. */
    unsigned pending,me,members,players,epoch,tail,head,count,scroll,accepted,failed,break_at;
    unsigned live,willing,request,joining,join_ack,join_at,join_stamp,drop_at,reason;
    unsigned fill_at,fill_request;
    uint32_t downbeat,carry,rtt,removed[16],removals;
    DuetClient clients[DUET_CLIENTS];
    LogEntry history[LOG_LINES],out;
    /* One extra, volatile performance reference. It can only emit PLAY. */
    Permission rights[LOG_BANK+1];
    unsigned answer_voice,answer_shape,answer_live;
    volatile unsigned answer;
    Onset fifo[LOG_QUEUE];
    unsigned put,get,source,revision,cancel;
    /* Host catalog survives scrollback eviction. Replaced IDs fail closed. */
    LogEntry book[LOG_BOOK];
    unsigned issued,floor,blocked;
} Duet;
void duet_open(Duet *d,unsigned role,unsigned id);
void duet_confirm(Duet *d);
int duet_share(Duet *d,unsigned index,const char *text,unsigned n);
void duet_onset(Duet *d,unsigned index,const char *text,unsigned n,unsigned bar);
void duet_service(Duet *d);
const LogEntry *duet_line(const Duet *d,int newest_index);
Pulse duet_ping(Duet *d,uint32_t now);
int duet_reply(Duet *d,uint32_t ip,const Pulse *p,uint32_t now,Pulse *reply);
int duet_receive(Duet *d,const Pulse *p,uint32_t now);
int duet_start(Duet *d,uint32_t now,unsigned bpm);
void duet_stop(Duet *d);
int duet_break(Duet *d,unsigned turn);
int duet_drop(Duet *d);
int duet_fill(Duet *d);
int duet_join(Duet *d);
int duet_ready(Duet *d,int on);
unsigned duet_ready_count(const Duet *d);
int duet_state(const Duet *d,unsigned index); /* physical row 0..3 */
int duet_age(const Duet *d,unsigned index,uint32_t now); /* ms or -1 */
int duet_rtt(const Duet *d,unsigned index); /* ms or -1 */
uint32_t duet_bye(Duet *d,unsigned index,Pulse *p); /* host: address, guest: 1 */
uint32_t duet_remove(Duet *d,unsigned label,uint32_t id,Pulse *p);
int duet_tempo(Duet *d,unsigned bpm); /* tempo_at is one-based, like break_at */
void duet_bar(Duet *d);
unsigned duet_nudge(Duet *d);
static inline unsigned duet_clock(Duet *d,uint32_t now){
    return !(now&15)&&d->role==GUEST?duet_nudge(d):d->bpm;
}
int duet_poll(Duet *d,uint32_t now);
int duet_speaks(const Duet *d,unsigned bar);
#ifdef RAMBLE_LINK
enum { PICK, FIND, KEY, CONNECT, LINKED };
enum { NET_RADIO=1,NET_KEY,NET_TIMEOUT,NET_WRONG_ROOM,NET_PORT };
typedef struct {
    Duet sync;
    volatile uint32_t frames;
    unsigned page,stage,choice,typed,turn,last_ping,selected,error,show_key,copied;
    unsigned since,sweep,scanning,found,bound,group;
    unsigned preview,preview_epoch,listen;
    unsigned roster,seat,kick,kick_id,ending,confirm_until;
    LogEntry outgoing;
    char name[33],pass[13];
} Session;
typedef struct { uint32_t session_id; uint16_t ref; uint8_t creator; } Credit;
extern Session session;
int roster_toggle(void);
void roster_turn(int delta);
int roster_remove(void);
uint32_t roster_confirm(Pulse *p);
void roster_cancel(void);
int log_count(void);
const char *log_text(int newest_index);
int log_creator(int newest_index);
int log_performer(int newest_index); /* -1 for CREATE */
int log_verb(int newest_index);
int log_bar(int newest_index); /* zero based song row, -1 for CREATE */
int log_me(void);
int log_peers(void);
int log_scroll(void);
int log_shared(void);
int log_toggle(void);
int log_preview(void);
int log_confirm(void);
void log_cancel(void);
int log_copy(void); /* 1-based destination, 0 on failure */
int log_answer(void);
int log_take_answer(void);
int log_next_turn(void);
void log_color(int voice,int shape);
extern const char *const answer_shapes[4];
void log_import(int id,const LogEntry *line);
Credit log_credit(int id);
void log_restore(int id,Credit credit);
void log_turn(int delta);
void log_listen(void);
void log_audible(void);
void log_service(void);
#endif
