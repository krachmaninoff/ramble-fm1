#pragma once
/* Two 33-sector generations. RMB2 commits remain readable. RMB3 reserves
   the exact destination and snapshot before writing a single payload byte.
   No erasing on load; only an explicit SAVE can recycle the inactive bank. */
enum { START=0x97000, BANK=33*4096, HEADER=256, MAX_DATA=134800 };
_Static_assert(START+2*BANK<=0xda000 && HEADER+MAX_DATA<=BANK,"save boundaries");
typedef struct { uint32_t magic,seq,size,check; } Commit;
enum { JOURNAL_OK,JOURNAL_INTERRUPTED,JOURNAL_READ_ONLY };
static int journal_warning; /* independent of whether a project was loaded */
enum { J_BAD=-1,J_EMPTY,J_VALID,J_PREPARED,J_LEGACY=0x32424d52u,J_CURRENT=0x33424d52u,
       J_INTENT=0x33504d52u,J_BLOCKS=33 };
typedef struct {
    uint32_t magic,address,seq,size,parent,crc,blocks[J_BLOCKS],check;
} JournalIntent;
_Static_assert(sizeof(JournalIntent)==160&&sizeof(Commit)+sizeof(JournalIntent)<=HEADER,"intent layout");
static unsigned journal_hash(unsigned h,const uint8_t *p,unsigned n){
    for(unsigned i=0;i<n;i++)h=(h^p[i])*16777619u;
    return h;
}
static unsigned intent_check(const JournalIntent *d){
    return journal_hash(2166136261u,(const uint8_t *)d,sizeof *d-4);
}
/* Independently verifiable prefixes. Never treat a valid intent alone as
   permission to erase arbitrary bytes inside the reserved extent. */
static unsigned journal_stride(unsigned size){
    unsigned n=128;while(n*J_BLOCKS<size)n*=2;return n;
}
static uint32_t journal_crc(const uint8_t *end){
    uint32_t crc;__builtin_memcpy(&crc,end-4,4);return crc;
}
static uint32_t commit_check(Commit c){
    uint32_t v=2166136261u;v=(v^c.magic)*16777619;v=(v^c.seq)*16777619;
    return (v^c.size)*16777619;
}
static int erased(const uint8_t *p,unsigned n){
    if(!p)return 0;
    for(unsigned i=0;i<n;i++)if(p[i]!=255)return 0;
    return 1;
}
/* A blank header does NOT establish ownership. Scan all slack, including
   the entire payload area of a seemingly empty bank, before either write. */
static unsigned journal_base(unsigned bank){return START+bank*BANK;}
static int journal_header(unsigned bank,Commit *c){
    const uint8_t *base=plat_data(journal_base(bank));
    if(!base)return J_BAD;
    __builtin_memcpy(c,base,sizeof *c);
    if(erased(base+sizeof *c,HEADER-sizeof *c)){
        if(erased(base,sizeof *c)){*c=(Commit){0};return J_EMPTY;}
        return c->magic==J_LEGACY&&c->seq&&c->size>=648&&c->size<=MAX_DATA&&
               c->check==commit_check(*c)?J_VALID:J_BAD;
    }
    JournalIntent d;__builtin_memcpy(&d,base+sizeof *c,sizeof d);
    if(d.magic!=J_INTENT||d.address!=journal_base(bank)||!d.seq||d.size<648||d.size>MAX_DATA||
       d.check!=intent_check(&d)||!erased(base+sizeof *c+sizeof d,HEADER-sizeof *c-sizeof d))return J_BAD;
    unsigned stride=journal_stride(d.size);
    for(unsigned i=0;i<J_BLOCKS;i++)if(i*stride>=d.size&&d.blocks[i])return J_BAD;
    *c=(Commit){J_CURRENT,d.seq,d.size,0};c->check=commit_check(*c);
    /* A torn commit must be an exact prefix of THIS commit, then erased. */
    const uint8_t *expected=(const uint8_t *)c;
    for(unsigned i=0;i<sizeof *c;i++)if(base[i]!=expected[i])
        return erased(base+i,sizeof *c-i)?J_PREPARED:J_BAD;
    return J_VALID;
}
static int journal_payload(unsigned bank,Commit c,int state,int retry);
static int inspect(unsigned bank,Commit *c){
    int status=journal_header(bank,c);
    if(status<0||!erased(plat_data(journal_base(bank))+HEADER+c->size,BANK-HEADER-c->size))return J_BAD;
    return journal_payload(bank,*c,status,0)?status:J_BAD;
}
/* Require a single unambiguous successor. Bind a preparation to its exact
   predecessor, never just a higher sequence number or a magic string. */
