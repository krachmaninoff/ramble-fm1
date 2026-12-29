#pragma once
/* Low voice nibble / articulation / cycle plus a bank bit;
   phrase = written source / harmony. Editing a step keeps its patch. */
const char *const timbres[]={"SUB","REED","ACID","RUBBER","TINES","ORGAN","MALLET","PLUCK",
    "VELVET","CHOIR","STRINGS","HAZE","LEAD","BELL","FLUTE","STATIC",
    "DEEP","REESE","FOLD","SLAB","HALO","TIDAL","DRONE","DARK",
    "ARP UP","ARP DN","BOWED","RHODES","TAPE STR","TAPE AH","TAPE FL","ONDES"};
const char *const gates[]={"HIT","PAD","LOOP"},*const voicings[]={"ONE","MIN","MAJ","SUS"},*const periods[]={"2 BAR","1 BAR","1/2","1/4"};
int tone_dial(int i,int id,int k){
    Sound v=library.synth[i][id];
    return !k?tone_id(v):k==1?(v.sound>>4)&3:k==2?v.phrase>>6:v.sound>>6;
}
static void shape_tone(int i,int id,int k,int delta){
    int n=wrap(tone_dial(i,id,k)+delta,!k?TIMBRES:k==1?3:4);
    Sound *v=&library.synth[i][id];
    if(!k){
        int was=v->bank;v->bank=n>>4;v->sound=(v->sound&240)|(n&15);
        if(was||v->bank){
            int sustain=(n>=HALO&&n<=BOWED)||n==ONDES;
            v->sound=(v->sound&207)|(sustain?PAD_MODE<<4:0);
        }
    }
    if(k==1)v->sound=(v->sound&207)|(n<<4);
    if(k==2)v->phrase=(v->phrase&63)|(n<<6);
    if(k==3)v->sound=(v->sound&63)|(n<<6);
}
/* Independent bass, keys and bed rhythms. Pitch contours are in semitones
   relative to C; all three lines in a family share a harmonic center. */
typedef struct { uint16_t rhythm[3];int8_t contour[8];uint8_t voice[3],chord; } Chart;
static const Chart charts[STYLES]={
    {{0x9125,0x24a4,0x8080},{0,7,3,10,5,0,3,-2},{3,6,8},1},
    {{0x8a8a,0x888a,0x8088},{0,0,7,5,3,3,10,5},{1,7,10},3},
    {{0x2622,0x222a,0x8000},{0,12,7,3,0,10,7,5},{2,5,8},1},
    {{0x9060,0x2222,0x8040},{0,-5,0,3,7,5,3,0},{0,5,9},1},
    {{0x8212,0x8442,0x8020},{0,3,-2,7,5,3,-5,0},{3,4,11},1},
    {{0x8008,0x8104,0x8000},{0,7,14,9,4,7,12,9},{0,14,9},3},
    {{0x1246,0x2282,0x8080},{0,7,10,5,3,0,7,12},{3,4,8},1},
    {{0x9284,0x6569,0x8800},{0,12,5,0,7,10,3,-2},{2,12,15},3},
    {{0x8898,0x4921,0x8040},{0,4,7,9,5,2,-1,2},{1,4,10},2},
    {{0xa28a,0x8c21,0x8082},{0,7,0,2,5,9,4,2},{1,7,11},3},
    {{0x8882,0xaaaa,0x8008},{0,7,12,14,5,12,9,7},{0,7,11},3},
    {{0x9049,0x5244,0x8200},{0,3,7,12,10,5,3,7},{3,6,9},1},
    {{0x8442,0x2a89,0x8100},{0,12,0,7,-2,3,5,0},{2,13,15},1},
    {{0x2226,0x9249,0x8888},{0,0,7,0,3,12,10,7},{2,12,8},1},
    {{0x9924,0x16a8,0x8420},{0,7,10,12,3,5,7,-2},{3,5,14},1},
    {{0x9081,0x4212,0x8010},{0,-5,7,0,10,3,5,-2},{0,13,11},3}
};
static void load_part(int i,int id,int delta){
    int last=library.synth[i][id].phrase&63;
    int next=wrap((last?last:delta<0?1:0)-1+delta,PART_LINES);
    int role=next%3;const Chart *c=&charts[next/3];
    PatternNotes n={.enabled=1};
    for(int j=0;j<16;j++)if(c->rhythm[role]&(0x8000u>>j))
        n.step[j]=25+c->contour[j/2]+(role==1&&j%2?7:0);
    Sound tone={.sound=c->voice[role]|(role==2?PAD_MODE<<4:0)|64,
                .phrase=(next+1)|(role==2?c->chord<<6:0)};
    write_notes(i,id,&n);library.synth[i][id]=tone;
}
