# /// script
# requires-python = ">=3.12"
# dependencies = ["pillow==13.0.0", "numpy==2.5.5"]
# ///
"""Build the local feature tour from the linked test captures. No network or player saves."""
import numpy as np
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse, json, math, shutil, subprocess, wave
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from screens import BUILD, VERSION, LENGTH, frame

FPS, RATE, BLOCK = 30, 44100, 1470
SIZE=(1920,1080)
INK='#02060d'; ICE='#eff8ff'; CYAN='#52efff'; DIM='#99b8d5'; LINE='#1b3d60'
NAME='RAMBLE-Demo'
TRAILER=False

@dataclass(frozen=True)
class Shot:
    source: str
    first: int
    last: int                 # exclusive, in native capture frames
    title: str
    copy: str
    gesture: str

    @property
    def repeat(self):return 2 if self.source=='ensemble' else 1
    @property
    def duration(self):return (self.last-self.first)*self.repeat
    @property
    def pair(self):return self.source=='handoff'

# No retiming: adjacent cuts within a take keep the same sample clock.
CHAPTERS=[
 ('Afterimage',[
    Shot('afterimage',0,120,'Afterimage.','A spoken hook and a slow chord open this\noriginal RAMBLE project.','M-VAVE FM-1    /    120 BPM'),
    Shot('afterimage',120,240,'The beat\ncomes in.','Listen for the whispered answer between\nthe kick and the keys.','DRUMS    /    VOICE'),
    Shot('afterimage',240,360,'Bass below.\nKeys above.','A carries the low end. B plays short notes\ninto a stereo delay.','A   REESE    /    B   TINES'),
    Shot('afterimage',360,480,'Five parts.','Voice, drums and three instruments share\none clock. Let’s start with the words.','VOICE    /    DRUMS    /    A    B    C'),
 ]),
 ('Preview a line',[
    Shot('tour',960,1080,'One tap.\nJust the voice.','On Voice, tap SEL to hear the selected line\nonce. The drums stay silent.','SEL    /    SPEAK'),
    Shot('tour',1080,1200,'Try a whisper.','In Edit, turn PRESETS to Hush. Press PLAY\nto hear the draft without leaving the editor.','PRESETS    /    PLAY TO PREVIEW'),
    Shot('tour',1200,1320,'Keep the beat.','Back on Voice, PLAY starts the song. Tap SEL\nto try line 02 over the running drums.','PLAY    /    SONG      SEL    /    SPEAK'),
 ]),
 ('Solo and mute',[
    Shot('tour',0,108,'Solo the\nwhole part.','To hear every line in order, solo Voice in Mix.\nHold OCT+ and tap SEL, then press PLAY.','GLO    /    VOICE    /    OCT+ + SEL'),
    Shot('tour',108,204,'Listen to\nthe reply.','HOME returns to Voice. The next line\nplays with the same solo setting.','HOME    /    SOLO STAYS ON'),
    Shot('tour',204,300,'Bring back\nthe band.','OCT− and SEL clear every solo. To silence\nonly Drums, select it and tap SEL.','MIX    /    SEL TO MUTE'),
 ]),
 ('Write a voice',[
    Shot('relay',285,360,'A word from\nthree letters.','Type HEL. Pick HELLO, then open the grid\nto finish the line.','SELECT    /    SEL TO ACCEPT'),
    Shot('relay',360,446,'Change the\nspeaker.','Keep the words. Turn PRESETS from Deadpan\nto Warm and press PLAY to preview.','PRESETS    /    PLAY'),
    Shot('solo',0,72,'Deadpan.','One sentence, four voices.','01   /   DEADPAN'),
    Shot('solo',72,144,'Warm.','Listen to the vowels in “catch the light.”','02   /   WARM'),
    Shot('solo',144,216,'Clear.','Same words, same pitch setting.','03   /   CLEAR'),
    Shot('solo',216,288,'Hush.','Listen to the breath between consonants.','04   /   HUSH'),
    Shot('relay',446,522,'Loop the line.','In Phrases, PLAY loops the line over the beat.\nOpen Scope to see the stereo output.','ARP    /    PLAY      OCT+ + EDIT'),
    Shot('relay',522,598,'Catch the\nvoice.','Record dry speech while the beat runs.\nThe original text remains editable.','REC    /    REC TO FINISH'),
 ]),
 ('Browse local sounds',[
    Shot('tour',300,408,'Look ahead.','Star the first phrase. Listen to it while\nbrowsing the next one.','OCT+ + ARP    /    EDIT TO STAR'),
    Shot('tour',408,516,'Find a sound.','Filter to Synth, then Favorites. LFO picks\na random sound. Hold OCT− for monitoring.','K2    /    BANK      SEL    /    HEAR'),
    Shot('tour',516,600,'Make a take.','REC captures the selection dry. Press it again\nto finish, then SEL to play the new clip.','REC    /    REC    /    SEL'),
 ]),
 ('From syllable to pad',[
    Shot('relay',598,695,'Loop a word.','The fixed outline is the take. The twisting\nstrands follow its live output.','K3    /    LOOP'),
    Shot('relay',695,802,'Stay on\nthe vowel.','Freeze the reading position. Increase the\ndensity, spread and grain size.','SEL    /    FREEZE GRAIN'),
    Shot('relay',802,886,'Stretch time.','Slow the same take to 32×. Then tune it\ndown seven semitones while it plays.','K1    /    K3    /    K4'),
    Shot('demo',265,345,'Cut a longer\nphrase.','Browse the word and syllable marks, then\nopen the same recording in Grain.','ALGO    /    SLICE'),
    Shot('demo',345,449,'Print the\ncloud.','Bake the frozen grains on A into a new\nrecording on B.','OCT+ + REC    /    BAKE'),
    Shot('demo',449,520,'Play it back.','Stretch the new recording. Track A still\nholds the original voice.','B    /    STRETCH'),
 ]),
 ('Arrange the song',[
    Shot('demo',870,970,'Build four\nrows.','Extend the song and repeat the first row.\nA row can point to an existing line.','K2    /    ROWS      K4    /    REPEATS'),
    Shot('demo',970,1060,'Leave room.','A vocal rest leaves the band running.\nQueue a different row for the next bar.','OCT+    /    QUEUE'),
    Shot('arrangement',200,300,'Make a\nvariation.','Copy the drum pattern before changing it.\nOther uses keep their original steps.','ENV    /    VARIATION'),
    Shot('arrangement',300,420,'Write the\nbass part.','Choose a pitch, then tap a white key to\nplace that note in the pattern.','SEQ    /    K2 + WHITE KEYS'),
    Shot('arrangement',420,540,'Delay an\nentrance.','Offset one lane by sixteenths. The queue\noutline shows the next destination.','OCT− + K1    /    OFFSET'),
 ]),
 ('Four grooves at 120 BPM',[
    Shot('solo',288,408,'Breaks.','Four solo drum patterns at the same tempo.\nEach second bar ends in a one-shot fill.','BREAKS    /    CELLAR'),
    Shot('solo',408,528,'Dub.','Listen to the space around the snare.\nTurn K4 to change the kit.','DUB    /    TAPE'),
    Shot('solo',528,648,'Deep house.','Tap SEQ during play to call the fill.\nTap again to cancel before it lands.','DEEP    /    JACK'),
    Shot('solo',648,768,'Shoegaze.','Six parts per style, including intros,\nbreaks and endings. Twelve kits.','GAZE    /    BLOOM'),
 ]),
 ('Inside the synth bank',[
    Shot('ensemble',0,60,'Deep bass.','One of 32 synth voices. Listen to the\nsub octave without the rest of the mix.','DEEP    /    HIT'),
    Shot('ensemble',240,300,'A drifting\ntriad.','Three pitches move together. The sustained\nvoice glides into the next chord.','HALO    /    PAD    /    MINOR'),
    Shot('ensemble',660,720,'Tine keys.','A short hammer transient gives way to\na tremolo tail.','RHODES    /    MODEL'),
    Shot('ensemble',720,780,'Tape strings.','Wear changes the pitch stability of this\nsynthesized tape voice.','TAPE STR    /    MODEL'),
    Shot('ensemble',900,960,'Slide between\nnotes.','Glide controls the pitch travel. Expression\nfades the note without changing its pitch.','ONDES    /    GLIDE + EXPRESSION'),
 ]),
 ('Sequencers and speech gates',[
    Shot('showcase',120,240,'Seven hits.\nSixteen steps.','Euclid distributes the hits. Rotate them\nagainst the beat and lower the odds.','EUCLID    /    K2–K4'),
    Shot('showcase',240,360,'One note row.','Enter a melody and enable the first two\nheads. B reads it backwards at half speed.','ORBIT    /    A + B'),
    Shot('showcase',360,480,'Three paths.','C bounces at quarter speed. Change the\nstart position and add swing.','ORBIT    /    C'),
    Shot('showcase',480,600,'Shape the\nattack.','Shorten the note and let the release trail\ninto the next step.','ENV    /    RISE + TIME + TAIL'),
    Shot('showcase',600,720,'Hold four\nkeys.','An arpeggio climbs and falls on B.\nDouble its rate while the chord is held.','ARP    /    UP + DOWN'),
    Shot('showcase',720,840,'Gate the\nsentence.','Leave every fourth step empty. Listen for\nthe gaps in the next spoken line.','GATE    /    WHITE KEYS'),
 ]),
 ('Effects and Morph',[
    Shot('showcase',840,960,'Sweep the\nfilter.','Close the low-pass filter on A and bring\nthe top end back in.','FX    /    CUTOFF'),
    Shot('showcase',960,1080,'Short echoes.','Switch the delay to comb mode and move\nthe taps a fraction of a millisecond at a time.','DELAY    /    COMB'),
    Shot('showcase',1080,1200,'Freeze the\nroom.','Hold the plate tail while the dry tracks\ncontinue. Release it before the next change.','PLATE    /    SEL'),
    Shot('showcase',1200,1320,'Move through\nthe mix.','Pan A between two endpoints. The smooth\ncurve makes a four-second round trip.','LFO    /    MORPH'),
    Shot('showcase',1320,1380,'Park the pan.','Hold the moving value, then release it.','OCT− + SEL'),
 ]),
 ('Mix and rebake',[
    Shot('band',240,338,'Hold that\nchord.','Freeze a short window of the synth output.\nThe other parts keep moving.','OCT− + SEL    /    FREEZE'),
    Shot('band',338,438,'Two tracks\ninto one.','Pick Drums and B. Record their combined\nsignal into A before the shared effects.','MIX    /    SOURCES    /    REC'),
    Shot('band',438,528,'A new take.','The combined recording is now a playable\nclip with its own trim and loop controls.','A    /    CLIP'),
    Shot('demo',1110,1224,'Print the\nwhole mix.','Include the direct voice and the effects.\nRecord the result into C.','MIX    /    DRY VOICE IN    /    REC'),
 ]),
 ('MIDI and USB control map',[
    Shot('demo',550,670,'MIDI input.','Channel 1 plays speech. Channels 2–4\nplay A, B and C. Channel 10 plays drums.','CONTROL MAP   /   LOCAL PLAYBACK'),
    Shot('demo',670,790,'Clock source.','Cycle local, USB or TRS clock. The screen\nhere shows internal playback.','OCT+ + FX    /    CLOCK'),
    Shot('demo',790,870,'USB audio.','In device mode, capture USB input with\nOCT− and REC. Hardware trial pending.','CONTROL MAP   /   LOCAL PLAYBACK'),
 ]),
 ('Session: two players',[
    Shot('tour',720,837,'Host or join.','Open Session and choose a role. The guest\nselects the matching host in the list.','OCT− + GLO    /    SIMULATED SETUP'),
    Shot('tour',837,960,'Four knobs.\nThree groups.','Set one character per knob. SEL advances.\nCompare both codes before confirming.','K1–K4    /    SIMULATED SETUP'),
    Shot('handoff',30,110,'Listen for the call.','The host starts the count-in and speaks first.','PLAY TOGETHER'),
    Shot('handoff',110,180,'Borrow a line.','The client answers in Clear with a rising contour.','LFO    /    ANSWER'),
    Shot('handoff',180,250,'Send it back.','The host answers the client in Hush. The writer keeps credit.','K2 VOICE    /    K3 SHAPE'),
    Shot('handoff',250,322,'Call a fill.','Both players reach the drum turnaround together.','ENV    /    BAND FILL'),
    Shot('handoff',322,455,'Give the voices a break.','One bar of vocal rest defers the host’s queued answer.','SEQ    /    BREAK'),
    Shot('handoff',455,545,'The answer lands.','Listen for the host’s pulsed reply. Neither song was rewritten.','HOST    /    PULSE'),
 ]),
 ('Save and return',[
    Shot('tour',600,720,'Protect the\noriginal.','Review changes to the working copy. Cancel\nis selected first. SAVE writes separately.','OCT+ + SAVE    /    HOME TO CANCEL'),
    Shot('showcase',1380,1500,'Reopen in\nsilence.','Stop and reload this local project. Its parts,\neffects and routes wait for Play.','PROJECT FILE    /    HOST CAPTURE'),
    Shot('showcase',1500,1620,'Back to\nthe music.','Press Play to hear the restored project.\nOpen Scope to watch the master output.','PLAY    /    SCOPE'),
 ]),
 ('Afterimage: last eight bars',[
    Shot('afterimage',480,600,'In the static.','The band thins out for a vocal break.\nThe pad carries the harmony across it.','AFTERIMAGE    /    BARS 09–10'),
    Shot('afterimage',600,720,'Listen for\nthe pickup.','A whispered word leaves space for the fill.\nScope follows the stereo master.','OCT+ + EDIT    /    SCOPE'),
    Shot('afterimage',720,840,'Full return.','The bass comes back under the opening\nline. The mixer shows all five parts.','AFTERIMAGE    /    BARS 13–14'),
    Shot('afterimage',840,960,'Two words.\nTwo voices.','The last two phrases split the title between\nClear and Deadpan.','AFTERIMAGE.RMB    /    16 BARS'),
    Shot('relay',0,234,'Start with\nyour words.','Offline text to speech for the FM-1.\nThe boot animation itself is silent.','RAMBLE    /    '+VERSION),
 ])]

