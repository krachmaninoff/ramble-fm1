#include "speech.h"

/* Original phone alphabet. Uppercase codes are vowels or consonants not
 * represented by one letter. Frequencies are design targets in Hz. */
typedef struct { uint16_t f[3]; uint8_t ms, voiced, hiss, closure; } Phone;
static const Phone phones[128] = {
    [' ']={{490,1500,2500},46,0,0,0}, ['.']={{490,1500,2500},245,0,0,0},
    ['?']={{490,1500,2500},245,0,0,0}, ['!']={{490,1500,2500},245,0,0,0},
    [',']={{490,1500,2500},125,0,0,0},
    ['A']={{760,1220,2660},135,100,2,0}, ['E']={{570,1830,2590},106,100,2,0},
    ['I']={{385,1990,2600},90,94,2,0}, ['O']={{475,870,2470},147,102,2,0},
    ['U']={{410,1120,2300},92,95,2,0}, ['a']={{685,1700,2480},123,100,2,0},
    ['e']={{430,2030,2680},102,92,2,0}, ['i']={{275,2260,2940},139,94,2,0},
    ['o']={{540,940,2550},123,100,2,0}, ['u']={{308,820,2220},139,94,2,0},
    ['@']={{480,1440,2500},79,84,2,0}, ['V']={{625,1260,2530},106,96,2,0},
    ['R']={{460,1350,1650},133,93,1,0},
    ['r']={{365,1250,1620},78,80,2,0}, ['l']={{365,1030,2720},88,80,1,0},
    ['w']={{302,690,2230},75,85,1,0}, ['y']={{295,2110,2880},69,72,2,0},
    ['m']={{250,970,2250},102,58,1,0}, ['n']={{270,1670,2540},88,61,1,0},
    ['N']={{290,2150,2710},107,59,1,0}, ['h']={{510,1540,2520},70,0,32,0},
    ['s']={{3700,5300,6870},105,0,95,0}, ['z']={{3600,5200,6700},92,45,63,0},
    ['S']={{2280,3050,4170},118,0,97,0}, ['Z']={{2100,3040,4100},91,38,64,0},
    ['f']={{1290,3740,6200},91,0,49,0}, ['v']={{450,1820,3690},76,55,33,0},
    ['T']={{1320,4520,5510},98,0,46,0}, ['D']={{398,1690,3110},74,54,30,0},
    ['b']={{390,980,2160},68,61,42,37}, ['p']={{580,1350,2780},86,0,85,51},
    ['d']={{460,1770,2850},72,62,56,45}, ['t']={{2100,3960,5500},82,0,97,51},
    ['g']={{425,1790,2350},75,60,55,42}, ['k']={{1410,2240,3230},91,0,91,49},
};

