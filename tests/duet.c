#undef NDEBUG
#include "duet.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
#ifdef RAMBLE_LINK
#include "core.h"
#endif

static void same(const Duet *a,const Duet *b){
    assert(a->count==b->count);
    for(unsigned i=0;i<a->count;i++)assert(!memcmp(duet_line(a,i),duet_line(b,i),sizeof(LogEntry)));
    assert(!duet_line(a,-1)&&!duet_line(b,b->count));
}
static Pulse exchange(Duet *h,Duet *g,unsigned t){
    Pulse p=duet_ping(g,t),r;
    assert(duet_reply(h,g->self,&p,t+50,&r));
    assert(duet_receive(g,&r,t+100));
    return r;
}
#ifdef RAMBLE_LINK
static void instrument(void){
    Duet h,*g=&session.sync;init();duet_open(&h,HOST,1);duet_open(g,GUEST,2);
    session.page=1;session.stage=LINKED;
    assert(!log_toggle()&&!log_copy());
    for(unsigned t=0;t<10;t++){
        exchange(&h,g,t*150);duet_confirm(&h);duet_confirm(g);
    }
    assert(duet_share(&h,0,"FLY: HIGH; NOW!",15));exchange(&h,g,1700);
    assert(log_count()==1&&log_verb(0)==LOG_CREATE&&log_bar(0)==-1&&log_performer(0)==-1);
    Project before=project;
    for(int i=2;i<LINES;i++)project.order[i]=i; /* hidden rows protected */
    assert(!log_copy());project=before;
    assert(log_copy()==3&&!log_shared()&&!audio.run&&audio.queued==-1);
    assert(ui.focus==2&&!strcmp(project.bank[2].text,log_text(0)));
    before.bank[2]=project.bank[2];assert(!memcmp(&before,&project,sizeof before));
    assert(log_toggle()&&log_shared()&&log_count()==1);
    session.frames=1800;action(SONG,1);action(SELECT,1);action(KNOB,1);action(PLAY,1);render(1);
    assert(audio.speech.playing&&audio.bar==1&&!g->out.verb&&log_count()==1);
    log_service();assert(g->out.verb==LOG_PLAY&&!g->out.n);exchange(&h,g,2000);
    assert(log_count()==2&&log_creator(0)==0&&log_performer(0)==1&&log_bar(0)==1);
    session.frames=2100;action(PLAY,1);action(SONG,1);action(TYPE,'!');assert(!log_shared());
    action(PLAY,1);render(1);log_service();exchange(&h,g,2300);
    assert(audio.speech.playing&&log_count()==2&&h.count==2&&!g->out.verb);
    assert(log_toggle());exchange(&h,g,2600);assert(log_creator(0)==1&&log_verb(0)==LOG_CREATE);
    assert(log_toggle()&&!log_shared());log_turn(10);assert(log_scroll()==2);
    before=project;assert(!duet_start(&h,2700,119));
    assert(duet_ready(g,1));exchange(&h,g,2800);
    assert(duet_start(&h,3000,119));exchange(&h,g,3100);exchange(&h,g,43000);exchange(&h,g,84000);
    session.frames=g->deadline-1;render(1);assert(audio.run&&g->playing&&g->bpm==119);
    unsigned elapsed=audio.frames;
    for(int i=0;i<180;i++)render(256);
    assert(g->left&&!g->playing&&audio.run&&audio.frames==elapsed+180*256);
    unsigned tick=audio.clock;render(64);
    assert(audio.clock==(tick+64*project.bpm)%(RATE*15)&&!memcmp(&before,&project,sizeof project));
    printf("Instrument: explicit reuse, real speech start, private edit, revoke; session %zu bytes\n",sizeof session);
}
static void controls(void){
    init();memset(&session,0,sizeof session);session.page=1;session.stage=LINKED;
    Duet *h=&session.sync,g;duet_open(h,HOST,1);duet_open(&g,GUEST,2);
    for(unsigned t=0;t<10;t++){exchange(h,&g,t*150);duet_confirm(h);duet_confirm(&g);}
    assert(duet_ready(&g,1));exchange(h,&g,1800);session.frames=1900;
    assert(duet_start(h,session.frames,180));project.section[1]=5;
    Project before=project;
    for(int i=0;i<1000&&h->turn<2;i++){
        if(!(i%8))exchange(h,&g,session.frames-100);
        render(256);duet_poll(&g,session.frames);
        if(h->playing&&!h->drop_at)assert(duet_drop(h));
    }
    assert(h->turn==2&&audio.run&&audio.bar==1&&!memcmp(&before,&project,sizeof project));
    Pulse bye;assert(roster_toggle()&&roster_remove());
    roster_turn(1);assert(!roster_confirm(&bye));roster_turn(-1);assert(roster_remove());
    session.confirm_until=session.frames;assert(!roster_confirm(&bye)&&h->members==1);
    assert(roster_remove()&&roster_confirm(&bye)==2&&duet_receive(&g,&bye,session.frames));
    unsigned frames=audio.frames;render(128);
    assert(g.left&&!h->members&&!h->left&&audio.run&&audio.frames==frames+128);
}
#endif
static void membership(void){
    Duet h,g[DUET_CLIENTS+1];duet_open(&h,HOST,1);
    for(unsigned i=0;i<=DUET_CLIENTS;i++)duet_open(&g[i],GUEST,2+i);
    for(unsigned t=0;t<10;t++)for(unsigned i=0;i<DUET_CLIENTS;i++){
        Pulse r=exchange(&h,&g[i],t*150);
        assert(!memcmp(&r.line,&(LogEntry){0},sizeof r.line));
        assert(!duet_share(&g[i],0,"A",1));duet_confirm(&g[i]);
    }
    Pulse p=duet_ping(&g[DUET_CLIENTS],1500),r;
    assert(!duet_reply(&h,10,&p,1550,&r));
    assert(!h.locked&&h.pending==1&&!duet_share(&h,0,"A",1));
    duet_confirm(&h);assert(duet_ready(g,1));exchange(&h,g,1700);
    assert(h.locked&&g->locked&&h.pending==2&&h.peer==g[1].self);
    assert(duet_share(&h,0,"A",1)&&duet_start(&h,2000,110));
    assert(!exchange(&h,g+1,2000).line.n&&!g[1].locked&&!g[1].armed);
    assert(duet_share(g,0,"B",1));
    for(unsigned i=1;i<DUET_CLIENTS;i++){
        duet_confirm(&h);r=exchange(&h,g+i,2300);
        assert(!r.line.n&&g[i].locked&&!g[i].armed&&!g[i].count);
    }
    exchange(&h,g,2500); /* queued before new confirmations */
    assert(g->failed&&!g->out.n&&h.count==1&&h.members==15&&g->armed);
    assert(duet_share(g,0,"C",1));p=duet_ping(g,2700);
    assert(!duet_reply(&h,3,&p,2750,&r));
    p.line.performer=2;assert(!duet_reply(&h,2,&p,2750,&r));
    p.line.performer=0;p.line.n=65;assert(!duet_reply(&h,2,&p,2750,&r));
    p.line.n=1;p.line.text[1]='!';assert(!duet_reply(&h,2,&p,2750,&r));
    p.line.text[1]=0;p.line.text[0]='\n';assert(!duet_reply(&h,2,&p,2750,&r));
    assert(h.count==1);
    for(unsigned i=0;i<DUET_CLIENTS;i++){
        exchange(&h,g+i,2900);
        assert(g[i].count==1+!i&&duet_line(&g[i],0)->creator==1);
    }
    assert(!duet_share(&h,0,"",0)&&!duet_share(&h,0,"?",65)&&!duet_share(&h,0,"\r",1));
    char full[LOG_LIMIT];memset(full,'Z',sizeof full);
    assert(duet_share(&h,0,full,sizeof full));
    for(int i=2;i<LOG_LINES;i++){duet_onset(&h,0,full,sizeof full,i);duet_service(&h);}
    assert(!duet_share(&h,0,"A",1));
    for(int j=0;j<=LOG_LINES;j++)for(unsigned i=0;i<DUET_CLIENTS;i++)exchange(&h,g+i,3200+j*150);
    assert(duet_share(&h,0,"A",1));
    for(unsigned i=0;i<DUET_CLIENTS;i++){exchange(&h,g+i,6000);same(&h,g+i);}
    assert(strlen(duet_line(&h,1)->text)==LOG_LIMIT);
    g->consent=0;exchange(&h,g,6250);
    assert(!g->locked&&!g->armed&&duet_share(&h,0,"B",1));
    duet_confirm(g);r=exchange(&h,g,6500);
    assert(!r.line.n&&g->locked&&!strcmp(duet_line(g,0)->text,"A"));
    duet_onset(g,0,"D",1,9);duet_service(g);assert(!g->out.verb);
    duet_onset(g,0,"C",1,9);assert(!g->out.verb);duet_service(g);
    assert(g->out.verb==LOG_PLAY&&!g->out.n&&!g->out.text[0]);
    p=duet_ping(g,6750);assert(duet_reply(&h,g->self,&p,6800,&r)); /* lost ACK */
    unsigned committed=h.tail;
    exchange(&h,g,7000);
    assert(!g->out.verb&&h.tail==committed&&!strcmp(duet_line(g,0)->text,"C"));
    assert(duet_line(g,0)->bar==9&&duet_line(g,0)->performer==1);
    assert(!strcmp(duet_line(g,1)->text,"A")&&!duet_receive(g,&r,7100));
    assert(duet_share(g,1,"D",1));p=duet_ping(g,7200);
    assert(duet_share(g,1,"D",1)&&!duet_ping(g,7300).line.n);
    exchange(&h,g,7400);assert(!g->cancel&&h.tail==committed);
    assert(!duet_reply(&h,g->self,&p,7600,&r)); /* reordered, revoked */
    exchange(&h,g+1,43000);p=duet_ping(g,54900);
    assert(!duet_reply(&h,g->self,&p,55000,&r)); /* late heartbeat before next audio poll */
    duet_poll(&h,55000);
    exchange(&h,g+4,55100);assert(h.pending==5&&g[4].me==5&&!g[4].locked);
    duet_confirm(&h);duet_confirm(g+4);
    for(unsigned t=55300;t<56600;t+=150)exchange(&h,g+4,t);
    assert(g[4].locked&&!g[4].count&&duet_line(&h,0)->performer==1);
    p=duet_ping(g+4,56700);p.line=(LogEntry){.verb=LOG_PLAY,.ref=1};p.base=1;
    assert(duet_reply(&h,g[4].self,&p,56750,&r)&&!r.grant&&!r.line.n&&h.tail==committed);
}
static void restart(void){
    Duet h,g;duet_open(&h,HOST,1);duet_open(&g,GUEST,2);
    for(unsigned i=0;i<10;i++){exchange(&h,&g,200*i);duet_confirm(&h);duet_confirm(&g);}
    for(unsigned cycle=0;cycle<3;cycle++){
        unsigned t=3000+cycle*92000;
        assert(h.locked&&g.locked&&duet_ready(&g,1));exchange(&h,&g,t);
        assert(duet_start(&h,t+200,120));
        for(unsigned j=500;j<89000;j+=500){
            exchange(&h,&g,t+j);duet_poll(&h,t+j+100);duet_poll(&g,t+j+100);
        }
        exchange(&h,&g,t+89000);assert(g.playing&&h.playing);
        assert(duet_fill(&h));duet_stop(cycle==1?&g:&h);exchange(&h,&g,t+89500);
        assert(!g.playing&&!h.playing&&!g.fill_at&&!h.fill_at&&g.locked&&h.locked);
        assert(!duet_ready_count(&h)&&!duet_start(&h,t+90000,120));
    }
    assert(h.events==3&&g.events==3);
    puts("Session: host and client stop, fresh ready and three starts on one pairing passed");
}
static void stage(void){
    Duet h,a,b;duet_open(&h,HOST,1);duet_open(&a,GUEST,2);duet_open(&b,GUEST,3);
    Duet *units[]={&h,&a,&b};unsigned clock[3]={0},entry=0,stamp=0;
    Pulse p,r,hello={0};
    for(unsigned t=1;t<=370000;t++){
        if(!(t%2205)){
            exchange(&h,&a,t-100);duet_confirm(&h);duet_confirm(&a);
            if(t>200000){
                p=duet_ping(&b,t-100);if(!p.to)hello=p;
                assert(duet_reply(&h,3,&p,t-50,&r));
                if(t<225000||t>235000)assert(duet_receive(&b,&r,t)); /* lose initial join offers */
                duet_confirm(&h);duet_confirm(&b);
            }
        }
        if(t==16000){assert(!duet_start(&h,t,137)&&duet_ready(&a,1));}
        if(t==22050){assert(duet_ready_count(&h)==1&&duet_start(&h,t,137));}
        if(t==225000){
            assert(h.playing&&a.playing&&b.live&&b.locked&&!b.armed&&!b.playing&&!b.events);
            assert(duet_state(&h,0)==PEER_LIVE&&duet_state(&h,1)==PEER_LOCKED);
            assert(duet_age(&h,1,t)<55&&duet_rtt(&h,1)==2);
            assert(duet_join(&b)&&!duet_join(&b)&&duet_drop(&h)&&!duet_drop(&a));
        }
        if(t==250000){
            assert(b.armed&&!b.events&&duet_state(&h,1)==PEER_JOINING&&h.join_ack==2);
            assert(a.joining==2&&a.drop_at==4&&b.drop_at==4&&!duet_tempo(&h,150));
            stamp=h.join_stamp;
        }
        for(int i=0;i<3;i++){
            Duet *u=units[i];
            if(duet_poll(u,t)&&i==2){
                entry=t;assert(h.turn==3&&u->turn==h.turn&&a.turn==h.turn&&h.downbeat==t);
            }
            if(u->playing){clock[i]+=duet_clock(u,t);if(clock[i]>=44100*240){clock[i]-=44100*240;duet_bar(u);}}
        }
    }
    assert(entry&&entry==stamp&&h.players==3&&a.players==3&&b.players==3);
    assert(h.events==1&&a.events==1&&b.events==1&&duet_state(&h,1)==PEER_LIVE);
    assert(!duet_remove(&h,2,2,&r));unsigned old=b.me;
    p=duet_ping(&b,370100);assert(duet_remove(&h,old,b.self,&r)==3);
    assert(!duet_receive(&a,&r,370100)&&duet_receive(&b,&r,370100));
    assert(b.left&&b.reason==LINK_REMOVED&&!b.playing&&h.players==1&&h.playing);
    assert(!duet_reply(&h,3,&p,370150,&r)&&!duet_reply(&h,3,&hello,370150,&r));
    duet_open(&b,GUEST,4);p=duet_ping(&b,370200);p.slot=old;
    assert(!duet_reply(&h,3,&p,370250,&r));p.slot=0;
    assert(duet_reply(&h,3,&p,370250,&r)&&duet_receive(&b,&r,370300));
    assert(b.me==old+4&&!b.locked&&h.pending==b.me&&!duet_remove(&h,old,3,&r));
    assert(duet_bye(&b,0,&p)&&!duet_reply(&h,3,&p,370350,&r)&&!h.pending&&h.playing);
    assert(duet_bye(&h,0,&r)==2&&duet_receive(&a,&r,370400)&&a.reason==LINK_ENDED&&!a.playing);
    printf("Stage: 137 BPM live entry at frame %u (turn 3), one launch each; targeted removal, replay rejection, leave/end\n",entry);
}
typedef struct {Pulse p;unsigned at,to,client;} Pending;
enum { HZ=44100, DURATION=665 };
static unsigned clock_at(int i,unsigned t){
    static const unsigned origin[]={0xfffe0000u,34910,0xff900000u,100000};
    return origin[i]+t+(i==1?t/10000:i==2?0u-t/10000:0);
}
/* A host tick may correspond to 0, 1 or 2 real guest samples. Exercise the
   exact sequencer increments, independently of display and packet cadence. */