# The short cut is a performance montage, with the original project and a
# second instrumental pass playing across the picture edits.
SHORT=[('Afterimage',[
    Shot('afterimage',0,120,'Afterimage.','An original five-track performance rendered\nwith RAMBLE’s FM-1 sound engine.','120 BPM    /    OFFLINE TEXT TO SPEECH'),
    Shot('relay',285,345,'Write a line.','Type HEL. Accept HELLO.','SELECT    /    SEL'),
    Shot('tour',1222,1282,'Try a reply.','Tap SEL to speak over a running beat.','VOICE    /    LIVE PREVIEW'),
    Shot('band',0,60,'Make it move.','Build a beat and call a one-shot fill.','DRUMS    /    12 KITS    /    96 PATTERNS'),
    Shot('afterimage',300,360,'Add keys.','Short notes leave space for the delay.','B    /    TINES'),
    Shot('afterimage',360,480,'Hear the\nanswer.','The next line comes in over the keys.','AFTERIMAGE    /    BARS 07–08')]),
    ('The sampler',[
    Shot('relay',520,640,'Catch a word.','Record speech to A. Keep the text.','REC    /    CLIP'),
    Shot('relay',681,801,'Freeze it.','Pin the vowel while the grains move.','GRAIN    /    FREEZE'),
    Shot('relay',801,921,'Stretch it.','Turn one word into a long pad.','STRETCH    /    32×'),
    Shot('afterimage',840,960,'Split the hook.','Two voices finish the phrase.','AFTERIMAGE    /    BARS 15–16')]),
    ('The band',[
    Shot('ensemble',720,780,'Tape strings.','Choose a sound for each instrument.','SYNTH    /    32 VOICES'),
    Shot('showcase',360,480,'Three paths.','Three playheads share one melody.','ORBIT    /    A + B + C'),
    Shot('showcase',1200,1320,'Bend the mix.','Move between two settings as you play.','MORPH    /    PAN'),
    Shot('demo',960,1080,'Arrange it.','Queue the next section on the bar.','SONG    /    FIVE LANES')]),
    ('Session',[
    Shot('handoff',105,225,'Trade a line.','The guest answers in a different voice.','SESSION   /   ANSWER'),
    Shot('handoff',225,345,'Share a fill.','Call a turnaround across both instruments.','SESSION   /   BAND FILL'),
    Shot('relay',104,224,'RAMBLE.','Write it. Say it. Play it.','M-VAVE FM-1    /    '+VERSION)])]

