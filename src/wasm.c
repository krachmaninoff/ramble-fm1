#include "core.h"
#include <stddef.h>
void *memset(void *p,int c,size_t n){uint8_t *d=p;while(n--)*d++=c;return p;}
void *memcpy(void *p,const void *q,size_t n){uint8_t *d=p;const uint8_t *s=q;while(n--)*d++=*s++;return p;}
/* Check the same wire format as recall without touching the live project. */
__attribute__((export_name("validate")))
int validate(int size){return read_project(storage(),size,0);}

__attribute__((export_name("fresh"))) void fresh(void){empty_project();}

/* A borrowed, NUL-terminated candidate, never the draft or its cursor.
   Keep the layout of Suggestions private to the native editor. */
__attribute__((export_name("suggestion")))
const char *suggestion(unsigned index){
    if(!ui.edit||ui.grid||ui.scope||ui.track||ui.bus||ui.song||ui.bank||ui.pattern||ui.morph||
       (ui.age&&(ui.clear||ui.replace>=0))||index>=ui.choices.count||
       index>=sizeof ui.choices.word/sizeof ui.choices.word[0])return NULL;
    return ui.choices.word[index];
}

static int dial(int k){
    if(browser.open)return source_dial(k);
    if(ui.morph)return morph_dial(k);
    if(ui.pattern)return pattern_dial(k);
    Mixer *m=&project.mix;
    Strip *s=&m->channel[ui.track];
    if(ui.bus){
        if(ui.routing)return !k?ui.destination:k==1?s->level:0;
        const int values[][4]={{s->level,s->pan,s->delay,s->plate},{s->type,s->cut,s->res,0},
            {s->delay,m->time,m->feedback,m->tone},{s->plate,m->decay,m->damp,m->pre},
            {m->ping,m->sync,m->width,m->echo},{m->return_level,m->bright,m->mod,m->feed}};
        return values[ui.bus-1+(ui.detail&&ui.bus>=3?2:0)][k];
    }
    if(ui.grid)return k?ui.pick/GLYPH_COLS:ui.pick;
    if(ui.song){
        const int row[]={lane_edit_ref(),project.length,project.bpm,project.repeats[ui.bar]};
        return row[k];
    }
    if(!ui.track)return project.bank[ui.focus].k[k];
    if(ui.track==1){Beat b=library.drum[lane_edit_ref()];return !k?project.bpm:k==1?b.style:k==2?b.part:b.kit;}
    int part=ui.track-2;
    Patch *p=&project.patch[part];
    if(atmosphere(part)&&!ui.steps)return k==0?p->grain[0]:k==1?p->pitch-24:k==2?p->grain[3]:s->plate;
    if(ui.steps){
        if(k>=2&&p->mode<SUB)return k==2?p->mode:s->plate;
        if(k>=2&&p->mode==SUB){Sound t=library.synth[part][lane_edit_ref()];return k==2?t.phrase&63:tone_id(t);}
        return k?ui.note:project.bpm;
    }
    if(ui.detail&&p->mode==SUB)return tone_dial(part,0,k);
    Detail *opt=&project.detail[part];
    if(ui.detail&&p->mode==CLIP){
        Slice cut=slice_info(part,opt->slice);
        const Cuts *cuts=&takes[slots[part]].cuts;
        const int v[]={cut.end?cuts->at[cut.first]:cut.lo,cut.end?cuts->at[cut.end]:cut.hi,opt->fade,opt->autoplay};
        return v[k];
    }
    if(ui.detail&&p->mode==GRAIN){
        const int v[]={opt->scan-100,opt->mix,opt->interval,project.quality};
        return v[k];
    }
    if(p->mode==CLIP)return p->trim[k];
    if(p->mode==GRAIN)return p->grain[k];
    if(p->mode==STRETCH){
        const int v[]={p->ratio,stretch_quality[part],p->pitch-24,p->cents_lo+p->cents_hi*256-600};
        return v[k];
    }
    return project.part[ui.track-2].macro[k];
}

