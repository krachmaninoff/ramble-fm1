"""Draw an FM-1 from the LCD and control events in tests/screengrab.c."""
from functools import lru_cache
from pathlib import Path
from math import cos,sin,radians
from PIL import Image,ImageDraw,ImageFilter,ImageFont

BUILD=Path('build')
SIZE=(1920,1080)
BUTTONS='FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT− OCT+'.split()
DIALS='SELECT PRESETS ALGO K1 K2 K3 K4'.split()
WHITE=(0,2,4,6,7,9,11,12,14,16,18,19,21,23,24,26)
ICE='#e5f2fc'
CYAN='#51efff'
CORAL='#ff766b'
BG='#020509'
INK='#060d14'
EDGE='#638397'
LCD=(575,70)

# Captions explain the gesture. The smaller labels on the schematic come
# from live engine state, so they follow the actual transitions and values.
CUES=[
    (0,'SEL','Speak the selected line once.'),
    (46,'ALGO / SEL','Choose a voice. Preview the same words again.'),
    (124,'K1 / SEL','Lower Rate to give each syllable more time.'),
    (213,'K2 / SEL','Raise Pitch to lift the voice into a higher register.'),
    (296,'K3 / SEL','Lower Formant for a darker vowel at the same pitch.'),
    (378,'K2 / K4 / SEL','Bring Pitch down and add Air for a breathier voice.'),
    (468,'K3 / REC','Restore the vowel shape. Print the whole line to A.'),
    (556,'ALGO','Turn through the word and its separate syllables.'),
    (615,'SEL / K4','Hear the selected cut and set its playback level.'),
    (682,'OCT+','Hold the vowel as a pad with one tap.'),
    (734,'KEYS','Play the pad at different pitches.'),
    (797,'HOME','Return to Voice while the pad sustains.'),
    (845,'ENV','Open a blank phrase slot.'),
    (900,'KEYS','Type the first letters of a word.'),
    (947,'SEL','Accept a suggestion. The next word is predicted.'),
    (1065,'OCT−','Delete the space after the last word.'),
    (1110,'ALGO / PLAY','Choose a lower voice. PLAY previews the draft.'),
    (1218,'EDIT / PRESETS','Finish the line, then select track A.'),
    (1291,'OCT+ / HOME','Release the drone and return to the text.'),
    (1349,'K1 / SEL','Slow down the question and listen to its rhythm.'),
    (1436,'K3 / SEL','Raise Formant for brighter, more distinct vowels.'),
    (1554,'REC','Print the second line. The next free track is B.'),
    (1654,'SEQ','Chop the recording into a playable word pattern.'),
    (1721,'ALGO','Choose the word to put on a step.'),
    (1775,'WHITE KEYS','Tap step 1 to put HEAR on the downbeat.'),
    (1812,'K2 / WHITE KEYS','Raise the next hit seven semitones. Repeat HEAR.'),
    (1890,'ALGO / K2 / WHITE KEYS','Choose ME and place a lower answer on step 11.'),
    (1975,'GLO','Open the mixer on the current track.'),
    (2004,'K1 / K3','Set the word level, then add delay.'),
    (2075,'K4','Add a plate reverb tail to the repeats.'),
    (2135,'PRESETS','Select the empty track C as the recording destination.'),
    (2200,'REC','Resample the mix and its effects to C. Watch the timer.'),
    (2282,'PLAY','Stop the original pattern. The new clip is on C.'),
    (2330,'SEL','Audition the resampled bar by itself.'),
    (2396,'SELECT / SEL','Choose Stretch. Play the resampled bar eight times slower.'),
    (2502,'PRESETS','Return to the vowel on track A.'),
    (2560,'ENV / SEL','Enable the note envelope for short bass hits.'),
    (2642,'EDIT / SELECT','Go back and select Grain to access a blank step lane.'),
    (2710,'SEQ / K3','Open Steps and turn Warp back to Clip.'),
    (2773,'K2','Lower the next notes by 19 semitones for bass.'),
    (2827,'WHITE KEYS','Place bass hits on 3, 7, 11 and 15.'),
    (2927,'PLAY','Start the word and bass patterns together.'),
    (2972,'PRESETS / K4','Select Drums and choose a kit.'),
    (3051,'WHITE KEYS','Place a kick on each quarter note.'),
    (3129,'K2','Load a house pattern across all three drum lanes.'),
    (3187,'SEQ','Queue a one-shot drum fill.'),
    (3232,'PRESETS / SEQ','Return to B and open the word pattern.'),
    (3317,'SEL / PRESETS','Mute the written part and switch to the resample on C.'),
    (3378,'SELECT / ALGO','Switch back to Clip and select a slice of the mix.'),
    (3426,'KEYS','Pitch the resampled words between the kicks.'),
    (3488,'ALGO / KEYS','Move to a different cut and answer on the keys.'),
    (3560,'ALGO','Turn back to the full two-second recording.'),
    (3596,'SELECT / SEL','Play the full bar through Stretch again.'),
    (3649,'GLO','Open the mixer on the resampled track.'),
    (3705,'OCT+ & SEL','Solo C to drop out the bass and drums.'),
    (3748,'HOME / SELECT','Return to Voice and choose a line.'),
    (3812,'SEL','Speak over the break without restarting the clock.'),
    (3853,'SELECT / SEL','Answer with another phrase.'),
    (3942,'GLO / PRESETS','Open the mixer and select B.'),
    (4003,'GLO / SEQ','Close the mixer and open the word pattern.'),
    (4059,'K2 / WHITE KEYS','Pitch ME up and write a new accent on step 15.'),
    (4100,'GLO','Return to the mixer for the drop.'),
    (4131,'OCT− & SEL','Clear all solos to bring the full beat back.'),
    (4179,'GLO / KEYS','Close the mixer. Play ME against its own pattern.'),
    (4224,'ALGO / KEYS','Choose YOU and play a pitched response.'),
    (4296,'ALGO / KEYS','Switch to HEAR and make a syncopated fill.'),
    (4376,'ALGO / KEYS','Repeat ME at different octaves.'),
    (4429,'PRESETS / SELECT','Switch C to the synth bank. The recording stays on C.'),
    (4477,'ALGO','Choose a short keyboard sound for the last phrase.'),
    (4524,'OCT− & K3','Hold OCT− and select minor chords.'),
    (4560,'KEYS','Answer the words with syncopated chords.'),
    (4788,'HOME / PLAY','Return to Voice and stop the arrangement.'),
    (4830,'SEL','Hear the original question on its own.'),
]

