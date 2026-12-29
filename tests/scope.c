#include "scope.h"
#undef NDEBUG /* Zig cc defines this at -O2; keep the checks live. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

enum { N=SCOPE_WINDOW, WINDOWS=73 };
static float left[WINDOWS*N],right[WINDOWS*N];
static scope_view saved;
static const scope_view zero;

static const scope_view *read_at(unsigned serial){
    const scope_view *v=scope_snapshot();
    assert(v && v->serial==serial);
    return v;
}

static void boundaries(void){
    assert(!memcmp(read_at(0),&zero,sizeof zero));
    left[0]=-.5f;
    left[31]=.25f;
    left[32]=.75f;
    left[N-1]=-1;
    scope_push(left,0,N-1);
    scope_push(0,0,0);
    assert(!memcmp(read_at(0),&zero,sizeof zero));
    scope_push(left+N-1,0,1);
    const scope_view *v=read_at(1);
    assert(v->row[0].wave[0]==-63 && v->row[0].wave[1]==95);
    assert(v->row[0].wave[31]==-127 && !v->row[0].wave[30]);
    assert(v->row[0].negative==-32767 && v->row[0].positive==24575);
    assert(v->row[0].width==0 && v->trace[0].left[127]==-15);
    assert(!memcmp(v->trace[0].left,v->trace[0].right,SCOPE_PHASE));
    saved=*v;
    scope_push(right,0,N+13);
    assert(!memcmp(v,&saved,sizeof saved)); /* ISR cannot change this frame */
    v=read_at(2);
    assert(!memcmp(v->row+1,saved.row,sizeof(scope_row)));
    assert(!memcmp(v->trace+1,saved.trace,sizeof(scope_trace)));
    scope_reset();
    assert(!memcmp(read_at(0),&zero,sizeof zero));
}

static void stereo(void){
    for(int i=0;i<N;i++){
        left[i]=(i&32)?-1:1;
        right[i]=-left[i];
    }
    scope_push(left,right,N);
    const scope_view *v=read_at(1);
    assert(v->row[0].width==255 && v->row[0].mid==255);
    assert(v->row[0].low==0 && v->row[0].high==0);
    for(int i=0;i<SCOPE_POINTS;i++)assert(!v->row[0].wave[i]);
    for(int i=0;i<SCOPE_PHASE;i++){
        assert(v->trace[0].left[i]==((i&4)?-127:127));
        assert(v->trace[0].right[i]==-v->trace[0].left[i]);
    }
    /* A quarter cycle lag must keep the actual channel ordering. */
    for(int i=0;i<N;i++)right[i]=((i+48)&32)?-1:1;
    scope_push(left,right,N);
    v=read_at(2);
    assert(v->row[0].width==180);
    assert(v->trace[0].left[0]==127 && v->trace[0].right[0]==-127);
    assert(v->trace[0].left[2]==127 && v->trace[0].right[2]==127);
    assert(v->trace[1].right[2]==-127);
}

static void bands(void){
    const int periods[]={512,48,8};
    for(int k=0;k<3;k++){
        scope_reset();
        int half=periods[k]/2;
        for(int i=0;i<N;i++){
            int j=i%periods[k];
            left[i]=2.f*(j<half?j:periods[k]-j)/half-1.f;
        }
        scope_push(left,0,N);
        const scope_row *r=read_at(1)->row;
        printf("triangle %d frames: low/mid/high %u/%u/%u\n",periods[k],r->low,r->mid,r->high);
        if(k==0)assert(r->low>130 && r->mid<50 && r->high<10);
        if(k==1)assert(r->mid>125 && r->low<50 && r->high<60);
        if(k==2)assert(r->high>140 && !r->low && !r->mid);
    }

    scope_reset();
    for(int i=0;i<N;i++)left[i]=1;
    scope_push(left,0,N);
    const scope_row *r=read_at(1)->row;
    assert(r->low==255 && !r->mid && !r->high && !r->negative);
    memset(left,0,sizeof left);
    unsigned release=0;
    for(unsigned i=1;i<=2*SCOPE_ROWS;i++){
        unsigned prev=r->low;
        scope_push(left,0,N);
        r=read_at(i+1)->row;
        assert(r->low==prev*3/4 && !r->positive && !r->negative && !r->width);
        if(!r->low && !release)release=i;
        if(release && i==release+SCOPE_ROWS-1)break;
    }
    assert(release && !memcmp(r,zero.row,sizeof zero.row));
    printf("full-scale release %u silent windows, history silent at %u\n",release,release+SCOPE_ROWS-1);
}

static void cuts(void){
    uint32_t seed=97;
    for(unsigned i=0;i<WINDOWS*N;i++){
        seed=1664525u*seed+1013904223u;
        left[i]=(int)(seed&65535)/32768.f-1.f;
        right[i]=(int)(seed>>16)/32768.f-1.f;
    }
    for(int mono=0;mono<=1;mono++){
        scope_reset();
        scope_push(left,mono?left:right,WINDOWS*N);
        saved=*read_at(WINDOWS);
        for(unsigned step=1;step<=256;step*=16){
            scope_reset();
            for(unsigned i=0;i<WINDOWS*N;){
                unsigned count=step==16?1+i%317:step;
                if(count>WINDOWS*N-i)count=WINDOWS*N-i;
                scope_push(left+i,mono?0:right+i,count);
                i+=count;
                if((i&255)==0)read_at(i/N);
            }
            assert(!memcmp(read_at(WINDOWS),&saved,sizeof saved));
        }
    }
}

#ifdef _WIN32
/* Publish a known time code in every point and validate whole snapshots
   while a real second thread laps both rings. Missed snapshots are legal. */
enum { RUN=8192 };
static DWORD WINAPI producer(void *unused){
    (void)unused;
    for(unsigned n=1;n<=RUN;n++){
        for(int i=0;i<N;i++)left[i]=(float)(1+n%64)/64;
        scope_push(left,0,N);
    }
    return 0;
}

static void concurrent(void){
    scope_reset();
    HANDLE thread=CreateThread(0,0,producer,0,0,0);
    assert(thread);
    unsigned last=0,checked=0;
    do{
        const scope_view *v=scope_snapshot();
        if(!v || !v->serial)continue;
        assert(v->serial>=last && v->serial<=RUN);
        checked+=last!=v->serial;
        last=v->serial;
        for(unsigned i=0;i<SCOPE_ROWS;i++){
            int tag=i<last?(int)(1+(last-i)%64):0;
            assert(v->row[i].positive==tag*32767/64);
            for(int j=0;j<SCOPE_POINTS;j++)assert(v->row[i].wave[j]==tag*127/64);
            if(i<SCOPE_TRACES)for(int j=0;j<SCOPE_PHASE;j++){
                assert(v->trace[i].left[j]==tag*127/64);
                assert(v->trace[i].right[j]==tag*127/64);
            }
        }
    }while(last<RUN);
    assert(WaitForSingleObject(thread,10000)==WAIT_OBJECT_0);
    CloseHandle(thread);
    printf("concurrent producer: %d windows, %u distinct snapshots checked\n",RUN,checked);
}
#endif

int main(void){
    boundaries();
    stereo();
    bands();
    cuts();
#ifdef _WIN32
    concurrent();
#endif
    printf("scope OK: %zu byte view, %zu byte row, %zu byte trace\n",
           sizeof(scope_view),sizeof(scope_row),sizeof(scope_trace));
    return 0;
}