static void drift(void){
    Duet d[4];Pending q[4]={0};unsigned local[4],clock[4]={0},bar[3][512]={0};
    unsigned random=71,drops=0,attempts=0,departed=0,last=0,expired=0,changes[3]={0};
    const unsigned when[]={150,350,480},tempo[]={137,60,180};Pulse stale={0};
    for(int i=0;i<4;i++){duet_open(d+i,i?GUEST:HOST,310+i);local[i]=clock_at(i,0);}
    for(unsigned t=1;t<=DURATION*HZ;t++){
        if(t==80*HZ){departed=d[3].me;last=d->clients[departed-1].last_rx;}
        if(t==90*HZ){
            assert(d[3].left&&expired==HZ+1&&d[0].playing&&d[1].playing&&d[2].playing);
            assert(!(d->members&(1u<<(departed-1)))&&!(d->consent&(1u<<(departed-1))));
            duet_open(d+3,GUEST,500);assert(!duet_receive(d+3,&stale,stale.echo+400));
        }
        if(!(t%2205))for(unsigned i=1;i<=3;i++){
            if(i==3&&t>=80*HZ&&t<90*HZ)continue;
            assert(!q[i].at);unsigned k=t/2205;
            Pulse p=duet_ping(d+i,local[i]);attempts++;
            if((i==1&&k>=5000&&k<5012)||(k+3*i)%10==0){drops++;continue;}
            random=random*1664525u+1013904223u;
            q[i]=(Pending){p,t+95+(random>>23),0,i};
        }
        for(unsigned i=1;i<=3;i++)if(q[i].at==t){
            Pending f=q[i];q[i].at=0;
            if(!f.to){
                Pulse r;assert(duet_reply(d,i,&f.p,local[0],&r));
                if(i==3&&r.cue)stale=r;
                attempts++;
                if((t/2205+i)%11==0){drops++;continue;}
                random=random*1664525u+1013904223u;
                q[i]=(Pending){r,t+95+(random>>23),i,i};
            }else{
                assert(duet_receive(d+i,&f.p,local[i]));
                duet_confirm(d+i);duet_confirm(d);
            }
        }
        if(t==HZ)for(int i=1;i<=3;i++)assert(duet_ready(d+i,1));
        if(t==3*HZ){assert(d->members==7);assert(duet_start(d,local[0],100));}
        if(t==92*HZ)assert(d[3].me==departed+4&&d[3].locked&&!d[3].playing&&!d[3].armed);
        for(int j=0;j<3;j++)if(t==when[j]*HZ){
            assert(!duet_tempo(d+1,tempo[j])&&duet_tempo(d,tempo[j]));
            changes[j]=d->turn+2;assert(d->tempo_at==changes[j]+1);
        }
        for(int i=0;i<4;i++)while(local[i]!=clock_at(i,t)){
            ++local[i];
            if(duet_poll(d+i,local[i])&&i<3)bar[i][0]=t;
            if(!i&&departed&&!expired&&!d->clients[departed-1].id)expired=local[0]-last;
            if(!d[i].playing)continue;
            unsigned rate=duet_clock(d+i,local[i]);
            assert(rate+1>=d[i].bpm&&rate<=d[i].bpm+1);
            clock[i]+=rate;
            if(clock[i]>=HZ*240){
                clock[i]-=HZ*240;duet_bar(d+i);unsigned n=d[i].turn;
                if(i<3){assert(n<512);bar[i][n]=t;}
                unsigned expected=100;
                for(int j=0;j<3;j++)if(changes[j]&&n>=changes[j])expected=tempo[j];
                assert(d[i].bpm==expected);
            }
        }
    }
    unsigned n=d->turn;assert(n>250&&d->events==1);
    for(int i=1;i<=2;i++){
        assert(d[i].events==1&&d[i].turn==n&&d[i].playing);
        unsigned peak=0,sum=0,after=0;
        for(unsigned j=0;j<=n;j++){
            assert(bar[i][j]&&bar[0][j]);int delta=(int)bar[i][j]-(int)bar[0][j];
            unsigned err=delta<0?-delta:delta;sum+=err;if(err>peak)peak=err;
            if(j&&bar[0][j-1]<251*HZ&&bar[0][j]>=251*HZ)after=err;
        }
        int end=(int)bar[i][n]-(int)bar[0][n];
        printf("Drift %+d ppm: %u boundaries, mean abs %.2f, peak %u, after outage %u, final %+d samples\n",
               i==1?100:-100,n+1,(double)sum/(n+1),peak,after,end);
        assert(peak<221&&sum<(n+1)*60);
    }
    printf("%d s: %u/%u drops, expired after %u samples; BPM switched at turns %u/%u/%u\n",
           DURATION,drops,attempts,expired,changes[0],changes[1],changes[2]);
}
int main(void){
    restart();
#ifdef RAMBLE_LINK
    instrument();
    controls();
#endif
    membership();
    stage();
    drift();
    Duet d[3];for(int i=0;i<3;i++)duet_open(d+i,i?GUEST:HOST,221+i);
    Pending q[64]={0};unsigned count=0,start[3]={0},drops=0,rejected=0;
    assert(!duet_start(d,0,100));
    Pulse stale={0};
    for(unsigned t=1;t<441000;t++){
        unsigned now[]={t+0xfffe0000u,t+34910+t/10000,t+123456-t/10000};
        if(!(t%2205))for(unsigned i=1;i<=2;i++){
            if(t>=(i==1?350000u:250000u))continue;
            unsigned k=t/2205+i;
            Pulse ping=duet_ping(d+i,now[i]);
            if(k%8==0){drops++;continue;}
            unsigned delay=k%11==0?3500:132+(k*53)%176;
            q[count++%64]=(Pending){ping,t+delay,0,i};
        }
        for(int j=0;j<64;j++)if(q[j].at==t){
            unsigned i=q[j].client;Pulse p=q[j].p,r;
            if(!q[j].to){
                if(!duet_reply(d,i,&p,now[0],&r)){rejected++;continue;}
                stale=r;
                if(t<90000)assert(!r.line.n&&!p.line.n);
                if((t/2205+i)%7==0){drops++;continue;}
                q[count++%64]=(Pending){r,t+132+(t%176),i,i};
                q[count++%64]=(Pending){r,t+3700,i,i};
            }else if(!duet_receive(d+i,&p,now[i]))rejected++;
        }
        if(t==44100){
            assert(!d->locked&&!d[1].locked&&!d[2].locked);
            for(int i=0;i<3;i++)duet_confirm(d+i);
        }
        if(t==60000){assert(d->pending&&d->locked);duet_confirm(d);assert(duet_ready(d+1,1)&&duet_ready(d+2,1));}
        if(t==88200){assert(d->locked&&d[1].locked&&d[2].locked);assert(duet_start(d,now[0],100));}
        if(t==90000){
            for(int i=0;i<3;i++)assert(duet_share(d+i,0,"REPEAT",6));
            assert(!duet_share(d+1,1,"D",1));
        }
        if(t==190000){duet_onset(d+1,0,"REPEAT",6,5);duet_service(d+1);}
        for(int i=0;i<3;i++)if(duet_poll(d+i,now[i]))start[i]=t;
        if(t==222222){
            assert(d->playing&&d[1].playing&&d[2].playing&&d->count==4);
            same(d,d+1);same(d,d+2);
            assert(duet_line(d,0)->performer==d[1].me&&duet_line(d,3)->creator==0);
            for(int j=0;j<20;j++)assert(duet_speaks(d,j)+duet_speaks(d+1,j)+duet_speaks(d+2,j)==1);
            assert(duet_speaks(d,0)&&duet_speaks(d+1,1)!=duet_speaks(d+1,3));
            assert(!duet_break(d+1,0)&&duet_break(d,0));
        }
        if(t==244000)for(int i=0;i<3;i++)assert(d[i].break_at==3&&!duet_speaks(d+i,2));
        if(t==300000){
            assert(d[2].left&&!d->left&&d->playing&&duet_speaks(d+1,3));
            assert(duet_share(d,0,"D",1)&&!duet_share(d+2,0,"D",1));
        }
    }
    same(d,d+1);assert(d->count==5&&d[2].count==4);
    for(int i=0;i<3;i++){
        int delta=(int)start[i]-(int)start[0];
        assert(d[i].events==1&&delta<220&&delta> -220&&d[i].left&&duet_speaks(d+i,1));
    }
    duet_open(d+1,GUEST,444);assert(!duet_receive(d+1,&stale,stale.echo+100));
    printf("Session: 4 slots, 3 clocks, skew %d/%d frames, %u dropped, %u stale; ordered log, break, local after loss\n",
           (int)start[1]-(int)start[0],(int)start[2]-(int)start[0],drops,rejected);
}
