#ifndef RAMBLE_SCOPE_H
#define RAMBLE_SCOPE_H

#include <stdint.h>
#include "speech.h"

enum {
    SCOPE_RATE = 44100, SCOPE_WINDOW = 1024,
    SCOPE_ROWS = 32, SCOPE_POINTS = 32,
    SCOPE_TRACES = 2, SCOPE_PHASE = 128
};

typedef struct {
    /* Chronological signed strongest (L+R)/2 in each 32-frame bin, +/-127. */
    int8_t wave[SCOPE_POINTS];
    int16_t negative, positive; /* across both channels, zero-based, +/-32767 */
    /* Stereo RMS envelopes, 255 = 1 FS. Approximate splits at 305, 2450 Hz;
       instantaneous attack, 3/4 release per window. Width is raw RMS of
       (L-R)/2 on the same scale, not a correlation or a percentage. */
    uint8_t low, mid, high, width;
} scope_row;

typedef struct {
    /* Synchronous L/R means, 8 frames per point, oldest first, +/-127. */
    int8_t left[SCOPE_PHASE], right[SCOPE_PHASE];
} scope_trace;

typedef struct {
    uint32_t serial; /* completed windows modulo 2^31, including silence */
    scope_row row[SCOPE_ROWS];        /* [0] newest, unfilled rows are zero */
    scope_trace trace[SCOPE_TRACES];  /* trace[i] belongs to row[i] */
} scope_view;

/* Cold boot is already silent. Reset only with producer and reader stopped. */
void scope_reset(void);

/* One audio producer. Planar finite PCM [-1,1], frames per channel. Pass
   NULL right for mono. Feed silence too; only audio advances the history. */
void scope_push(const float *left, const float *right, unsigned frames);

/* One foreground reader. Call once per display frame, reuse across bands.
   Static copy valid until the next snapshot/reset. NULL after two collisions:
   skip that display frame. The audio producer never waits for the reader. */
const scope_view *scope_snapshot(void);

/* Strip 0 already carries isolated speech. Only its vowel color has to
   cross separately; publish it once per audio block. */
void voice_scope_reset(void);
void voice_scope_push(const Speech *voice);
unsigned voice_formant(void);

/* Two consecutive exposures of each mixer strip and the actual recording
   tap, decimated to the take rate. Shared across all three LCD bands. */
enum { TRACE_N=80, TRACE_LANES=6, TRACE_AGES=2, TRACE_REC=5 };
typedef struct { int8_t pcm[TRACE_LANES][TRACE_N]; } TraceBlock;
typedef struct { TraceBlock block[TRACE_AGES];unsigned serial; } TraceView;
void trace_sample(const float channels[5],float recording);
const TraceView *trace_snapshot(void);

#endif
