#include "duet.h"
enum { MAGIC=0x374d4252, SECOND=44100, BAR_CLOCK=SECOND*240, ALL_CLIENTS=(1u<<DUET_CLIENTS)-1 };
_Static_assert(sizeof(Pulse)==172,"wire layout");
static unsigned seat(unsigned label){return 1u<<((label-1)%DUET_CLIENTS);}
void duet_open(Duet *d,unsigned role,unsigned id){
    __builtin_memset(d,0,sizeof *d);
    d->role=role;d->self=id;d->roundtrip=~0u;d->answer_voice=1;
}
void duet_confirm(Duet *d){
    if(d->left||!d->peer)return;
    if(d->role==GUEST)d->consent=1;
    else if(d->pending)d->consent|=seat(d->pending);
}
static int valid(const LogEntry *l){
    if(l->n>LOG_LIMIT||l->verb>LOG_PLAY||l->bar>=16)return 0;
    unsigned spoken=0;
    for(unsigned i=0;i<l->n;i++){
        char c=l->text[i];
        if((c>='A'&&c<='Z')||(c>='0'&&c<='9'))spoken=1;
        else if(c!=' '&&c!='.'&&c!=','&&c!='!'&&c!='?'&&c!='\''&&c!='-'&&c!=':'&&c!=';')return 0;
    }
    for(unsigned i=l->n;i<=LOG_LIMIT;i++)if(l->text[i])return 0;
    if(!l->verb)return !l->n&&!l->creator&&!l->performer&&!l->bar&&!l->ref;
    if(l->verb==LOG_CREATE)return spoken&&!l->bar&&l->creator==l->performer;
    return l->ref&&(!l->n||spoken);
}
const LogEntry *duet_line(const Duet *d,int i){
    return (unsigned)i<d->count?&d->history[(d->head-1-i)%LOG_LINES]:0;
}
static void append(Duet *d,LogEntry line){
    d->history[d->head++%LOG_LINES]=line;d->tail++;
    if(d->count<LOG_LINES)d->count++;
    if(d->scroll&&d->scroll+1<d->count)d->scroll++;
}
/* Host order, including its own onsets. 0: retry under back pressure;
   -1: unknown/expired reference. Never trust a guest's attribution. */
static int commit(Duet *d,DuetClient *c,LogEntry l){
    for(unsigned i=0;i<DUET_CLIENTS;i++)
        if((d->members&(1u<<i))&&d->tail-d->clients[i].read>=LOG_LINES)return 0;
    unsigned who=c?c->label:0;
    if(l.verb==LOG_CREATE){
        if(d->issued==65535)return -1;
        l.ref=++d->issued;l.creator=who;l.performer=who;
        unsigned k=l.ref%LOG_BOOK;d->book[k]=l;
        for(unsigned i=0;i<DUET_CLIENTS;i++)d->clients[i].known[k/32]&=~(1u<<(k%32));
        if(c)c->known[k/32]|=1u<<(k%32);
    }else{
        unsigned k=l.ref%LOG_BOOK,bar=l.bar;
        if(l.ref<=(c?c->floor:d->floor)||d->book[k].ref!=l.ref||(c&&!(c->known[k/32]&(1u<<(k%32)))))return -1;
        l=d->book[k];l.verb=LOG_PLAY;l.performer=who;l.bar=bar;
    }
    append(d,l);return l.ref;
}
static int matches(const LogEntry *l,const char *text,unsigned n){
    if(!n||l->n!=n)return 0;
    for(unsigned i=0;i<n;i++)if(l->text[i]!=text[i])return 0;
    return 1;
}
static int submit(Duet *d,unsigned index,LogEntry l){
    Permission *p=&d->rights[index];
    if(d->role==HOST){
        int ref=commit(d,0,l);
        if(ref>0)p->line.ref=ref;
        return ref;
    }
    d->out=l;d->source=index;d->revision=p->revision;return 1;
}
static void revoke(Duet *d,unsigned index){
    d->rights[index].enabled=0;
    /* Stop retries immediately. Retire the upload number even if an earlier
       copy was already in flight; never reuse it for different text. */
    if(d->out.verb&&d->source==index){d->cancel=1;d->out=(LogEntry){0};}
}
int duet_share(Duet *d,unsigned index,const char *text,unsigned n){
    if(index>=LOG_BANK||!d->locked||!d->consent||d->left||!n||n>LOG_LIMIT)return 0;
    Permission *p=&d->rights[index];
    int same=matches(&p->line,text,n);
    if(same&&p->enabled){revoke(d,index);return 1;}
    if(d->cancel||d->blocked)return 0;
    if(same&&p->line.ref){
        /* An old copy needs its creator's fresh release to this audience. */
        if(p->line.ref<=d->floor&&p->line.creator!=d->me){
            for(unsigned i=0;i<d->count;i++){
                const LogEntry *l=duet_line(d,i);
                if(l->ref>d->floor&&l->creator==p->line.creator&&matches(l,text,n)){p->line=*l;break;}
            }
            if(p->line.ref<=d->floor)return 0;
        }
        if(p->line.ref>d->floor){p->enabled=1;p->revision++;return 1;}
    }
    if(d->out.verb)return 0;
    LogEntry l={.n=n,.verb=LOG_CREATE};__builtin_memcpy(l.text,text,n);
    if(!valid(&l))return 0;
    Permission old=*p;
    p->line=l;p->enabled=1;p->revision++;
    if(submit(d,index,l)<=0){*p=old;return 0;}
    p->line.creator=d->me;d->scroll=0;return 1;
}
/* Audio owns the producer. No transport, synthesis, history scans or text
   copies here. Foreground drains under the same short lock as reception. */
