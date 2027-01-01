/* Local audition has its own generators. Never borrow a running slot, change
   the arrangement cursor or publish a preview to the session log. */
static Audio cue_audio;
static DrumState cue_drums;
static Head cue_head;
static unsigned shuffle_seed=73;
static const int cue_times[]={RATE/2,RATE,2*RATE,4*RATE};
static void source_pack(uint8_t p[9]){
    __builtin_memcpy(p,browser.stars,6);p[6]=browser.pick;
    /* XOR the defaults so projects which don't need V12 keep their old format. */
    p[7]=browser.filter|((browser.length^2)<<3)|(browser.fade<<5)|(browser.mute<<7);
    p[8]=browser.mode|((browser.level^2)<<2)|((browser.pan^1)<<4)|(browser.send<<6);
}
static int source_unpack(Browser *b,const uint8_t *p){
    __builtin_memcpy(b->stars,p,6);b->pick=p[6];b->filter=p[7]&7;
    b->length=((p[7]>>3)&3)^2;b->fade=(p[7]>>5)&3;b->mute=p[7]>>7;
    b->mode=p[8]&3;b->level=((p[8]>>2)&3)^2;b->pan=((p[8]>>4)&3)^1;b->send=p[8]>>6;
    return !(p[5]&128)&&b->pick<SOURCE_COUNT&&b->filter<6&&b->fade<3&&b->mode<3&&b->pan<3;
}
int source_star(int i){return (unsigned)i<SOURCE_COUNT&&((browser.stars[i/8]>>(i%8))&1);}
static int category(int i){return i<SOURCE_TAKE?1:i<SOURCE_TONE?2:i<SOURCE_BEAT?3:4;}
int source_available(int i){
    if((unsigned)i>=SOURCE_COUNT)return 0;
    if(browser.filter==5?!source_star(i):browser.filter&&browser.filter!=category(i))return 0;
    if(i<SOURCE_TAKE)return project.bank[i].n!=0;
    if(i<SOURCE_TONE)return takes[slots[i-SOURCE_TAKE]].n!=0;
    if(i<SOURCE_BEAT)return 1;
    for(int j=0;j<3;j++)for(int k=0;k<16;k++)if(drum_at(i-SOURCE_BEAT,j,k))return 1;
    return 0;
}
const char *source_name(int i){
    if((unsigned)i>=SOURCE_COUNT)return "";
    if(i<SOURCE_TAKE)return project.bank[i].text;
    if(i<SOURCE_TONE){const Line *l=&takes[slots[i-SOURCE_TAKE]].origin;return l->n?l->text:"TAKE";}
    if(i<SOURCE_BEAT)return timbres[i-SOURCE_TONE];
    return kits[library.drum[i-SOURCE_BEAT].kit];
}
int source_dial(int k){
    int v[]={browser.length,browser.filter,browser.mode,browser.fade,browser.level,browser.pan,browser.send,!browser.mute};
    return v[k+4*!!ui.detail];
}
static int source_next(int i,int dir){
    for(int n=0;n<SOURCE_COUNT;n++){
        i=wrap(i+dir,SOURCE_COUNT);if(source_available(i))return i;
    }
    return -1;
}
static void source_start(int i){
    browser.playing=0;
    if(!source_available(i))return;
    browser.position=0;browser.duration=cue_times[browser.length];
    if(i<SOURCE_TAKE){
        cue_audio.current=prepared[i][published[i]];
        speech_start(&cue_audio.speech,&cue_audio.current.phones);
        cue_audio.speech.profile=cue_audio.current.line.profile;
    }else if(i<SOURCE_TONE){
        const Take *take=&takes[slots[i-SOURCE_TAKE]];
        int frames=take_stride(take)*take->n;
        if(frames<browser.duration)browser.duration=frames;
    }else if(i>=SOURCE_BEAT){
        cue_drums=(DrumState){.live=library.drum[i-SOURCE_BEAT]};
        cue_audio.seed=73;cue_audio.step=0;cue_audio.clock=RATE*15;
        cue_audio.phase=cue_audio.sweep=cue_audio.prev=cue_audio.kick=cue_audio.hat=cue_audio.snare=0;
    }
    __asm__ volatile("" ::: "memory");browser.playing=i+1;
}
static float source_tick(void){
    int i=browser.playing-1,t=browser.position++,left=browser.duration-t;
    Audio *a=&cue_audio;float v=0;
    if(i<SOURCE_TAKE){
        const uint8_t *p=a->current.line.k;int k[]={p[0],p[1],p[2],p[3]};
        speech_render(&a->speech,k,&v,1);
        if(!a->speech.playing)left=1;
    }else if(i<SOURCE_TONE){
        const Take *take=&takes[slots[i-SOURCE_TAKE]];
        int step=take_stride(take),j=t/step,w=take_pcm(take,j);
        if(j+1<(int)take->n)w+=(take_pcm(take,j+1)-w)*(t%step)/step;
        v=w*(1.f/32768);
    }else if(i<SOURCE_BEAT)v=source_tone(&cue_head,i-SOURCE_TONE,!t);
    else{
        if(a->clock>=RATE*15){
            a->clock-=RATE*15;int s=a->step++&15,id=i-SOURCE_BEAT;
            int kick=drum_at(id,0,s),sn=drum_at(id,1,s),hat=drum_at(id,2,s);
            if(kick){a->kick=.16f*kick;a->phase=0;a->sweep=voices_drum[cue_drums.live.kit].sweep;}
            if(sn){a->snare=.10f*sn;cue_drums.ring=0;}
            if(hat)a->hat=.041f*hat;
        }
        a->clock+=project.bpm;v=drum_sample(a,&cue_drums);
    }
    int edge=left<t?left:t,fade=1544<<browser.fade;
    if(edge<fade)v*=edge/(float)fade;
    if(left<=1){
        if(!browser.mode||audio.record>=0)browser.playing=0;
        else source_start(browser.mode==1?i:source_next(i,1));
    }
    return v;
}
static void play(void);
static int source_action(int key,int d){
    Browser *b=&browser;
    if(key==PANIC){b->open=b->playing=0;return 0;}
    if(key==SOURCES&&!b->open){
        if(audio.record>=0||ui.routing||ui.edit||ui.scope){notice(BUSY);return 1;}
        b->open=1;ui.detail=0;
        if(!source_available(b->pick)){int j=source_next(b->pick,1);if(j>=0)b->pick=j;}
        return 1;
    }
    if(key==HOME||key==CANCEL||key==SOURCES){
        if(audio.record>=0)audio.record=-1;
        else b->open=ui.detail=0;
        b->playing=0;return 1;
    }
    if(key==REC){
        if(audio.record>=0)finish();
        else if(!source_available(b->pick))notice(EMPTY);
        else{
            b->playing=0;capture(SOURCE_FEED);
        }
        return 1;
    }
    if(audio.record>=0)return 1;
    if(key==PLAY){play();return 1;}
    if(key==ACCEPT){
        if(b->playing==b->pick+1)b->playing=0;
        else if(source_available(b->pick))source_start(b->pick);else notice(EMPTY);
    }else if(key==SELECT||key==SHUFFLE){
        if(key==SHUFFLE){shuffle_seed=shuffle_seed*1664525u+1013904223u;d=1+(shuffle_seed>>24)%SOURCE_COUNT;}
        int before=b->pick,dir=d<0?-1:1;
        for(int n=0;n<(d<0?-d:d);n++){
            int j=source_next(b->pick,dir);if(j<0)break;b->pick=j;
        }
        if(key==SHUFFLE&&before==b->pick){int j=source_next(before,1);if(j>=0)b->pick=j;}
    }else if(key==FAVORITE){
        if(source_available(b->pick))b->stars[b->pick/8]^=1<<(b->pick%8);
        if(b->filter==5){int j=source_next(b->pick,1);if(j>=0)b->pick=j;}
    }else if(key==TRACK||(key>=KNOB&&key<KNOB+4)){
        int k=key==TRACK?1:key-KNOB+4*!!ui.detail;
        uint8_t *field[]={&b->length,&b->filter,&b->mode,&b->fade,&b->level,&b->pan,&b->send,&b->mute};
        const int max[]={3,5,2,2,3,2,3,1};
        *field[k]=limit(*field[k]+(k==7?-d:d),0,max[k]);
        if(k==1&&!source_available(b->pick)){int j=source_next(-1,1);if(j>=0)b->pick=j;}
    }
    return 1;
}
