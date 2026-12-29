#include "scope.h"
#include <stdatomic.h>

/* Only completed windows cross the ISR boundary. Atomic words make even a
   discarded copy race-free. The sequence is odd only during publication. */
typedef _Atomic uint32_t Word;
enum { ROW_WORDS = sizeof(scope_row)/4, TRACE_WORDS = sizeof(scope_trace)/4 };
_Static_assert(ATOMIC_INT_LOCK_FREE == 2 && sizeof(Word) == 4, "lock-free scope words");
_Static_assert(sizeof(scope_row) == 40 && sizeof(scope_trace) == 256, "scope layout");
static struct {
    Word sequence;
    Word rows[SCOPE_ROWS][ROW_WORDS];
    Word traces[SCOPE_TRACES][TRACE_WORDS];
} history;
static scope_view view;

/* Producer-private partial measurements persist across arbitrary block cuts. */
static struct {
    scope_row row;
    scope_trace trace;
    unsigned n;
    float l8, r8, l64, r64, power, power8, power64, side;
    float negative, positive, strongest;
} work;
_Static_assert(sizeof(history)+sizeof(view)+sizeof(work) < 4000, "scope RAM budget");

void scope_reset(void){
    __builtin_memset(&work,0,sizeof work);
    __builtin_memset(&history,0,sizeof history);
}

static void publish(Word *to,const void *from,unsigned words){
    const unsigned char *p=from;
    for(unsigned i=0;i<words;i++){
        uint32_t value;
        __builtin_memcpy(&value,p+4*i,4);
        atomic_store_explicit(to+i,value,memory_order_relaxed);
    }
}

static void collect(void *to,const Word *from,unsigned words){
    unsigned char *p=to;
    for(unsigned i=0;i<words;i++){
        uint32_t value=atomic_load_explicit(from+i,memory_order_relaxed);
        __builtin_memcpy(p+4*i,&value,4);
    }
}

const scope_view *scope_snapshot(void){
    for(int attempt=0;attempt<2;attempt++){
        uint32_t seq=atomic_load_explicit(&history.sequence,memory_order_acquire);
        if(seq&1)continue;
        uint32_t newest=(seq>>1)-1u;
        for(unsigned i=0;i<SCOPE_ROWS;i++)
            collect(&view.row[i],history.rows[(newest-i)&(SCOPE_ROWS-1)],ROW_WORDS);
        for(unsigned i=0;i<SCOPE_TRACES;i++)
            collect(&view.trace[i],history.traces[(newest-i)&(SCOPE_TRACES-1)],TRACE_WORDS);
        atomic_thread_fence(memory_order_acquire);
        if(atomic_load_explicit(&history.sequence,memory_order_relaxed)==seq){
            view.serial=seq>>1;
            return &view;
        }
    }
    return 0;
}

/* Floor of 255 * sqrt(mean square), saturated. Eight probes per level,
   once per window. A small negative power from roundoff also maps to zero. */
static unsigned level(float power){
    float scaled=power*(255.f*255.f/SCOPE_WINDOW);
    unsigned value=0;
    for(unsigned bit=128;bit;bit>>=1){
        unsigned v=value|bit;
        if(v*v<=scaled)value=v;
    }
    return value;
}

static unsigned envelope(unsigned prev,float power){
    unsigned release=prev*3/4,measured=level(power);
    return measured>release?measured:release;
}

static void finish(void){
    /* Nested box averages split sum of squares orthogonally: variation
       inside 8 frames, variation between 8-frame means within 64 frames,
       and the 64-frame means. Average channel powers, not channel signals,
       so anti-phase audio retains its energy. */
    scope_row *row=&work.row;
    float total=work.power*.5f, smooth=work.power8*4, bass=work.power64*32;
    row->low=envelope(row->low,bass);
    row->mid=envelope(row->mid,smooth-bass);
    row->high=envelope(row->high,total-smooth);
    row->width=level(work.side*.25f);
    row->negative=(int16_t)(work.negative*32767.f);
    row->positive=(int16_t)(work.positive*32767.f);

    uint32_t seq=atomic_load_explicit(&history.sequence,memory_order_relaxed);
    unsigned slot=seq>>1;
    atomic_store_explicit(&history.sequence,seq+1,memory_order_relaxed);
    atomic_thread_fence(memory_order_release);
    publish(history.rows[slot&(SCOPE_ROWS-1)],row,ROW_WORDS);
    publish(history.traces[slot&(SCOPE_TRACES-1)],&work.trace,TRACE_WORDS);
    atomic_store_explicit(&history.sequence,seq+2,memory_order_release);

    work.power=work.power8=work.power64=work.side=0;
    work.negative=work.positive=0;
    work.n=0;
}

