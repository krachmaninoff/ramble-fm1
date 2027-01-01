#ifndef RAMBLE_SPEECH_H
#define RAMBLE_SPEECH_H
#include <stdint.h>

enum { TEXT_LIMIT = 64, PHONE_LIMIT = 448 };
enum { DEADPAN, WARM, CLEAR, HUSH, GRAVEL, GLASS_VOICE, PULSE_VOICE, CHOIR,
       ROWAN, MARA, ELLIS, SPEECH_PROFILES };
typedef struct { uint8_t phone, index; } PhoneEvent;
typedef struct {
    PhoneEvent events[PHONE_LIMIT];
    unsigned count;
    uint8_t beats[TEXT_LIMIT]; /* vowel groups in the clause at this text offset */
    uint8_t delivery[TEXT_LIMIT/4]; /* two bits per text offset, compiled only */
} Phrase;

enum { TRACT_ORDER=18 };
typedef struct {
    float reflection[TRACT_ORDER],transmission[TRACT_ORDER],memory[TRACT_ORDER+1];
    float time,rate,older,newer,period,remaining,carry,jitter,shimmer,air;
    float start,body,end,amplitude,position,periodicity,envelope,flow;
    float opening,open_step,pressure,dispersion[2];
    unsigned phone,left,right,advance,final,wh;
} Tract;

typedef struct {
    const Phrase *program;
    uint32_t cursor, elapsed, duration, closure, seed;
    float phase, low, previous, fade, dc;
    float freq[3], coefficient[3], radius[3], y1[3], y2[3];
    float voice, noise, pitch;
    float bandwidth[2], held_sample, speaker;
    unsigned sample_clock;
    unsigned playing, stopping, character;
    unsigned profile, syllable;
    float inflection, slope, pitch_target, breath_noise;
    float accent, level, blend, blend_step;
    float curvature, clarity;
    unsigned weak;
    Tract tract;
} Speech;

/* Prepare in foreground, then keep the published phrase immutable until idle. */
int phrase_compile(Phrase *out, const char *text, unsigned length);
void speech_start(Speech *s, const Phrase *phrase);
unsigned speech_frames(const Phrase *p,unsigned style,int rate);
void speech_render(Speech *s, const int controls[4], float *mono, unsigned frames);
#endif