void duet_onset(Duet *d,unsigned index,const char *text,unsigned n,unsigned bar){
    if(!d->locked||!d->consent||d->left||index>LOG_BANK||bar>=16)return;
    Permission *p=&d->rights[index];
    if(!p->enabled||d->blocked||!matches(&p->line,text,n))return;
    if(d->put-d->get==LOG_QUEUE){d->failed=1;return;}
    d->fifo[d->put++%LOG_QUEUE]=(Onset){p->revision,index,bar};
}
void duet_service(Duet *d){
    if(!d->locked||!d->consent||d->left||d->blocked){d->get=d->put;return;}
    while(!d->cancel&&!d->out.verb&&d->get!=d->put){
        Onset o=d->fifo[d->get%LOG_QUEUE];Permission *p=&d->rights[o.index];
        if(p->enabled&&p->revision==o.revision){
            int r=submit(d,o.index,(LogEntry){.verb=LOG_PLAY,.bar=o.bar,.ref=p->line.ref});
            if(!r)return;
            if(r<0){d->failed=1;p->enabled=0;}
        }
        d->get++;
    }
}
Pulse duet_ping(Duet *d,uint32_t now){
    Pulse p={.magic=MAGIC,.from=d->self,.to=d->peer,.serial=++d->serial,.sent=now,
             .ready=d->consent,.slot=d->me,.epoch=d->epoch,.ack=d->tail,
              .flags=d->locked|(d->playing<<1)|(d->willing<<2),.rtt=d->rtt,.live=d->request,.fill_at=d->fill_request,
             .join_at=d->request&&d->armed?d->join_at:0,
             .skew=d->phase>32767?32767:d->phase< -32767?-32767:d->phase};
    if(d->locked&&d->consent&&!d->left&&((!d->blocked&&d->out.verb)||d->cancel)){p.base=d->accepted+1;p.line=d->out;}
    return p;
}
static int header(const Duet *d,const Pulse *p){
    return !d->left&&p->magic==MAGIC&&p->from&&p->from!=d->self&&!p->reserved&&p->ready<=1&&valid(&p->line);
}
static void expand(Duet *d,unsigned epoch,unsigned floor){
    d->epoch=epoch;d->floor=floor;d->get=d->put;
    for(unsigned i=0;i<=LOG_BANK;i++)d->rights[i].enabled=0;
    d->answer=0;
}
static void local_clock(Duet *d){
    d->answer=d->answer_live=0;
    d->fill_at=d->fill_request=0;
    d->armed=d->playing=d->players=d->break_at=d->tempo_at=d->next_bpm=0;
    d->live=d->request=d->joining=d->join_ack=d->join_at=d->drop_at=0;
    d->phase=d->trim=0;
}
void duet_stop(Duet *d){
    /* Stop the performance, not the pairing. Require fresh readiness. */
    local_clock(d);d->willing=0;
    for(unsigned i=0;i<DUET_CLIENTS;i++)d->clients[i].flags&=~4u;
}
/* Invalidate every sender whose audience grows, including the host. A
   returning seat isn't its own new recipient. Fresh seats get no history. */
static void roster(Duet *d){
    unsigned mask=0,first=0;
    d->pending=0;
    for(unsigned i=0;i<DUET_CLIENTS;i++){
        DuetClient *c=&d->clients[i];unsigned bit=1u<<i;
        if(!c->id)continue;
        if(!first)first=c->id;
        if(!(d->consent&bit)){
            if(!d->pending)d->pending=c->label;
        }else if(c->ready&&c->samples>=6){
            if(!(d->members&bit)){
                c->read=d->tail;c->inflight=0;
                expand(d,d->epoch+1,d->issued);
                for(unsigned j=0;j<DUET_CLIENTS;j++){
                    DuetClient *other=&d->clients[j];
                    if(other==c&&c->epoch)continue; /* returning sender */
                    if(other!=c&&!other->epoch)continue; /* not admitted yet */
                    other->epoch=d->epoch;other->floor=d->floor;
                }
            }
            mask|=bit;
        }
    }
    d->peer=d->pending?d->clients[(d->pending-1)%DUET_CLIENTS].id:first;
    d->members=mask;d->locked=mask!=0;d->players&=mask;
    d->joining&=mask;d->join_ack&=d->joining;
    if(!d->joining)d->join_at=0;
    if(!d->players)local_clock(d);
    if(!first)d->left=1;
}
/* A heartbeat may extend only its own lease. Only the expiry scan can
   advance the next check, even under continuous traffic on another slot. */