typedef struct { const char *word, *sound; } Rule;
static const Rule exceptions[] = {
    {"catch","katS"},{"send","sEnd"},{"back","bak"},{"it","It"},
    {"hold","hoUld"},{"turn","tRn"},{"lights","lAIts"},{"on","On"},
    {"ramble","ramb@l"},{"night","nAIt"},{"echo","EkoU"},{"rain","reIn"},
    {"the","D@"},{"this","DIs"},{"that","Dat"},{"they","DeI"},{"there","DEr"},
    {"is","Iz"},{"are","Ar"},{"all","Ol"},{"one","wVn"},{"two","tu"},{"of","Vv"},
    {"a","@"},{"to","tu"},{"at","at"},{"you","yu"},{"your","yOr"},{"i","AI"},
    {"we","wi"},{"do","du"},{"for","fOr"},{"was","wVz"},{"said","sEd"},
    {"signal","sIgn@l"},{"returns","rItRnz"},{"dawn","dOn"},{"hello","h@loU"},
    {"world","wRld"},{"stations","steIS@nz"},{"listening","lIs@nIN"},
    {"through","Tru"},{"live","lIv"},{"read","rid"},{"time","tAIm"},{"voice","vOIs"},
    {"music","myuzIk"},{"machine","m@Sin"},{"water","wOtR"},{"light","lAIt"},
    {"quiet","kwAI@t"},{"sound","sAUnd"},{"test","tEst"},{"again","@gEn"},
    {"can","kan"},{"hear","hIr"},{"here","hIr"},{"have","hav"},
    {"love","lVv"},{"me","mi"},{"she","Si"},{"he","hi"},
    {"name","neIm"},{"good","gUd"},{"morning","mOrnIN"},
    {"blue","blu"},{"please","pliz"},{"thank","TaNk"},{"would","wUd"},
    {"could","kUd"},{"how","hAU"},{"now","nAU"},{"my","mAI"},{"what","wVt"},
    {"go","goU"},{"know","noU"},{"people","pip@l"},{"radio","reIdioU"},
    {"eye","AI"},{"heart","hArt"},{"come","kVm"},{"into","Intu"},{"out","AUt"},

    /* Function words, pronouns and contractions. */
    {"and","and"},{"as","az"},{"be","bi"},{"been","bIn"},{"by","bAI"},
    {"does","dVz"},{"done","dVn"},{"from","frVm"},{"give","gIv"},
    {"has","haz"},{"his","hIz"},{"if","If"},{"its","Its"},{"no","noU"},
    {"off","Of"},{"only","oUnli"},{"our","AUr"},{"own","oUn"},{"put","pUt"},
    {"shall","Sal"},{"should","SUd"},{"so","soU"},{"some","sVm"},{"than","Dan"},
    {"their","DEr"},{"them","DEm"},{"these","Diz"},{"those","DoUz"},
    {"though","DoU"},{"too","tu"},{"upon","@pAn"},{"very","vEri"},
    {"were","wR"},{"where","wEr"},{"who","hu"},{"why","wAI"},{"with","wID"},
    {"without","wIDAUt"},{"won","wVn"},{"yours","yOrz"},
    {"i'm","AIm"},{"i'll","AIl"},{"i'd","AId"},{"i've","AIv"},{"it's","Its"},
    {"you're","yUr"},{"you've","yuv"},{"you'll","yul"},{"you'd","yud"},
    {"we're","wIr"},{"we'll","wil"},{"we've","wiv"},{"we'd","wid"},
    {"they're","DEr"},{"they'll","DeIl"},{"they've","DeIv"},{"that's","Dats"},
    {"there's","DErz"},{"what's","wVts"},{"who's","huz"},{"let's","lEts"},
    {"he's","hiz"},{"she's","Siz"},{"can't","kant"},{"don't","doUnt"},
    {"won't","woUnt"},{"isn't","Iz@nt"},{"aren't","Arnt"},{"wasn't","wVz@nt"},
    {"didn't","dId@nt"},{"doesn't","dVz@nt"},{"couldn't","kUd@nt"},
    {"wouldn't","wUd@nt"},{"shouldn't","SUd@nt"},{"haven't","hav@nt"},

    /* Everyday vocabulary and common irregular spellings. */
    {"about","@bAUt"},{"above","@bVv"},{"across","@krOs"},{"after","aftR"},
    {"air","Er"},{"alive","@lAIv"},{"almost","OlmoUst"},{"alone","@loUn"},
    {"already","OlrEdi"},{"also","OlsoU"},{"always","OlweIz"},{"another","@nVDR"},
    {"answer","ansR"},{"any","Eni"},{"around","@rAUnd"},{"away","@weI"},
    {"beautiful","byut@f@l"},{"because","bIkOz"},{"before","bIfOr"},
    {"behind","bIhAInd"},{"below","bIloU"},{"between","bItwin"},
    {"blood","blVd"},{"book","bUk"},{"both","boUT"},{"break","breIk"},
    {"bring","brIN"},{"brother","brVDR"},{"build","bIld"},{"busy","bIzi"},
    {"call","kOl"},{"caught","kOt"},{"change","tSeIndZ"},{"child","tSAIld"},
    {"choose","tSuz"},{"city","sIti"},{"clothes","kloUDz"},{"cold","koUld"},
    {"color","kVlR"},{"colour","kVlR"},{"control","k@ntroUl"},{"cough","kOf"},
    {"country","kVntri"},{"dance","dans"},{"dead","dEd"},{"door","dOr"},
    {"down","dAUn"},{"draw","drO"},{"drive","drAIv"},{"earth","RT"},
    {"easy","izi"},{"eight","eIt"},{"enough","InVf"},{"even","iv@n"},
    {"evening","ivnIN"},{"ever","EvR"},{"every","Evri"},{"everyone","EvriwVn"},
    {"everything","EvriTIN"},{"face","feIs"},{"fall","fOl"},{"family","fam@li"},
    {"father","fADR"},{"find","fAInd"},{"fire","fAIr"},{"first","fRst"},
    {"five","fAIv"},{"floor","flOr"},{"food","fud"},{"foot","fUt"},
    {"forever","f@rEvR"},{"four","fOr"},{"friend","frEnd"},{"full","fUl"},
    {"future","fyutSR"},{"girl","gRl"},{"gone","gOn"},{"great","greIt"},
    {"green","grin"},{"half","haf"},{"happy","hapi"},{"hard","hArd"},
    {"head","hEd"},{"heard","hRd"},{"heavy","hEvi"},{"high","hAI"},
    {"home","hoUm"},{"hour","AUr"},{"house","hAUs"},{"human","hyum@n"},
    {"idea","AIdi@"},{"inside","InsAId"},{"kind","kAInd"},{"laugh","laf"},
    {"learn","lRn"},{"leave","liv"},{"life","lAIf"},{"listen","lIs@n"},
    {"little","lIt@l"},{"long","lON"},{"look","lUk"},{"lost","lOst"},
    {"many","mEni"},{"maybe","meIbi"},{"memory","mEm@ri"},{"mind","mAInd"},
    {"minute","mIn@t"},{"money","mVni"},{"more","mOr"},{"mother","mVDR"},
    {"move","muv"},{"new","nu"},{"nothing","nVTIN"},{"number","nVmbR"},
    {"often","Of@n"},{"old","oUld"},{"once","wVns"},{"open","oUp@n"},
    {"other","VDR"},{"over","oUvR"},{"place","pleIs"},{"pretty","prIti"},
    {"pull","pUl"},{"push","pUS"},{"question","kwEstS@n"},{"ready","rEdi"},
    {"real","ri@l"},{"really","ri@li"},{"red","rEd"},{"remember","rImEmbR"},
    {"right","rAIt"},{"rise","rAIz"},{"rough","rVf"},{"run","rVn"},
    {"says","sEz"},{"school","skul"},{"second","sEk@nd"},{"shoe","Su"},
    {"small","smOl"},{"someone","sVmwVn"},{"something","sVmTIN"},
    {"son","sVn"},{"sorry","sAri"},{"south","sAUT"},{"space","speIs"},
    {"stand","stand"},{"strange","streIndZ"},{"sure","SUr"},{"talk","tOk"},
    {"thought","TOt"},{"three","Tri"},{"today","t@deI"},{"together","t@gEDR"},
    {"tomorrow","t@mAroU"},{"tonight","t@nAIt"},{"touch","tVtS"},{"tough","tVf"},
    {"true","tru"},{"truth","truT"},{"try","trAI"},{"use","yuz"},
    {"walk","wOk"},{"wall","wOl"},{"want","wAnt"},{"watch","wAtS"},
    {"weather","wEDR"},{"welcome","wElk@m"},{"went","wEnt"},{"whole","hoUl"},
    {"woman","wUm@n"},{"women","wImIn"},{"wonder","wVndR"},{"wood","wUd"},
    {"word","wRd"},{"work","wRk"},{"write","rAIt"},{"year","yIr"},
    {"yesterday","yEstRdeI"},{"young","yVN"},{"zero","ziroU"},

    /* Performance, synthesis, transport and prompts. */
    {"audio","OdioU"},{"bass","beIs"},{"beat","bit"},{"bounce","bAUns"},
    {"breath","brET"},{"breathe","briD"},{"button","bVt@n"},{"chord","kOrd"},
    {"chorus","kOr@s"},{"close","kloUz"},{"cue","kyu"},{"delay","dIleI"},
    {"fade","feId"},{"filter","fIltR"},{"frequency","frikw@nsi"},{"gain","geIn"},
    {"ghost","goUst"},{"groove","gruv"},{"guitar","gItAr"},{"hush","hVS"},
    {"key","ki"},{"layer","leIR"},{"level","lEv@l"},{"loop","lup"},
    {"loud","lAUd"},{"melody","mEl@di"},{"meter","mitR"},{"microphone","mAIkr@foUn"},
    {"midi","mIdi"},{"mix","mIks"},{"noise","nOIz"},{"note","noUt"},
    {"pattern","patRn"},{"pause","pOz"},{"phase","feIz"},{"phrase","freIz"},
    {"piano","pianoU"},{"power","pAUR"},{"preset","prisEt"},{"pressure","prESR"},
    {"pulse","pVls"},{"record","rIkOrd"},{"repeat","rIpit"},{"resample","risamp@l"},
    {"return","rItRn"},{"reverse","rIvRs"},{"reverb","rivRb"},{"rhythm","rID@m"},
    {"sample","samp@l"},{"scene","sin"},{"sequence","sikw@ns"},{"session","sES@n"},
    {"silence","sAIl@ns"},{"silent","sAIl@nt"},{"snare","snEr"},{"solo","soUloU"},
    {"song","sON"},{"source","sOrs"},{"speed","spid"},{"static","statIk"},
    {"station","steIS@n"},{"stereo","stErioU"},{"studio","studioU"},
    {"synth","sInT"},{"system","sIst@m"},{"tempo","tEmpoU"},{"texture","tEkstSR"},
    {"tune","tun"},{"vinyl","vAIn@l"},{"volume","vAlyum"},{"warm","wOrm"},
    {"wave","weIv"},{"whisper","wIspR"},{"wire","wAIr"},{"xylophone","zAIl@foUn"},
    {"bus","bVs"},{"gas","gas"},{"yes","yEs"},{"goes","goUz"},
    {"echoes","EkoUz"},{"news","nuz"},{"being","biIN"},
    {"sing","sIN"},{"king","kIN"},{"ring","rIN"},{"thing","TIN"},
    {"singer","sINR"},{"finger","fINgR"},{"anger","aNgR"},{"danger","deIndZR"},
    {"tie","tAI"},{"lie","lAI"},{"die","dAI"},{"pie","pAI"},{"dye","dAI"},
    {"clear","klIr"},{"higher","hAIR"},{"black","blak"},
    {"tried","trAId"},{"cried","krAId"},{"died","dAId"},{"tied","tAId"},
    {"flies","flAIz"},{"skies","skAIz"},{"sigh","sAI"},{"sight","sAIt"},
    {"check","tSEk"},{"mic","mAIk"},{"orange","Or@ndZ"},{"get","gEt"},
    {"gear","gIr"},{"guest","gEst"},{"guide","gAId"},{"guy","gAI"},
    {"six","sIks"},{"seven","sEv@n"},{"nine","nAIn"},{"ten","tEn"},
    {"choir","kwAIr"},{"then","DEn"},{"goodbye","gUdbAI"},{"okay","oUkeI"},
    {"early","Rli"},{"sometimes","sVmtAImz"},{"far","fAr"},{"gold","goUld"},
    {"ocean","oUS@n"},{"sunrise","sVnrAIz"},{"shadow","SadoU"},{"yellow","yEloU"},
    {"body","bAdi"},{"flower","flAUR"},{"deadpan","dEdpan"},{"going","goUIN"},
    {"backward","bakwRd"},{"forward","fOrwRd"},{"longer","lONgR"},
    {"receive","rIsiv"},{"message","mEsIdZ"},{"transmit","tranzmIt"},
    {"copy","kApi"},{"reset","risEt"},{"queue","kyu"},{"vision","vIZ@n"},
    {"violet","vAI@l@t"},{"xenon","zinAn"},{"vocal","voUk@l"},{"vowel","vAU@l"},
    {"hi","hAI"},{"hey","heI"},{"oh","oU"},{"ok","oUkeI"},{"bye","bAI"},
    {"yeah","ya"},{"heyday","heIdeI"},
    {"anyone","EniwVn"},{"anything","EniTIN"},{"anywhere","EniwEr"},
    {"goodnight","gUdnAIt"},{"sunshine","sVnSAIn"},{"moonlight","munlAIt"},
    {"everybody","EvribAdi"},{"nobody","noUbAdi"},{"everywhere","EvriwEr"},
    {"lazy","leIzi"},{"crazy","kreIzi"},{"baby","beIbi"},{"few","fyu"},
    {"neon","niAn"},{"dial","dAI@l"},{"tired","tAIrd"},{"business","bIzn@s"},
    {"throughout","TruAUt"},{"queueing","kyuIN"},{"address","@drEs"},
    {"readable","rid@b@l"},{"village","vIlIdZ"},{"language","laNgwIdZ"},
    {"magic","madZIk"},{"mirror","mIrR"},{"mountain","mAUnt@n"},
    {"electric","IlEktrIk"},{"digital","dIdZIt@l"},{"analog","an@lOg"},
    {"loose","lus"},{"lose","luz"},{"coffee","kOfi"},
    {"freeze","friz"},{"frozen","froUz@n"},{"smooth","smuD"},{"breathing","briDIN"},
    {"spoke","spoUk"},{"spoken","spoUk@n"},{"listener","lIs@nR"},{"reply","rIplAI"},
    {"guitarist","gItArIst"},{"rhythmic","rIDmIk"},{"sustain","s@steIn"},
    {"release","rIlis"},{"attack","@tak"},{"decay","dIkeI"},{"built","bIlt"},
    {"double","dVb@l"},{"halfway","hafweI"},{"squeeze","skwiz"},
    {"fadeout","feIdAUt"},{"rewind","riwAInd"},{"playback","pleIbak"},
    {"held","hEld"},{"beatbox","bitbAks"}
};
static const Rule groups[] = {
    {"eigh","eI"},{"ough","O"},{"augh","O"},{"tion","S@n"},{"ssion","S@n"},
    {"sion","Z@n"},{"ture","tSR"},{"tch","tS"},{"igh","AI"},{"dge","dZ"},
    {"air","Er"},{"ear","Ir"},{"eer","Ir"},{"ore","Or"},
    {"sh","S"},{"th","T"},{"ph","f"},{"ch","tS"},{"ck","k"},{"ng","N"},
    {"nk","Nk"},{"gh","g"},{"ew","u"},{"ie","i"},{"ue","u"},
    {"qu","kw"},{"wh","w"},{"wr","r"},{"kn","n"},{"ee","i"},{"ea","i"},
    {"oo","u"},{"ou","AU"},{"oi","OI"},{"oy","OI"},{"ow","oU"},{"oa","oU"},
    {"ar","Ar"},{"ir","R"},{"ur","R"},{"er","R"},{"or","Or"},{"ai","eI"},
    {"ay","eI"},{"au","O"},{"aw","O"}
};
static const char *digits[] = {"ziroU","wVn","tu","Tri","fOr","fAIv","sIks","sEv@n","eIt","nAIn"};
static const char *letters[] = {"a","b","k","d","E","f","g","h","I","dZ","k","l","m",
                                "n","A","p","k","r","s","t","V","v","w","ks","i","z"};

