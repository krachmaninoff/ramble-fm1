"""FM-1 lesson view. The gesture stream is emitted by tests/screengrab.c.

Each cue leads a group of real gestures. A rim identifies the controls to
watch; the filled keys and moving dial pointers show the actual performance.
"""
from functools import lru_cache
from pathlib import Path
from math import cos,sin,radians
from PIL import Image,ImageDraw,ImageFilter,ImageFont

BUILD=Path('build')
SIZE=(1920,1080)
BUTTONS='FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT− OCT+'.split()
DIALS='SELECT PRESETS ALGO K1 K2 K3 K4'.split()
WHITE=(0,2,4,6,7,9,11,12,14,16,18,19,21,23,24,26)
BLACK=(1,3,5,8,10,13,15,17,20,22,25)
ICE='#e5f2fc'
CYAN='#51efff'
CORAL='#ff766b'
BG='#020509'
INK='#060d14'
EDGE='#638397'
LCD=(575,70)

# The first 28 seconds are the isolated voice, then 20 seconds of harmony.
# Subsequent timestamps are in the same 30 fps clock as the panel player.
INTRO=[
    (0,'SEL','Speak the selected phrase once.'),
    (57,'ALGO / K2','Choose a voice, then adjust its pitch.'),
    (127,'SEL','Preview the same words with the new voice.'),
    (163,'K1','Slow the speech to stretch out the vowels.'),
    (238,'REC','Print the whole phrase to a free track.'),
    (298,'ALGO','Turn to isolate a word or syllable.'),
    (354,'K4 / SEL','Set the clip level, then listen to the cut.'),
    (447,'OCT+','Tap to turn the cut into a sustained pad.'),
    (513,'K2','Transpose the held sound.'),
    (577,'K3 / K2','Widen the cloud of grains, then retune the pad.'),
    (648,'KEYS','Play the voice-derived pad at different pitches.'),
    (845,'PRESETS','Turn to move between tracks.'),
    (907,'SELECT','Choose the synth bank on an empty track.'),
    (970,'ALGO','Turn to select a synth sound.'),
    (1055,'OCT− + K2','Hold for detail and choose a looping envelope.'),
    (1121,'OCT− + K3 / K4','Choose a chord shape and set the swell length.'),
    (1208,'K4','Release OCT− and balance the synth level.'),
    (1255,'KEYS','Play chords over the sustained vocal pad.'),
]
LATER=[
    (842,'HOME','Return to the voice without stopping the pad.'),
    (889,'ENV','Open a blank phrase slot.'),
    (935,'KEYS','Type letters. The last key inserts a space.'),
    (1090,'SELECT','Turn to highlight a suggested word.'),
    (1137,'SEL','Insert the word and accept the next suggestion.'),
    (1217,'OCT−','Delete the space before punctuation.'),
    (1261,'LFO / K2','Open the character grid and choose a row.'),
    (1349,'K1 / SEL','Select a character, then press to insert it.'),
    (1436,'ALGO','Choose a lower voice for the bass.'),
    (1491,'PLAY','While editing, audition the draft.'),
    (1554,'LFO / K1','Return to text and slow the voice for a longer sample.'),
    (1642,'K2','Fine-tune the voice before recording.'),
    (1690,'REC','Print the second phrase to its own track.'),
    (1774,'ALGO','Turn to the word you want to play.'),
    (1846,'SEL','Audition the isolated word.'),
    (1891,'K1','Trim the consonant to start on the vowel.'),
    (1965,'KEYS','Play an octave lower to hear the bass.'),
    (2058,'K4','Set the bass level.'),
    (2106,'ENV / K4','Open the note envelope and switch it on.'),
    (2194,'K2 / K3','Set note length and soften the release.'),
    (2282,'EDIT / SELECT','Return to the sample and choose Grain.'),
    (2370,'SEQ / K3','Open the step editor and switch back to Clip.'),
    (2458,'K1','Set the tempo in beats per minute.'),
    (2538,'K2','Set the pitch of the next hits.'),
    (2609,'WHITE KEYS','Place bass hits between the quarter notes.'),
    (2741,'K2','Choose a higher pitch for a pickup.'),
    (2808,'WHITE KEYS','Tap a step to store that pitch.'),
    (2860,'PLAY','Start the pattern with the pad and bass.'),
    (2931,'PRESETS','Move to the drum track.'),
    (3012,'K4','Change the kit without changing the rhythm.'),
    (3071,'WHITE KEYS','Place a kick on steps 1, 5, 9 and 13.'),
    (3163,'SELECT','Choose the snare lane.'),
    (3204,'WHITE KEYS','Place the backbeat on steps 5 and 13.'),
    (3266,'SELECT','Switch to the hi-hats.'),
    (3307,'WHITE KEYS','Add hats between the kicks.'),
    (3402,'K2','Load a style to replace the three drum lanes.'),
    (3477,'SEQ','Queue a one-shot drum fill.'),
    (3535,'GLO','Open the mixer.'),
    (3580,'PRESETS','Select the channel to adjust.'),
    (3633,'K1','Balance the bass against the kick.'),
    (3711,'PRESETS / GLO','Select a channel, then close the mixer.'),
    (3795,'SEL','Stop the held chord.'),
    (3845,'ALGO','Choose a shorter keyboard sound.'),
    (3928,'K4','Bring up the instrument level.'),
    (4007,'KEYS','Play short chords between the drum hits.'),
    (4273,'PRESETS / K3','Select Drums and change the drum part.'),
    (4347,'SEQ','Cue a fill before the breakdown.'),
    (4380,'GLO / PRESETS','Open the mixer, then select the pad.'),
    (4427,'OCT+ & SEL','Solo the selected channel.'),
    (4485,'HOME','Return to the Voice track.'),
    (4528,'SELECT / SEL','Choose a phrase and speak it over the pad.'),
    (4623,'SELECT / SEL','Audition another line without stopping the clock.'),
    (4712,'GLO / PRESETS','Open the mixer and select the soloed pad.'),
    (4757,'SEL','Mute the pad and leave the effect tails.'),
    (4794,'OCT− & SEL','Clear all solos to bring the beat back.'),
    (4840,'PRESETS / GLO','Select the lead track, then close the mixer.'),
    (4903,'KEYS','Play a higher answer to the chord pattern.'),
    (5258,'HOME','Return to Voice while the beat plays.'),
    (5300,'OCT+ & EDIT','Open the stereo master scope.'),
    (5396,'HOME','Close the scope.'),
    (5444,'PLAY','Stop the arrangement.'),
    (5486,'SEL','Hear the original phrase on its own.'),
]
CUES=INTRO+[(f+600,k,s) for f,k,s in LATER]