static void expire(Duet *d,uint32_t now){
    unsigned changed=0,wait=SECOND+1;
    d->watch=0;
    for(unsigned i=0;i<DUET_CLIENTS;i++){
        DuetClient *c=&d->clients[i];if(!c->id)continue;
        uint32_t age=now-c->last_rx;
        if(age>SECOND){
            *c=(DuetClient){.label=c->label};d->consent&=~(1u<<i);changed=1;
        }else{
            d->watch=1;if(SECOND+1-age<wait)wait=SECOND+1-age;
        }
    }
    d->scan_at=now+wait;
    if(changed)roster(d);
}
static void lost(Duet *d){
    local_clock(d);d->locked=d->consent=d->members=d->willing=0;d->left=1;
}
int duet_state(const Duet *d,unsigned i){
    if(d->role!=HOST||i>=DUET_CLIENTS||!d->clients[i].id)return PEER_EMPTY;
    unsigned bit=1u<<i;
    if(!(d->consent&bit))return PEER_PENDING;
    if(!(d->members&bit)||!(d->clients[i].flags&1))return PEER_SYNC;
    if(d->joining&bit)return PEER_JOINING;
    return (d->players&bit)&&(d->clients[i].flags&2)?PEER_LIVE:PEER_LOCKED;
}
int duet_age(const Duet *d,unsigned i,uint32_t now){
    if(!duet_state(d,i))return -1;
    int32_t age=(int32_t)(now-d->clients[i].last_rx);
    return age<0?0:age>SECOND?1000:age*10/441;
}
int duet_rtt(const Duet *d,unsigned i){
    if(!duet_state(d,i)||!d->clients[i].rtt)return -1;
    return (d->clients[i].rtt*10+220)/441;
}
uint32_t duet_bye(Duet *d,unsigned i,Pulse *p){
    if(!d->role||d->left||!d->peer)return 0;
    if(d->role==HOST&&!duet_state(d,i))return 0;
    int host=d->role==HOST;
    *p=(Pulse){.magic=MAGIC,.from=d->self,.serial=++d->serial,.bye=host?LINK_ENDED:LINK_LEAVE,
               .to=host?d->clients[i].id:d->peer,.slot=host?d->clients[i].label:d->me};
    return host?d->clients[i].ip:1;
}
static void detach(Duet *d,unsigned i){
    DuetClient *c=&d->clients[i];
    *c=(DuetClient){.label=c->label};d->consent&=~(1u<<i);
    roster(d);d->left=0; /* deliberate departures leave the AP open */
}
uint32_t duet_remove(Duet *d,unsigned label,uint32_t id,Pulse *p){
    unsigned i=(label-1)%DUET_CLIENTS;
    if(!label||!id||d->role!=HOST||d->clients[i].label!=label||d->clients[i].id!=id)return 0;
    uint32_t ip=duet_bye(d,i,p);if(!ip)return 0;
    p->bye=LINK_REMOVED;d->removed[d->removals++%16]=id;detach(d,i);return ip;
}
/* A host's sequencer carries the fractional tick across every downbeat.
   Project two boundaries, never quantize a newcomer to packet arrival. */
