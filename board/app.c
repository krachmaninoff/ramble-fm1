#include "core.h"
/* USB suspend detection lives behind APP_SYSEX in the platform. */
int app_sysex(const uint8_t *frame,uint32_t n){(void)frame;(void)n;return 0;}
#include "flash_policy.h"
#ifdef BOARD
#include "musical.h"
int musical_prompt_shown;
static unsigned midi_deadline;
static int midi_oct_tap;
#endif
#if FM1B_BLE
int app_ble_load(struct plat_ble_rec *r){(void)r;return 0;}
int app_ble_save(const struct plat_ble_rec *r){(void)r;return 0;}
#endif
#if FM1B_WIFI_OWN
static uint32_t temporary_networks[PLAT_WIFI_STORE_SIZE/4];
uint8_t *app_wifi_store(void){return (uint8_t *)temporary_networks;}
void app_wifi_store_dirty(void){} /* Never persist session networks. */
#include "network.h"
#endif
static uint32_t buttons_before,keys_before,started,repeat_at,map_at;
static int map_pending;
static int delete_pending;
static float master_smooth;
static int writable,storage_alert;
static volatile int importing;
static volatile int project_switch;
#include "journal.h"
/* The scanner drives switches and piano keys. Encoders have no matrix
   positions; their frames and live values are on the LCD. */
enum { PANEL_DIVISOR=5 };
_Static_assert(100>=15*PANEL_DIVISOR,"panel floor");
static void panel_lights(void){
    const unsigned all=(1u<<NB)-1,keys=(1u<<NKEYS)-1;
    const unsigned fx=1u<<B_FX,sel=1u<<B_SEL,env=1u<<B_ENV,lfo=1u<<B_LFO,edit=1u<<B_EDIT,
        mix=1u<<B_GLO,home=1u<<B_HOME,save=1u<<B_SAVE,arp=1u<<B_ARP,seq=1u<<B_SEQ,
        play=1u<<B_PLAY,rec=1u<<B_REC,down=1u<<B_OCTDN,up=1u<<B_OCTUP;
    unsigned b=0,k=0;
    if(audio.record>=0)b=rec|home;
    else if(ui.manage)b=home|sel;
    else if(ui.notice==CONFIRM)b=home|(ui.replace>=0?rec:down|sel);
    else if(ui.notice==MUSIC_TO_HOST||ui.notice==MUSIC_TO_DEVICE)b=sel|home;
#ifdef RAMBLE_LINK
    else if(session.page){
        b=home|sel;
        if(session.ending||session.kick)b=home|sel;
        else if(session.roster)b=home|arp|up|env;
        else if(session.stage==KEY)b|=down|play|edit;
        else if(session.stage==FIND)b|=play|edit;
        else if(session.stage==LINKED){
            b|=edit|play|rec;
            if(session.sync.role==HOST)b|=arp|up|(session.sync.playing?seq|fx:0);
            if(session.sync.playing)b|=lfo|env;
        }
    }
#endif
    else if(buttons_before&up){
        b=up|home|save|fx|edit|arp;
        if(ui.pattern||ui.bus==1)b|=sel;
        if(ui.bus==1||ui.track)b|=rec;
    }else if(buttons_before&down){
        b=down|mix|seq|rec;
        if(ui.bank||ui.song||ui.steps||ui.track==1||voice_page())b|=env;
        if(ui.song)b|=fx;
        if(ui.song||ui.bank||ui.bus==1||ui.morph||ui.track>=2)b|=sel;
        if(ui.morph||(ui.track>=2&&project.patch[ui.track-2].mode==CLIP))b|=edit;
    }else if(ui.scope)b=home|play;
    else if(browser.open)b=sel|home|lfo|edit|rec|down;
    else if(ui.routing)b=sel|home|rec|edit;
    else if(ui.morph)b=sel|home|down|edit|lfo;
    else if(ui.pattern){b=sel|home|edit|down|up|play;
        if(ui.pattern==ORBIT||ui.pattern==ARP)k=keys;
    }else if(ui.bus)b=home|play|sel|fx|mix|(ui.bus==1?edit|rec|up:ui.bus>=3?down:0);
    else if(ui.bank||ui.song)b=home|sel|env|down|up|play|(ui.song?fx|lfo|seq:arp);
    else if(!ui.track){
        const Line *l=&project.bank[ui.focus];
        b=env|edit|up;
        if(ui.edit){
            b|=home|lfo;
            if(ui.grid||ui.choices.count)b|=sel;
            if(ui.caret[ui.focus])b|=down;
            if(l->n)b|=play|rec|seq|arp;
            if(l->n<TEXT_LIMIT)k=keys;
        }else b|=home|arp|seq|mix|(l->n?sel|rec:0)|(ui.welcome?sel:play)|(!audio.run&&has_beat()?down:0);
    }else if(ui.track==1)b=home|play|seq|rec|(audio.run||empty_drums()?sel:0);
    else{
        int i=ui.track-2,mode=project.patch[i].mode;
        b=home|play|edit|seq|env|arp;
        if(ui.steps)b|=sel|down;
        else if(mode>=SUB||takes[slots[i]].n){b|=sel|down|(mode<SUB?up:0);k=keys;}
        else b|=rec;
    }
    if((ui.track==1||ui.steps||ui.pattern==GATE)&&!ui.song&&!ui.bus&&!ui.morph&&!ui.manage&&!browser.open&&
       !ui.scope&&audio.record<0&&ui.notice!=CONFIRM&&!ui.map&&!ui.routing&&(!ui.pattern||ui.pattern==GATE)
#ifdef RAMBLE_LINK
       &&!session.page
#endif
    ){
        static const uint8_t white[]=PLAT_WHITE_KEYS;
        for(int j=0;j<16;j++)k|=1u<<white[j];
    }
    if(journal_busy())b&=~(rec|save);
    /* PLAY's green die denotes active transport. Red is the physical
       button's normal channel, including its steady resting light. */
    if((audio.run||preview_line())&&(b&play))b=(b&~play)|LED_PLAY_GREEN;
    plat_lights(b,k,0,0,0);
    /* Pinned unity build, fm1_input.h. Use scan PWM, never alternate LCD
       frames. The standard mid period of eight would be only 12.5%. */
#ifndef PLAT_HOST
    fm1__mid_n=PANEL_DIVISOR;
#endif
    plat_lights_mid(all&~(b|((b&LED_PLAY_GREEN)?play:0)),keys&~k);
}
static void display_frame(unsigned ms){
    for(unsigned y=0;y<240;y+=80){
        lcd_sync();
        uint16_t *p=draw_band(ms,y);
        for(unsigned j=0;j<19200;j++){unsigned c=p[j];p[j]=(c>>8)|(c<<8);}
        lcd_blit(0,y,240,80,p);
    }
    lcd_sync();
}
/* lcd_init has already cleared the panel. Keep it dark through project
   recall and the platform's 30 + 400 ms startup waits. Only app_frame can
   advance the animation, so don't expose a frozen first frame here. */