@lru_cache(None)
def font(size,mono=True):
    path='IBMPlexMono-Medium.ttf' if mono else 'BarlowSemiCondensed-Medium.ttf'
    return ImageFont.truetype(str(BUILD/path),size)

def text(d,x,y,s,size=24,color=ICE,mono=True):
    d.text((x,y),s,font=font(size,mono),anchor='mm',fill=color)

@lru_cache(1024)
def roles(track,page,preview,chop,flags,mix,beat,fill,dst,running):
    """The active functions of the physical legends in this performance."""
    playing,enabled,frozen,env=(bool(flags&(1<<i)) for i in range(4))
    target='ABC'[dst] if dst>=0 else ''
    d=['Line','Track','Voice','Rate','Pitch','Formant','Air','Volume']
    b=['Effects','Stop' if preview else 'Speak','New line','Morph','Type','Mixer',
       'Home' if running or preview else 'New song','Store','Phrases','Song',
       'Stop' if running else 'Start','Print '+target,'Beat' if beat and not running else '', 'Next line']
    if page==1:
        d=['']*7+['Volume'];b=['']*14;b[6]='Cancel';b[11]='Finish '+target
    elif page==2:
        d=['Channel','Channel','','Level','Pan','Delay','Plate','Volume']
        b=['Effects','Unmute' if mix&1 else 'Mute','','Morph','Sources','Back','Voice','Store',
           'Arp' if track>=2 else 'Phrases','Steps' if track>=2 else 'Song',b[10],'Resample','Clear solo','Solo']
    elif page==3:
        d=['','Track','','Attack','Length','Release','Enable','Volume']
        b[1:6]=['Disable' if env else 'Enable','Back','Morph','Back','Mixer']
        b[6]='Voice';b[8:10]=['Arp','Steps'];b[11:]=['Capture','Detail','Activate']
    elif page==5:
        d[:2]=['Word','Cursor'];b[1]='Insert';b[3:7]=['Grid','Done','Mixer','Voice']
        b[8:11]=['Add bar','Beat','Stop' if preview else 'Speak'];b[12]='Erase'
    elif page==6:
        d=['Pitch','Track','Slice','Tempo','Pitch','Warp','Space','Volume']
        b[1:5]=['Mute' if enabled else 'Enable','Envelope','Morph','New line'];b[6]='Voice'
        b[8:10]=['Arp','Back'];b[11:]=['Capture','Erase','Map']
    elif page==7:
        d=['Lane','Track','','Tempo','Style','Part','Kit','Volume']
        b[1:5]=['Fill' if running else 'Add beat','','Morph',''];b[6]='Voice'
        b[9]='Cancel' if fill else 'Fill' if running else 'Song';b[11:]=['Drums','Detail','Map']
    elif page in (9,10,11,12):
        d=['Texture' if page==9 else 'Engine','Track','Slice']+{
            9:['Position','Pitch','Width','Space'],10:['Position','Size','Density','Spread'],
            11:['Trim in','Trim out','Loop','Gain'],12:['Ratio','Quality','Pitch','Fine']}[page]+['Volume']
        b[1]='Hear' if not playing else ('Release' if frozen else 'Freeze') if page==10 else 'Stop'
        b[2]='Envelope';b[4]='Dry clip' if page==9 else 'Engine';b[6]='Voice'
        b[8]='Arp';b[9]='Chop' if chop else 'Steps';b[11]='Capture' if running else 'Print'
        b[12]='More';b[13]='Dry clip' if page==9 else 'Drone'
    elif page in (13,14):
        d=['Engine','Track','Sound']+(['Tone','Decay','Glide','Gain'] if page==13 else ['Sound','Play','Chord','Cycle'])+['Volume']
        b[1]='Stop' if playing else 'Hear';b[2]='Envelope';b[4]='Engine';b[6]='Voice'
        b[8]='Arp';b[9]='Steps';b[11]='Capture';b[12]='More';b[13]='Map'
    else:assert page==8,page
    return d,b