static uint32_t bar_span(unsigned bpm,unsigned carry){return (BAR_CLOCK-carry+bpm-1)/bpm;}
static void request_join(Duet *d,unsigned bit,const Pulse *p){
    if(!d->playing||d->tempo_at||p->live!=d->cue||(d->players&bit))return;
    if(!d->joining){
        d->join_at=d->turn+3;
        d->join_stamp=d->downbeat+(2*BAR_CLOCK-d->carry+d->bpm-1)/d->bpm;
    }
    if(d->join_at==d->turn+3)d->joining|=bit;
    if((d->joining&bit)&&p->join_at==d->join_at)d->join_ack|=bit;
}
int duet_reply(Duet *d,uint32_t ip,const Pulse *p,uint32_t now,Pulse *r){
    if(d->role!=HOST||!ip||!header(d,p)||p->line.creator||p->line.performer||p->cue||p->tempo||p->start||
       p->grant||p->floor||p->break_at||p->drop_at||p->joining||p->join_stamp||p->flags>7||
       (p->bye&&p->bye!=LINK_LEAVE)||(p->line.verb==LOG_CREATE?p->line.ref:p->line.n)||
       p->members||p->players||p->echo||p->turn||p->next_bpm||p->tempo_at||(p->to&&p->to!=d->self)||
       (!p->to&&(p->slot||p->ready||p->line.verb||p->bye||p->live)))return 0;
    if(!p->to)for(unsigned j=0;j<16;j++)if(d->removed[j]==p->from)return 0;
    if(d->watch&&(int32_t)(now-d->scan_at)>=0)expire(d,now);
    if(d->left)return 0;
    unsigned k=DUET_CLIENTS;
    for(unsigned i=0;i<DUET_CLIENTS;i++){
        DuetClient *c=&d->clients[i];
        if(c->id==p->from||c->ip==ip){
            if(c->id!=p->from||c->ip!=ip||(int32_t)(p->serial-c->seen)<=0)return 0;
            k=i;break;
        }
        if(!c->id&&c->label<=255-DUET_CLIENTS&&k==DUET_CLIENTS)k=i;
    }
    if(k==DUET_CLIENTS)return 0;
    DuetClient *c=&d->clients[k];unsigned bit=1u<<k;
    if(p->to&&(!c->id||p->slot!=c->label))return 0;
    if(!p->to&&c->ready)return 0;
    if(p->bye){detach(d,k);return 0;}
    if(!c->id){c->label=c->label?c->label+DUET_CLIENTS:k+1;c->epoch=0;}
    if(!d->watch){d->watch=1;d->scan_at=now+SECOND+1;}
    c->id=p->from;c->ip=ip;c->seen=p->serial;c->last_rx=now;c->samples++;c->ready=p->ready;
    /* A playing client can leave the rotation while keeping its seat. A
       late joiner need not be playing yet, so only act on a falling edge. */
    if((d->armed||(d->playing&&(c->flags&2)))&&!(p->flags&6))d->players&=~bit;
    c->rtt=p->rtt;c->skew=p->skew;c->flags=p->flags;
    roster(d);
    *r=(Pulse){.magic=MAGIC,.from=d->self,.to=c->id,.serial=++d->serial,.sent=now,.echo=p->sent,
               .slot=c->label,.epoch=c->epoch,.floor=c->floor,.members=d->members,.ready=!!(d->members&bit)};
    if(!r->ready)return 1;
    /* A client proposes a specific bar, never a toggle. A duplicated packet
       cannot schedule a second turnaround or roll a late cue forward. */
    if(p->fill_at&&d->playing&&(d->players&bit)&&(p->flags&3)==3&&p->epoch==c->epoch&&
       d->fill_at<=d->turn&&(p->fill_at-d->turn==3||p->fill_at-d->turn==2))d->fill_at=p->fill_at;
    if(c->inflight&&p->ack==c->read+1){c->read++;c->inflight=0;}
    if((p->line.verb||p->base)&&p->epoch==c->epoch&&p->base==c->accepted+1){
        int ref=p->line.verb?commit(d,c,p->line):-1;
        if(ref){c->accepted++;c->grant=ref>0?(unsigned)ref:0;}
    }
    r->ack=c->accepted;r->grant=c->grant;r->base=c->read;
    if(!d->blocked&&c->read!=d->tail){
        r->line=d->history[c->read%LOG_LINES];c->inflight=1;
        unsigned j=r->line.ref%LOG_BOOK;c->known[j/32]|=1u<<(j%32);
    }
    if(d->playing){r->live=d->cue;request_join(d,bit,p);}
    if(((d->players|d->joining)&bit)&&(d->armed||d->playing)){
        r->cue=d->cue;r->start=d->deadline;r->tempo=d->bpm;r->players=d->players;r->break_at=d->break_at;
        r->turn=d->turn;r->tempo_at=d->tempo_at;r->next_bpm=d->next_bpm;
        r->drop_at=d->drop_at;r->joining=d->join_ack|(d->joining&bit);
        r->fill_at=d->fill_at;
        if(r->joining){r->join_at=d->join_at;r->join_stamp=d->join_stamp;}
    }
    return 1;
}
int duet_receive(Duet *d,const Pulse *p,uint32_t now){
    if(p->bye){
        if(d->role!=GUEST||!header(d,p)||p->from!=d->peer||p->to!=d->self||p->slot!=d->me||
           (p->bye!=LINK_REMOVED&&p->bye!=LINK_ENDED)||(int32_t)(p->serial-d->seen)<=0)return 0;
        lost(d);d->reason=p->bye;return 1;
    }
    uint32_t trip=now-p->echo;
    if(d->role!=GUEST||!header(d,p)||p->to!=d->self||trip>SECOND/4||
       !p->slot||p->members>ALL_CLIENTS||((p->players|p->joining)&~p->members)||p->flags||p->rtt||p->skew||
       (p->joining&&(!p->live||p->live!=p->cue||p->joining&p->players||
           (p->join_at-p->turn!=2&&p->join_at-p->turn!=3)))||
        (p->line.verb&&(!p->line.ref||!p->line.n))||
        (p->fill_at&&(!p->cue||p->fill_at-p->turn>3))||
       (p->cue&&d->received&&(int32_t)(p->cue-d->received)<0)||
       (p->tempo_at&&(!p->cue||p->next_bpm<50||p->next_bpm>180||
                      (p->tempo_at-p->turn!=2&&p->tempo_at-p->turn!=3)))||
       p->ready!=!!(p->members&seat(p->slot))||(!p->ready&&(p->line.verb||p->cue))||
       (d->peer&&(d->peer!=p->from||d->me!=p->slot||(int32_t)(p->serial-d->seen)<=0)))return 0;
    if(d->peer&&now-d->last_rx>SECOND){lost(d);return 0;}
    int32_t guess=(int32_t)(p->sent+trip/2-now);
    if(!d->samples)d->offset=guess;
    else if(trip<=d->roundtrip+176){
        int32_t change=(int32_t)((uint32_t)guess-(uint32_t)d->offset);
        if(change>SECOND/2||change< -SECOND/2)return 0;
        d->offset=(int32_t)((uint32_t)d->offset+change/(d->playing?8:4));
    }else d->roundtrip+=8; /* age out an obsolete minimum on a slower path */
    if(trip<d->roundtrip)d->roundtrip=trip;
    d->rtt=trip;
    d->peer=p->from;d->me=p->slot;d->seen=p->serial;d->last_rx=now;d->samples++;
    unsigned locked=d->consent&&p->ready&&d->samples>=6;
    if(d->out.verb||d->cancel){
        Permission *a=&d->rights[d->source];
        int ack=locked&&p->ack==d->accepted+1;
        if(ack||!locked||p->epoch!=d->epoch){
            if(ack&&p->grant){
                if(d->revision==a->revision)a->line.ref=p->grant;
            }else if(!d->cancel){
                d->failed=1;
                if(d->revision==a->revision)a->enabled=0;
            }
            d->cancel=0;d->out=(LogEntry){0};
        }
    }
    if(locked){
        if(!d->locked||(p->epoch!=d->epoch&&(int32_t)(p->base-d->tail)>0))d->tail=p->base;
        d->accepted=p->ack;
        if(p->line.n&&p->base==d->tail)append(d,p->line);
    }
    if(d->epoch!=p->epoch)expand(d,p->epoch,p->floor);
    d->locked=locked;d->members=locked?p->members:0;
    unsigned bit=seat(d->me);
    if(!locked||!p->cue||!((p->players|p->joining)&bit)){
        unsigned request=d->request;
        if(!d->consent||d->armed||d->playing||p->live)d->willing=0;
        local_clock(d);d->live=locked?p->live:0;
        if(d->live==request)d->request=request;
        return 1;
    }
    d->live=p->live;
    if((p->joining&bit)&&!d->playing&&!d->armed){
        int32_t ahead=(int32_t)(p->join_stamp-(uint32_t)d->offset-now);
        if(d->request!=p->cue||ahead<=SECOND/8||ahead>10*SECOND||p->tempo<50||p->tempo>180)return 1;
        d->received=p->cue;d->applied=(uint32_t)d->offset;d->deadline=p->join_stamp-d->applied;
        d->turn=p->join_at-1;d->bpm=p->tempo;d->trim=0;d->armed=1;
    }else if(p->cue!=d->received){
        int32_t ahead=(int32_t)(p->start-(uint32_t)d->offset-now);
        if(d->playing||d->armed)return 1;
        d->received=p->cue;
        if(d->willing&&!p->live&&!p->turn&&p->tempo>=50&&p->tempo<=180&&ahead>SECOND/8&&ahead<=SECOND*3){
            d->applied=(uint32_t)d->offset;d->deadline=p->start-d->applied;
            d->bpm=p->tempo;d->turn=d->phase=d->trim=0;d->armed=1;
        }
    }
    if(!d->armed&&!d->playing)return 1;
    d->phase=(int32_t)((uint32_t)d->offset-d->applied);
    d->players=p->players;d->break_at=p->break_at;d->drop_at=p->drop_at;
    if(p->fill_at>d->turn&&p->fill_at<=d->turn+4){d->fill_at=p->fill_at;d->fill_request=0;}
    d->join_at=p->join_at;d->joining=p->joining;
    if(p->join_at&&d->turn+1>=p->join_at)d->players|=p->joining;
    /* A faster host may already have crossed the boundary. Never erase a
       pending change just because its announcement has ended. */
    if(p->tempo_at>d->turn+1&&p->tempo_at<=d->turn+3){
        d->tempo_at=p->tempo_at;d->next_bpm=p->next_bpm;
    }
    return 1;
}
static unsigned ready_mask(const Duet *d){
    unsigned mask=0;
    for(unsigned i=0;i<DUET_CLIENTS;i++)if(d->clients[i].flags&4)mask|=1u<<i;
    return mask&d->members;
}
int duet_ready(Duet *d,int on){
    if(d->role!=GUEST||!d->consent||d->left||d->live||d->playing||d->armed)return 0;
    d->willing=!!on;return 1;
}
int duet_start(Duet *d,uint32_t now,unsigned bpm){
    if(d->role!=HOST||!d->locked||d->left||d->armed||d->playing||bpm<50||bpm>180)return 0;
    unsigned mask=ready_mask(d);if(!mask)return 0;
    local_clock(d);d->turn=0;d->players=mask;d->bpm=bpm;
    if(!++d->cue)d->cue=1;
    d->carry=0;d->downbeat=d->deadline=now+SECOND*2;d->armed=1;return 1;
}
int duet_join(Duet *d){
    if(d->role!=GUEST||!d->locked||!d->live||d->playing||d->armed||d->request)return 0;
    d->request=d->live;return 1;
}
int duet_fill(Duet *d){
    if(!d->locked||!d->consent||!d->playing||d->left||!d->players||d->fill_request||d->fill_at>d->turn)return 0;
    if(d->role==HOST)d->fill_at=d->turn+3;
    else if(d->role==GUEST&&d->me&&(d->players&seat(d->me)))d->fill_request=d->turn+3;
    else return 0;
    return 1;
}
int duet_drop(Duet *d){
    if(d->role!=HOST||!d->locked||!d->playing||d->drop_at>d->turn)return 0;
    d->drop_at=d->turn+3;return 1;
}
int duet_break(Duet *d,unsigned turn){
    if(d->role!=HOST||!d->locked||!d->playing||d->break_at>turn)return 0;
    d->break_at=turn+3;return 1; /* one-based: a full bar of notice */
}
int duet_tempo(Duet *d,unsigned bpm){
    if(d->role!=HOST||!d->locked||!d->playing||d->joining||bpm<50||bpm>180||
       (d->tempo_at&&d->tempo_at!=d->turn+3))return 0;
    d->next_bpm=bpm;d->tempo_at=d->turn+3;return 1;
}
void duet_bar(Duet *d){
    if(!d->playing)return;
    if(d->role==HOST){
        unsigned span=bar_span(d->bpm,d->carry);
        d->downbeat+=span;d->carry+=span*d->bpm-BAR_CLOCK;
    }
    d->turn++;
    if(d->fill_at<=d->turn)d->fill_at=0;
    if(d->fill_request<=d->turn+1)d->fill_request=0;
    if(d->join_at&&d->turn+1>=d->join_at){
        d->players|=d->role==HOST?d->join_ack:d->joining;
        d->joining=d->join_at=d->join_ack=0;
    }
    if(d->tempo_at==d->turn+1){
        d->trim=d->trim*(int)d->next_bpm/(int)d->bpm;
        d->bpm=d->next_bpm;d->tempo_at=d->next_bpm=0;
    }
}
/* Guest sequencer only. One clock unit per 16 samples at most. Track paid
   whole samples separately so arrival jitter never steps the playhead. */