static int append(Phrase *p, const char *sound, unsigned index) {
    for (unsigned j = 0; sound[j]; ++j) {
        unsigned code = (uint8_t)sound[j];
        if (p->count >= PHONE_LIMIT || code >= 128 || !phones[code].ms) return 0;
        p->events[p->count++] = (PhoneEvent){code,index};
    }
    return 1;
}

static unsigned prefix(const char *text, unsigned n, const char *rule) {
    unsigned i = 0;
    while (i < n && rule[i] && text[i] == rule[i]) ++i;
    return rule[i] ? 0 : i;
}

static int vowel(char c) { return c=='a' || c=='e' || c=='i' || c=='o' || c=='u'; }
static const char *lookup(const char *s, unsigned n) {
    for (unsigned i = 0; i < sizeof exceptions/sizeof *exceptions; ++i)
        if (exceptions[i].word[0]==s[0] && prefix(s,n,exceptions[i].word)==n) return exceptions[i].sound;
    return 0;
}

/* Keep spelling rules separate from suffixes: the base of "bikes" still
 * has a silent e. A restored e need not occupy a byte in the source. */
static int stem(Phrase *p, const char *s, unsigned n, unsigned start, int long_end) {
    for (unsigned i = 0; i < n;) {
        char ch = s[i], next = i+1 < n ? s[i+1] : 0;
        if (ch=='\'' || (ch=='e' && i==n-1 && n>2 && !vowel(s[i-1])) ||
            (ch=='b' && i==n-1 && i && s[i-1]=='m')) { ++i; continue; }
        unsigned length = 0;
        const char *sound = letters[ch-'a'];
        if (!i && (ch=='g' || ch=='k') && next=='n') { sound="n"; length=2; }
        else if (!i && ch=='x') { sound="z"; length=1; }
        else if (ch=='l' && i && i+2==n && next=='e' && !vowel(s[i-1])) { sound="@l"; length=2; }
        else if (ch=='a' && prefix(s+i,n-i,"ation")) { sound="eIS@n"; length=5; }
        else if (ch=='i' && prefix(s+i,n-i,"ing")) { sound="IN"; length=3; }
        else if (ch=='o' && next=='w' && i+2<n && (s[i+2]=='n' || s[i+2]=='d')) { sound="AU"; length=2; }
        else if (ch=='o' && next=='o' && i+2<n && s[i+2]=='k') { sound="U"; length=2; }
        for (unsigned j = 0; !length && j < sizeof groups/sizeof *groups; ++j) {
            length = prefix(s+i,n-i,groups[j].word);
            if (length) sound = groups[j].sound;
        }
        if (!length) {
            length = ch==next && !vowel(ch) ? 2 : 1;
            /* A dropped final e still softens c/g in sliced, raging, etc. */
            int soft=long_end && !next && i && vowel(s[i-1]);
            if (ch=='c' && (soft || next=='i' || next=='e' || next=='y')) sound="s";
            if (ch=='g' && (soft || next=='e' || next=='y' || (next=='i' && i))) sound="dZ";
            if (ch=='y') {
                sound=!i || vowel(next) ? "y" : next ? "I" : "AI";
                for (unsigned k=0; !next && k<i; ++k) if (vowel(s[k])) { sound="i"; break; }
            }
            if (ch=='a' && next=='l' && i+2<n && s[i+2]=='l') sound="O";
            if (vowel(ch) && ((i+3==n && s[i+2]=='e') || (long_end && i+2==n)) &&
                !vowel(next) && next!='x' && next!='y' && next!='w')
                sound = ch=='a' ? "eI" : ch=='e' ? "i" : ch=='i' ? "AI" : ch=='o' ? "oU" : "yu";
        }
        if (!append(p,sound,start+i)) return 0;
        i += length;
    }
    return 1;
}