def dial_center(i):
    return [(455,174),(241,363),(455,363),(1194,181),(1360,181),(1526,181),(1692,181),(241,174)][i]

@lru_cache(1024)
def dial(angle,lit,function):
    im=Image.new('RGB',(316,316),INK);d=ImageDraw.Draw(im)
    ink=[EDGE,'#5097ae',CYAN,CYAN][lit]
    if lit:
        d.ellipse((35,35,281,281),outline=ink,width=11)
        im=im.filter(ImageFilter.GaussianBlur(14));d=ImageDraw.Draw(im)
    d.arc((25,25,291,291),135,405,fill=ink,width=4+lit)
    for j in range(19):
        a=radians(135+j*15);u,v=cos(a),sin(a);r=112 if j%3 else 106
        d.line((158+u*r,158+v*r,158+u*123,158+v*123),fill=ink,width=3)
    d.ellipse((65,65,251,251),fill=('#0b1722' if lit<2 else '#0d3b48'),outline=ICE if lit else EDGE,width=4)
    a=radians(angle-90);u,v=cos(a),sin(a)
    d.line((158+u*98,158+v*98,158+u*131,158+v*131),fill=CYAN if lit else ICE,width=11)
    size=46
    while font(size,False).getlength(function)>163:size-=2
    text(d,158,156,function,size,CYAN if lit else '#acd5ec',False)
    return im.resize((158,158),Image.Resampling.LANCZOS)

def body():
    im=Image.new('RGB',SIZE,BG);d=ImageDraw.Draw(im)
    d.rounded_rectangle((94,32,1826,925),50,fill=INK,outline='#7593ac',width=3)
    d.rounded_rectangle((106,44,1814,913),39,outline='#203746',width=2)
    for x in (132,1788):
        for y in (70,887):
            d.ellipse((x-6,y-6,x+6,y+6),outline=EDGE,width=2);d.line((x-4,y-4,x+4,y+4),EDGE,2)
    d.rounded_rectangle((563,58,1067,562),16,fill='black',outline='#578899',width=2)
    for i,name in enumerate(DIALS+['MASTER']):
        x,y=dial_center(i);text(d,x,y-92,name,26)
    d.rounded_rectangle((153,592,1767,870),25,outline='#344d60',width=2)
    return im

def button_rect(i):
    if i>=12:
        x=162+(i-12)*195;return (x,466,x+173,549)
    x=1110+i%6*110;y=317+i//6*126
    return x,y,x+97,y+103