unsigned duet_nudge(Duet *d){
    int step=(d->phase>2)-(d->phase< -2),bpm=(int)d->bpm;
    d->trim+=step;
    if(d->trim>=bpm){d->trim-=bpm;d->applied++;d->phase--;}
    if(d->trim<=-bpm){d->trim+=bpm;d->applied--;d->phase++;}
    return bpm+step;
}
int duet_poll(Duet *d,uint32_t now){
    if(d->role==HOST){
        if(d->watch&&(int32_t)(now-d->scan_at)>=0)expire(d,now);
    }else if(d->peer&&!d->left&&now-d->last_rx>SECOND)lost(d);
    if(d->armed&&d->locked&&(int32_t)(now-d->deadline)>=0){
        if(now-d->deadline>SECOND/8){local_clock(d);return 0;}
        d->armed=d->request=d->willing=0;d->events++;d->playing=1;return 1;
    }
    return 0;
}
static unsigned size_of_group(unsigned mask){
    unsigned n=0;for(;mask;mask&=mask-1)n++;return n;
}
unsigned duet_ready_count(const Duet *d){return size_of_group(ready_mask(d));}
int duet_speaks(const Duet *d,unsigned bar){
    if(!d->playing||!d->locked||!d->players)return 1;
    if(bar+1==d->break_at)return 0;
    if(!(bar&1))return d->role==HOST;
    if(d->role==HOST)return 0;
    unsigned before=seat(d->me)-1;
    return size_of_group(d->players&before)==(bar/2)%size_of_group(d->players);
}
#ifdef RAMBLE_LINK
#include "core.h"
_Static_assert(LOG_LIMIT==TEXT_LIMIT&&LINES==LOG_BANK&&BARS==16,"session dimensions");
void roster_cancel(void){session.kick=session.kick_id=session.ending=0;}
int roster_toggle(void){
    if(!session.page||session.stage!=LINKED||session.sync.role!=HOST||session.sync.left||
       session.preview||session.show_key||session.ending)return 0;
    roster_cancel();session.roster^=1;return 1;
}
void roster_turn(int delta){
    if(!session.roster||!delta)return;
    roster_cancel();session.seat=(session.seat+(unsigned)delta)%DUET_CLIENTS;
}
int roster_remove(void){
    Duet *d=&session.sync;
    if(!session.page||!session.roster||session.show_key||session.ending||!duet_state(d,session.seat))return 0;
    DuetClient *c=&d->clients[session.seat];session.kick=c->label;session.kick_id=c->id;
    session.confirm_until=session.frames+4*SECOND;return 1;
}
uint32_t roster_confirm(Pulse *p){
    uint32_t ip=0;
    if(session.page&&session.roster&&session.kick&&!session.show_key&&
       (int32_t)(session.confirm_until-session.frames)>0)
        ip=duet_remove(&session.sync,session.kick,session.kick_id,p);
    roster_cancel();return ip;
}
static const LogEntry *entry(int i){return duet_line(&session.sync,i);}
int log_count(void){return session.sync.count;}
const char *log_text(int i){const LogEntry *l=entry(i);return l?l->text:"";}
int log_creator(int i){const LogEntry *l=entry(i);return l?l->creator:-1;}
int log_performer(int i){const LogEntry *l=entry(i);return l&&l->verb==LOG_PLAY?l->performer:-1;}
int log_verb(int i){const LogEntry *l=entry(i);return l?l->verb:0;}
int log_bar(int i){const LogEntry *l=entry(i);return l&&l->verb==LOG_PLAY?l->bar:-1;}
int log_me(void){return session.sync.me;}
int log_peers(void){return session.sync.locked?(int)size_of_group(session.sync.members):0;}
int log_scroll(void){return session.sync.scroll;}
void log_turn(int delta){
    int i=log_scroll()+delta,n=log_count();session.copied=session.sync.failed=0;
    session.sync.scroll=i<0||!n?0:i>=n?n-1:i;
}
static int blocked(void){return audio.record>=0||session.show_key||session.sync.pending||session.error;}
static int active(void){return session.page&&session.stage==LINKED&&!session.roster&&!session.ending&&session.sync.locked&&!blocked();}
int log_shared(void){
    const Permission *p=&session.sync.rights[ui.focus];const Line *l=&project.bank[ui.focus];
    return session.sync.locked&&p->enabled&&matches(&p->line,l->text,l->n);
}
int log_toggle(void){
    if(!active())return 0;
    const Line *l=&project.bank[ui.focus];session.copied=session.sync.blocked=0;
    session.sync.failed=!duet_share(&session.sync,ui.focus,l->text,l->n);
    return !session.sync.failed;
}
void log_cancel(void){session.preview=0;session.outgoing=(LogEntry){0};}
int log_preview(void){
    log_cancel();session.copied=0;
    if(!active())return 0;
    if(log_shared())return log_toggle(); /* revocation needs no confirmation */
    const Line *l=&project.bank[ui.focus];LogEntry e={.verb=LOG_CREATE,.n=l->n};
    if(l->n<=LOG_LIMIT)__builtin_memcpy(e.text,l->text,l->n);
    if(!valid(&e)){session.sync.failed=1;return 0;}
    session.outgoing=e;session.preview_epoch=session.sync.epoch;
    session.preview=ui.focus+1;session.sync.failed=0;return 1;
}
static int unchanged(void){
    const Line *l=&project.bank[ui.focus];
    return active()&&session.preview==(unsigned)ui.focus+1&&session.preview_epoch==session.sync.epoch&&
           matches(&session.outgoing,l->text,l->n);
}
int log_confirm(void){
    int ok=unchanged()&&!log_shared()&&log_toggle();log_cancel();return ok;
}
Credit log_credit(int id){
    const Permission *p=&session.sync.rights[id];const Line *l=&project.bank[id];
    if(!p->line.ref||!matches(&p->line,l->text,l->n))return (Credit){0};
    return (Credit){session.sync.self,p->line.ref,p->line.creator};
}
void log_restore(int id,Credit credit){
    Duet *d=&session.sync;Permission *p=&d->rights[id];const Line *l=&project.bank[id];
    revoke(d,id);p->revision++;p->line=(LogEntry){0};
    if(credit.ref&&credit.session_id==d->self){
        p->line.ref=credit.ref;p->line.creator=credit.creator;p->line.n=l->n;
        __builtin_memcpy(p->line.text,l->text,l->n);
    }
}
int log_copy(void){
    if(!active()||session.preview)return 0;
    const LogEntry *l=entry(log_scroll());int id=free_phrase();
    session.copied=0;session.sync.failed=1;
    if(!l||id<0||l->creator==log_me())return 0;
    log_import(id,l);
    log_restore(id,(Credit){session.sync.self,l->ref,l->creator});
    session.sync.failed=0;session.copied=id+1;return id+1;
}
/* A reply is prepared on the foreground thread. The audio thread consumes
   the published reference once, only on the next eligible vocal turn. */
