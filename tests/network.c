#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "plat.h"
#include "core.h"
#include "duet.h"
static uint32_t temporary_networks[PLAT_WIFI_STORE_SIZE/4];
static unsigned ms,held,scans,asked,port,forget,tx;
static int ap,sta,enc[4],mismatch;
static const char rooms[][12]={"RAMBLE-A000","RAMBLE-1234","RAMBLE-ABCG","RAMBLE-CAFE","NOTME"};
uint32_t plat_ms(void){return ms;}
uint32_t plat_buttons(void){return held;}
int32_t plat_enc(int i){int d=enc[i-EN_K1];enc[i-EN_K1]=0;return d;}
uint32_t plat_lock(void){return 0;}
void plat_unlock(uint32_t f){(void)f;}
void app_panic(void){action(PANIC,1);}
static void own_rand(uint8_t *p,unsigned n){memset(p,42,n);}
int plat_wifi_state(void){return sta;}
int plat_wifi_fail(void){return WIFI_FAIL_KEY;}
int plat_wifi_ap_state(void){return ap;}
void plat_wifi_ap_stop(void){ap=WIFI_AP_OFF;}
void plat_wifi_ap_forget(void){}
void plat_wifi_mode(int mode){sta=mode?WIFI_STARTING:WIFI_OFF;}
void plat_wifi_leave(void){assert(sta!=WIFI_STARTING);sta=WIFI_OFF;}
int plat_wifi_ap_default_key(char *p){memcpy(p,"abcd2345efgh",13);return 1;}
int plat_wifi_ap_start(const uint8_t *s,uint32_t n,const char *k,int ch){
    assert(n==11&&!memcmp(s,"RAMBLE-",7)&&!strcmp(k,"abcd2345efgh")&&ch==6);
    ap=WIFI_AP_STARTING;return 0;
}
int plat_wifi_ap_client(int i,uint8_t mac[6],uint32_t *ip){memset(mac,1,6);*ip=0xc0a80402;return !i;}
uint32_t plat_wifi_scans(void){return scans;}
int plat_wifi_scan(void){assert(sta==WIFI_ON);asked++;return 0;}
int plat_wifi_found_ap(int i,struct plat_wifi_ap *a){
    if(i>=5)return 0;
    a->ssid_len=strlen(rooms[i]);memcpy(a->ssid,rooms[i],a->ssid_len);
    a->sec=i?PLAT_WIFI_SEC_PSK:PLAT_WIFI_SEC_OPEN;return 1;
}
int plat_wifi_join_ssid(const uint8_t *s,uint32_t n,const char *k){
    assert(n==11&&!memcmp(s,rooms[3],n)&&!strcmp(k,"abcd2345efgh"));sta=WIFI_JOINING;return 0;
}
int plat_wifi_joining(struct plat_wifi_ap *a){return plat_wifi_found_ap(mismatch?1:3,a);}
int plat_wifi_joined_slot(void){return 2;}
void plat_wifi_forget(int i){assert(i==2);forget++;}
uint32_t plat_wifi_addr(void){return sta==WIFI_CONNECTED?0xc0a80402:0;}
int plat_net_udp_open(uint16_t p,void (*rx)(void *,uint32_t,uint16_t,const uint8_t *,uint32_t,int64_t),void *c){
    assert(!port&&rx&&!c&&(ap==WIFI_AP_UP||sta==WIFI_CONNECTED));port=p;return 0;
}
void plat_net_udp_close(uint16_t p){assert(port==p);port=0;}
int plat_net_udp_send(uint16_t p,uint32_t ip,uint16_t dst,const void *data,uint32_t n){
    assert(p==port&&p==dst&&ip&&data&&n==sizeof(Pulse));tx++;return 0;
}
#include "../board/network.h"
#define PRESS(b) net_input(1u<<(b),0,0)
static void join(void){
    net_poll();assert(!port&&session.stage==FIND);sta=WIFI_ON;net_poll();
    assert(!session.found);scans++;net_poll();assert(session.found==2);
    net_input(0,0,-1);assert(!strcmp(session.name,rooms[3]));PRESS(B_SEL);
    assert(session.stage==KEY);net_input(0,1,0);PRESS(B_HOME);assert(!session.pass[0]);PRESS(B_SEL);
    for(int g=0;g<3;g++){
        for(int i=0;i<4;i++)enc[i]=1+(int)(strchr(dial_chars,"abcd2345efgh"[4*g+i])-dial_chars);
        net_input(0,0,0);PRESS(B_SEL);
    }
    assert(session.stage==CONNECT&&!session.pass[0]&&!port);
}
int main(void){
    init();session.page=1;PRESS(B_SEL);net_poll();assert(!port&&!session.show_key);
    ap=WIFI_AP_UP;net_poll();assert(port&&!session.show_key);
    held=1u<<B_OCTUP;net_poll();assert(session.show_key);held=0;net_poll();assert(!session.show_key);
    PRESS(B_EDIT);assert(!port&&!ap&&!session.pass[0]);
    net_input(0,0,1);PRESS(B_SEL);join();sta=WIFI_FAILED;net_poll();assert(session.error==NET_KEY&&!port);
    PRESS(B_SEL);join();sta=WIFI_CONNECTED;mismatch=1;net_poll();assert(session.error==NET_WRONG_ROOM&&!port);
    PRESS(B_SEL);join();sta=WIFI_CONNECTED;mismatch=0;session.frames=4410;net_poll();
    assert(port&&forget==2&&tx==1&&asked==3);ms+=20001;net_poll();assert(!port&&session.error==NET_TIMEOUT);
    PRESS(B_SEL);PRESS(B_EDIT);assert(sta==WIFI_OFF&&!session.sync.role);
    puts("Direct network: delayed bind, private host key, stable filter, grouped dials, retry, wrong room, timeout and teardown passed");
}