static int word(Phrase *p, const char *s, unsigned n, unsigned start) {
    while (n>1 && s[n-1]=='\'') --n;
    const char *known=lookup(s,n);
    if (known) return append(p,known,start);
    int plural=n>2 && s[n-1]=='s' && s[n-2]!='s';
    int past=n>3 && s[n-3]!='e' && s[n-2]=='e' && s[n-1]=='d';
    int ing=n>5 && prefix(s+n-3,3,"ing");
    unsigned base=n;
    if (plural) {
        --base;
        if (s[base-1]=='\'') --base;
        else if (base>2 && s[base-1]=='e') {
            char c=s[base-2];
            if (c=='x' || c=='z' || (c=='s' && s[base-3]=='s') ||
                (c=='h' && (s[base-3]=='s' || s[base-3]=='c'))) --base;
        }
    } else if (past) {
        base-=2;
        if (lookup(s,base+1)) ++base;
    } else if (ing) base-=3;
    if (base==n) return stem(p,s,n,start,0);
    known=lookup(s,base);
    /* A consonant + y changes to -ies or -ied. Try the restored base in
     * the lexicon first, then apply the same final-y rule as in isolation. */
    unsigned size=base, y=plural ? base-1 : base;
    char restored[TEXT_LIMIT];
    if (!known && (ing || ((plural || past) && y>=2 && s[y]=='e' && s[y-1]=='i' && !vowel(s[y-2])))) {
        for (unsigned j=0;j<base;++j) restored[j]=s[j];
        if (ing) {
            restored[base]='e';
            known=lookup(restored,base+1);
        } else {
            restored[y-1]='y';
            known=lookup(restored,y);
            s=restored; size=y;
        }
    }
    if (known) {
        if (!append(p,known,start)) return 0;
    } else if (!stem(p,s,size,start,past || ing)) return 0;
    unsigned last=p->events[p->count-1].phone;
    const char *ending;
    if (ing) ending="IN";
    else if (past) ending=last=='t' || last=='d' ? "Id" : phones[last].voiced ? "d" : "t";
    else if (last=='s' || last=='z' || last=='S' || last=='Z') ending="Iz";
    else ending=phones[last].voiced ? "z" : "s";
    return append(p,ending,start+base);
}