def timeline():
    shots=[];chapters=[];start=0
    for i,(name,group) in enumerate(SHORT if TRAILER else CHAPTERS,1):
        chapters.append((start,name))
        for shot in group:
            assert 0<=shot.first<shot.last<=LENGTH[shot.source]
            shots.append((start,i,name,shot));start+=shot.duration
    return shots,chapters,start

def stamp(f):return f'{f//1800}:{f//30%60:02}'
def srt(f):
    ms=round(f*1000/FPS)
    return f'{ms//3600000:02}:{ms//60000%60:02}:{ms//1000%60:02},{ms%1000:03}'

def metadata(folder,shots,chapters,total):
    title='RAMBLE | Afterimage — 60 second performance' if TRAILER else 'RAMBLE | From text to a five-track performance'
    info=[';FFMETADATA1','title='+title,f'comment=FM-1 development build {VERSION}. Original score: Afterimage. Native screen captures and simulated Session.']
    desc=[title+' on the M-VAVE FM-1','',
          'Type a line, give it a voice and turn it into a playable instrument. This tour uses the native 240×240 renderer and sound engines. Session is a two-player simulation; host left, guest right.',
          'Music: Afterimage, rendered with the RAMBLE sound engine. '+('Performance montage; the soundtrack continues across screen changes.' if TRAILER else 'Listen for isolated examples between passages of the score.'),
          '',f'Development build {VERSION} · Screen capture, not physical hardware footage.','']
    for i,(start,name) in enumerate(chapters):
        end=chapters[i+1][0] if i+1<len(chapters) else total
        assert end-start>=10*FPS
        info.extend(['[CHAPTER]','TIMEBASE=1/30',f'START={start}',f'END={end}','title='+name])
        desc.append(f'{stamp(start)} {name}')
    captions=[]
    for j,(start,_,_,shot) in enumerate(shots):
        captions.extend([str(j+1),f'{srt(start)} --> {srt(start+shot.duration)}',shot.copy,''])
    (folder/'chapters.txt').write_text('\n'.join(info)+'\n',encoding='utf8')
    (folder/(NAME+'.txt')).write_text('\n'.join(desc)+'\n',encoding='utf8')
    (folder/(NAME+'.srt')).write_text('\n'.join(captions),encoding='utf8')

