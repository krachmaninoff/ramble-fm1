/* Destructive operations affect working RAM only. The board journal and
   browser backup own their respective reload paths. */
static void erase_take(int i){
    Take *t=&takes[slots[i]];t->n=t->peak=0;t->origin=(Line){0};t->cuts=(Cuts){0};
    project.detail[i].slice=0;
    for(int id=0;id<VARIATIONS;id++)__builtin_memset(notes(i,id).slice,0,PAT_STEPS);
    browser.stars[1]&=~(1u<<i);
}
static void clear_strip(int i){
    int tr=i+2;
    erase_take(i);pattern_forget(i);
    project.patch[i]=(Patch){.trim={0,127,0,85},.grain={44,85,24,16},.pitch=24,.cents_lo=88,.cents_hi=2};
    project.part[i]=(Part){.macro={53,72,42,80}};project.detail[i]=defaults;
    stretch_quality[i]=0;project.mix.channel[tr]=(Strip){.level=100,.pan=100,.cut=82,.res=12};
    Pattern p;pattern_default(&p);
    pattern.mode[i]=p.mode[i];pattern.pitch[i]=p.pitch[i];pattern.row[PAT_A+i]=p.row[PAT_A+i];
    pattern.orbit[i]=p.orbit[i];pattern.env[i]=p.env[i];pattern.arp[i]=p.arp[i];
    __builtin_memset(library.synth[i],0,sizeof library.synth[i]);
    __builtin_memset(lanes.notes[i],0,sizeof lanes.notes[i]);
    for(int j=0;j<BARS;j++){
        assign(j,tr,0);lanes.row[j].pause&=~(1<<tr);lanes.row[j].offset[tr]=0;
    }
    __builtin_memset(&morph.route[(tr-1)*MOR_PARAMS],0,MOR_PARAMS*sizeof(MorphRoute));
    morph_reset(&morph);
}
static int manage_busy(void){
#ifdef RAMBLE_LINK
    if(session.sync.role)return 1;
#endif
    return audio.record>=0||audio.run||sounding()||moving||browser.open;
}
static void project_apply(void){
    int op=ui.operation,t=ui.track,id=lane_edit_ref(),i=t-2;
    ui.manage=ui.confirming=ui.agree=0;
    if(manage_busy()){notice(BUSY);return;}
    if(op==NEW_SONG||op==EXAMPLE_SONG){
        int reduce=ui.reduce;init();ui.reduce=reduce;ui.skip=1;
        if(op==NEW_SONG){
            project.length=1;project.order[0]=project.order[1]=REST;
            __builtin_memset(project.drums,0,sizeof project.drums);
            for(int j=0;j<2;j++){project.bank[j]=blank;prepare(j);ui.caret[j]=0;}
            project.order[0]=0;hints();
        }
        return;
    }
    if(op==CLEAN_STEPS){
        if(!t)__builtin_memset(pattern.gate,0,sizeof pattern.gate);
        else if(t==1){for(int s=0;s<16;s++)drum_set(id,ui.lane,s,0);}
        else write_notes(i,id,&(PatternNotes){0});
    }else if(op==CLEAN_ORBIT)__builtin_memset(pattern.phrase,0,sizeof pattern.phrase);
    else if(i<0){notice(LIMIT);return;}
    else if(op==CLEAN_TAKE)erase_take(i);
    else if(op==CLEAN_TRACK)clear_strip(i);
    ui.undo=0;pattern_reset();
}
static int manage_action(int key,int delta){
    ui.skip=1;
    if(key==PANIC||key==CANCEL||key==HOME||(ui.manage&&key==MANAGE)){
        ui.manage=ui.confirming=ui.agree=0;return key!=PANIC;
    }
    if(key==MANAGE){
        if(manage_busy()||ui.edit||ui.scope||ui.routing){notice(BUSY);return 1;}
        ui.notice=ui.age=ui.detail=ui.clear=0;ui.replace=-1;
        ui.manage=1;ui.operation=ui.track>=2?CLEAN_TAKE:CLEAN_STEPS;return 1;
    }
    if(key==SELECT){
        if(ui.confirming)ui.agree=delta>0;
        else{
#ifdef BOARD
            const int count=LOAD_SONG+1;
#else
            const int count=LOAD_SONG;
#endif
            do ui.operation=wrap(ui.operation+(delta>0?1:-1),count);
            while(ui.track<2&&(ui.operation==CLEAN_TAKE||ui.operation==CLEAN_TRACK));
        }
    }else if(key==ACCEPT){
        if(!ui.confirming){ui.confirming=1;ui.agree=0;}
        else if(!ui.agree)ui.confirming=0;
        else project_apply();
    }
    return 1;
}
