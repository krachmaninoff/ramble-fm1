#pragma once
#include <stdint.h>

enum { MOR_LEVEL,MOR_PAN,MOR_CUT,MOR_SEND,MOR_PLATE,MOR_POS,MOR_SIZE,MOR_DENS,MOR_SPREAD,MOR_FINE,MOR_PARAMS };
enum { MOR_LINEAR,MOR_SMOOTH,MOR_IN,MOR_OUT };
enum { MOR_ROUTES=40, MOR_BASE=-1000 };

/* V8: five mixer routes each on VOICE and DRUMS, ten each on A/B/C.
   Endpoints are offsets from the parameter minimum. High nibbles store
   the extra bits for cents (A low nibble, B high). A zero record is
   untouched: show the current base until the first edit or capture. */
typedef struct { uint8_t a,b,high,time,position,flags; } MorphRoute;
typedef struct { MorphRoute route[MOR_ROUTES]; } Morph;
extern Morph morph;

/* Signed display units: pan -100..100, fine -600..600 cents, size ms,
   density grains/s. Time = full round trip in tenths; position = 0..100
   before shaping. Value includes bypass. Reading never advances a route. */
typedef struct { int low,high,base,a,b,time,curve,hold,enabled,position,value; } MorphView;
extern const char *const morph_names[MOR_PARAMS],*const morph_curves[4];
MorphView morph_view(int track,int param);
int morph_dial(int k); /* K1..4 = A/B/TIME/CURVE; DETAIL = A/B/POS/HOLD */
int morph_action(int key,int delta);
int morph_custom(void);
int morph_valid(const Morph *m);
void morph_reset(const Morph *routes); /* validated V8 settings, or NULL for V1..V7 */
int morph_span(int frames); /* apply modulation, return frames to next control tick */
void sampler_morph(int slot,const int values[5]); /* POS..FINE, MOR_BASE = bypass */