def audio_file(path,signal):
    with wave.open(str(path),'wb') as f:
        f.setparams((2,2,RATE,0,'NONE',''));f.writeframes(np.rint(signal).astype('<i2').tobytes())

def fade(data,attack,release):
    if attack:data[:attack]*=np.linspace(0,1,attack,dtype='f')[:,None]
    if release:data[-release:]*=np.linspace(1,0,release,dtype='f')[:,None]

def sound(folder,shots,total):
    score=np.fromfile(BUILD/'afterimage.pcm',dtype='<i2').reshape(3840*BLOCK,2)
    # Save the unedited project pass separately so it can be compared to the player.
    if not TRAILER:audio_file(folder/'Afterimage.wav',score[:960*BLOCK])
    if TRAILER:
        assert total==1800
        signal=score[:total*BLOCK].astype('f');fade(signal,0,RATE)
        audio_file(folder/'Afterimage-60s.wav',signal)
    else:
        signal=np.zeros((total*BLOCK,2),dtype='f')
        for j,(start,_,_,s) in enumerate(shots):
            a=start*BLOCK;b=a+s.duration*BLOCK;data=signal[a:b]
            if s.source=='afterimage':data[:]=score[s.first*BLOCK:s.last*BLOCK]
            else:
                ch=1 if s.source=='ensemble' else 2
                with wave.open(str(BUILD/(s.source+'.wav')),'rb') as wav:
                    assert wav.getframerate()==RATE and wav.getnchannels()==ch and wav.getsampwidth()==2
                    wav.setpos(s.first*s.repeat*BLOCK)
                    data[:]=np.frombuffer(wav.readframes(b-a),dtype='<i2').reshape(b-a,ch)
            prev=shots[j-1][3] if j else None
            nxt=shots[j+1][3] if j+1<len(shots) else None
            fade(data,0 if prev and prev.source==s.source and prev.last==s.first else 400,
                 0 if nxt and nxt.source==s.source and nxt.first==s.last else 2100)
        # Underscore only the instructional passages. Keep the four voices,
        # drum kit, synth comparisons, actual Session split and reload exposed.
        # An eighth-note release lets the backing return in gaps between words.
        def bed(first,last,bar,level,native=1):
            a=first*BLOCK;b=last*BLOCK;src=bar*60*BLOCK
            backing=score[src:src+b-a].astype('f');direct=signal[a:b];direct*=native
            peaks=np.sqrt(np.mean(direct.reshape(-1,BLOCK*2)**2,axis=1))
            duck=0;curve=[]
            for peak in peaks:
                duck=max(duck*.87,min(1.,peak/2100));curve.append(level*(1-.77*duck))
            gain=np.interp(np.arange(b-a),np.arange(len(curve))*BLOCK,curve).astype('f')
            backing*=gain[:,None];fade(backing,1200,11025);direct+=backing
        for start,_,chapter,shot in shots:
            if chapter=='Write a voice' and shot.first==285:bed(start,start+161,48,.67)
            if chapter=='Browse local sounds' and shot.first==300:bed(start,start+300,34,.43)
            if chapter=='Arrange the song' and shot.first==870:bed(start,start+530,49,1,0)
            if chapter=='MIDI and USB control map' and shot.first==550:bed(start,start+320,18,1,0)
            if chapter=='Session: two players' and shot.first==720:bed(start,start+240,53,1)
            if chapter=='Save and return' and shot.first==600:bed(start,start+120,40,.8)
            if shot.source=='relay' and shot.first==0:bed(start,total,44,.95)
    peak=float(np.abs(signal).max());assert 3000<peak<32767,peak
    audio_file(folder/'sound.wav',signal)
    levels=np.sqrt(np.mean(signal.reshape(total,-1)**2,axis=1))/4400
    print(f'Mix peak {peak:.1f}, stereo RMS {np.sqrt(np.mean(signal**2)):.1f}')
    return np.minimum(levels,1.)