static int nucleus(unsigned c);
static int glide(unsigned a,unsigned b);
enum { DECLARE, CONTINUE, EMPHASIZE, ASK };
/* Mark clause lengths in the foreground. The audio thread can locate a
   vowel in the sentence without scanning a 448-event program. */
static void phrase_beats(Phrase *p){
    __builtin_memset(p->delivery,0,sizeof p->delivery);
    unsigned first=0,n=0,prev=0;
    for(unsigned i=0;i<p->count;i++){
        unsigned c=p->events[i].phone;
        if(nucleus(c)&&!glide(prev,c))n++;
        if(c=='.'||c=='?'||c=='!'||c==','){
            /* The appended comma supplies release time, not an instruction
               to raise the voice. Store real punctuation on the preceding
               words so delivery can change before the last vowel. */
            unsigned kind=c=='!'?EMPHASIZE:c=='?'?ASK:c==','&&i+1<p->count?CONTINUE:DECLARE;
            for(unsigned j=first;j<i;j++){
                unsigned x=p->events[j].index;
                p->beats[x]=(uint8_t)n;
                p->delivery[x>>2]|=(uint8_t)(kind<<(2*(x&3)));
            }
            n=0;first=i+1;
        }
        prev=c;
    }
}
int phrase_compile(Phrase *out, const char *text, unsigned length) {
    out->count = 0;
    if (!text || !length || length > TEXT_LIMIT) return 0;
    char normalized[TEXT_LIMIT];
    for (unsigned i = 0; i < length; ++i) {
        unsigned c = (uint8_t)text[i];
        if (c=='\t' || c=='\n' || c=='\r') c=' ';
        if (c < 32 || c > 126) return 0;
        normalized[i] = c>='A' && c<='Z' ? c+32 : c;
    }
    int spoken = 0;
    for (unsigned i = 0; i < length;) {
        unsigned start = i;
        char c = normalized[i++];
        if (c>='a' && c<='z') {
            while (i < length && ((normalized[i]>='a' && normalized[i]<='z') || normalized[i]=='\'')) ++i;
            if (!word(out,normalized+start,i-start,start)) goto invalid;
            spoken = 1;
        } else if (c>='0' && c<='9') {
            if (!append(out,digits[c-'0'],start) || !append(out," ",start)) goto invalid;
            spoken = 1;
        } else if (c=='.' || c=='!' || c=='?') {
            if (!append(out,c=='?' ? "?" : c=='!' ? "!" : ".",start)) goto invalid;
        } else if (c==',' || c==':' || c==';') {
            if (!append(out,",",start)) goto invalid;
        } else if (c==' ' || c=='-') {
            if (out->count && out->events[out->count-1].phone!=' ' && !append(out," ",start)) goto invalid;
        } else goto invalid;
    }
    if (spoken && append(out,",",length-1)){phrase_beats(out);return 1;}
invalid:
    out->count = 0;
    return 0;
}

void speech_start(Speech *s, const Phrase *phrase) {
    *s = (Speech){.program=phrase, .seed=7211, .playing=phrase && phrase->count && phrase->count<=PHONE_LIMIT};
}

static float cosine(float x) {
    float z = x*x;
    return 1+z*(-.5f+z*(1.f/24+z*(-1.f/720+z/40320)));
}

static int nucleus(unsigned c) {
    return c!='w' && phones[c].voiced>=84 && phones[c].hiss<10;
}

static int glide(unsigned a, unsigned b) {
    return (b=='I' && (a=='A' || a=='e' || a=='O')) ||
           (b=='U' && (a=='A' || a=='o'));
}

/* Weak forms in running speech. Use neighbouring phones only: the published
 * program has no dependency on a text buffer or dictionary during playback. */
static int weak_beat(unsigned prev,unsigned c,unsigned next) {
    if (c=='@') return 1;
    if (c=='u' && next==' ') return prev=='t' || prev=='d' || prev=='y';
    if (c=='a' && next=='n') return prev=='k' || prev==' ';
    if (c=='V' && next=='v') return prev==' ';
    if (c=='I') return (prev==' ' && (next=='t' || next=='z' || next=='n')) ||
                       (prev=='r' && (next=='t' || next=='p' || next=='v' || next=='k'));
    return 0;
}