static int journal_target(const Commit old[2],const int state[2]){
    journal_warning=JOURNAL_READ_ONLY;
    if(state[0]<0||state[1]<0)return -1;
    unsigned active=state[1]==J_VALID&&(state[0]!=J_VALID||old[1].seq>old[0].seq);
    int have=state[active]==J_VALID;
    unsigned dst=have?!active:0,seq=have?old[active].seq:0;
    if(!have&&state[1]!=J_EMPTY)return -1;
    if(seq==~0u||(state[dst]==J_VALID&&old[dst].seq!=seq-1))return -1;
    if(state[dst]==J_PREPARED&&old[dst].seq!=seq+1)return -1;
    if(state[dst]!=J_EMPTY){
        unsigned newer=state[dst]==J_PREPARED?dst:active;
        if(old[newer].magic==J_CURRENT){
            JournalIntent d;
            __builtin_memcpy(&d,plat_data(journal_base(newer))+sizeof(Commit),sizeof d);
            uint32_t parent=have?journal_crc(plat_data(journal_base(!newer))+HEADER+old[!newer].size):0;
            if(d.parent!=parent)return -1;
        }
    }
    journal_warning=state[dst]==J_PREPARED?JOURNAL_INTERRUPTED:JOURNAL_OK;
    return (int)dst;
}
/* Return 1 if restored (even with a protected peer), 0 if no project yet,
   -1 if nothing usable. INTERRUPTED is conditional: only a matching partial
   block can be reclaimed. An unprovable retry reports READ_ONLY, no erase. */
static int journal_load(void){
    Commit old[2]={{0}};int state[2];
    for(unsigned i=0;i<2;i++)state[i]=inspect(i,old+i);
    int dst=journal_target(old,state);
    if(state[0]!=J_VALID&&state[1]!=J_VALID)return dst<0?-1:0;
    unsigned newer=state[1]==J_VALID&&(state[0]!=J_VALID||old[1].seq>old[0].seq);
    if(read_project(plat_data(journal_base(newer))+HEADER,old[newer].size,1))return 1;
    journal_warning=JOURNAL_READ_ONLY;return -1;
}

/* Main loop only. stream_project owns the format and CRC. Its callback may
   borrow stack bytes, live editable settings, or even a two-byte PCM block.
   Only exact take buffers are safe to retain; REC/BAKE pin those until idle. */
typedef struct {const uint8_t *p;unsigned n;} JournalSpan;
enum { J_IDLE,J_HEADERS,J_SLACK,J_VALIDATE,J_WAIT,J_ERASE,J_MORE,J_BLANK,
       J_PREPARE,J_VERIFY,J_PROGRAM,J_CHECK,J_COMMIT,J_READBACK,J_SECTOR=4096 };
static struct {
    unsigned phase,bank,base,pos,used,count,sliced;
    uint32_t quiet_since;
    Commit old[2],next;
    int state[2];
    JournalIntent intent;
    JournalSpan span[28];
    uint8_t meta[2560],page[256];
} writer;
_Static_assert(sizeof writer<3584,"journal RAM budget");
static int journal_busy(void){return writer.phase!=J_IDLE;}
static int journal_collect(const uint8_t *p,unsigned n){
    if(!n||n>MAX_DATA-writer.next.size||writer.count>=sizeof writer.span/sizeof writer.span[0])return 0;
    int pcm=0;
    for(int i=0;i<=SLOTS;i++)if(p==(const uint8_t *)takes[i].pcm){
        if(n>sizeof takes[i].pcm||n!=take_bytes(&takes[i]))return 0;
        pcm=1;break;
    }
    if(!pcm){
        if(n>sizeof writer.meta-writer.used)return 0;
        __builtin_memcpy(writer.meta+writer.used,p,n);
        p=writer.meta+writer.used;writer.used+=n;
    }
    writer.span[writer.count++]=(JournalSpan){p,n};writer.next.size+=n;
    return 1;
}
/* Hash snapshot spans without allocating another page or pinning transient
   addresses. A partial block can be proved by completing its erased suffix
   from the new SAVE in RAM only; never guess the missing bytes on NOR. */
