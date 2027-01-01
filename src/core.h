#pragma once
#include "suggest.h"
#include "pattern.h"
#include "morph.h"
#ifdef BOARD
#define POOL __attribute__((section(".pool")))
#else
#define POOL
#endif
enum { RATE=44100, FRAMES=256, CAP=22050, LINES=8, BARS=16, SLOTS=3 };
enum { REST=LINES, SECTIONS=8, MAX_REPEATS=16, GLYPH_COLS=12, GLYPH_ROWS=4, SPACE_CELL=44 };
/* speech.h also calls profile 2 CLEAR. Core clients use VOICE_CLEAR for
   the profile; CLEAR on the panel is a separate, confirmed command. */
enum { VOICE_CLEAR=CLEAR };
#define CLEAR 40
enum { PLAY=1, EDIT, NEXT, VOICE, SELECT, ACCEPT, ERASE, MOVE, TYPE, REC, HOME, GRID,
       TRACK, KNOB, DETAIL=21, DRUM, SONG, SAVE, RECALL, REDUCE, CANCEL, PANIC, BAKE, NOTE, STEPS,
       MIX,FX,SOLO,DRY,INCLUDE,PHRASES=37,COPY,UNDO,QUEUE=41,LOOP,DELETE_AT,
       EUCLID=44,ORBIT,ENV,ARP,GATE,ACTIVATE,NOTE_OFF,LATCH_CLEAR,CONTINUOUS,
       MORPH=53,MORPH_A,MORPH_B,MORPH_HOLD,
       PAUSE_LANE=57,PAUSE_ROW,INSERT_PAUSE,OFFSET,LANE_EDIT,SCOPE_VIEW=62,FILL=63,ICE_HOLD=64,
       SOURCES,FAVORITE,SHUFFLE,MANAGE,NEW_LINE,LINE_BEAT,ADD_BAR,CONTROL_MAP,CHOP,BEAT_RECALL,DRONE_VIEW };
enum { CLEAN_TAKE,CLEAN_STEPS,CLEAN_ORBIT,CLEAN_TRACK,NEW_SONG,EXAMPLE_SONG,LOAD_SONG };
enum { LANES=5, VARIATIONS=4, ROW_PAUSE=1<<LANES };
typedef struct { char text[65]; uint8_t n,profile,k[4]; } Line;
typedef struct { Line line; Phrase phones; } Program;
enum { CLIP,GRAIN,STRETCH,SUB,CHIME,ENGINES };
enum { STYLES=16, PARTS=6, KITS=12, DRUM_FEED=-4, GROUP_FEED=-5 };
typedef struct { uint8_t style,part,kit; } Beat;
typedef struct { uint8_t sound,phrase,bank; } Sound;
static inline int tone_id(Sound v){return (v.sound&15)+16*v.bank;}
typedef struct { Beat drum[VARIATIONS]; Sound synth[SLOTS][VARIATIONS]; } Library;
extern Library library;
extern const char *const styles[STYLES+1],*const parts[PARTS],*const kits[KITS];
int fill_state(void);
enum { TIMBRES=32, PART_LINES=STYLES*3, STRIKE=0,PAD_MODE,LOOP_MODE };
enum { DEEP_BASS=16,REESE,FOLD_BASS,SLAB,HALO,TIDAL,DRONE,DARK,ARP_UP,ARP_DN,BOWED,RHODES,TAPE_STR,TAPE_AH,TAPE_FL,ONDES };
extern const char *const timbres[TIMBRES],*const gates[3],*const voicings[4],*const periods[4];
int tone_dial(int i,int id,int k);
void synth_freeze(int i);
int synth_frozen(int i);
enum { SLICES=36, LABEL_BYTES=72, UNNAMED=255, GRAIN_AUTO=0, GRAIN_22, GRAIN_44 };
/* A selection of zero is the whole take. 1..SLICES name individual cuts;
   SLICES+1..2*SLICES name words by their first cut. */
