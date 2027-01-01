#undef NDEBUG
#ifndef BOARD
#define PLAT_HOST 1
#endif
#ifndef FM1B_USB_HOST
#define FM1B_USB_HOST 1
#endif
#include "../board/musical.h"

#ifndef BOARD
Musical musical;
#endif
#if defined(BOARD) && !defined(PLAT_HOST)
/* Compile only: exercise real freestanding code generation and platform ABI. */
void musical_probe(int linked,const Program *p){musical_block(linked,p);}
int role_probe(int on,int confirmed){return musical_host(on,confirmed);}
float tick_probe(int k[4],int i){
    return musical_expression(k)*musical_gain(i)*musical_tick(project.bpm);
}
#else
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Link the real core, pattern, speech, sampler and mixer. Only the platform
   inputs are fake; every event below goes through the bounded packet drain. */
static struct { uint32_t packet,stamp;int port; } queue[64];
static unsigned put,get,now,link;
static int host,alive,lost,switches;
static Program line;
#ifdef BOARD
/* Include the real board dispatcher in the host harness. No flash, LCD,
   radio or USB devices. Build with -DBOARD -DPLAT_HOST on every unit. */
#include "../board/app.h"
#ifdef RAMBLE_LINK
#include "duet.h"
static void net_poll(void){}
uint32_t plat_lock(void){return 0;}
void plat_unlock(uint32_t state){assert(!state);}
static void net_input(unsigned b,unsigned k,int d){(void)b;(void)k;(void)d;}
#endif
static unsigned buttons,ms,held_keys;
static int host_change;
uint32_t plat_ms(void){return ms;}
uint32_t plat_buttons(void){return buttons;}
uint32_t plat_keys(void){return held_keys;}
int plat_battery(void){return -1;}
static unsigned bright,lit_keys;
void plat_lights(uint32_t b,uint32_t k,uint32_t db,uint32_t dk,int glow){
    bright=b;lit_keys=k;assert(!(db|dk|glow));
}
void plat_lights_mid(uint32_t b,uint32_t k){
    unsigned lit=bright&LED_PLAY_GREEN?(bright&~LED_PLAY_GREEN)|(1u<<B_PLAY):bright;
    assert((lit|b)==(1u<<NB)-1&&!(lit&b));
    assert((lit_keys|k)==(1u<<NKEYS)-1&&!(lit_keys&k));
}
int32_t plat_enc(int i){(void)i;return 0;}
int plat_usb_host_msg(void){int m=host_change;host_change=0;return m;}
int plat_usb_audio_rec(void){return 0;}
static int routed,streaming;
static int32_t usb_input[2*FRAMES];
void plat_usb_audio_stats(plat_usb_audio_stats_t *s){*s=(plat_usb_audio_stats_t){.out_alt=streaming};}
const int32_t *plat_usb_audio_in(void){return routed?usb_input:NULL;}
void plat_usb_audio_route(int on){routed=on;}
const uint8_t *plat_data(uint32_t off){(void)off;assert(0);return 0;}
int plat_data_erase_begin(uint32_t off){(void)off;assert(0);return -1;}
int plat_data_erase_more(void){assert(0);return -1;}
int plat_data_write(uint32_t off,const void *p,uint32_t n){(void)off;(void)p;(void)n;assert(0);return -1;}
#define flash_ok 0
#define FL_FAR(f) fake_jedec
static uint32_t fake_jedec(void){return 0;}
static void lcd_sync(void){assert(0);}
static void lcd_blit(int x,int y,int w,int h,uint16_t *p){(void)x;(void)y;(void)w;(void)h;(void)p;assert(0);}
uint16_t *draw_band(unsigned t,int y){(void)t;(void)y;assert(0);return 0;}
#include "../board/app.c"
static void panel(unsigned held){buttons=held;ms+=10;app_input_only();}
#endif
uint32_t plat_ticks24(void){return now;}
uint32_t plat_midi_in_t24(void){assert(get);return queue[(get-1)%64].stamp;}
int plat_midi_in(uint32_t *p,int *port){
    if(get==put)return 0;
    *p=queue[get%64].packet;*port=queue[get%64].port;get++;return 1;
}
int plat_usb_lost(void){int flag=lost;lost=0;return flag;}
uint32_t plat_midi_out_link(void){return link;}
int plat_usb_alive(void){return alive;}
int plat_usb_host_state(void){return host;}
void plat_usb_host(int on){switches++;host=on?USBH_LOOKING:USBH_OFF;lost=1;}
static void send(int port,unsigned status,unsigned a,unsigned b){
    assert(put-get<64);
    queue[put%64].packet=(status>>4)|(status<<8)|(a<<16)|(b<<24);
    queue[put%64].stamp=now;queue[put%64].port=port;put++;
}
static void poll(void){musical_block(0,&line);}
static void event(int port,int status,int a,int b){send(port,status,a,b);poll();}
static void rt(int port,int status){event(port,status,0,0);}
static void setup(void){
    init();musical=(Musical){0};get=put=now=host=lost=switches=0;alive=link=1;
    line.line=project.bank[0];phrase_compile(&line.phones,line.line.text,line.line.n);
    for(int i=0;i<SLOTS;i++)project.patch[i].mode=SUB;
}
static void routing(void){
    setup();ui.track=4;ui.edit=1;Project saved=project;
    send(PORT_USB,0xfa,0,0);send(PORT_USB,0xf8,0,0);send(PORT_TRS,0xfb,0,0);
    send(PORT_BLE,0x91,60,90);send(PORT_USB,0xc1,1,0);send(PORT_USB,0x94,60,1);
    send(PORT_USB,0x91,60,255);send(PORT_USB,0x91,60,90);queue[put-1].packet^=1;
    poll();assert(!audio.run&&!sounding()&&!ui.skip&&!switches);
    send(PORT_USB,0x90,72,64);send(PORT_USB,0x91,60,127);
    send(PORT_TRS,0x92,72,96);send(PORT_USB,0x93,48,32);poll();
    assert(musical_voice()&&audio.speech.playing&&!audio.run&&ui.skip);
    assert(heads[0].running&&heads[1].running&&heads[2].running);
    assert(heads[1].target==heads[0].target*2&&heads[2].target*2==heads[0].target);
    assert(musical_gain(0)>musical_gain(1)&&musical_gain(1)>musical_gain(2));
    int k[]={78,48,64,15};float gain=musical_expression(k),s[256];
    assert(k[1]>48&&gain>.50f&&gain<.51f);
    speech_render(&audio.speech,k,s,256);assert(audio.speech.sample_clock);
    ui.focus=1;ui.track=1;event(PORT_TRS,0x80,72,32);assert(musical_voice());
    event(PORT_USB,0x90,72,0);assert(!musical_voice()&&!audio.speech.playing);
    event(PORT_USB,0x91,67,100);event(PORT_USB,0x81,60,1);assert(heads[0].running);
    event(PORT_TRS,0x91,67,50);event(PORT_USB,0x81,67,0);assert(heads[0].running);
    event(PORT_TRS,0x91,67,0);assert(!heads[0].running);
    musical_take(2);pattern_manual(1,12); /* local steal, even at the same pitch */
    event(PORT_TRS,0x82,72,0);assert(heads[1].running&&musical_gain(1)==1);
    send(PORT_USB,0x92,64,100);send(PORT_USB,0x82,64,0);poll();
    assert(heads[1].running&&musical_gain(1)==1); /* tap fully inside one batch */
    assert(ui.track==1&&ui.edit&&!memcmp(&saved,&project,sizeof saved));
}
static float energy(int velocity){
    setup();event(PORT_USB,0x91,60,velocity);float e=0;
    for(int j=0;j<RATE*2;j++){
        if(!(j&255))poll();
        float s=pattern_sample(0,100)*musical_gain(0);if(j>=RATE)e+=s*s;
    }
    assert(heads[0].running&&heads[0].played==RATE*2);return e;
}
static void expression(void){
    float quiet=energy(32),loud=energy(64);
    assert(quiet>0&&loud==4*quiet);
    float root=heads[0].target;
    event(PORT_TRS,0xe1,127,127);assert(heads[0].target==root);
    event(PORT_USB,0xb1,64,127);event(PORT_USB,0x81,60,0);
    event(PORT_USB,0xe1,127,127);
    assert(heads[0].target>root*1.122f&&heads[0].target<root*1.123f);
    assert(heads[0].played==RATE*2&&heads[0].running);
    event(PORT_USB,0xe1,0,64);assert(heads[0].target==root);
    event(PORT_TRS,0xb1,64,0);assert(heads[0].running);
    event(PORT_USB,0xb1,64,0);assert(!heads[0].running);
    event(PORT_USB,0x91,60,100);event(PORT_USB,0xb1,123,0);assert(!heads[0].running);
    event(PORT_USB,0xb1,64,127);event(PORT_USB,0x91,60,100);
    event(PORT_USB,0xb1,120,0);assert(!heads[0].running);
    event(PORT_USB,0x91,60,100);event(PORT_USB,0x91,60,0);
    event(PORT_USB,0xb1,121,0);assert(!heads[0].running);
    for(int mode=CLIP;mode<=STRETCH;mode++){
        setup();project.patch[0].mode=mode;event(PORT_USB,0x91,60,90);
        assert(!sounding()&&!musical.gate[1].owner);
        takes[0].n=4000;project.patch[0].trim[2]=1;
        event(PORT_USB,0x91,60,90);render(256);float pos=heads[0].pos;
        event(PORT_USB,0xe1,0,0);assert(heads[0].pos==pos&&heads[0].rate<.223f);
        event(PORT_USB,0xe1,0,64);assert(heads[0].rate==.25f);
        event(PORT_USB,0x81,60,0);assert(!heads[0].running);
    }
    printf("SUB energy 1-2 s (32/64): %.4f / %.4f\n",quiet,loud);
}
static void connections(void){
    setup();assert(!musical_host(1,0)&&!switches);
    send(PORT_USB,0x99,36,127);send(PORT_TRS,0x99,38,64);send(PORT_USB,0x99,42,45);
    send(PORT_USB,0x91,60,100);send(PORT_TRS,0x92,60,100);poll();
    assert(audio.kick==.23f&&audio.snare>.1f&&audio.hat>0&&musical_drums()&&!audio.run);
    assert(!musical_host(1,1)&&!switches);
    audio.run=1;musical_kit(0,0,1); /* sequenced hat now owns this lane */
    alive=0;poll();assert(!audio.kick&&audio.hat&&audio.snare);
    assert(!heads[0].running&&heads[1].running);
    event(PORT_TRS,0xb9,120,0);assert(!audio.snare&&!musical_drums()&&audio.run);
    audio.run=0;event(PORT_TRS,0x99,36,64);assert(!audio.hat&&audio.kick);
    event(PORT_TRS,0xb9,123,0);
    event(PORT_TRS,0x82,60,0);alive=1;link++;poll();
    event(PORT_USB,0x91,60,100);assert(heads[0].running);
    link++;poll();assert(!heads[0].running); /* fast replug, no observed idle */
#if FM1B_USB_HOST
    assert(musical_host(1,1)&&switches==1);poll();
    event(PORT_USB,0x91,60,1);assert(!sounding());
    host=USBH_CONNECTED;alive=0;link++;poll();
    event(PORT_USB,0x91,60,90);event(PORT_TRS,0x93,48,80);
    assert(heads[0].running&&heads[2].running);
    for(int j=0;j<40;j++)send(PORT_USB,0x91,60,90);
    send(PORT_TRS,0x83,48,0);lost=1;poll();
    assert(put-get==41-MUSIC_BATCH&&!heads[0].running&&heads[2].running);
    poll();poll();assert(!sounding()&&get==put);
    assert(musical_host(0,1)&&switches==2);
#else
    assert(!musical_host(1,1)&&!switches);
#endif
}
/* Drive the same unsigned sixteenth accumulator as render(), independent of
   UI frames. Check missing edges, t24 wrap, clock owner and exact pulse count. */
