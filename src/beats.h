#pragma once
/* Sixteenth masks, leftmost bit first. Each family has an independent
   pocket, cut and turnaround. A loaded part becomes ordinary editable hits. */
const char *const styles[]={"CUSTOM","BREAKS","ROCK","HOUSE","DUB","TRIP HOP","AMBIENT","DEEP","ELECTRO",
    "JAZZ","ALT ROCK","GAZE","GARAGE","JUNGLE","TECHNO","FUNK","HALFTIME"};
const char *const parts[]={"MAIN","LIFT","BREAK","FILL","INTRO","OUTRO"};
const char *const kits[]={"PULSE","CELLAR","ARENA","JACK","TAPE","BRUSH","GLASS","DUST","STEEL","BLOOM","RIM","COIL"};
typedef struct { uint16_t main[3],cut[3];uint8_t turn[3]; } BeatScore;
static const BeatScore scores[STYLES]={
    {{0x9124,0x0a49,0xabba},{0xa043,0x1548,0x82bd},{0x91,0x6a,0xac}},
    {{0x8284,0x0808,0xaaab},{0x8822,0x022d,0xa088},{0x84,0x5b,0x82}},
    {{0x8888,0x0808,0x2322},{0x808a,0x0815,0x2a03},{0x88,0x17,0xa2}},
    {{0x0082,0x0080,0x2a2a},{0x0020,0x0202,0x2820},{0x82,0x25,0x28}},
    {{0x8220,0x0809,0xa2a4},{0x9010,0x0822,0x40a3},{0x20,0x4a,0x29}},
    {{0x8020,0x0008,0x0882},{0x0002,0x0200,0x4008},{0x08,0x02,0x51}},
    {{0x8888,0x0848,0x26a2},{0x8084,0x0218,0x22e2},{0x89,0x2a,0x36}},
    {{0x8248,0x0a08,0xcaba},{0xa010,0x0226,0x9349},{0x49,0x96,0x6d}},
    {{0x8422,0x0924,0x9999},{0x8048,0x2281,0x9364},{0x92,0x49,0x93}},
    {{0x8a08,0x0812,0xaaaa},{0x9104,0x004b,0xcc08},{0xc2,0x2d,0x88}},
    {{0x8282,0x0808,0xeeea},{0x8028,0x0609,0xa8c0},{0xa2,0x5d,0xea}},
    {{0x8108,0x0828,0x5652},{0x9041,0x0a04,0x3256},{0x21,0x9a,0x53}},
    {{0x9221,0x094a,0xebae},{0x8485,0x3228,0x59d3},{0x46,0xb9,0xed}},
    {{0x8888,0x0208,0xaaaa},{0x8880,0x2045,0x4aca},{0x8c,0x37,0xaa}},
    {{0x9142,0x0c09,0xb6b2},{0xa124,0x0249,0x9b24},{0x44,0x9b,0xb2}},
    {{0x9021,0x0084,0xaacb},{0x8402,0x0092,0x8601},{0x22,0x95,0xcb}}
};
static int beat_hit(Beat beat,int lane,int step){
    const BeatScore *p=&scores[beat.style?beat.style-1:0];
    unsigned mask=p->main[lane],turn=p->turn[lane];
    switch(beat.part){
    case 1:mask|=lane==0?0x0042:lane==1?0x0120:0x5555;break;
    case 2:mask=p->cut[lane];break;
    case 3:mask=(mask&0xff00)|turn;break;
    case 4:mask=lane==0?(mask&0x8080):lane==1?(turn&0x0f):(mask&0xaaaa)|0x0002;break;
    case 5:mask=(mask&0xff00)|(lane==0?0x80:lane==1?0x40:(0x80|(turn&0x30)));break;
    }
    if(!(mask&(0x8000u>>step)))return 0;
    return 1+((lane==2?step%4==2:step%4==0)||(beat.part==3&&step==15));
}
/* Body pitch and decay, sweep, snare ring, noise mix and hat length.
   Units are cycles/frame and per-frame envelope multipliers. */
typedef struct { float pitch,decay,sweep,ring,snap,noise,hat,metal; } Kit;
static const Kit voices_drum[KITS]={
    {.00119f,.99968f,.004f,.0041f,.99914f,1,.9974f,0},
    {.00135f,.99943f,.006f,.0045f,.99947f,.59f,.9980f,.26f},
    {.00144f,.99963f,.008f,.0040f,.99966f,.71f,.9992f,.15f},
    {.00115f,.99976f,.009f,.0050f,.99931f,.85f,.9987f,.33f},
    {.00092f,.99985f,.002f,.0034f,.99963f,.36f,.9965f,.13f},
    {.00179f,.99936f,.002f,.0043f,.99977f,.92f,.99935f,.07f},
    {.00110f,.99984f,.003f,.0096f,.99968f,.29f,.99948f,.64f},
    {.00127f,.99952f,.003f,.0039f,.99939f,.48f,.9972f,.08f},
    {.00167f,.99947f,.011f,.0062f,.99922f,.33f,.9985f,.75f},
    {.00106f,.99981f,.005f,.0036f,.99981f,.72f,.99951f,.19f},
    {.00123f,.9996f,.007f,.0084f,.9977f,.17f,.9973f,.24f},
    {.00099f,.99988f,.014f,.0057f,.9994f,.61f,.9981f,.5f}
};
typedef struct {
    Beat live;
    int cue,playing;
    float ring,bell;
} DrumState;
static DrumState drums;
int fill_state(void){return drums.playing?2:drums.cue?1:0;}
static void cue_fill(void){
    if(!audio.run){notice(EMPTY);return;}
    if(drums.playing||drums.cue){drums.cue=drums.playing=0;return;}
    drums.cue=audio.step>=8?2:1;
}
static void drum_bar(int id){
    drums.live=library.drum[id];drums.playing=0;
    if(drums.cue==2)drums.cue=1;
}
static int drum_hit(int lane,int step){
    int v=pattern_drum(lane,step);
    if(!drums.playing||(audio.blocked&2))return v;
    Beat b=drums.live;b.part=3;
    return beat_hit(b,lane,step);
}
static float drum_wave(float phase){float x=2*phase-1;return 4*x*(1-(x<0?-x:x));}
static inline float drum_sample(Audio *a,DrumState *kit){
    const Kit *k=&voices_drum[kit->live.kit];
    a->seed=a->seed*1664525u+1013904223u;
    float noise=(a->seed>>9)*(1.f/4194304)-1;
    a->phase+=k->pitch+a->sweep;if(a->phase>=1)a->phase-=1;
    float sn=noise,hi=noise-a->prev;
    if(kit->live.kit){
        kit->ring+=k->ring;if(kit->ring>=1)kit->ring-=1;
        kit->bell+=.147f+k->ring*5;if(kit->bell>=1)kit->bell-=1;
        sn=noise*k->noise+drum_wave(kit->ring)*(1-k->noise);
        hi+=k->metal*(drum_wave(kit->bell)-hi);
    }
    float s=a->kick*drum_wave(a->phase)+sn*a->snare+hi*a->hat;
    a->prev=noise;a->sweep*=.9972f;a->kick*=k->decay;a->snare*=k->snap;a->hat*=k->hat;
    return s;
}
static float percussion(Audio *a){return drum_sample(a,&drums);}
