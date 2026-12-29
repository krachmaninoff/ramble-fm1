#pragma once
#include "core.h"
#include "plat.h"

/* Live only. One consumer of plat_midi_in (render block boundary). Foreground
   publishes single words and defers the drain during shared control changes.
   No MIDI thru, PC map, role switching or phrase compilation in the drain. */
enum { MUSIC_LOCAL, MUSIC_USB, MUSIC_TRS, MUSIC_BATCH=16, MUSIC_PULSE=RATE*15/6 };
typedef struct {
    uint8_t owner,key,velocity,down;
    float gain,base,applied;
} MusicGate;
typedef struct {
    volatile unsigned follow,panic,hold;
    MusicGate gate[4]; /* Ch 1 focused speech; 2/3/4 A/B/C, C4 = normal rate */
    struct { int16_t bend; uint8_t pedal; } control[2][4];
    uint8_t drum[3],discard,flush,online,attacks,replacing;
    uint32_t link;
    unsigned source,pending,running,paused,credit,speed,bpm;
    uint32_t last,period;
} Musical;
extern Musical musical;

/* Board-only screen contract: display musical_message() when non-null, ahead
   of the normal message table. The role prompt must actually reach the UI
   before SEL can confirm. Everything here runs in the foreground. */
enum { MUSIC_CLOCK=NO_WORDS+1,MUSIC_TO_HOST,MUSIC_TO_DEVICE,MUSIC_LOOKING,
       MUSIC_CONNECTED,MUSIC_DEVICE,MUSIC_NO_HOST,MUSIC_NO_MIDI,MUSIC_LOW,
       MUSIC_LOST,MUSIC_BUSY,MUSIC_LINK,MUSIC_CANCEL };
enum { SAVE_INTERRUPTED=MUSIC_CANCEL+1,SAVE_PROTECTED,SAVE_PENDING,SAVE_QUIET };
extern int musical_prompt_shown;
static inline const char *musical_source(void){
    return musical.follow==MUSIC_USB?"USB":musical.follow==MUSIC_TRS?"TRS":"LOCAL";
}
static inline const char *musical_message(void){
    switch(ui.notice){
    case MUSIC_CLOCK:return musical.follow==MUSIC_USB?"CLOCK USB":musical.follow==MUSIC_TRS?"CLOCK TRS":"CLOCK LOCAL";
    case MUSIC_TO_HOST:musical_prompt_shown=ui.notice;return "USB HOST? SEL YES";
    case MUSIC_TO_DEVICE:musical_prompt_shown=ui.notice;return "USB DEVICE? SEL YES";
    case MUSIC_LOOKING:return "HOST: POWER MIDI DEVICE";
    case MUSIC_CONNECTED:return "HOST: MIDI CONNECTED";
    case MUSIC_DEVICE:return "USB DEVICE";
    case MUSIC_NO_HOST:return "HOST NOT BUILT";
    case MUSIC_NO_MIDI:return "HOST: NO MIDI";
    case MUSIC_LOW:return "HOST: LOW BATTERY";
    case MUSIC_LOST:return "HOST: MIDI LOST";
    case MUSIC_BUSY:return "STOP BEFORE USB SWITCH";
    case MUSIC_LINK:return "SESSION OWNS CLOCK";
    case MUSIC_CANCEL:return "USB SWITCH CANCELLED";
    default:return 0;
    }
}

/* Owner gestures only, in the main loop. A powered controller replaces the
   computer (including USB audio). Enumeration may stall the main loop. */