/* A release with no written mark is distinct from an explicit full stop. */
enum { UNMARKED=256 };
static int ending(const Phrase *p,unsigned j){
    int c=p->events[j].phone;
    return c==','&&j+1==p->count?UNMARKED:c;
}
static void bend(Speech *s,float end,float arch,int pair){
    if(pair)end=s->pitch_target+.30f*(end-s->pitch_target);
    float step=16.f/s->duration;
    s->slope=(end-s->pitch_target+4*arch)*step;
    s->curvature=-8*arch*step*step;
}

/* Look through a short coda ("lights?"), not the entire remaining phrase.
 * Count a diphthong as a single beat and carry the pitch into its release. */
static void articulate(Speech *s, unsigned c, unsigned next) {
    const PhoneEvent *ev=s->program->events;
    unsigned prev=s->cursor ? ev[s->cursor-1].phone : ' ';
    int vowel=nucleus(c), tail=glide(prev,c), pair=glide(c,next);
    int boundary=0;
    for (unsigned j=s->cursor+1; vowel && j<s->program->count && j<=s->cursor+6; ++j) {
        unsigned ch=ev[j].phone;
        if (ch=='.' || ch=='?' || ch=='!' || ch==',') {
            boundary=ending(s->program,j);
            break;
        }
        /* Digit expansions end in a space, even before a question mark. */
        if (ch==' ' && j+1<s->program->count) {
            const Phone *after=&phones[ev[j+1].phone];
            if (after->voiced || after->hiss) break;
        }
        if (nucleus(ch) && !(pair && j==s->cursor+1)) break;
    }
    if(s->profile==DEADPAN){
        /* Stay on the clock and at one pitch until the marked vowel. Carry
           its pitch through a voiced coda; reset at the following gap. */
        s->slope=s->curvature=s->accent=0;
        if(!phones[c].voiced&&!phones[c].hiss)s->pitch_target=s->inflection=0;
        if(boundary&&boundary!=UNMARKED){
            float end=boundary=='?'?.36f:boundary==','?.13f:boundary=='!'?-.12f:-.22f;
            s->accent=boundary=='!'?.42f:0;
            bend(s,end,boundary=='!'&&!tail?.26f:0,pair);
        }
        return;
    }
    int warm=s->profile==WARM, clear=s->profile==CLEAR;
    unsigned x=ev[s->cursor].index;
    unsigned intent=(s->program->delivery[x>>2]>>(2*(x&3)))&3;
    s->curvature=0;
    if (!phones[c].voiced && !phones[c].hiss) {
        if (c==' ') {
            /* Link through unstressed words; don't stack a full word gap
             * onto either side of punctuation. */
            if ((!phones[prev].voiced && !phones[prev].hiss) ||
                (!phones[next].voiced && !phones[next].hiss)) s->duration/=8;
            else s->duration=(unsigned)(s->duration*(s->weak ? .24f : clear ? .44f : warm ? .52f : .69f));
        } else {
            s->syllable=s->weak=0; s->pitch_target=0;
            if (c==',' && s->cursor+1==s->program->count && (prev=='.'||prev=='?'||prev=='!'))
                s->duration/=4;
            else if (c==',') s->duration=(unsigned)(s->duration*(clear ? .84f : warm ? 1.f : 1.12f));
            else if(c=='!'||c=='?')s->duration=s->duration*(c=='!'?78:89)/100;
        }
        s->accent=0;
        s->slope=0;
    } else if (vowel) {
        float strength=clear ? 1.25f : warm ? 1.f : .76f;
        if (!tail) {
            /* Start words higher, settle on unstressed vowels and let a
             * phrase drift down until punctuation resets the register. */
            unsigned j=s->cursor;
            while (j && s->cursor-j<4) {
                unsigned ch=ev[j-1].phone;
                if (nucleus(ch) || (!phones[ch].voiced && !phones[ch].hiss)) break;
                --j;
            }
            int onset=!j || !nucleus(ev[j-1].phone) || s->weak;
            s->weak=!pair && (c=='@' || (!boundary && weak_beat(prev,c,next)));
            float lift=s->weak ? -.05f : onset ? .086f : .008f;
            lift-=(s->syllable<8 ? s->syllable : 8)*.012f;
            ++s->syllable;
            s->accent=s->weak ? (c=='@' ? .68f : .80f) : 1.f+lift;
            s->pitch_target=strength*(lift+.016f);
            /* A last weak syllable (REA-dy!) is too late to make the
               accent audible. Carry the clause into the stressed vowel. */
            if(intent==EMPHASIZE&&!s->weak){
                s->pitch_target+=.084f;s->accent*=1.17f;
            }else if(intent==ASK&&!boundary)s->pitch_target+=.018f;
            if (boundary=='!') { s->pitch_target+=.115f; s->accent+=.13f; }
        }
        float length=tail ? .55f : pair ? .82f : s->weak ? .69f : .93f;
        if (boundary) length*=clear ? 1.10f : warm ? 1.19f : 1.24f;
        else if (clear) length*=.93f;
        if(boundary==',')length*=.92f;
        /* Time the extra voices at phoneme boundaries. Keep stop releases
           intact, shortening or stretching only the voiced centre. */
        if(s->profile==GRAVEL)length*=1.08f;
        if(s->profile==GLASS_VOICE)length*=.88f;
        if(s->profile==PULSE_VOICE)length*=s->weak?.76f:.91f;
        if(s->profile==CHOIR)length*=1.28f;
        s->duration=(unsigned)(s->duration*length);
        /* Quadratic pitch gesture at control rate. Delay a question's rise,
         * lean into a stressed vowel, carry the apex across a diphthong. */
        float end=boundary=='?' ? .27f : boundary=='!' ? -.21f :
                  boundary=='.' ? -.24f : boundary==UNMARKED ? -.16f :
                  boundary==',' ? .065f : s->pitch_target-.065f;
        float arch=boundary=='?' ? -.063f : tail || s->weak ? 0 :
                   boundary=='!' ? .11f : clear ? .082f : warm ? .061f : .034f;
        if(!boundary&&!tail&&!s->weak){
            if(s->profile==GLASS_VOICE)arch=.13f;
            if(s->profile==PULSE_VOICE)end=s->pitch_target-.19f;
            if(s->profile==CHOIR)arch=.072f;
        }
        bend(s,end,arch,pair);
    } else {
        s->accent=.92f;
        s->slope=0;
        if (phones[c].closure) {
            /* A fused /tS/ or /dZ/ shares its release with the fricative. */
            unsigned release=s->duration-s->closure;
            if (prev=='s' || prev=='S') s->closure=s->closure*3/4;
            if ((c=='t' && next=='S') || (c=='d' && next=='Z')) release/=4;
            else release=release*3/4;
            s->duration=s->closure+release;
        } else if (phones[c].hiss>40) {
            int fused=(c=='S' && prev=='t') || (c=='Z' && prev=='d');
            s->duration=s->duration*(fused ? 5 : 7)/8;
        } else if (phones[c].voiced && phones[c].hiss<10 && nucleus(next)) {
            s->duration=(unsigned)(s->duration*(warm ? .87f : clear ? .78f : .94f));
        }
    }
    /* Anticipate sonorants only in the last third. An /h/ already has the
     * mouth shape of the vowel it precedes. Never glide through a stop. */
    int link=phones[next].voiced && phones[next].hiss<10;
    s->blend=link && c=='h' ? .86f : 0;
    s->blend_step=0;
    if (link && phones[c].voiced && phones[c].hiss<10) {
        s->blend=pair ? -.21f : -.9f;
        s->blend_step=(pair ? 16.f : 22.f)/s->duration;
    }
}