static unsigned journal_suffix(unsigned h,unsigned skip,unsigned n){
    for(unsigned i=0;i<writer.count&&n;i++){
        JournalSpan s=writer.span[i];
        if(skip>=s.n){skip-=s.n;continue;}
        unsigned take=s.n-skip;if(take>n)take=n;
        h=journal_hash(h,s.p+skip,take);n-=take;skip=0;
    }
    return h;
}
static int journal_payload(unsigned bank,Commit c,int state,int retry){
    if(state==J_EMPTY)return 1;
    const uint8_t *base=plat_data(journal_base(bank)),*p=base+HEADER;
    if(c.magic==J_LEGACY)return read_project(p,c.size,0);
    JournalIntent d;__builtin_memcpy(&d,base+sizeof c,sizeof d);
    unsigned stride=journal_stride(c.size);
    for(unsigned pos=0,i=0;pos<c.size;pos+=stride,i++){
        unsigned n=c.size-pos;if(n>stride)n=stride;
        if(journal_hash(2166136261u,p+pos,n)==d.blocks[i])continue;
        /* Any commit bytes require a complete, validated project. Allow
           just one short block, followed by nothing but erased bytes. */
        if(state!=J_PREPARED||!erased(base,sizeof c)||!erased(p+pos+n,c.size-pos-n))return 0;
        unsigned used=n;while(used&&p[pos+used-1]==255)used--;
        if(!used)return 1;
        if(used==n)return 0;
        if(!retry)return 1; /* provisional only: SAVE must prove the suffix */
        if(writer.next.size<pos+n)return 0;
        unsigned h=journal_hash(2166136261u,p+pos,used);
        return journal_suffix(h,pos+used,n-used)==d.blocks[i];
    }
    return d.crc==journal_crc(p+c.size)&&read_project(p,c.size,0);
}
static int journal_begin(void){
    if(journal_busy()||audio.record>=0)return 0;
    writer.count=writer.used=writer.next.size=0;
    if(!stream_project(journal_collect)||writer.next.size<648)return 0;
    unsigned size=writer.next.size,stride=journal_stride(size);
    JournalSpan last=writer.span[writer.count-1];
    if(last.n!=4)return 0;
    writer.intent=(JournalIntent){.magic=J_INTENT,.size=size,.crc=journal_crc(last.p+4)};
    for(unsigned p=0,i=0;p<size;p+=stride,i++){
        unsigned n=size-p;if(n>stride)n=stride;
        writer.intent.blocks[i]=journal_suffix(2166136261u,p,n);
    }
    writer.quiet_since=plat_ms();writer.phase=J_HEADERS;
    return 1;
}
static unsigned journal_page(void){
    unsigned skip=writer.pos,used=0;
    for(unsigned i=0;i<writer.count&&used<sizeof writer.page;i++){
        JournalSpan s=writer.span[i];
        if(skip>=s.n){skip-=s.n;continue;}
        unsigned n=s.n-skip;
        if(n>sizeof writer.page-used)n=sizeof writer.page-used;
        __builtin_memcpy(writer.page+used,s.p+skip,n);
        used+=n;skip=0;
    }
    return used;
}
/* The first sector must demonstrate suspend while quiet. In the default
   unsliced build begin() is synchronous; never assume a JEDEC ID suffices.
   Wait through the longest echo gap (~372 ms) before a blocking erase. */
static int journal_can_erase(void){
#if FM1B_ERASE_SLICED
    if(writer.sliced&&!plat_flash_held())return 1;
#endif
    uint32_t now=plat_ms();
    int active=audio.run||audio.record>=0||sounding()||plate_energy>.00003f||plat_usb_audio_rec();
#if FELUCCA_UAC_OUT
    active|=usb.up&&usb.config&&uo.alt;
#endif
#ifdef RAMBLE_LINK
    active|=session.sync.armed||session.sync.playing;
#endif
    for(int i=0;i<FRAMES&&!active;i++)
        active=samples[i]>.00003f||samples[i]<-.00003f||second[i]>.00003f||second[i]<-.00003f;
    if(active)writer.quiet_since=now;
    return now-writer.quiet_since>=400;
}
static int journal_end(int result){writer.phase=J_IDLE;return result;}
/* One page program OR one erase API step per pass, never both. Blank scans
   yield every sector. As with stream_project at SAVE, the core's read-only
   codec validation is a single bounded project CRC pass (interrupts on). */