static inline int musical_host(int host,int confirmed){
#if FM1B_USB_HOST
    if(!confirmed||audio.run||audio.record>=0||sounding()||musical.gate[0].owner||musical.pending)return 0;
    if((plat_usb_host_state()!=USBH_OFF)!=!!host)plat_usb_host(!!host);
    return 1;
#else
    (void)host;(void)confirmed;return 0;
#endif
}
static inline void musical_follow(unsigned source){
    musical.follow=source<=MUSIC_TRS?source:MUSIC_LOCAL;
}
static inline void musical_cycle(void){
    musical_follow(musical.follow+1);ui.skip=1;notice(MUSIC_CLOCK);ui.age=1600;
}
static inline void musical_panic(void){musical_follow(MUSIC_LOCAL);musical.panic=1;}
static inline void musical_hold(unsigned on){
    __asm__ volatile("" ::: "memory");musical.hold=on;__asm__ volatile("" ::: "memory");
}
static inline void musical_take(int lane){
    musical.gate[lane].owner=0;musical.attacks&=~(1u<<lane);
}
static inline int musical_voice(void){return musical.gate[0].owner!=0;}
static inline int musical_drums(void){return musical.drum[0]|musical.drum[1]|musical.drum[2];}
static inline int musical_active(void){
    return musical.running||musical_voice()||musical_drums()||musical.gate[1].owner||
           musical.gate[2].owner||musical.gate[3].owner;
}
static inline void musical_kit(int kick,int snare,int hat){
    if(kick)musical.drum[0]=0;
    if(snare)musical.drum[1]=0;
    if(hat)musical.drum[2]=0;
}
static inline float musical_gain(int slot){
    const MusicGate *g=&musical.gate[slot+1];return g->owner?g->gain:1.f;
}
static inline float musical_expression(int k[4]){
    const MusicGate *g=musical.gate;
    if(!g->owner)return 1.f;
    int bend=musical.control[g->owner-1][0].bend;
    k[1]=clamp(k[1]+4*(g->key-60)+bend/1024,0,127);
    return g->gain;
}
static inline void music_release(int lane){
    /* A tap shorter than one block never attacked. It cannot release a
       panel/sequence voice that was already sounding on this lane. */
    if(!((musical.attacks&~musical.replacing)&(1u<<lane))){
        if(!lane)audio.speech.playing=0;
        else{
            Head *h=&heads[lane-1];h->last*=musical.gate[lane].gain;
            h->running=0; /* sampler_tick fades the scaled tail */
        }
    }
    musical_take(lane);
}
static inline void music_drums_off(int source){
    if(musical.drum[0]==source){musical.drum[0]=0;audio.kick=0;}
    if(musical.drum[1]==source){musical.drum[1]=0;audio.snare=0;}
    if(musical.drum[2]==source){musical.drum[2]=0;audio.hat=0;}
}
static inline void music_silence(int source){
    for(int i=0;i<4;i++)if(musical.gate[i].owner==source)music_release(i);
    music_drums_off(source);
    __builtin_memset(musical.control[source-1],0,sizeof musical.control[0]);
}
static inline void music_hit(int source,int key,int velocity){
    int lane=key==35||key==36?0:key==38||key==40?1:key==42||key==44||key==46?2:-1;
    if(lane<0)return;
    ui.skip=1;
    float v=velocity*(2.f/127);
    musical.drum[lane]=source;
    if(!lane){audio.kick=.115f*v;audio.phase=0;audio.sweep=.004f;}
    else if(lane==1)audio.snare=.10f*v;
    else audio.hat=.041f*v;
}
static inline void music_tune(int lane){
    MusicGate *g=&musical.gate[lane];Head *h=&heads[lane-1];
    if(!h->running){musical_take(lane);return;}
    float *rate=h->mode>=SUB?&h->target:&h->rate;
    if(h->mode>=SUB)h->decay=1.f;
    if(*rate!=g->applied)g->base=*rate; /* live sample retune/mode change */
    /* +/- two semitones, exp(x) for |x| <= ln(2)/6. Never bend the bent rate. */
    float x=musical.control[g->owner-1][lane].bend*(.11552453f/8192);
    g->applied=*rate=g->base*(1+x*(1+x*(.5f+x*(1.f/6+x/24))));
    if(h->mode==GRAIN)for(int j=0;j<8;j++)h->particles[j].rate=*rate;
}
/* Coalesce retriggers within the block: at most one program copy and three
   sampler attacks, even when the entire batch consists of note-ons. */
static inline void music_attack(int lane,const Program *line){
    MusicGate g=musical.gate[lane];
    if(!lane){
        audio.preview=audio.request=0;audio.id=ui.focus;audio.current=*line;
        speech_start(&audio.speech,&audio.current.phones);audio.speech.profile=line->line.profile;
    }else pattern_manual(lane-1,clamp(g.key-60,-24,24));
    musical.gate[lane]=g; /* trigger_slice revokes the previous owner */
}
static inline void music_channel(unsigned src,unsigned status,int a,int b,const Program *line){
    Musical *m=&musical;unsigned lane=status&15,cmd=status>>4;
    if(lane==9){
        if(cmd==9&&b)music_hit(src,a,b);
        if(cmd==11&&(a==120||a==123))music_drums_off(src);
        return;
    }
    if(lane>=4)return;
    MusicGate *g=&m->gate[lane];uint8_t *pedal=&m->control[src-1][lane].pedal;
    if(cmd==9&&b){
        if(!lane?(!line||!line->phones.count):
           (project.patch[lane-1].mode<SUB&&takes[slots[lane-1]].n<3))return;
        if(g->owner&&!(m->attacks&(1u<<lane)))m->replacing|=1u<<lane;
        *g=(MusicGate){src,a,b,1,b*(1.f/127),0,0};m->attacks|=1u<<lane;ui.skip=1;return;
    }
    if(cmd==14){m->control[src-1][lane].bend=(a|(b<<7))-8192;return;}
    if(cmd==11){
        if(a==64)*pedal=b>=64;
        if(a==121){*pedal=0;m->control[src-1][lane].bend=0;}
    }
    if(g->owner!=src)return;
    if(((cmd==8||cmd==9)&&a==g->key)||(cmd==11&&a==123))g->down=0;
    if((cmd==11&&a==120)||(!g->down&&!*pedal))music_release(lane);
}

/* Keep the core's single transport and its bar/queue logic. Each F8 grants
   exactly 1/24 quarter, interpolated at the measured rate. Reserve one unit
   until the next edge so a missing pulse cannot fire the next sixteenth. */