void app_splash(void){}
void app_init(void){
#if FM1B_BLE
    plat_ble_enable(0);
#endif
    empty_project();writable=flash_ok&&ramble_flash_known(FL_FAR(fl_jedec_ram)());
    if(writable&&(journal_load()<0||journal_warning==JOURNAL_READ_ONLY))writable=0;
    storage_alert=!writable?SAVE_PROTECTED:journal_warning==JOURNAL_INTERRUPTED?SAVE_INTERRUPTED:0;
    ui.notice=ui.age=0;
    panel_lights();
}
void app_ui_init(void){started=plat_ms();}
void app_panic(void){
#ifdef BOARD
    midi_oct_tap=musical_prompt_shown=0;
#endif
#ifdef RAMBLE_LINK
    session.sync.armed=session.sync.playing=session.sync.consent=session.sync.locked=0;
#endif
    action(PANIC,1);
}
void app_render(int32_t *lr,uint32_t n,uint32_t gain){
    if(project_switch){for(uint32_t i=0;i<2*n;i++)lr[i]=0;return;}
    record_usb=plat_usb_audio_in();
    if(audio.record>=0&&feed==-3&&(!record_usb||!plat_usb_alive())){
        audio.record=-1;notice(QUIET);
    }
    while(n){unsigned len=n>256?256:n;float *data=render(len);
        for(unsigned i=0;i<len;i++){
            master_smooth+=.004f*(gain*(1.f/4096)-master_smooth);
            *lr++=(int32_t)(data[i]*master_smooth*8300000.f);*lr++=(int32_t)(second[i]*master_smooth*8300000.f);
        }n-=len;
    }
    record_usb=0;
    if(importing&&(audio.record<0||feed!=-3)){plat_usb_audio_route(0);importing=0;}
}
#define HIT(b) (pressed&(1u<<(b)))
#ifdef BOARD
static int midi_link_busy(void){
#ifdef RAMBLE_LINK
    return session.sync.role||session.sync.armed||session.sync.playing;
#else
    return 0;
#endif
}
static void midi_feedback(int code){ui.skip=1;notice(code);ui.age=1800;}
static int midi_role_busy(void){
    return journal_busy()||midi_link_busy()||audio.run||audio.record>=0||sounding()||
           musical_active()||musical.pending||plat_usb_audio_rec();
}
static int midi_buttons(uint32_t held,uint32_t pressed,uint32_t hits,int turned){
    const unsigned up=1u<<B_OCTUP,down=1u<<B_OCTDN;
    if((held&(up|down))==(up|down)){midi_oct_tap=0;return 0;}
    /* A modifier must not queue a line or advance the editing focus on its
       way down. Standalone OCT+ commits the original action on release. */
    if(HIT(B_OCTUP))midi_oct_tap=sample_page()?DRONE_VIEW:ui.bank||ui.song?QUEUE:
        !ui.bus&&!ui.track&&!ui.pattern&&!ui.morph?NEXT:0;
    if((held&~up)||hits||turned)midi_oct_tap=0;
    if((held&up)&&HIT(B_FX)){
        if(midi_link_busy())midi_feedback(MUSIC_LINK);else musical_cycle();
        return 1;
    }
    if((held&up)&&HIT(B_HOME)){
#if FM1B_USB_HOST
        if(midi_role_busy())midi_feedback(MUSIC_BUSY);
        else{
            musical_prompt_shown=0;midi_deadline=plat_ms()+4000;
            midi_feedback(plat_usb_host_state()==USBH_OFF?MUSIC_TO_HOST:MUSIC_TO_DEVICE);
            ui.age=4000;
        }
#else
        midi_feedback(MUSIC_NO_HOST);
#endif
        return 1;
    }
    if(ui.notice==MUSIC_TO_HOST||ui.notice==MUSIC_TO_DEVICE){
        int target=ui.notice==MUSIC_TO_HOST;
        if((int32_t)(plat_ms()-midi_deadline)>=0||hits||turned||HIT(B_HOME)){
            midi_feedback(MUSIC_CANCEL);return !!HIT(B_HOME)||!!HIT(B_SEL);
        }
        if(HIT(B_SEL)){
            if(held!=(1u<<B_SEL)||musical_prompt_shown!=ui.notice||!ui.age||
               target!=(plat_usb_host_state()==USBH_OFF))midi_feedback(MUSIC_CANCEL);
            else if(midi_role_busy()||!musical_host(target,1))midi_feedback(MUSIC_BUSY);
            else midi_feedback(target?MUSIC_LOOKING:MUSIC_DEVICE);
            return 1;
        }
        if(pressed)midi_feedback(MUSIC_CANCEL);
    }
    if(!(held&up)&&midi_oct_tap){action(midi_oct_tap,1);midi_oct_tap=0;}
#if FM1B_USB_HOST
    if(!ui.notice||(ui.notice>=MUSIC_LOOKING&&ui.notice<=MUSIC_LOST)){
        int msg=plat_usb_host_msg();
        if(msg==USBH_MSG_MIDI)midi_feedback(MUSIC_CONNECTED);
        if(msg==USBH_MSG_NOMIDI)midi_feedback(MUSIC_NO_MIDI);
        if(msg==USBH_MSG_LOW)midi_feedback(MUSIC_LOW);
        if(msg==USBH_MSG_LOST)midi_feedback(MUSIC_LOST);
        if(msg==USBH_MSG_OFF)midi_feedback(MUSIC_DEVICE);
    }
#endif
    return 0;
}
#endif
void app_input_only(void){
    if(journal_busy()){
        int result=journal_poll();
        if(result==SAVED||result==ERROR){
            if(result==ERROR&&journal_warning==JOURNAL_READ_ONLY)notice(SAVE_PROTECTED);
            else notice(result);
        }else if(!ui.notice||ui.notice==BUSY||ui.notice==SAVE_PENDING||ui.notice==SAVE_QUIET)
            notice(writer.phase==J_WAIT?SAVE_QUIET:SAVE_PENDING);
    }
    uint32_t held=plat_buttons(),pressed=held&~buttons_before,keys=plat_keys(),hits=keys&~keys_before;
    uint32_t releases=keys_before&~keys;
    buttons_before=held;keys_before=keys;
    if(pressed||hits)ui.skip=1;
    for(int j=0;j<27;j++)if(releases&(1u<<j))action(NOTE_OFF,j-12);
    int dir=plat_enc(EN_SELECT),algo=plat_enc(EN_ALGO),track=plat_enc(EN_PRESET);
#ifdef RAMBLE_LINK
    if(!ui.manage)net_poll();
#endif
    /* A short tap keeps its shortcut. Hold OCT+ alone to inspect controls;
       entering the map never advances a phrase or queues a row. */
    if(HIT(B_OCTUP)){map_at=plat_ms()+320;map_pending=1;}
    if(held!=(1u<<B_OCTUP)||hits||track||algo||ui.manage||audio.record>=0||ui.notice==CONFIRM
#ifdef RAMBLE_LINK
       ||session.page
#endif
       ){map_pending=ui.map=0;}
    if(map_pending&&(int32_t)(plat_ms()-map_at)>=0){
        midi_oct_tap=0;ui.skip=1;
        ui.map=1+(((ui.map?ui.map-1:0)+dir)%4+4)%4;
        for(int i=0;i<4;i++)(void)plat_enc(EN_K1+i);
        return;
    }
    /* OCT- prefixes shortcuts even while typing. A tap erases on release;
       holding by itself repeats. Never delete on the way into a chord. */
    if(!voice_page()||audio.record>=0||hits||dir||algo||track||
#ifdef RAMBLE_LINK
       session.page||
#endif
       (held&~(1u<<B_OCTDN)))delete_pending=0;
    else if(!ui.edit){
        if(HIT(B_OCTDN))delete_pending=!audio.run&&has_beat()?3:0;
        if(!(held&(1u<<B_OCTDN))){if(delete_pending==3)action(BEAT_RECALL,1);delete_pending=0;}
    }
    else if(HIT(B_OCTDN)){delete_pending=1;repeat_at=plat_ms()+410;}
    else if(delete_pending){
        if(!(held&(1u<<B_OCTDN))){if(delete_pending==1)action(ERASE,1);delete_pending=0;}
        else if((int32_t)(plat_ms()-repeat_at)>=0){
            action(ERASE,1);delete_pending=2;repeat_at=plat_ms()+80;
        }
    }
    if((held&(1u<<B_OCTUP))&&(held&(1u<<B_OCTDN))){
        if(HIT(B_OCTDN)||HIT(B_OCTUP))app_panic();
        return;
    }
    if(ui.manage){
        for(int i=0;i<4;i++)(void)plat_enc(EN_K1+i);
        if(HIT(B_HOME)||HIT(B_SAVE))action(CANCEL,1);
        else if(HIT(B_SEL)&&held==(1u<<B_SEL)&&!dir){
            if(ui.confirming&&ui.agree){
                project_switch=1;
                if(midi_role_busy()){action(CANCEL,1);notice(BUSY);}
                else if(ui.operation==LOAD_SONG&&!writable){action(CANCEL,1);notice(SAVE_PROTECTED);}
                else if(ui.operation==LOAD_SONG){
                    action(CANCEL,1);int result=journal_load();ui.skip=1;
                    notice(result==1?LOADED:!result?EMPTY:ERROR);
                }else action(ACCEPT,1);
                project_switch=0;
            }else action(ACCEPT,1);
        }else if(dir)action(SELECT,dir);
        return;
    }
#ifdef RAMBLE_LINK
    if(HIT(B_PLAY)&&(session.sync.armed||session.sync.playing)){
        uint32_t lock=plat_lock();duet_stop(&session.sync);plat_unlock(lock);
        log_cancel();roster_cancel();transport_stop();return;
    }
    if(HIT(B_GLO)&&(held&(1u<<B_OCTDN))){
        if(audio.record>=0||browser.open){notice(BUSY);return;}
        midi_oct_tap=ui.scope=0;log_cancel();roster_cancel();session.roster=0;
        session.page=!session.page;ui.skip=1;return;
    }
    if(session.page){
        net_input(pressed,hits,dir);
        for(int i=0;i<4;i++)(void)plat_enc(EN_K1+i);
        return;
    }
#endif
#ifdef BOARD
    if(midi_buttons(held,pressed,hits,dir||algo||track))return;
    if(HIT(B_SAVE)&&(held&(1u<<B_OCTUP))){
        midi_oct_tap=0;
        if(midi_role_busy())notice(BUSY);else action(MANAGE,1);
        return;
    }
#endif
    if(HIT(B_ARP)&&(held&(1u<<B_OCTUP))){midi_oct_tap=0;action(SOURCES,1);return;}
    if(browser.open){
        if(HIT(B_HOME))action(HOME,1);
        else if(HIT(B_REC)){if(journal_busy())notice(BUSY);else action(REC,1);}
        else if(HIT(B_PLAY))action(PLAY,1);
        else if(HIT(B_EDIT))action(FAVORITE,1);
        else if(HIT(B_LFO))action(SHUFFLE,1);
        else if(HIT(B_SEL))action(ACCEPT,1);
        else if(!HIT(B_SAVE)){
            if(ui.detail!=!!(held&(1u<<B_OCTDN)))action(DETAIL,!ui.detail);
            if(dir)action(SELECT,dir);
            if(track)action(TRACK,track);
            for(int j=0;j<4;j++){int d=plat_enc(EN_K1+j);if(d)action(KNOB+j,d);}
        }
        if(!HIT(B_SAVE))return;
    }
    if(HIT(B_HOME)){
        if(voice_page()&&!ui.edit&&!audio.run&&!preview_line()&&audio.record<0&&ui.notice!=CONFIRM&&!midi_role_busy())action(MANAGE,2);
        else action(HOME,1);
        return;
    }
    if(HIT(B_GLO))action(MIX,1);
    if(HIT(B_FX))action(ui.song?((held&(1u<<B_OCTDN))?PAUSE_ROW:PAUSE_LANE):FX,1);
    if((ui.bus||ui.pattern||ui.morph||ui.track>=2||ui.bank||ui.song)&&ui.detail!=!!(held&(1u<<B_OCTDN)))action(DETAIL,!!(held&(1u<<B_OCTDN)));
    if(HIT(B_PLAY))action(PLAY,1);
    if(HIT(B_REC)){
        int cmd=held&(1u<<B_OCTUP)?(voice_page()?REC:ui.bus==1?INCLUDE:BAKE):REC;
        int usb_confirm=cmd==REC&&ui.age&&ui.notice==CONFIRM&&ui.replace>=0&&ui.replace_source==-3;
        if(cmd!=INCLUDE&&journal_busy())notice(BUSY); /* don't recycle snapshot PCM */
        else if((usb_confirm||(held&(1u<<B_OCTDN)))&&audio.record<0){
            plat_usb_audio_stats_t stats;plat_usb_audio_stats(&stats);
            if(plat_usb_host_state()!=USBH_OFF||!plat_usb_alive()||!stats.out_alt)notice(QUIET);
            else {
                plat_usb_audio_route(1);
                action(REC,2);
                importing=audio.record>=0&&feed==-3;
                if(!importing)plat_usb_audio_route(0);
            }
        }
        else action(cmd,cmd==REC&&voice_page()?(held&(1u<<B_OCTUP)?4:3):
            cmd==REC&&ui.track>=2&&!ui.bus&&!ui.steps&&!ui.pattern&&!ui.morph&&!ui.song&&!audio.run?3:1);
    }
    if(HIT(B_EDIT)){
        if(held&(1u<<B_OCTUP)){midi_oct_tap=0;action(SCOPE_VIEW,1);}
        else if(ui.steps&&!lane_editor()&&ui.track>=2&&project.patch[ui.track-2].mode<SUB&&!ui.scope)action(NEW_LINE,1);
        else action(EDIT,1);
    }
    if(HIT(B_LFO)&&!ui.song)action(ui.edit?GRID:MORPH,1);
    if(HIT(B_SEQ)){
        if(ui.edit&&voice_page()&&!(held&(1u<<B_OCTDN)))action(LINE_BEAT,1);
        else if(can_chop()&&!(held&(1u<<B_OCTDN)))action(CHOP,1);
        else if(ui.track==1&&audio.run&&!ui.song&&!ui.bus&&!ui.pattern&&!ui.morph&&!(held&(1u<<B_OCTDN)))action(FILL,1);
        else if(ui.song&&(held&(1u<<B_OCTDN)))action(INSERT_PAUSE,1);
        else if(ui.song||lane_editor())action(SONG,1);
        else if(held&(1u<<B_OCTDN))action(ui.pattern==EUCLID?ORBIT:ui.pattern==ORBIT?GATE:EUCLID,1);
        else action(ui.track>=2?STEPS:SONG,1);
    }
    if(HIT(B_ARP))action(ui.edit&&voice_page()?ADD_BAR:!ui.song&&ui.track>=2?ARP:PHRASES,1);
    if(HIT(B_ENV)&&!ui.bank&&!ui.song){
        if(voice_page())action((held&(1u<<B_OCTDN))?UNDO:NEW_LINE,1);
        else if((held&(1u<<B_OCTDN))&&!ui.bus&&!ui.pattern&&!ui.morph&&(ui.track==1||ui.steps))action(UNDO,1);
        else if(ui.track>=2)action(ENV,1);
    }
    if(ui.bank||ui.song){
        if(HIT(B_ENV))action(ui.detail?UNDO:COPY,1);
#ifndef BOARD
#endif
        if(ui.detail&&HIT(B_SEL))action(ui.song?PAUSE_LANE:CLEAR,1);
        if(ui.song&&HIT(B_LFO))action(LOOP,1);
    }
    if(HIT(B_SEL)){
        if(ui.pattern&&(held&(1u<<B_OCTUP)))action(ACTIVATE,1);
        else if(ui.bus==1&&(held&(1u<<B_OCTUP)))action(SOLO,1);
        else if(ui.bus==1&&ui.detail)action(SOLO,-1);
        else if(ui.detail&&ui.track>=2&&!ui.pattern&&!ui.bus&&!ui.morph&&project.patch[ui.track-2].mode==GRAIN)action(CONTINUOUS,1);
        else if(!((ui.bank||ui.song)&&ui.detail))action(ACCEPT,1);
    }
    if(track)action(ui.edit&&!ui.track?MOVE:TRACK,track);
    if(algo)action(VOICE,algo);
    if(dir)action(SELECT,dir);
#ifndef BOARD
#endif
    for(int j=0;j<4;j++){int delta=plat_enc(EN_K1+j);if(delta){delete_pending=0;action(ui.song&&ui.detail&&!j?OFFSET:KNOB+j,delta);}}
    if(ui.track==1||ui.steps||ui.pattern==GATE){static const uint8_t white[]=PLAT_WHITE_KEYS;
        for(int j=0;j<16;j++)if(hits&(1u<<white[j]))action(DRUM,j);
    }else if(!ui.song)for(int j=0;j<27;j++)if(hits&(1u<<j)){
        if(!ui.track)action(TYPE,j==26?' ':'A'+j);else action(NOTE,j-12);
    }
    if(HIT(B_SAVE)){
        storage_alert=0;
        if(audio.record>=0||journal_busy())notice(BUSY);
        else if(!writable)notice(SAVE_PROTECTED);
        else notice(journal_begin()?SAVE_PENDING:ERROR);
    }
    if(ui.skip&&storage_alert&&!ui.notice){
        notice(storage_alert);ui.age=3000;storage_alert=0;
    }
}
void app_frame(void){
    /* The platform already schedules app_frame at most once per 16 ms. */
    app_input_only();uint32_t now=plat_ms();
    panel_lights();
    ui.power=1+plat_battery();
    display_frame(now-started);
}