@lru_cache(None)
def font(size,mono=False):
    return ImageFont.truetype(str(BUILD/('IBMPlexMono-Medium.ttf' if mono else 'BarlowSemiCondensed-Medium.ttf')),size)

def text(d,x,y,body,size,fill=ICE,width=840,mono=False,anchor='lt'):
    f=font(size,mono)
    if f.getlength(body)>width:raise ValueError(f'Text overflow {round(f.getlength(body))}/{width}: {body}')
    d.text((x,y),body,font=f,fill=fill,anchor=anchor)

def logo(im,x,y,w):
    with Image.open(BUILD/'signature.png') as mark:
        mark=mark.resize((w,round(w*40/214)),Image.Resampling.LANCZOS);im.paste(mark,(x,y),mark)

@lru_cache(None)
def ground(pair):
    # Build the soft pool of light once, not at every encoded frame.
    im=Image.new('RGB',(480,270),INK);d=ImageDraw.Draw(im)
    for x in ([133,347] if pair else [354]):d.ellipse((x-102,27,x+102,240),fill='#073c60')
    im=im.filter(ImageFilter.GaussianBlur(46)).resize(SIZE,Image.Resampling.BICUBIC)
    d=ImageDraw.Draw(im)
    for y in range(140,958,24):
        for x in range(98,1824,24):
            if pair or x>900:d.point((x,y),'#23608a')
    return im

