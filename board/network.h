#pragma once
#include "duet.h"
enum { SESSION_PORT=42705 };
#define HOST_IP 0xc0a80401u
static const char dial_chars[]="abcdefghjkmnpqrstuvwxyz23456789";
_Static_assert(PLAT_WIFI_AP_KEY_MAX==sizeof session.pass,"Wi-Fi key buffer");
static void net_clear_key(void){
    volatile char *p=session.pass;
    for(unsigned i=0;i<sizeof session.pass;i++)p[i]=0;
    session.typed=session.group=session.show_key=0;
}
static void net_stop(void){
    if(session.bound){session.bound=0;plat_net_udp_close(SESSION_PORT);}
    if(session.sync.role==HOST)plat_wifi_ap_stop();
    else if(session.sync.role==GUEST&&plat_wifi_state()!=WIFI_STARTING)plat_wifi_leave();
    plat_wifi_mode(WIFI_MODE_OFF);
    memset(temporary_networks,0,sizeof temporary_networks);
    net_clear_key();
}
static void net_fail(unsigned code){
    session.error=code;
    uint32_t lock=plat_lock();Duet *d=&session.sync;
    d->armed=d->playing=d->consent=d->locked=d->answer=d->answer_live=0;
    d->left=1;session.roster=session.ending=session.preview=session.kick=0;
    plat_unlock(lock);net_stop();
}
static void net_send(uint32_t ip,const Pulse *p){
    plat_net_udp_send(SESSION_PORT,ip,SESSION_PORT,p,sizeof *p);
}
static int net_client(uint32_t ip,uint8_t mac[6]){
    uint32_t addr;
    for(int i=0;i<DUET_CLIENTS;i++)if(plat_wifi_ap_client(i,mac,&addr)&&addr&&addr==ip)return 1;
    return 0;
}
static void net_receive(void *ctx,uint32_t ip,uint16_t port,const uint8_t *data,uint32_t n,int64_t stamp){
    (void)ctx;(void)stamp;
    if(!session.bound||!data||n!=sizeof(Pulse)||port!=SESSION_PORT||session.stage<CONNECT||session.error)return;
    Duet *d=&session.sync;
    uint8_t mac[6]={0};
    if(d->role==GUEST?ip!=HOST_IP:!net_client(ip,mac))return;
    Pulse p,r;memcpy(&p,data,sizeof p);
    uint32_t state=plat_lock(),t=session.frames;
    if(audio.record>=0||session.show_key||d->pending)d->blocked=1;
    int ok;
    if(d->role==HOST){
        /* A recycled DHCP address never inherits a confirmed seat. */
        for(unsigned i=0;i<DUET_CLIENTS;i++)if(d->clients[i].ip==ip&&memcmp(mac,d->clients[i].mac,6)){
            plat_unlock(state);return;
        }
        ok=duet_reply(d,ip,&p,t,&r);
        if(ok)memcpy(d->clients[(r.slot-1)%DUET_CLIENTS].mac,mac,6);
    }else ok=duet_receive(d,&p,t);
    plat_unlock(state);
    if(!ok)return;
    session.stage=LINKED;
    if(d->role==HOST)net_send(ip,&r);
}
static void net_leave(void){
    session.stage=PICK;
    uint32_t state=plat_lock();
    session.sync.armed=session.sync.playing=session.sync.locked=0;
    plat_unlock(state);
    for(unsigned i=0;session.bound&&i<(session.sync.role==HOST?DUET_CLIENTS:1);i++){
        Pulse p;state=plat_lock();uint32_t ip=duet_bye(&session.sync,i,&p);plat_unlock(state);
        if(ip)net_send(session.sync.role==HOST?ip:HOST_IP,&p);
    }
    if(session.sync.role&&!session.error)net_stop();
    state=plat_lock();uint32_t t=session.frames;
    memset(&session,0,sizeof session);session.frames=t;session.page=1;plat_unlock(state);
}
static void net_open(void){
    uint32_t id;own_rand((uint8_t *)&id,sizeof id);
    uint32_t state=plat_lock();
    duet_open(&session.sync,session.choice?GUEST:HOST,id?id:1);
    plat_unlock(state);
    session.since=plat_ms();
    if(session.choice){
        session.stage=FIND;session.scanning=1;plat_wifi_mode(WIFI_MODE_MAN);return;
    }
    memcpy(session.name,"RAMBLE-",7);
    for(int j=0;j<4;j++)session.name[7+j]="0123456789ABCDEF"[(id>>(4*j))&15];
    plat_wifi_mode(WIFI_MODE_OFF);plat_wifi_ap_forget();
    session.stage=CONNECT;
    int ok=plat_wifi_ap_default_key(session.pass);
    plat_wifi_ap_forget();
    if(!ok||plat_wifi_ap_start((uint8_t *)session.name,11,session.pass,6))net_fail(NET_RADIO);
}
/* Browse one completed sweep. Never retarget SEL when signal strengths change. */
static void net_list(void){
    struct plat_wifi_ap ap;session.found=0;session.name[0]=0;
    for(int i=0;i<32&&plat_wifi_found_ap(i,&ap);i++){
        if(ap.sec!=PLAT_WIFI_SEC_PSK||ap.ssid_len!=11||memcmp(ap.ssid,"RAMBLE-",7))continue;
        int j=7;
        for(;j<11;j++){
            unsigned c=ap.ssid[j];if((c<'0'||c>'9')&&(c<'A'||c>'F'))break;
        }
        if(j==11&&session.found++==session.selected){memcpy(session.name,ap.ssid,11);session.name[11]=0;}
    }
}
static void net_poll(void){
    Duet *d=&session.sync;
    if(!d->role||session.error)return;
    session.show_key=session.page&&session.bound&&d->role==HOST&&!!(plat_buttons()&(1u<<B_OCTUP));
    if(session.stage==LINKED){uint32_t state=plat_lock();log_service();plat_unlock(state);}
    if(d->left){if(session.bound)net_stop();return;}
    if(d->role==HOST&&session.stage==LINKED&&!d->left&&!d->peer){session.roster=0;session.stage=CONNECT;}
    int host=d->role==HOST,state_wifi=host?plat_wifi_ap_state():plat_wifi_state();
    int timeout=plat_ms()-session.since>=20000u;
    if(host?state_wifi==WIFI_AP_FAILED:state_wifi==WIFI_FAILED){
        net_fail(!host&&plat_wifi_fail()==WIFI_FAIL_KEY?NET_KEY:NET_RADIO);return;
    }
    if(session.stage==FIND){
        if(!session.scanning)return;
        if(timeout){net_fail(NET_TIMEOUT);return;}
        if(state_wifi==WIFI_ON){
            if(session.scanning==1){session.sweep=plat_wifi_scans();if(!plat_wifi_scan())session.scanning=2;}
            else if(plat_wifi_scans()!=session.sweep){session.scanning=session.selected=0;net_list();}
        }
        return;
    }
    if(session.stage<CONNECT)return;
    if(host?state_wifi!=WIFI_AP_UP:state_wifi!=WIFI_CONNECTED||!plat_wifi_addr()){
        if(session.bound||timeout)net_fail(session.bound?NET_RADIO:NET_TIMEOUT);
        return;
    }
    if(!session.bound){
        if(!host){
            struct plat_wifi_ap ap;
            int slot=plat_wifi_joined_slot();if(slot>=0)plat_wifi_forget(slot);
            if(!plat_wifi_joining(&ap)||ap.sec!=PLAT_WIFI_SEC_PSK||ap.ssid_len!=11||memcmp(session.name,ap.ssid,11)){
                net_fail(NET_WRONG_ROOM);return;
            }
        }
        if(plat_net_udp_open(SESSION_PORT,net_receive,0)){net_fail(NET_PORT);return;}
        session.bound=1;session.since=plat_ms();
    }else if(!host&&session.stage==CONNECT&&timeout){net_fail(NET_TIMEOUT);return;}
    if(host)return;
    unsigned t=session.frames;if(t-session.last_ping<2205)return;
    session.last_ping=t;uint32_t state=plat_lock();
    Pulse p=duet_ping(d,session.frames);plat_unlock(state);
    net_send(HOST_IP,&p);
}
static void net_input(uint32_t buttons,uint32_t keys,int turn){
    Duet *d=&session.sync;
    if(buttons&(1u<<B_HOME)){
        if(session.stage==KEY&&!session.error){net_clear_key();session.stage=FIND;return;}
        if(session.preview)log_cancel();else if(session.kick||session.ending)roster_cancel();
        else if(session.roster)session.roster=0;else session.page=0;
        return;
    }
    if(session.error||d->left){
        if(buttons==(1u<<B_EDIT)||buttons==(1u<<B_SEL)){
            int guest=d->role==GUEST;net_leave();session.choice=guest;
            if(buttons==(1u<<B_SEL))net_open();
        }
        return;
    }
    if(session.ending){if(buttons==(1u<<B_SEL))net_leave();return;}
    if(buttons==(1u<<B_EDIT)){
        if(d->role==HOST&&d->peer&&!d->left){
            log_cancel();roster_cancel();session.ending=1;session.confirm_until=session.frames+4*RATE;
        }else net_leave();
        return;
    }
    if(session.stage==PICK){
        if(turn)session.choice=turn>0;
        if(buttons&(1u<<B_SEL))net_open();
    }else if(session.stage==FIND){
        if(session.scanning)return;
        if(turn&&session.found){int n=session.found;session.selected=((int)session.selected+n+turn%n)%n;net_list();}
        if(buttons==(1u<<B_PLAY)||(!session.found&&buttons==(1u<<B_SEL))){
            session.name[0]=0;session.found=0;session.scanning=1;session.since=plat_ms();
        }else if(buttons==(1u<<B_SEL)&&session.name[0]){net_clear_key();session.stage=KEY;}
    }else if(session.stage==KEY){
        if(turn){session.group=clamp((int)session.group+turn,0,2);session.typed=4*session.group;}
        if((buttons&(1u<<B_OCTDN))&&session.typed){session.pass[--session.typed]=0;session.group=session.typed/4;}
        for(int i=0;i<26&&session.typed<12;i++)if(keys&(1u<<i)){
            session.pass[session.typed++]='a'+i;session.group=session.typed<12?session.typed/4:2;
        }
        for(int i=0;i<4;i++){
            int delta=plat_enc(EN_K1+i);if(!delta)continue;
            int pos=4*session.group+i,j=0,n=sizeof dial_chars-1;
            while(j<n&&dial_chars[j]!=session.pass[pos])j++;
            if(j==n)j=delta>0?-1:0;
            session.pass[pos]=dial_chars[(n+j+delta%n)%n];session.typed=pos+1;
        }
        if(buttons==(1u<<B_SEL)&&session.group<2){session.typed=4*++session.group;return;}
        if(buttons==(1u<<B_SEL)||buttons==(1u<<B_PLAY)){
            for(int i=0;i<12;i++)if(!session.pass[i]){session.group=i/4;session.typed=i;return;}
            int result=plat_wifi_join_ssid((const uint8_t *)session.name,11,session.pass);
            net_clear_key();session.since=plat_ms();session.stage=CONNECT;
            if(result)net_fail(NET_RADIO);
        }
    }else if(session.stage==LINKED&&!session.show_key){
        if(buttons==(1u<<B_ARP)){roster_toggle();return;}
        if(session.roster){
            roster_turn(turn);
            Pulse bye;uint32_t state=plat_lock(),ip=0;
            if(buttons==(1u<<B_ENV))roster_remove();
            else if(buttons==(1u<<B_SEL)&&session.kick)ip=roster_confirm(&bye);
            plat_unlock(state);
            if(ip)net_send(ip,&bye);
            return;
        }
        if(turn&&!session.preview&&!d->answer)log_turn(turn);
        if(d->playing&&d->locked&&!d->pending&&!session.preview){
            int voice=plat_enc(EN_K2),shape=plat_enc(EN_K3);
            if(voice||shape)log_color(voice,shape);
            if(buttons==(1u<<B_LFO)){d->failed=!log_answer();return;}
            if(buttons==(1u<<B_ENV)){uint32_t state=plat_lock();duet_fill(d);plat_unlock(state);return;}
        }
        if(d->role==HOST&&d->playing&&!d->pending&&!session.preview){
            int delta=plat_enc(EN_K1);
            if(delta){
                uint32_t state=plat_lock();
                int bpm=d->next_bpm?d->next_bpm:d->bpm;
                duet_tempo(d,clamp(bpm+delta,50,180));plat_unlock(state);
            }
        }
        if(!buttons)return;
        if(session.preview){
            if(buttons==(1u<<B_SEL)){uint32_t state=plat_lock();log_confirm();plat_unlock(state);}
            return;
        }
        if(buttons==(1u<<B_SEL)&&d->locked&&!d->pending){if(!d->answer)log_copy();return;}
        uint32_t state=plat_lock();
        if(buttons&(1u<<B_PLAY)){
            if(audio.record<0&&!d->pending){
                if(d->role==HOST)duet_start(d,session.frames,project.bpm);
                else if(d->locked){if(d->live)duet_join(d);else duet_ready(d,!d->willing);}
            }
        }else if(buttons&(1u<<B_SEL))duet_confirm(d);
        else if(buttons==(1u<<B_REC)&&!log_preview())d->failed=1;
        else if(buttons==(1u<<B_SEQ))duet_break(d,session.turn);
        else if(buttons==(1u<<B_FX))duet_drop(d);
        plat_unlock(state);
    }
}
