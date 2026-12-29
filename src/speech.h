#ifndef RAMBLE_SPEECH_H
#define RAMBLE_SPEECH_H
#include <stdint.h>

enum { TEXT_LIMIT = 64, PHONE_LIMIT = 448 };
enum { DEADPAN, WARM, CLEAR, HUSH, GRAVEL, GLASS_VOICE, PULSE_VOICE, CHOIR, SPEECH_PROFILES };
typedef struct { uint8_t phone, index; } PhoneEvent;
typedef struct {
    PhoneEvent events[PHONE_LIMIT];
    unsigned count;
} Phrase;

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
} Speech;

/* Prepare in foreground, then keep the published phrase immutable until idle. */
int phrase_compile(Phrase *out, const char *text, unsigned length);
void speech_start(Speech *s, const Phrase *phrase);
void speech_render(Speech *s, const int controls[4], float *mono, unsigned frames);
#endif