typedef struct {
    /* Whole-take trim residuals in PCM samples. Fade and added grain gap
       in ms; scan = 100 + signed %, mix = wet %. Step selections latch. */
    uint8_t fine[2],slice,fade,autoplay,auto_gain,scan,mix,interval,step[16];
} Detail;
typedef struct {
    uint16_t at[SLICES+1]; /* source samples, end exclusive */
    uint8_t word[SLICES],count,truncated;
    char labels[LABEL_BYTES]; /* private NUL-separated snapshot, independent of bank */
} Cuts;
typedef struct {
    int lo,hi,first,end,syllable; /* effective trim; [first,end) in Cuts; 0 = word */
    const char *name; /* NULL for whole take or unnamed cut */
} Slice;
typedef struct { uint8_t step[16],macro[4],enabled; } Part;
typedef struct {
    uint8_t mode, trim[4], grain[4], freeze, ratio, pitch, cents_lo, cents_hi;
} Patch;
typedef struct { float pos,rate; int age,duration; } Particle;
/* A short birth history for the LCD. Age is derived from Head.played, in
   samples, so a held scan never stops the life cycle of its grains. */
enum { GRAIN_TRAILS=16 };
typedef struct { uint32_t born; uint16_t start,span,life,seed; } Emission;
extern Emission emissions[SLOTS][GRAIN_TRAILS];
typedef struct {
    int running,mode,take,reverse,wait,hop,played,slice;
    unsigned seed;
    float pos,old,newer,rate,gain,meter,last;
    float target,osc,mod,filter,env,decay,slew;
    Sound tone;
    float upper,lower,motion,shade,attack;
    float satellite,slow,flutter,hammer,expression;
    Particle particles[8];
} Head;
typedef struct {uint8_t level,pan,delay,plate,flags,type,cut,res;} Strip;
enum { SOURCE_FEED=-6, SOURCE_TAKE=LINES, SOURCE_TONE=LINES+SLOTS,
       SOURCE_BEAT=SOURCE_TONE+TIMBRES, SOURCE_COUNT=SOURCE_BEAT+VARIATIONS };
typedef struct {
    uint8_t stars[6],pick,filter,length,mode,fade,level,pan,send,mute;
    int open,playing,position,duration;
} Browser;
extern Browser browser;
int source_star(int index);
int source_available(int index);
int source_dial(int k);
const char *source_name(int index);
float source_tone(Head *h,int id,int start);
void source_mix(float mono,float out[2]);
typedef struct {
    Strip channel[5];
    uint8_t time,feedback,tone,ping,sync,width,echo;
    uint8_t decay,damp,pre,return_level,bright,mod,feed,hold;
} Mixer;
enum { MUTED=1,SOLOED=2,BYPASS=4 };
typedef struct {
    Line bank[LINES]; uint8_t order[BARS],length,bpm;
    uint8_t drums[3][16];
    Patch patch[SLOTS];
    Part part[SLOTS];
    Mixer mix;
    uint8_t section[BARS],repeats[BARS],loop;
    Detail detail[SLOTS]; uint8_t quality;
} Project;
typedef struct {
    int16_t pcm[CAP]; unsigned n; Line origin;
    uint16_t wave[220];
    Cuts cuts;
    uint16_t peak;
    uint8_t stride; /* 0: legacy 16-bit. 4..127: companded print, frames per sample */
} Take;
static inline int take_stride(const Take *t){return t->stride?t->stride:4;}
static inline unsigned take_bytes(const Take *t){return t->stride?t->n:t->n*2;}
static inline int take_ms(const Take *t,int n){return (n*take_stride(t)*10)/441;}
static inline int take_pcm(const Take *t,int j){
    if(!t->stride)return t->pcm[j];
    unsigned a=((const uint8_t*)t->pcm)[j];
    int mag=((132+8*(a&15))<<((a>>4)&7))-132;
    return a&128?-mag:mag;
}
int print_length(void);
typedef struct {
    int focus,edit,grid,bar,lane,track,choice,pick,detail,song,reduce,skip;
    int caret[LINES],flash,changed,notice,age;
    int steps,note,replace,replace_source,bus,include;
    int routing,sources,destination;
    int power; /* 0 hidden, 1..4 = zero to three bars, 5 = USB */
    int bank,back,clear,undo; /* back: SONG/PHRASES or 0; clear: 1 line, 2 row while confirming */
    Suggestions choices;
    int pattern,orbit; /* page command (0 outside runners), shared note cursor */
    int morph,param; /* MORPH page open; selected parameter on ui.track */
    int scope; /* master projection over the current panel */
    int manage,operation,confirming,agree;
    unsigned gesture;
    int direction,step_key,map,welcome;
} Panel;
typedef struct {
    Program current; Speech speech;
    int run,bar,id,step,first;
    volatile int preview,request; /* one-based local line, independent of transport */
    volatile int record;
    int source_mask;
    unsigned display_phase;
    int audition,read;
    int repeat; /* current pass, 1..repeats[bar] */
    volatile int queued; /* -1 none, row or BARS + phrase. Use helpers below. */
    /* Downbeat snapshot. blocked includes leading rests, paused does not. */
    uint8_t ref[LANES],offset[LANES],paused,blocked,closing;
    unsigned clock,frames,seed;
    float kick,snare,hat,sweep,phase,prev,energy,drum,level,last,tail;
} Audio;
extern Project project;
extern Mixer *morph_mix; /* audio view, aliases project.mix when bypassed */
extern Panel ui;
extern Audio audio;
extern Take takes[SLOTS+1];
extern int slots[SLOTS];
extern Head heads[SLOTS];
extern int feed;
extern int16_t record_edges[220][2];
extern float strip_pcm[LANES];
extern float return_pcm[2];
#ifdef BOARD
extern const int32_t *record_usb;
#endif
void sampler_reset(int);
void sampler_turn(int,int,int);
/* Sampler functions use slot indices 0..2, not the five-channel UI index. */
Slice slice_info(int track,int selection);
void slice_turn(int track,int delta);
void trigger_slice(int track,int note,int selection);
int sampler_gain(int track);
int grain_quality(void); /* effective shared GRAIN_22 / GRAIN_44 */
void trigger(int,int);
float sampler_tick(int);
int sounding(void);
const Take *recording(void);
extern float samples[FRAMES];
extern float plate_energy;
extern float second[FRAMES],meters[5];
float *right_output(void);
void mix_default(Mixer *m);
void mix_reset(void);
void mix_turn(int k,int delta);
void mix_prepare(void);
void mix_sample(const float in[5],float out[2],float *voice);
void mix_frame(const float in[5],float out[2],float *voice);
int mix_valid(const Mixer *m);
extern const char alphabet[];
extern const char *const voices[];
extern const char *const sections[SECTIONS];
int phrase_uses(int id); /* active occurrences, not repeat count */
int free_phrase(void);   /* first safe copy destination or -1 */
/* SONG/STEP display API. Rows, track IDs (VOICE, DRUMS, A/B/C), pattern
   IDs and steps are zero based. Track 0 references a phrase or REST.
   lane_paused is the cell flag alone: a row pause overlays all five. */