static int journal_poll(void){
    const uint8_t *p;unsigned n;int rc;
    switch(writer.phase){
    case J_IDLE:return 0;
    case J_HEADERS:{
        for(unsigned i=0;i<2;i++){
            writer.state[i]=journal_header(i,writer.old+i);
            if(writer.state[i]<0){journal_warning=JOURNAL_READ_ONLY;return journal_end(ERROR);}
        }
        writer.bank=0;writer.pos=HEADER+writer.old[0].size;writer.phase=J_SLACK;
        break;
    }
    case J_SLACK:
        n=BANK-writer.pos;if(n>J_SECTOR)n=J_SECTOR;
        if(!erased(plat_data(journal_base(writer.bank)+writer.pos),n)){
            journal_warning=JOURNAL_READ_ONLY;return journal_end(ERROR);
        }
        writer.pos+=n;
        if(writer.pos==BANK)writer.phase=J_VALIDATE;
        break;
    case J_VALIDATE:{
        if(!journal_payload(writer.bank,writer.old[writer.bank],writer.state[writer.bank],1)){
            journal_warning=JOURNAL_READ_ONLY;return journal_end(ERROR);
        }
        if(!writer.bank){writer.bank=1;writer.pos=HEADER+writer.old[1].size;writer.phase=J_SLACK;break;}
        int dst=journal_target(writer.old,writer.state);
        if(dst<0)return journal_end(ERROR);
        writer.bank=dst;writer.pos=0;writer.base=journal_base(dst);
        Commit parent=writer.old[!dst];
        writer.next.magic=J_CURRENT;writer.next.seq=parent.seq+1;writer.next.check=commit_check(writer.next);
        writer.intent.address=writer.base;writer.intent.seq=writer.next.seq;
        writer.intent.parent=parent.seq?journal_crc(plat_data(journal_base(!dst))+HEADER+parent.size):0;
        writer.intent.check=intent_check(&writer.intent);
        writer.phase=writer.old[dst].size?J_ERASE:J_PREPARE;
        break;
    }
    case J_WAIT:
        /* No mutations yet. Recheck both banks after an indefinite wait. */
        if(!journal_can_erase())return BUSY;
        writer.phase=J_HEADERS;break;
    case J_ERASE:
    case J_MORE:
        if(writer.phase==J_ERASE&&!journal_can_erase()){
            if(!writer.pos)writer.phase=J_WAIT;
            return BUSY;
        }
        rc=writer.phase==J_MORE?plat_data_erase_more():plat_data_erase_begin(writer.base+writer.pos);
        if(rc<0)return journal_end(ERROR);
        if(!rc)writer.sliced=writer.phase==J_MORE;
        writer.phase=rc?J_MORE:J_BLANK;
        break;
    case J_BLANK:
        if(!erased(plat_data(writer.base+writer.pos),J_SECTOR))return journal_end(ERROR);
        writer.pos+=J_SECTOR;
        if(writer.pos<HEADER+writer.old[writer.bank].size)writer.phase=J_ERASE;
        else {writer.pos=0;writer.phase=J_PREPARE;}
        break;
    case J_PREPARE:
        if(!erased(plat_data(writer.base),HEADER)||
           plat_data_write(writer.base+sizeof(Commit),&writer.intent,sizeof writer.intent))return journal_end(ERROR);
        writer.phase=J_VERIFY;break;
    case J_VERIFY:
        p=plat_data(writer.base);
        if(!erased(p,sizeof(Commit))||!erased(p+sizeof(Commit)+sizeof writer.intent,
           HEADER-sizeof(Commit)-sizeof writer.intent))return journal_end(ERROR);
        for(unsigned i=0;i<sizeof writer.intent;i++)
            if(p[sizeof(Commit)+i]!=((const uint8_t *)&writer.intent)[i])return journal_end(ERROR);
        writer.phase=J_PROGRAM;
        break;
    case J_PROGRAM:
        n=journal_page();
        if(!n||n>writer.next.size-writer.pos||!erased(plat_data(writer.base+HEADER+writer.pos),n)||
           plat_data_write(writer.base+HEADER+writer.pos,writer.page,n))return journal_end(ERROR);
        writer.pos+=n;
        if(writer.pos==writer.next.size)writer.phase=J_CHECK;
        break;
    case J_CHECK:
        if(!journal_payload(writer.bank,writer.next,J_VALID,0))return journal_end(ERROR);
        writer.phase=J_COMMIT;break;
    case J_COMMIT:
        if(!erased(plat_data(writer.base),sizeof(Commit))||plat_data_write(writer.base,&writer.next,sizeof writer.next))return journal_end(ERROR);
        writer.pos=0;writer.phase=J_READBACK;break;
    case J_READBACK:{
        /* Verify exact snapshot bytes, including CRC, then header and tail. */
        if(writer.pos<writer.next.size){
            n=journal_page();p=plat_data(writer.base+HEADER+writer.pos);
            if(!p||!n)return journal_end(ERROR);
            for(unsigned i=0;i<n;i++)if(p[i]!=writer.page[i])return journal_end(ERROR);
            writer.pos+=n;break;
        }
        n=BANK-HEADER-writer.pos;if(n>J_SECTOR)n=J_SECTOR;
        if(!erased(plat_data(writer.base+HEADER+writer.pos),n))return journal_end(ERROR);
        writer.pos+=n;
        if(writer.pos+HEADER==BANK){
            Commit c;
            if(journal_header(writer.bank,&c)!=J_VALID||c.seq!=writer.next.seq||c.size!=writer.next.size)return journal_end(ERROR);
            journal_warning=JOURNAL_OK;
            return journal_end(SAVED);
        }
        break;
    }
    default:return journal_end(ERROR);
    }
    return 0;
}