static Program response;
const char *const answer_shapes[]={"PLAIN","RISE","DIVE","PULSE"};
void log_color(int voice,int shape){
    Duet *d=&session.sync;
    int offset=voice%SPEECH_PROFILES;
    d->answer_voice=((int)d->answer_voice+offset+SPEECH_PROFILES)%SPEECH_PROFILES;
    d->answer_shape=(d->answer_shape+(unsigned)shape)&3;
}
int log_next_turn(void){
    Duet *d=&session.sync;
    if(!d->playing||!d->locked||!d->players)return 0;
    for(int i=1;i<=4*DUET_CLIENTS;i++)if(duet_speaks(d,d->turn+i))return i;
    return 0;
}
int log_answer(void){
    Duet *d=&session.sync;
    if(d->answer){d->answer=0;return 1;}
    if(!active()||!d->playing||!d->consent||!d->players||session.preview||d->left)return 0;
    const LogEntry *l=entry(log_scroll());
    if(!l||l->creator==d->me||!l->ref||l->ref<=d->floor||!valid(l))return 0;
    if((d->out.verb&&d->source==LOG_BANK)||session.listen||d->get!=d->put)return 0;
    response.line=project.bank[ui.focus];response.line.n=l->n;
    __builtin_memcpy(response.line.text,l->text,sizeof response.line.text);
    if(!phrase_compile(&response.phones,response.line.text,l->n))return 0;
    Permission *right=d->rights+LOG_BANK;
    right->line=*l;right->enabled=1;right->revision++;
    __asm__ volatile("" ::: "memory");d->answer=l->ref;
    return 1;
}
int log_take_answer(void){
    Duet *d=&session.sync;unsigned ref=d->answer;
    if(!ref||!d->playing||!d->locked||!d->players||!d->consent||d->left||blocked()||
       ref<=d->floor||ref!=d->rights[LOG_BANK].line.ref||!d->rights[LOG_BANK].enabled)return 0;
    audio.current=response;audio.current.line.profile=d->answer_voice;
    audio.id=REST;d->answer_live=d->answer_shape+1;d->answer=0;
    return 1;
}
static unsigned performing(void){return session.sync.answer_live?LOG_BANK:(unsigned)audio.id;}
void log_listen(void){
    session.listen=0;
    unsigned index=performing();
    if(!session.sync.locked||!audio.speech.playing||blocked()||index>LOG_BANK)return;
    const Permission *p=&session.sync.rights[index];
    if(p->enabled)session.listen=p->revision;
}
void log_audible(void){
    /* Gain smoothing and filter tails can outlive a mute or a solo change. */
    const Strip *s=project.mix.channel;
    if(!s->level||(s->flags&MUTED))return;
    if(!(s->flags&SOLOED))for(int j=1;j<5;j++)if(s[j].flags&SOLOED)return;
    unsigned revision=session.listen;session.listen=0;
    unsigned index=performing();
    if(blocked()||index>LOG_BANK||session.sync.rights[index].revision!=revision)return;
    const Line *l=&audio.current.line;
    duet_onset(&session.sync,index,l->text,l->n,audio.bar);
}
void log_service(void){
    Duet *d=&session.sync;
    if(!d->locked||!d->playing||d->left||!d->players)d->answer=0;
    if(!session.page||session.show_key||d->left){session.roster=0;roster_cancel();}
    if((session.ending||session.kick)&&(int32_t)(session.confirm_until-session.frames)<=0)roster_cancel();
    if(session.kick&&session.kick_id!=d->clients[session.seat].id)roster_cancel();
    d->blocked=blocked();
    if(session.preview&&!unchanged())log_cancel();
    for(int i=0;i<LINES;i++){
        Permission *p=&d->rights[i];const Line *l=&project.bank[i];
        if(p->enabled&&(!d->locked||!matches(&p->line,l->text,l->n)))revoke(d,i);
    }
    duet_service(d);
}
#endif