int lane_ref(int row,int track); /* -1 for invalid coordinates */
int lane_paused(int row,int track);
int row_paused(int row);
int lane_offset(int row,int track); /* leading sixteenths, 0..15 */
int lane_uses(int track,int id); /* active occurrences, including paused */
int lane_editor(void); /* non-voice SONG editor */
int lane_edit_ref(void); /* current editor reference; base pattern elsewhere */
int lane_step(int track,int id,int drum,int step); /* drums 0..2; pitch 0 or note+25 */
int lane_slice(int track,int id,int step);
int lane_enabled(int track,int id);
int lane_position(int track); /* sounding local step, -1 if waiting/paused */
int queued_bar(void);    /* zero-based, -1 if no queued song row */
int queued_line(void);   /* zero-based, REST, or -1 if no cue */
int next_line(void);     /* next downbeat incl. cue, REST, or -1 for stop */
int preview_line(void); /* one-based line or zero */
int can_chop(void);
int has_beat(void);
void empty_project(void);
int empty_drums(void);
int sample_page(void);
int atmosphere(int slot);
void texture_off(int slot);
int voice_page(void);
void init(void);
void action(int key,int delta);
void transport_stop(void);
float *render(int n);
uint16_t *draw(unsigned ms);
uint16_t *draw_band(unsigned ms,int offset);
uint8_t *storage(void);
int pack(void);
int unpack(int size);
typedef int (*Sink)(const uint8_t *,unsigned);
int stream_project(Sink sink);
int read_project(const uint8_t *data,int size,int apply);
void notice(int code);
enum { SAVED=1, ERROR, LOADED, FULL, QUIET, READY, BUSY, EMPTY, LIMIT, LONG, CONFIRM, NO_WORDS };
extern uint8_t stretch_quality[SLOTS];