def panel(d,x,y,w):
    d.rectangle((x-16,y-16,x+w+15,y+w+15),fill='#030a14',outline='#246085',width=2)
    for a in (-1,1):
        for b in (-1,1):
            u=x-16 if a<0 else x+w+15;v=y-16 if b<0 else y+w+15
            d.line([(u-34*a,v),(u,v),(u,v-34*b)],fill=CYAN,width=3)

def slate(i,name,shot):
    im=ground(shot.pair).copy();d=ImageDraw.Draw(im)
    logo(im,98,57,304)
    text(d,442,76,'FM-1    /    '+VERSION,26,DIM,420,True)
    label='SESSION   /   SIMULATION' if shot.pair else 'AFTERIMAGE   /   120 BPM' if TRAILER or shot.source=='afterimage' else 'NATIVE CAPTURE   /   240 × 240'
    text(d,1820,76,label,25,CYAN,680,True,'rt')
    d.line((100,145,1820,145),LINE,2)
    if shot.pair:
        for x,label in [(214,'HOST   /   LEFT'),(1130,'CLIENT 01   /   RIGHT')]:
            panel(d,x,221,576);text(d,x,166,label,24,CYAN,650,True)
        text(d,100,841,shot.title,72,width=1160)
        text(d,100,925,shot.copy,37,DIM,1600)
        text(d,1820,863,shot.gesture,28,CYAN,620,True,'rt')
    else:
        panel(d,1064,204,720)
        text(d,100,227,f'{i:02}   /   '+name.upper(),28,CYAN,890,True)
        lines=shot.title.splitlines();y=335 if len(lines)>1 else 396
        for j,line in enumerate(lines):
            text(d,95,y+120*j,line,124,CYAN if j else ICE,890)
        for j,line in enumerate(shot.copy.splitlines()):text(d,101,636+j*56,line,46,DIM,907)
        d.rounded_rectangle((100,803,113,844),radius=2,fill=CYAN)
        text(d,140,809,shot.gesture,30,ICE,820,True)
    return im