/* Second bank: pitch ratio, tract scale, glottal drive and aspiration.
   Reuse otherwise idle DEADPAN sample-hold state for a companion oscillator. */
typedef struct {float ratio,tract,drive,air;} Colour;
static const Colour colours[SPEECH_PROFILES]={
    {1,1,0,0},{.94f,.952f,1.88f,.063f},{1.53f,1.10f,1.73f,.032f},{1,1.025f,.43f,.81f},
    {.80f,.88f,1.62f,.22f},{1.35f,1.17f,1.16f,.16f},{1.08f,.99f,1.75f,.025f},{1.16f,1.02f,1.48f,.12f}
};
static float colour_source(Speech *s,unsigned style,float source){
    if(style==GRAVEL){
        /* Alternating strong/weak closures produce a rough subharmonic. */
        if(s->phase<s->pitch)s->sample_clock^=1u;
        return source*(s->sample_clock?1.42f:.58f);
    }
    if(style==GLASS_VOICE){
        float u=s->phase*2;if(u>=1)u-=1;
        return source*.74f+.58f*(4*u*(1-u)-.666667f);
    }
    if(style==PULSE_VOICE){
        /* A clipped carrier with a short, per-phone pluck. */
        if(!s->elapsed)s->held_sample=1;
        s->held_sample*=.99948f;
        float bend=s->phase-.26f;
        float edge=bend/(.018f+(bend<0?-bend:bend));
        return source*(.38f+.96f*s->held_sample)+.16f*(2*s->phase-1-edge);
    }
    s->held_sample+=s->pitch*1.498307f;
    if(s->held_sample>=1)s->held_sample-=1;
    float p=s->held_sample<.86f?s->held_sample*(1.f/.86f):(1-s->held_sample)*(1.f/.14f);
    return .82f*source+.72f*(p*p-.24f);
}
#include "natural.h"

/* Foreground timing pass. Run exactly the same phone-boundary rules as
   playback without synthesising or filtering a single sample. */
unsigned speech_frames(const Phrase *p,unsigned style,int rate){
    Speech s={.profile=style,.program=p};unsigned total=0;
    while(s.cursor<p->count){
        if(style>=ROWAN&&style<SPEECH_PROFILES){
            natural_begin(&s,rate,&speakers[style-ROWAN]);s.cursor+=s.tract.advance;
        }else{
            unsigned c=p->events[s.cursor].phone;
            unsigned unit=70-(((unsigned)rate*205u)>>9);
            s.duration=phones[c].ms*unit;s.closure=phones[c].closure*unit;
            if(style)articulate(&s,c,s.cursor+1<p->count?p->events[s.cursor+1].phone:' ');
            ++s.cursor;
        }
        total+=s.duration;
    }
    return total;
}