def key_rect(k):
    if k in WHITE:
        x=173+WHITE.index(k)*99;return x,696,x+88,850
    x=173+WHITE.index(k-1)*99+53;return x,611,x+80,682

@lru_cache(1024)
def switch(w,h,label,light,color,rounding,function):
    im=Image.new('RGB',(w+24,h+24),INK);d=ImageDraw.Draw(im)
    bounds=(12,12,11+w,11+h)
    if light>=2:
        d.rounded_rectangle(bounds,rounding,outline=color,width=7)
        im=im.filter(ImageFilter.GaussianBlur(6));d=ImageDraw.Draw(im)
    bg=['#0a141f','#103344','#155467',color][light]
    d.rounded_rectangle(bounds,rounding,fill=bg,outline=EDGE if not light else color,width=2+(light>1))
    x,y=12+w//2,12+h//2
    text(d,x,y-(13 if function else 0),label,24,INK if light==3 else ICE)
    if function:
        assert font(20,False).getlength(function)<w-8,function
        text(d,x,y+15,function,20,INK if light==3 else '#a5d6ee',False)
    if rounding==13:d.ellipse((w-8,20,w,28),fill=INK if light==3 else color if light else '#49627a')
    return im.crop((8,8,im.width-8,im.height-8))

class Diagram:
    def __init__(self):
        self.base=body();self.until=[-100]*48;self.angle=[0]*7;self.cue=0
        self.prior=None;self.pressed=['']*14
        assert all(a[0]<b[0] for a,b in zip(CUES,CUES[1:]))
        self.bottom=None

    def draw(self,f,frame,ev):
        while self.cue+1<len(CUES) and CUES[self.cue+1][0]<=f:self.cue+=1
        _,control,instruction=CUES[self.cue]
        focus=control.replace(' / ',' + ').replace(' & ',' + ').split(' + ')
        if self.bottom!=control+instruction:
            self.bottom=control+instruction
            d=ImageDraw.Draw(self.base);d.rectangle((0,938,1919,1079),BG)
            caption=f'[{control}]  {instruction}';face=font(54,False)
            assert face.getlength(caption)<1800,caption
            d.text((960,994),caption,font=face,anchor='mm',fill='white')
        im=self.base.copy();buttons,keys=ev[:2];mode,mask,step,transport=ev[9:13]
        knobs,actions=roles(*ev[13:],transport&1)
        def light(i,active):
            if active:self.until[i]=f+9
            return 3 if f<self.until[i] else 2 if f<self.until[i]+5 else 0
        for i,k in enumerate(DIALS+['MASTER']):
            delta=ev[2+i] if i<7 else 0;level=light(41+i,delta) if i<7 else 0
            if i<7:self.angle[i]=(self.angle[i]+delta*(12 if i<3 else 4))%360
            x,y=dial_center(i)
            im.paste(dial(self.angle[i] if i<7 else 132,level or int(k in focus),knobs[i]),(x-79,y-79))
            if level:text(ImageDraw.Draw(im),x,y-92,k,26,CYAN)
        def put(r,label,level,color,rad,func=''):
            x,y,right,bot=r
            im.paste(switch(right-x+1,bot-y+1,label,level,color,rad,func),(x-4,y-4))
        for i,k in enumerate(BUTTONS):
            down=buttons&(1<<i);level=light(i,down)
            if down:
                # On a transition the press still describes the command
                # just executed, not the next command in the new view.
                self.pressed[i]=(self.prior or actions)[i]
                if buttons&(1<<1) and buttons&(1<<13):self.pressed[i]='Solo'
                if buttons&(1<<1) and buttons&(1<<12):self.pressed[i]='Clear solo'
            if not level:level=int(k in focus or (k=='PLAY' and transport&1) or (k=='REC' and transport&2))
            put(button_rect(i),k,level,CORAL if k=='REC' else CYAN,13,self.pressed[i] if level==3 else actions[i])
        self.prior=actions
        for k in range(27):
            level=light(14+k,keys&(1<<k));label=''
            if mode==1:label='SP' if k==26 else chr(65+k)
            if mode==2 and k in WHITE:
                j=WHITE.index(k);label=str(j+1)
                if not level:level=2 if step==j else int(bool(mask&(1<<j)))
            put(key_rect(k),label,level,CYAN,30)
        im.paste(frame.resize((480,480),Image.Resampling.NEAREST),LCD)
        return im