static inline unsigned musical_tick(unsigned local){
    Musical *m=&musical;
    if(!m->running)return local;
    unsigned n=m->speed<m->credit?m->speed:m->credit;m->credit-=n;return n;
}
static inline void music_stop(void){
    Musical *m=&musical;m->pending=0;
    if(!m->running)return;
    m->running=0;m->paused=audio.run;audio.run=0;
    for(int i=0;i<SLOTS;i++)if(pattern_live.player[i].owned&&pattern_live.player[i].mode!=ARP){
        heads[i].running=0;pattern_forget(i);
    }
}
static inline void music_clock(unsigned status,uint32_t now){
    Musical *m=&musical;
    if(status==0xfc){music_stop();return;}
    if(status==0xfa||status==0xfb){
        if(audio.run&&!m->running)return; /* local PLAY owns its own stop */
        if(status==0xfb&&!m->paused)return;
        m->pending=status;m->last=now;m->period=0;return;
    }
    if(status!=0xf8)return;
    uint32_t dt=now-m->last;m->last=now;
    if(!m->pending&&dt>=240000&&dt<=1440000){ /* 10..60 ms, allow block jitter */
        m->period=m->period?(7*m->period+dt+4)>>3:dt;
        m->bpm=clamp((60000000u+m->period/2)/m->period,50,180);
    }
    int start=m->pending==0xfa;
    if(m->pending){
        if(start){
            audio.bar=audio.step=audio.clock=audio.audition=0;audio.queued=-1;
            audio.repeat=audio.first=1;pattern_start();m->credit=0;
        }
        audio.run=m->running=1;m->paused=m->pending=0;ui.skip=1;
    }
    if(!m->running)return;
    if(m->credit>5*MUSIC_PULSE){music_stop();return;}
    m->credit+=MUSIC_PULSE-start;
    unsigned bpm=m->bpm?m->bpm:project.bpm;
    m->speed=(unsigned)(m->credit*(float)bpm*(1.f/MUSIC_PULSE)+.999f);
}
static inline void musical_block(int wireless,const Program *line){
    Musical *m=&musical;
    if(m->hold)return;
    if(m->panic){
        m->panic=0;music_silence(MUSIC_USB);music_silence(MUSIC_TRS);
        music_stop();m->flush=64;
    }
    if(m->running&&!audio.run)m->running=0;
    if(wireless){
        line=0; /* never substitute a draft for a Session speech onset */
        if(musical_voice())music_release(0);
    }
    unsigned source=wireless?MUSIC_LOCAL:m->follow;
    if(source!=m->source){
        if(source)music_stop();
        m->source=source;m->pending=m->running=m->paused=m->bpm=m->period=0;
    }
    int host=plat_usb_host_state();
    int online=host==USBH_OFF?plat_usb_alive():host==USBH_CONNECTED;
    uint32_t link=plat_midi_out_link();
    if(plat_usb_lost()||(m->online&&(!online||link!=m->link))){
        music_silence(MUSIC_USB);m->discard=64;
        if(source==MUSIC_USB){music_stop();m->paused=m->period=m->bpm=0;}
    }
    m->online=online;m->link=link;
    if((m->running||m->pending)&&plat_ticks24()-m->last>7200000u)music_stop();
    for(int n=0;n<MUSIC_BATCH;n++){
        uint32_t p;int port;
        if(!plat_midi_in(&p,&port)){m->discard=m->flush=0;break;}
        int drop=m->discard;if(drop)m->discard--;
        if(m->flush){m->flush--;continue;}
        if(port!=PORT_USB&&port!=PORT_TRS)continue;
        if(port==PORT_USB&&(!online||drop))continue;
        unsigned src=port==PORT_USB?MUSIC_USB:MUSIC_TRS,status=(p>>8)&255;
        if((p&15)!=(status>>4)||status<0x80)continue;
        if(status>=0xf8){if(src==source)music_clock(status,plat_midi_in_t24());}
        else if(!(p&0x80800000u))music_channel(src,status,(p>>16)&127,p>>24,line);
    }
    for(int i=0;i<4;i++)if(m->attacks&(1u<<i))music_attack(i,line);
    m->attacks=m->replacing=0;
    if(!audio.speech.playing)musical_take(0);
    /* Stopped percussion shares the core's three envelopes. Never wake a
       stale sequencer hit alongside a new MIDI hit. Retire inaudible tails. */
    if(musical_drums()){
        if(audio.kick<1e-6f)m->drum[0]=0;
        if(audio.snare<1e-6f)m->drum[1]=0;
        if(audio.hat<1e-6f)m->drum[2]=0;
        if(!audio.run&&musical_drums()){
            if(!m->drum[0])audio.kick=0;
            if(!m->drum[1])audio.snare=0;
            if(!m->drum[2])audio.hat=0;
        }
    }
    for(int lane=1;lane<=SLOTS;lane++)if(m->gate[lane].owner)music_tune(lane);
}