void speech_render(Speech *s, const int controls[4], float *mono, unsigned frames) {
    unsigned style=s->profile;
    if(style>=ROWAN&&style<SPEECH_PROFILES){natural_render(s,controls,mono,frames);return;}
    const Colour *colour=&colours[style<SPEECH_PROFILES?style:0];
    float fundamental=(68+controls[1]*.95f)*colour->ratio;
    for (unsigned i=0; i<frames; ++i) {
        mono[i] = 0;
        if (!s->playing) continue;
        PhoneEvent ev = s->program->events[s->cursor];
        const Phone *phone = &phones[ev.phone];
        if (!(s->elapsed%16)) {
            unsigned next=s->cursor+1<s->program->count ? s->program->events[s->cursor+1].phone : ' ';
            if (!s->elapsed) {
                s->character = ev.index;
                /* Integer rate curve without a reciprocal multiply on pi32v2. */
                unsigned samples_per_ms = 70-(((unsigned)controls[0]*205u)>>9);
                s->duration = phone->ms*samples_per_ms;
                s->closure = phone->closure*samples_per_ms;
                articulate(s,ev.phone,next);
            }
            float scale = .78f + controls[2]*.0035f;
            float breath = controls[3]/127.f;
            s->pitch_target+=s->slope;
            s->slope+=s->curvature;
            s->inflection+=(style==CLEAR||!style ? .036f : .024f)*(s->pitch_target-s->inflection);
            if (style) {
                scale*=colour->tract;
                s->blend+=s->blend_step;
                s->level+=.052f*(s->accent-s->level);
            }
            s->pitch = fundamental*(1+s->inflection)*(1.f/44100);
            int silent = s->elapsed < s->closure;
            float target = silent ? 0 : phone->voiced*.01f;
            float hiss = silent ? 0 : phone->hiss*.01f + target*breath*.12f;
            float attack=.18f;
            if (!style) target*=1+s->accent;
            else if (silent) {
                /* Residual voicing under /b d g/, no air before release. */
                target=phone->voiced*.0028f;
            } else {
                target*=s->level;
                hiss=phone->hiss*.01f;
                if (phone->closure) {
                    /* Narrow release followed by aspiration. Keep the
                     * shortest, fast-rate stops from dissolving into hiss. */
                    unsigned age=s->elapsed-s->closure;
                    attack=age<96 ? .47f : .18f;
                    hiss*=age<192 ? (style==WARM ? 1.23f : style==CLEAR ? 1.06f : .75f) :
                          age<352 ? .72f : phone->voiced ? .19f : .32f;
                } else if (ev.phone=='s' || ev.phone=='z' || ev.phone=='S' || ev.phone=='Z') {
                    hiss*=style==WARM ? .86f : style==CLEAR ? .78f : .62f;
                } else if (phone->hiss>=30) {
                    /* /f th h/ have no strong sibilant peak. Balance these
                     * separately rather than lifting the entire noise bed. */
                    hiss*=style==WARM ? 1.39f : style==CLEAR ? 1.13f : .95f;
                }
                if(style==GLASS_VOICE)hiss*=1.28f;
                hiss+=target*breath*.095f;
            }
            s->voice += .14f*(target-s->voice);
            s->noise += attack*(hiss-s->noise);
            if (style==WARM) {
                /* Open the speaker for consonants, retain dark vowel tone. */
                s->clarity+=.25f*((phone->hiss>=30 ? .28f : 0)-s->clarity);
            }
            for (int j=0; j<3; ++j) {
                float dest = phone->f[j]*scale;
                if (style && s->blend>0) dest+=s->blend*(phones[next].f[j]*scale-dest);
                if (!s->freq[j]) s->freq[j] = dest;
                float glide_rate=phone->hiss>40 ? .24f : .066f;
                if (style && s->freq[j]>dest+750) glide_rate=.22f;
                s->freq[j] += glide_rate*(dest-s->freq[j]);
                float radius = 1 - (.0049f + .0034f*j + .028f*s->noise);
                s->radius[j] = radius;
                s->coefficient[j] = 2*radius*cosine(s->freq[j]*(6.2831853f/44100));
            }
        }
        s->seed = s->seed*1664525u+1013904223u;
        float noise = (s->seed >> 9)*(1.f/4194304)-1;
        s->phase += s->pitch;
        if (s->phase >= 1) s->phase -= 1;
        /* A skewed, continuous glottal pulse gives each perfectly periodic
         * cycle a short closure without the aliased step of a bare saw. */
        float pulse = s->phase < .72f ? s->phase*(1.f/.72f) : (1-s->phase)*(1.f/.28f);
        if (style) {
            /* Quicker closure adds upper harmonics to drive the second and
             * third formants, particularly for a low fundamental. */
            pulse=s->phase<.91f ? s->phase*(1.f/.91f) : (1-s->phase)*(1.f/.09f);
        }
        float source = pulse*pulse-.24f;
        if (style) {
            /* A short, continuous peak supplies energy above the first
             * formant without boosting the low end or the fricatives. */
            float peak=s->phase-.91f;
            if (peak<0) peak=-peak;
            if (peak<.023f) source+=(1-peak*(1.f/.023f))*(style==CLEAR ? .78f : .44f);
        }
        if(style>=GRAVEL)source=colour_source(s,style,source);
        s->low += .42f*(source-s->low);
        float excitation = 1.85f*s->voice*s->low + 1.55f*s->noise*noise;
        if (style) {
            s->breath_noise+=.28f*(noise-s->breath_noise);
            float air=colour->air+(style==HUSH?.60f*pulse:0);
            excitation=s->voice*(colour->drive*s->low+air*s->breath_noise)+.91f*s->noise*noise;
        }
        float delta = excitation-s->previous;
        s->previous = excitation;
        float mixed = 0;
        for (int j = 0; j < 3; ++j) {
            float r = s->radius[j];
            float y = delta*(1-r) + s->coefficient[j]*s->y1[j]-r*r*s->y2[j];
            s->y2[j]=s->y1[j]; s->y1[j]=y;
            mixed += y*(j==0 ? 1.f : j==1 ? .81f : .58f);
        }
        s->fade += s->stopping ? -.005f : .005f;
        if (s->fade > 1) s->fade = 1;
        if (s->fade <= 0) { s->playing = 0; continue; }
        mixed *= 3.2f;
        float shaped = mixed/(1+(mixed < 0 ? -mixed : mixed));
        /* Band-limit before the 11.025 kHz sample-and-hold; keep some grit
         * without losing the stop bursts and consonants in the formants. */
        float out=shaped;
        if (!style) {
            s->bandwidth[0] += .43f*(shaped-s->bandwidth[0]);
            s->bandwidth[1] += .43f*(s->bandwidth[0]-s->bandwidth[1]);
            if (!(s->sample_clock++ & 3u))
                s->held_sample = (int)(s->bandwidth[1]*2048)*(1.f/2048);
            out=s->held_sample;
        }
        s->speaker += (style==WARM ? .36f+s->clarity : .59f)*(out-s->speaker);
        s->dc += (style ? .005f : .010f)*(s->speaker-s->dc);
        mono[i] = .94f*s->fade*(s->speaker-s->dc);
        if (++s->elapsed >= s->duration) {
            s->elapsed = 0;
            if (++s->cursor >= s->program->count) s->playing = 0;
        }
    }
}