static void advance(int frames){
    while(frames--&&audio.run){
        audio.first=0;audio.clock+=musical_tick(project.bpm);
        if(audio.clock>=RATE*15){audio.clock-=RATE*15;audio.first=1;
            if(++audio.step==16){audio.step=0;audio.bar++;}}
    }
}
static void clocking(void){
    setup();now=0xfff00000u;musical_follow(MUSIC_TRS);
    rt(PORT_USB,0xfa);rt(PORT_USB,0xf8);rt(PORT_TRS,0xf8);assert(!audio.run);
    rt(PORT_TRS,0xfa);assert(!audio.run);rt(PORT_TRS,0xf8);assert(audio.run&&audio.first);
    for(int j=1;j<=96;j++){
        advance(918+(j&3?1:0));now+=500000;rt(PORT_TRS,0xf8);
    }
    advance(256);assert(audio.bar==1&&!audio.step&&musical.bpm==120&&project.bpm==100);
    rt(PORT_USB,0xfc);assert(audio.run);
    rt(PORT_TRS,0xfc);unsigned position=audio.clock;assert(!audio.run&&position);
    now+=1000000;rt(PORT_TRS,0xf8);advance(512);assert(!audio.run&&audio.clock==position);
    rt(PORT_TRS,0xfb);assert(!audio.run);rt(PORT_TRS,0xf8);
    assert(audio.run&&audio.clock==position&&audio.bar==1);
    rt(PORT_TRS,0xfa);rt(PORT_TRS,0xf8);assert(audio.run&&!audio.clock&&!audio.step&&!audio.bar);
    advance(RATE);assert(!audio.step&&audio.clock<MUSIC_PULSE);
    now+=7200001;poll();assert(!audio.run);rt(PORT_TRS,0xf8);assert(!audio.run);
    musical_follow(MUSIC_USB);rt(PORT_USB,0xfa);rt(PORT_USB,0xf8);assert(audio.run);
    alive=0;poll();assert(!audio.run);
    alive=1;poll();audio.run=1;audio.bar=4;
    send(PORT_USB,0xfa,0,0);send(PORT_USB,0xf8,0,0);send(PORT_USB,0xfc,0,0);
    send(PORT_USB,0x90,60,127);send(PORT_TRS,0x91,60,127);
    musical_block(1,&line);assert(audio.run&&audio.bar==4&&musical_tick(123)==123);
    assert(!musical_voice()&&heads[0].running);
}
static void jitter(void){
    setup();musical_follow(MUSIC_USB);rt(PORT_USB,0xfa);rt(PORT_USB,0xf8);
    /* Two bars, serviced at block edges, with a tempo change and stamped
       arrival times distinct from the service times. */
    unsigned pulse=0,stamp=0,frames=0;
    while(pulse<192){
        advance(FRAMES);frames+=FRAMES;now=(unsigned)((uint64_t)frames*24000000/RATE);
        unsigned interval=pulse<96?600000:400000;
        if(now-stamp>=interval){
            stamp+=interval;pulse++;send(PORT_USB,0xf8,0,0);queue[(put-1)%64].stamp=stamp;
        }
        poll();assert(audio.run);
        unsigned step=(unsigned)(audio.bar*16+audio.step);
        assert(step<=pulse/6&&step+1>=pulse/6);
    }
    advance(512);assert(audio.bar==2&&audio.step==0&&musical.bpm==150);
    printf("USB: %u pulses @ 100 -> 150 BPM, %d bars, project %d BPM\n",pulse,audio.bar,project.bpm);
}
#ifdef BOARD
static void gestures(void){
    /* No LCD drawing before the platform can pump frames. Our LCD stubs
       reject any premature blit, even if it is only the first frame. */
    setup();app_splash();app_init();ms+=430;app_ui_init();panel(0);assert(!ui.skip&&!ui.notice);
    int initial_length=project.bank[0].n;
    held_keys=1;panel(0);assert(ui.skip&&ui.notice==SAVE_PROTECTED);
    panel(0);panel(0);held_keys=0;panel(0);
    assert(ui.edit&&project.bank[0].n==initial_length+1);
    panel(1u<<B_SAVE);assert(ui.notice==SAVE_PROTECTED);panel(0);
    setup();panel(0);assert(!switches&&!audio.run&&!musical.follow);
    unsigned up=1u<<B_OCTUP,fx=1u<<B_FX,home=1u<<B_HOME;
    panel_lights();assert((bright&(1u<<B_ENV))&&!lit_keys);
    action(TRACK,1);panel_lights();assert((lit_keys&1)&&!(lit_keys&2));action(HOME,1);
    panel(up);ms+=400;panel(up);assert(ui.map==1);panel(0);assert(!ui.map&&!ui.focus);
    panel(1u<<B_ENV);panel(0);assert(ui.edit&&ui.focus==2);
    panel_lights();assert(lit_keys==0x7ffffff&&!(bright&(1u<<B_REC)));
    action(TYPE,'A');action(TYPE,'B');action(TYPE,'C');
    panel_lights();assert(bright&(1u<<B_REC));
    panel(1u<<B_OCTDN);panel((1u<<B_OCTDN)|(1u<<B_ENV));panel(0);
    assert(!strcmp(project.bank[2].text,"AB"));
    panel(1u<<B_OCTDN);panel(0);assert(!strcmp(project.bank[2].text,"A"));
    panel(1u<<B_SEQ);panel(0);assert(audio.audition==3);panel(1u<<B_SEQ);panel(0);assert(!audio.run);
    panel(1u<<B_ARP);panel(0);assert(ui.song&&project.order[2]==2);setup();
    panel(up);panel(up|fx);panel(0);
    assert(!ui.focus&&!ui.bus&&musical.follow==MUSIC_USB&&!strcmp(musical_message(),"CLOCK USB"));
    panel(1u<<B_SEL);panel(0);render(256);
    assert(audio.preview&&!audio.run&&musical.follow==MUSIC_USB);
    panel(1u<<B_EDIT);panel(0);panel(1u<<B_PLAY);panel(0);render(256);
    assert(!audio.preview&&!audio.run&&musical.follow==MUSIC_USB);
    panel(1u<<B_EDIT);panel(0);
    action(SONG,1);panel(up|fx);panel(0);
    assert(!strcmp(musical_source(),"TRS")&&audio.queued==-1&&ui.song);
    panel(up);panel(0);assert(audio.queued==0);
    action(HOME,1);panel(up|fx);panel(0);assert(!musical.follow);
    panel(up);panel(0);assert(ui.focus==1);
    panel(fx);panel(0);assert(ui.bus==2);action(HOME,1);
    panel(up|home);panel(0);assert(!switches);
#if FM1B_USB_HOST
    unsigned sel=1u<<B_SEL;
    panel(sel);panel(0);assert(!switches); /* prompt wasn't displayed */
    panel(up|home);panel(0);assert(musical_message()&&ui.notice==MUSIC_TO_HOST);
    panel(home);panel(0);assert(!switches&&ui.notice==MUSIC_CANCEL);
    panel(up|home);panel(0);assert(musical_message());ms+=4100;panel(sel);panel(0);
    assert(!switches);
    panel(up|home);panel(0);assert(musical_message());panel(sel);panel(0);
    assert(switches==1&&host==USBH_LOOKING&&ui.notice==MUSIC_LOOKING);
    host=USBH_CONNECTED;host_change=USBH_MSG_MIDI;panel(0);assert(ui.notice==MUSIC_CONNECTED);
    panel(up|home);panel(0);assert(musical_message()&&ui.notice==MUSIC_TO_DEVICE);
    panel(sel);panel(0);assert(switches==2&&host==USBH_OFF&&ui.notice==MUSIC_DEVICE);
    action(PLAY,1);panel(up|home);panel(0);assert(ui.notice==MUSIC_BUSY&&switches==2);
#else
    assert(ui.notice==MUSIC_NO_HOST);
#endif
}
static float rendered(void){
    float sum=0;int32_t lr[FRAMES*2];app_render(lr,FRAMES,4096);
    for(unsigned i=0;i<FRAMES*2;i++)sum+=lr[i]<0?-(float)lr[i]:(float)lr[i];
    return sum;
}
static void integration(void){
    setup();alive=1;streaming=1;host=USBH_OFF;
#ifdef RAMBLE_LINK
    duet_open(&session.sync,HOST,111);
    session.sync.locked=session.sync.consent=session.sync.playing=session.sync.players=1;
    session.sync.bpm=120;action(PLAY,1);action(REC,1);
    /* All three tracks in setup() have synths. A quiet synth is still
       occupied; confirm the destination before testing linked stop. */
    assert(audio.record<0&&ui.replace==0&&project.patch[0].mode==SUB);
    action(REC,1);assert(audio.record==0);
    for(int j=0;j<40;j++)rendered();
    panel(1u<<B_PLAY);panel(0);
    assert(!audio.run&&!session.sync.playing&&session.sync.locked&&session.sync.consent);
    assert(audio.record<0&&takes[slots[0]].n>1000&&takes[slots[0]].peak);
    session.sync=(Duet){0};setup();alive=1;streaming=1;host=USBH_OFF;
#endif
    for(unsigned j=0;j<FRAMES;j++){usb_input[2*j]=4194304;usb_input[2*j+1]=2097152;}
    panel((1u<<B_REC)|(1u<<B_OCTDN));panel(0);assert(!routed&&ui.replace==0);
    panel(1u<<B_REC);panel(0);assert(routed&&feed==-3);
    for(int j=0;j<20;j++)rendered();
    panel(1u<<B_REC);panel(0);rendered();assert(!routed&&audio.record<0);
    assert(takes[slots[0]].n==1280&&takes[slots[0]].pcm[1024]==12287);
    const unsigned usbrec=(1u<<B_REC)|(1u<<B_OCTDN);
    int original=slots[0];panel(usbrec);panel(0);assert(!routed&&ui.replace==0);
    panel(1u<<B_REC);panel(0);assert(routed&&audio.record==0&&feed==-3);
    rendered();panel(1u<<B_HOME);panel(0);rendered();assert(!routed&&slots[0]==original&&takes[original].n==1280);
    action(TRACK,1);panel((1u<<B_REC)|(1u<<B_OCTDN));panel(0);assert(!routed&&ui.replace==1);
    panel(1u<<B_REC);panel(0);assert(routed&&audio.record==1);
    alive=0;rendered();assert(!routed&&!takes[slots[1]].n);
    setup();send(PORT_TRS,0xfa,0,0);send(PORT_TRS,0xf8,0,0);
    assert(!rendered()&&!audio.run);
    send(PORT_TRS,0x99,36,110);assert(rendered()>0&&audio.drum>0&&!audio.run);
    setup();send(PORT_USB,0x90,60,96);float v=0;
    for(int j=0;j<20;j++)v+=rendered();
    assert(v>0&&musical_voice()&&!audio.run&&audio.energy>0);
    send(PORT_USB,0x80,60,0);rendered();assert(!audio.speech.playing);
    setup();send(PORT_TRS,0x91,60,80);assert(rendered()>0&&musical.gate[1].owner);
    action(TRACK,2);action(NOTE,0);send(PORT_TRS,0x81,60,0);rendered();
    assert(heads[0].running&&!musical.gate[1].owner);
    send(PORT_USB,0x91,64,100);rendered();project.part[0].enabled=1;project.part[0].step[0]=25;
    action(PLAY,1);rendered();send(PORT_USB,0x81,64,0);rendered();
    assert(heads[0].running&&pattern_live.player[0].owned&&!musical.gate[1].owner);
    app_panic();rendered();assert(!audio.run&&!sounding()&&!musical.follow);
    setup();takes[0].n=4000;project.patch[0].mode=STRETCH;
    send(PORT_TRS,0x91,60,127);send(PORT_TRS,0xe1,127,127);rendered();
    float bent=heads[0].rate;assert(bent>.28f);
    int controls[]={MOR_BASE,MOR_BASE,MOR_BASE,MOR_BASE,200};sampler_morph(0,controls);
    float adjusted=heads[0].rate;assert(adjusted>bent*1.12f);
    send(PORT_TRS,0xe1,0,64);rendered();assert(heads[0].rate<adjusted*.9f);
    setup();musical_follow(MUSIC_TRS);send(PORT_TRS,0xfa,0,0);send(PORT_TRS,0xf8,0,0);
    rendered();assert(audio.run&&audio.id==0&&audio.frames==FRAMES);
    for(unsigned j=1;j<=96;j++){
        now+=600000;send(PORT_TRS,0xf8,0,0);rendered();
        for(int k=0;k<3;k++)rendered();
        render(78+(j&1));
    }
    assert(audio.bar==1&&audio.id==1&&audio.step==0&&musical.running);
    send(PORT_TRS,0xfc,0,0);rendered();unsigned pos=audio.clock;assert(!audio.run);
    send(PORT_TRS,0xfb,0,0);send(PORT_TRS,0xf8,0,0);rendered();
    assert(audio.run&&audio.bar==1&&audio.clock>pos);
#ifdef RAMBLE_LINK
    session.sync.role=HOST;session.sync.armed=1;session.sync.deadline=session.frames+RATE;
    send(PORT_TRS,0xfc,0,0);rendered();assert(audio.run&&!musical.running);
    session.sync=(Duet){0};
#endif
    panel(1u<<B_PLAY);panel(0);assert(!audio.run&&!musical.follow);
    puts("board: gestures, app_render, steals, two phrase onsets and continue OK");
}
#endif
static void panic_test(void){
    setup();musical_hold(1);event(PORT_USB,0x91,48,127);assert(!sounding()&&put!=get);
    musical_hold(0);poll();assert(heads[0].running);
    for(int j=0;j<64;j++)send(PORT_TRS,0x92,j,127);
    musical_panic();while(get!=put)poll();assert(!sounding());
    event(PORT_TRS,0x92,72,32);assert(heads[1].running);
}
int main(void){
    routing();expression();connections();clocking();jitter();panic_test();
#ifdef BOARD
    gestures();integration();
#endif
    printf("musical OK: %zu bytes, host=%d, %d packets/block\n",sizeof musical,FM1B_USB_HOST,MUSIC_BATCH);
}
#endif