def composite(base,shot,raw,t,clock,total,levels,cuts):
    im=base.copy();d=ImageDraw.Draw(im)
    if shot.pair:
        for x,j in [(214,0),(1130,240)]:im.paste(raw.crop((j,0,j+240,240)).resize((576,576),Image.Resampling.NEAREST),(x,221))
    else:
        im.paste(raw.resize((720,720),Image.Resampling.NEAREST),(1064,204))
        # Braid the score's recent RMS into two tapered strands. Keep every
        # pixel of the device capture and the explanatory type untouched.
        for strand,color in ((-1,'#2961d0'),(1,CYAN)):
            path=[]
            for j in range(505):
                pos=clock-(504-j)/4;idx=math.floor(pos);u=pos-idx
                level=0 if idx<0 else levels[idx]*(1-u)+levels[min(idx+1,clock)]*u
                env=math.sin(math.pi*j/504)**.54
                y=914+strand*env*(3+41*level)*math.sin(.22*pos+strand*.35)
                path.append((101+j*1.5,round(y)))
            d.line(path,fill=color,width=2,joint='curve')
        if TRAILER:
            # At 120 BPM each quarter lasts 15 frames. The head advances
            # from the soundtrack clock, independently of the picture cuts.
            for j in range(4):
                x=912+24*j;active=clock//15%4==j
                d.rectangle((x,907,x+11,920),outline=CYAN if active else LINE,fill=CYAN if active else None)
    d.line((100,1000,1820,1000),LINE,3)
    d.line((100,1000,100+1720*clock//total,1000),CYAN,3)
    for marker in cuts:
        x=100+1720*marker//total;d.line((x,994,x,1006),ICE,2)
    # Reveal the explanatory type without displacing the native panel.
    if t<9:
        box=(88,833,1830,972) if shot.pair else (84,308,1012,856)
        alpha=1-((9-t)/10)**3
        im.paste(Image.blend(ground(shot.pair).crop(box),im.crop(box),alpha),box)
    return im

def poster():
    im=ground(False).copy();d=ImageDraw.Draw(im)
    logo(im,92,106,800)
    text(d,100,335,'M-VAVE FM-1',42,CYAN,820,True)
    text(d,88,437,'Afterimage.' if TRAILER else 'Turn text',175,ICE,920)
    text(d,88,626,'60 seconds.' if TRAILER else 'into music.',175,CYAN,920)
    text(d,100,920,'ORIGINAL SCORE   /   120 BPM' if TRAILER else 'OFFLINE SPEECH    /    FIVE TRACKS',35,DIM,900,True)
    panel(d,1070,178,720)
    raw=frame('afterimage',15) if TRAILER else frame('tour',1004)
    im.paste(raw.resize((720,720),Image.Resampling.NEAREST),(1070,178))
    return im

def render(folder,shots,chapters,total,levels):
    target=folder/'film.mp4'
    # Give loudnorm a complete final 100 ms analysis window, then trim
    # resampled PCM to precisely 1,600 stereo frames per video frame.
    frames=total*48000//FPS
    master=f'apad=pad_dur=0.3,loudnorm=I=-16:LRA=11:TP=-1.5,aresample=48000,atrim=end_sample={frames},asetpts=N/SR/TB'
    cmd=['ffmpeg','-loglevel','error','-y','-f','rawvideo','-pix_fmt','rgb24','-s','1920x1080','-r','30','-i','-',
         '-i',str(folder/'sound.wav'),'-f','ffmetadata','-i',str(folder/'chapters.txt'),
         '-map','0:v','-map','1:a','-map_metadata','2','-map_chapters','2',
         '-c:v','libx264','-preset','veryfast','-threads','4','-crf','15','-pix_fmt','yuv420p',
         '-af',master,'-ar','48000','-c:a','aac','-b:a','256k',
         '-movflags','+faststart',str(target)]
    with subprocess.Popen(cmd,stdin=subprocess.PIPE) as encoder:
        for start,i,name,shot in shots:
            print(stamp(start),name,shot.title.replace('\n',' '),flush=True)
            base=slate(i,name,shot)
            with (BUILD/(shot.source+'.rgb')).open('rb') as capture:
                width=480 if shot.pair else 240;stride=width*240*2
                capture.seek(shot.first*stride)
                for t in range(shot.duration):
                    if not t%shot.repeat:raw=Image.frombytes('RGB',(width,240),capture.read(stride),'raw','BGR;16')
                    image=composite(base,shot,raw,t,start+t,total,levels,[n for n,_ in chapters])
                    encoder.stdin.write(image.tobytes())
        encoder.stdin.close()
        if encoder.wait():raise RuntimeError('Video encoding failed')
    data=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-show_chapters','-of','json',target]))
    video,audio=data['streams'][:2]
    assert (video['width'],video['height'],int(video['nb_frames']))==(1920,1080,total)
    assert audio['channels']==2 and abs(float(audio['duration'])-total/FPS)<.04,(audio['duration'],total/FPS)
    assert len(data['chapters'])==len(chapters)
    for (n,title),meta in zip(chapters,data['chapters']):
        assert meta['tags']['title']==title and abs(float(meta['start_time'])-n/FPS)<.002
    target.replace(BUILD/(NAME+'.mp4'))

def main():
    global TRAILER,NAME
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--proof',action='store_true',help='Only render the storyboard, thumbnail and text')
    parser.add_argument('--trailer',action='store_true',help='Cut the one-minute performance montage')
    args=parser.parse_args()
    TRAILER=args.trailer
    if TRAILER:NAME='RAMBLE-Trailer'
    shots,chapters,total=timeline()
    with TemporaryDirectory(dir=BUILD) as tmp:
        folder=Path(tmp);metadata(folder,shots,chapters,total);levels=sound(folder,shots,total)
        proof=Image.new('RGB',(4*400,225*math.ceil(len(shots)/4)),INK)
        for j,(start,i,name,shot) in enumerate(shots):
            t=shot.duration//2
            raw=frame(shot.source,shot.first+t//shot.repeat)
            im=composite(slate(i,name,shot),shot,raw,t,start+t,total,levels,[n for n,_ in chapters])
            proof.paste(im.resize((400,225),Image.Resampling.LANCZOS),(400*(j%4),225*(j//4)))
        proof.save(BUILD/(NAME+'-Storyboard.png'));poster().save(folder/(NAME+'.png'))
        print(f'{len(chapters)} chapters / {len(shots)} shots / {total} frames / {total/FPS:.2f} seconds',flush=True)
        if not args.proof:
            if shutil.disk_usage(BUILD).free<300*1024**2:raise SystemExit('Free 300 MiB before encoding')
            render(folder,shots,chapters,total,levels)
        for suffix in ('.png','.srt','.txt'):
            filename=NAME+suffix
            (folder/filename).replace(BUILD/(NAME+('-proof' if args.proof else '')+suffix))
        cue='Afterimage-60s.wav' if TRAILER else 'Afterimage.wav'
        (folder/cue).replace(BUILD/cue)

if __name__=='__main__':main()