int state(int id){
    int part=ui.track-2;
    switch(id){
    case 0:return audio.run;
    case 1:return ui.edit;
    case 2:return ui.focus;
    case 3:return ui.track;
    case 4:return ui.song;
    case 5:return ui.grid;
    case 6:return audio.record+1;
    case 7:return sounding();
    case 8:return audio.frames;
    case 9:return audio.id;
    case 10:return project.bank[ui.focus].n;
    case 11:return ui.steps;
    case 12:return ui.bus;
    case 13:return ui.detail;
    case 14:return ui.bank;
    case 15:return ui.bar;
    case 16:return project.section[ui.bar];
    case 17:return project.loop;
    case 18:return audio.queued;
    case 19:return ui.undo;
    case 20:return ui.age?ui.clear:0;
    case 21:return ui.pick;
    case 22:return ui.lane;
    case 23:return project.bank[ui.focus].profile;
    case 24:return ui.include;
    case 25:return project.mix.channel[ui.track].flags;
    case 26:return project.mix.hold;
    case 27:return part>=0?project.patch[part].mode:-1;
    case 28:return part>=0&&heads[part].running&&heads[part].mode==project.patch[part].mode;
    case 29:return part>=0&&project.patch[part].freeze;
    case 30:return part>=0&&lane_enabled(ui.track,lane_edit_ref());
    case 31:return ui.reduce;
    case 32:return audio.run?audio.step:-1;
    case 33:return ui.choice;
    case 34:return ui.choices.count;
    case 35:return ui.age?ui.replace:-1;
    case 36:return feed;
    case 37:return ui.caret[ui.focus];
    case 38:return audio.bar;
    case 39:return audio.repeat;
    case 40:case 41:case 42:case 43:return dial(id-40);
    case 44:case 45:case 46:return takes[slots[id-44]].n;
    case 47:{
        int mask=0;
        int t=ui.steps?ui.track:1,ref=lane_edit_ref();
        for(int j=0;j<16;j++)if(ui.pattern==GATE?pattern.gate[j]:lane_step(t,ref,ui.lane,j))mask|=1<<j;
        return mask;
    }
    case 48:return part>=0?project.detail[part].slice:0;
    case 49:return part>=0&&project.detail[part].auto_gain;
    case 50:return part>=0?sampler_gain(part):0;
    case 51:return ui.pattern;
    case 52:return pattern_active();
    case 53:return part>=0?pattern.mode[part]:ui.track?(pattern.drum[ui.lane]?EUCLID:0):pattern.voice;
    case 54:return ui.pattern==ARP?pattern.arp_scale:ui.pattern==ORBIT?pattern.orbit_scale:pattern.euclid_scale;
    case 55:return ui.orbit;
    case 56:return pattern.length;
    case 57:return part>=0?pattern.pitch[part]-24:0;
    case 58:return pattern_chord(part)->count;
    case 59:return pattern_chord(part)->down;
    case 60:case 61:{
        /* Two JS-safe masks, low 24 and high 25 notes, including HOLD. */
        const PatternChord *chord=pattern_chord(part);
        int mask=0;
        for(int j=0;j<chord->count;j++){
            int bit=chord->note[j]+(id==60?24:0);
            if(bit>=0&&bit<(id==60?24:25))mask|=1<<bit;
        }
        return mask;
    }
    case 62:return pattern.phrase[ui.orbit];
    case 63:return pattern_chord(0)->down+pattern_chord(1)->down+pattern_chord(2)->down;
    case 64:return ui.morph;
    case 65:return ui.param;
    case 66:case 67:case 68:case 69:case 70:case 71:case 72:{
        if(!ui.morph)return 0;
        MorphView v=morph_view(ui.track,ui.param);
        const int fields[]={v.low,v.high,v.enabled,v.hold,v.value,v.position,v.base};
        return fields[id-66];
    }
    /* Keep selection, per-cell pause, row overlay and the latched pass
       independent. Editing a different variation must not move its cursor. */
    case 73:return lane_editor();
    case 74:return lane_edit_ref();
    case 75:{
        int mask=0;
        for(int t=0;t<LANES;t++)mask|=lane_paused(ui.bar,t)<<t;
        return mask;
    }
    case 76:return row_paused(ui.bar);
    case 77:return lane_offset(ui.bar,ui.track);
    case 78:return lane_uses(ui.track,ui.track||ui.song?lane_edit_ref():ui.focus);
    case 79:
        if(ui.pattern==GATE)return pattern.voice==GATE?lane_position(0):-1;
        if(ui.track==1?pattern.drum[ui.lane]:part<0||pattern.mode[part])return -1;
        return audio.ref[ui.track]==lane_edit_ref()?lane_position(ui.track):-1;
    case 101:return audio.paused;
    case 102:return audio.ref[ui.track];
    case 103:return audio.offset[ui.track];
    case 109:return ui.scope;
    case 110:return fill_state();
    case 111:return part>=0&&synth_frozen(part);
    case 112:return part>=0?tone_dial(part,lane_edit_ref(),0):0;
    case 113:return part>=0?tone_dial(part,lane_edit_ref(),1):0;
    case 114:return ui.routing;
    case 115:return audio.record>=0?audio.source_mask:ui.sources;
    case 116:return ui.destination;
    case 117:return browser.open;
    case 118:return browser.pick;
    case 119:return browser.playing;
    case 120:return source_star(browser.pick);
    case 121:return source_available(browser.pick);
    case 122:return ui.manage;
    case 123:return ui.operation;
    case 124:return ui.confirming;
    case 125:return ui.agree;
    case 126:return preview_line();
    case 127:return voice_page()&&audio.record<0;
    case 128:return ui.map;
    case 129:return can_chop();
    case 130:return has_beat();
    case 131:return audio.audition;
    case 132:return ui.welcome;
    case 133:return empty_drums();
    case 134:return sample_page()?1+atmosphere(part):0;
    default:
        if(id>=80&&id<80+LANES)return lane_ref(ui.bar,id-80);
        if(id>=85&&id<85+PAT_STEPS&&ui.steps)return lane_step(ui.track,lane_edit_ref(),0,id-85);
        if(id>=104&&id<104+LANES)return (int)(meters[id-104]*1000);
        return 0;
    }
}
