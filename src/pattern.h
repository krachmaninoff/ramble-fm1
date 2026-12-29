#pragma once
#include <stdint.h>

/* UI track IDs: 0 speech, 1 drums, 2..4 instruments. Per-instrument arrays
   and pattern_release use slots 0..2. Notes are semitone offsets from C. */
enum { PAT_SLOTS=3, PAT_STEPS=16, PAT_KEYS=49, PAT_REST=0, PAT_ZERO=25 };
enum { PAT_CHROMATIC, PAT_MAJOR, PAT_MINOR, PAT_MAJOR_PENT, PAT_MINOR_PENT, PAT_DORIAN, PAT_SCALES };
enum { PAT_FORWARD, PAT_REVERSE, PAT_BOUNCE, PAT_PARTICLE };
enum { PAT_UP, PAT_DOWN, PAT_UP_DOWN, PAT_PLAYED, PAT_RANDOM };
enum { PAT_QUARTER, PAT_HALF, PAT_NORMAL, PAT_DOUBLE, PAT_QUAD }; /* relative to sixteenths */
enum { PAT_VOICE, PAT_KICK, PAT_SNARE, PAT_HAT, PAT_A, PAT_B, PAT_C, PAT_LANES };

/* V7 extension: bytes only. No live notes, random state, UI or timers. */
typedef struct { uint8_t length,pulses,rotation,chance; } EuclidRow;
typedef struct { uint8_t speed,direction,transpose,start; } OrbitHead; /* transpose biased +24 */
typedef struct { uint8_t attack,duration,release,enabled; } PatternEnv; /* units 1,10,5 ms */
typedef struct { uint8_t rate,order,gate,hold; } ArpSettings;
typedef struct {
    EuclidRow row[PAT_LANES];
    uint8_t voice,gate[PAT_STEPS],drum[3]; /* voice: 0/GATE/EUCLID; drums: boolean */
    uint8_t mode[PAT_SLOTS]; /* 0 (existing steps/manual), EUCLID, ORBIT, ARP or CONTINUOUS */
    uint8_t pitch[PAT_SLOTS],euclid_scale; /* biased +24 */
    uint8_t phrase[PAT_STEPS],length,swing,orbit_scale; /* 0 rest, 1..49 pitch +25 */
    OrbitHead orbit[PAT_SLOTS];
    PatternEnv env[PAT_SLOTS];
    ArpSettings arp[PAT_SLOTS];
    uint8_t arp_scale;
} Pattern;

typedef struct {
    int position,previous,direction; /* -1 unplayed positions; direction +/-1 */
    int hit,skipped,note; /* last event; note after quantization */
    unsigned events,fires,seed;
} PatternTrace;
typedef struct {
    PatternTrace trace;
    int mode,owned,gate,wait,period,closing,remaining,attack,release,start,keys,swing;
    unsigned chord_id,revision;
    float gain,slope;
} PatternPlayer;
typedef struct { uint8_t step[PAT_STEPS],slice[PAT_STEPS],enabled; } PatternNotes;
typedef struct {
    PatternTrace row[PAT_LANES];
    PatternPlayer player[PAT_SLOTS]; /* trace for ORBIT, ARP and STEPS; Euclid uses row */
    PatternNotes notes[PAT_SLOTS];
    uint8_t drums[3][PAT_STEPS];
    int open,started; float voice_gain;
} PatternLive;
typedef struct {
    unsigned id,revision;
    uint8_t count,down;
    int8_t note[PAT_KEYS]; /* in press order, including latched keys */
    uint8_t pressed[PAT_KEYS];
} PatternChord;

extern Pattern pattern;
extern PatternLive pattern_live;
extern const char *const pattern_scales[PAT_SCALES];
int pattern_quantize(int note,int scale);
int pattern_pulse(const EuclidRow *row,int step);
int pattern_lane(void); /* EUCLID row at the UI focus */
int pattern_active(void); /* selected page is active on its target */
int pattern_dial(int k); /* 0..3, displayed units, respects DETAIL */
const PatternChord *pattern_chord(int slot);
void pattern_release(int slot,int note);

/* Core hooks. */
void pattern_default(Pattern *p);
int pattern_custom(void);
int pattern_valid(const Pattern *p);
void pattern_reset(void);
void pattern_start(void);
int pattern_action(int key,int delta);
void pattern_manual(int slot,int note);
void pattern_set_mode(int slot,int mode);
void pattern_forget(int slot);
void pattern_rest(int slot);
void pattern_step(int step);
int pattern_drum(int lane,int step);
float pattern_voice(float sample);
float pattern_sample(int slot,unsigned tick);