void scope_push(const float *left,const float *right,unsigned frames){
    if(!right)right=left;
    while(frames){
        /* Keep the hot accumulators in registers until the next trace point
           or block edge. Never pad a short block or regroup its sums. */
        unsigned count=8-(work.n&7);
        if(count>frames)count=frames;
        frames-=count;
        work.n+=count;
        float a=work.l8,b=work.r8,power=work.power,side=work.side;
        float negative=work.negative,positive=work.positive,strongest=work.strongest;
        do{
            float l=*left++,r=*right++,sum=l+r,diff=l-r;
            power+=l*l+r*r;
            side+=diff*diff;
            a+=l;
            b+=r;
            float lo=l<r?l:r,hi=l>r?l:r;
            if(lo<negative)negative=lo;
            if(hi>positive)positive=hi;
            if(sum*sum>strongest*strongest)strongest=sum;
        }while(--count);
        work.power=power;
        work.side=side;
        work.negative=negative;
        work.positive=positive;
        work.strongest=strongest;
        unsigned n=work.n;
        if(n&7){
            work.l8=a;
            work.r8=b;
            return;
        }
        a*=.125f;
        b*=.125f;
        work.l8=work.r8=0;
        work.power8+=a*a+b*b;
        work.l64+=a;
        work.r64+=b;
        work.trace.left[n/8-1]=(int8_t)(a*127.f);
        work.trace.right[n/8-1]=(int8_t)(b*127.f);
        if(n&31)continue;
        work.row.wave[n/32-1]=(int8_t)(work.strongest*63.5f);
        work.strongest=0;
        if(n&63)continue;
        a=work.l64*.125f;
        b=work.r64*.125f;
        work.l64=work.r64=0;
        work.power64+=a*a+b*b;
        if(n==SCOPE_WINDOW)finish();
    }
}

static Word formant;
enum { TRACE_WORDS_PER_BLOCK=sizeof(TraceBlock)/4 };
#ifdef BOARD
__attribute__((section(".pool")))
#endif
static Word strips[TRACE_AGES+1][TRACE_WORDS_PER_BLOCK];
static Word trace_serial;
static TraceBlock staging;
static int point;
void voice_scope_reset(void){
    atomic_store_explicit(&formant,0,memory_order_relaxed);__builtin_memset(strips,0,sizeof strips);
    atomic_store_explicit(&trace_serial,0,memory_order_relaxed);point=0;
}
void trace_sample(const float channels[5],float recording){
    for(int j=0;j<TRACE_LANES;j++){
        float sample=(j==TRACE_REC?recording:channels[j])*360.f;
        staging.pcm[j][point]=(int8_t)(sample>127?127:sample< -127?-127:sample);
    }
    if(++point<TRACE_N)return;
    point=0;unsigned n=atomic_load_explicit(&trace_serial,memory_order_relaxed);
    publish(strips[n%(TRACE_AGES+1)],&staging,TRACE_WORDS_PER_BLOCK);
    atomic_store_explicit(&trace_serial,n+1,memory_order_release);
}
const TraceView *trace_snapshot(void){
    static TraceView view;
    for(int attempt=0;attempt<2;attempt++){
        unsigned n=atomic_load_explicit(&trace_serial,memory_order_acquire);
        for(unsigned j=0;j<TRACE_AGES;j++)collect(&view.block[j],strips[(n+TRACE_AGES-j)%(TRACE_AGES+1)],TRACE_WORDS_PER_BLOCK);
        atomic_thread_fence(memory_order_acquire);
        if(n==atomic_load_explicit(&trace_serial,memory_order_relaxed)){view.serial=n;return &view;}
    }
    return 0;
}
void voice_scope_push(const Speech *s){
    float v=s->freq[1]*.046f;
    atomic_store_explicit(&formant,v>255?255:v>0?(unsigned)v:0,memory_order_relaxed);
}
unsigned voice_formant(void){return atomic_load_explicit(&formant,memory_order_relaxed);}