@lru_cache(None)
def font(size,mono=True):
    path='IBMPlexMono-Medium.ttf' if mono else 'BarlowSemiCondensed-Medium.ttf'
    return ImageFont.truetype(str(BUILD/path),size)

def text(d,x,y,s,size=24,color=ICE):
    d.text((x,y),s,font=font(size),anchor='mm',fill=color)

def dial_center(i):
    return [(455,174),(241,363),(455,363),(1194,181),(1360,181),(1526,181),(1692,181),(241,174)][i]

@lru_cache(1200)
def dial(angle,lit):
    # Render the small curved parts at double density. The LCD itself
    # always goes through nearest-neighbour scaling to keep its pixel grid.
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
    d.line((158+u*52,158+v*52,158+u*93,158+v*93),fill=CYAN if lit else ICE,width=11)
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
        x,y=dial_center(i)
        im.paste(dial(132 if i==7 else 0,0),(x-79,y-79))
        text(d,x,y-92,name,26)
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

@lru_cache(512)
def switch(w,h,label,light,color,rounding):
    im=Image.new('RGB',(w+24,h+24),INK);d=ImageDraw.Draw(im)
    bounds=(12,12,11+w,11+h)
    if light>=2:
        d.rounded_rectangle(bounds,rounding,outline=color,width=7)
        im=im.filter(ImageFilter.GaussianBlur(6));d=ImageDraw.Draw(im)
    bg=['#0a141f','#103344','#155467',color][light]
    d.rounded_rectangle(bounds,rounding,fill=bg,outline=EDGE if not light else color,width=2+(light>1))
    text(d,12+w//2,12+h//2,label,24,INK if light==3 else ICE)
    if rounding==13:
        d.ellipse((w-8,20,w,28),fill=INK if light==3 else color if light else '#49627a')
    return im

class Diagram:
    def __init__(self):
        self.base=body();self.until=[-100]*48;self.angle=[0]*7;self.cue=0
        assert all(a[0]<b[0] for a,b in zip(CUES,CUES[1:]))
        self.bottom=None

    def draw(self,f,frame,ev):
        while self.cue+1<len(CUES) and CUES[self.cue+1][0]<=f:self.cue+=1
        _,control,instruction=CUES[self.cue]
        focus=control.replace(' / ',' + ').replace(' & ',' + ').split(' + ')
        if self.bottom!=control+instruction:
            self.bottom=control+instruction
            d=ImageDraw.Draw(self.base);d.rectangle((0,938,1919,1079),BG)
            caption=f'[{control}]  {instruction}'
            face=font(54,False)
            assert face.getlength(caption)<1800,caption
            d.text((960,994),caption,font=face,anchor='mm',fill='white')
        im=self.base.copy();buttons,keys=ev[:2];mode,mask,step,transport=ev[9:]
        def light(i,active):
            if active:self.until[i]=f+9
            return 3 if f<self.until[i] else 2 if f<self.until[i]+5 else 0
        for i,k in enumerate(DIALS):
            delta=ev[2+i];level=light(41+i,delta)
            self.angle[i]=(self.angle[i]+delta*(12 if i<3 else 4))%360
            x,y=dial_center(i)
            if level or k in focus or self.angle[i]:
                im.paste(dial(self.angle[i],level or int(k in focus)),(x-79,y-79))
                text(ImageDraw.Draw(im),x,y-92,k,26,CYAN if level else ICE)
        def put(r,label,level,color,rad):
            x,y,right,bot=r
            piece=switch(right-x+1,bot-y+1,label,level,color,rad)
            # Keep each pad independent, including the narrow gaps.
            im.paste(piece.crop((8,8,piece.width-8,piece.height-8)),(x-4,y-4))
        for i,k in enumerate(BUTTONS):
            level=light(i,buttons&(1<<i))
            if not level:level=int(k in focus or (k=='PLAY' and transport&1) or (k=='REC' and transport&2))
            put(button_rect(i),k,level,CORAL if k=='REC' else CYAN,13)
        for k in range(27):
            level=light(14+k,keys&(1<<k));label=''
            if mode==1:label='SP' if k==26 else chr(65+k)
            if mode==2 and k in WHITE:
                j=WHITE.index(k);label=str(j+1)
                if not level:level=2 if step==j else int(bool(mask&(1<<j)))
            put(key_rect(k),label,level,CYAN,30)
        im.paste(frame.resize((480,480),Image.Resampling.NEAREST),LCD)
        return im
