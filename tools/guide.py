"""Print reference from the native demo and two-player simulation captures."""

from functools import lru_cache
from math import cos, sin, radians
from pathlib import Path
import zlib

from PIL import Image, ImageDraw, ImageFont
from screens import VERSION, frame as capture, gallery
from panel_movie import BUTTONS, DIALS, WHITE, button_rect, dial_center, key_rect


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build'
PAPER, INK, MARK = '#000000', '#f2f8ff', '#52efff'
MUTED, RULE, ROW, ALERT = '#b7cde0', '#45718a', '#091724', '#ff857d'
SIZE = (2480, 3508)  # A4 at 300 dpi
LEFT, RIGHT, COLUMN = 160, 2320, 1280
MANUAL = 16


@lru_cache(None)
def face(size):
    return ImageFont.truetype(str(BUILD / 'BarlowSemiCondensed-Medium.ttf'), size)


def frame(index, linked=False):
    return capture('linked' if linked else 'demo',index)


class Sheet:
    def __init__(self, number, title, lead, footer, total=MANUAL):
        self.image = Image.new('RGB', SIZE, PAPER)
        self.image.info.update(words=[],links=[])
        self.draw = ImageDraw.Draw(self.image)
        with Image.open(BUILD/'signature.png') as logo:
            alpha=logo.getchannel('A').resize((428,80),Image.Resampling.LANCZOS)
            self.image.paste(INK,(LEFT,117,LEFT+428,197),alpha)
            self.image.paste(MARK,(LEFT+408,117,LEFT+428,197),alpha.crop((408,0,428,80)))
        self.text(680, 189, 'M-VAVE FM-1', 46,color=MUTED)
        self.text(1130, 189, 'CHEAT SHEET' if total==2 else 'PLAYER MANUAL', 46)
        if total==MANUAL and number!=1:
            self.text(2010,189,'CONTENTS',44,340,'rs',MARK)
            self.link((1700,105,2050,220),1)
        self.draw.rectangle((2110, 112, RIGHT, 215), MARK)
        self.text(2215, 184, f'{number:02} / {total:02}', 56, 205, 'ms',PAPER)
        self.rule(249, 4)
        self.draw.rectangle((LEFT,249,LEFT+int(2160*number/total),254),MARK)
        self.text(LEFT - 6, 460, title, min(194,int(1040*194/face(194).getlength(title))), 1060)
        self.lines(COLUMN, 352, lead, 50, 64, 3)
        self.rule(3250, 5)
        self.text(LEFT, 3334, f'RAMBLE   {VERSION}', 43, 500,color=MARK)
        self.text(RIGHT, 3334, footer, 43, 1650,'rs',ALERT if footer.startswith('Panic') else MUTED)

    def link(self,rect,target):
        self.image.info['links'].append((rect,target))

    def text(self, x, y, string, size, width=480, anchor='ls',color=INK):
        font = face(size)
        if font.getlength(string) > width:
            raise ValueError(f'Layout overflow ({width}px): {string}')
        self.draw.text((x, y), string, font=font, anchor=anchor, fill=color)
        self.image.info['words'].append((self.draw.textbbox((x,y),string,font=font,anchor=anchor),string))

    def lines(self, x, y, copy, size=51, leading=64, limit=6):
        rows = copy.splitlines()
        if len(rows) > limit:
            raise ValueError(f'Too many lines: {copy}')
        for i, line in enumerate(rows):
            self.text(x, y + leading * i, line, size, 1040)

    def rule(self, y, thickness=3):
        self.draw.rectangle((LEFT, y, RIGHT, y + thickness - 1), RULE)

    def still(self, column, image, caption):
        x = LEFT + 560 * column
        self.draw.rectangle((x-8,567,x+487,1062),outline=RULE,width=3)
        self.image.paste(image.resize((480, 480), Image.Resampling.NEAREST), (x, 575))
        self.text(x, 1127, caption, 45,color=MARK)

    def strip(self, *shots):
        for i, (index, label) in enumerate(shots):
            self.still(i, frame(index), label)

    def block(self, i, title, copy):
        x = LEFT if i % 2 == 0 else COLUMN
        y = 1210 + 566 * (i // 2)
        self.draw.rectangle((x, y, x + 1039, y + 3), RULE)
        self.draw.rectangle((x, y, x + 112, y + 13), MARK)
        self.text(x, y + 103, title, 76, 1040,color=MARK)
        self.lines(x, y + 184, copy)

    def table(self, title, rows):
        self.rule(2352, 7)
        self.text(LEFT, 2454, title, 69, 2160)
        for i, (label, action) in enumerate(rows):
            y = 2506 + i * 115
            self.rule(y, 2)
            self.text(LEFT, y + 74, label, 47, 520,color=MARK)
            self.text(720, y + 74, action, 49, 1600)


def start_here():
    p=Sheet(1,'Start here','Five tracks: VOICE, DRUMS and A, B, C.\nTurn PRESETS to move between them. Each\nof A, B and C plays a synth or a recording.',
            'Choose a chapter above. On any page select CONTENTS to return here.')
    for j,(index,title) in enumerate([(0,'01    VOICE'),(1,'02    TYPE'),(4,'03    PRINT'),(6,'04    CHOP')]):
        p.still(j,capture('first',index),title)
    p.block(0,'Hear your first line',
            'Press EDIT. Type CAN YOU HEAR ME with the\nkeys. The far right key adds a space. Press\nPLAY to hear the draft once. Turn ALGO to\nchange voice. Press PLAY again to compare.\nIn the browser enable sound first. Use Enter\nto hear the words as you edit.')
    p.block(1,'Turn speech into a beat',
            'Press REC. The first free track gets the line\n(A on a blank song, B in this example). Wait\nfor CLIP. Press SEQ to hear six hits. Turn\nALGO to pick a cut. Tap a white key to place\nit. Hold OCT− and press ENV to undo. PLAY\nstops the beat. SAVE stores the song.')
    p.rule(1800,4)
    p.text(LEFT,1900,'Contents',78,720,color=MARK)
    p.text(RIGHT,1896,'Already have a song? SAVE before starting over.',47,1360,'rs',MUTED)
    for j,(name,_) in enumerate(SECTIONS[1:]):
        x=LEFT if j<8 else COLUMN;y=1975+154*(j%8)
        p.draw.line((x,y,x+1030,y),RULE,3)
        p.text(x,y+94,f'{j+2:02}',51,90,color=MARK)
        p.text(x+123,y+94,name,58,865)
        p.link((x,y,x+1030,y+151),j+2)
    return p.image


def speaking():
    p=Sheet(5,'Voice','Each of eight lines stores its own voice and\nfour settings. A print is a separate recording.\nEditing a line leaves its recordings intact.',
            'Each line holds 64 characters. RAMBLE speaks digits one at a time.')
    for i,(src,n,name) in enumerate([('first',1,'01    SUGGEST'),('first',2,'02    PUNCTUATE'),
                                      ('first',3,'03    PREVIEW'),('first',4,'04    PRINT')]):
        p.still(i,capture(src,n),name)
    p.block(0,'01   Finish a word',
            'On VOICE press ENV to find an unused line.\nType C A. Turn SELECT to browse the words.\nPress SEL on CAN. A space follows the word.\nAccept YOU, HEAR and ME. Tap OCT− to erase\nthe final space. Turn PRESETS to move the\ncursor without changing the selected line.')
    p.block(1,'02   Hear the question',
            'Press LFO. Use K2 to reach the last row, then\nK1 to find the question mark. Press SEL, then\nPLAY. Tap OCT− and try a period instead.\nThe question rises and the statement falls.\nA comma gives a shorter pause. An exclamation\nadds stress. LFO returns to suggestions.')
    p.block(2,'03   Shape the delivery',
            'Turn ALGO left from Deadpan: one click for\nEllis, two for Mara, three for Rowan. Start at\nRate 64, Pitch 48, Formant 64 and Air 15.\nPress PLAY after changing just one knob.\nLower K3 for a darker vowel at the same pitch.\nRaise K4 for a breathier attack.')
    p.block(3,'04   Keep the right take',
            'Press REC for a clean print from the start.\nFor just a fragment, press PLAY in TEXT, then\nhold OCT+ and tap REC during the word.\nREC ends the take. HOME cancels it. When a\nslot already has a take, check the destination\nbefore pressing REC again to replace it.')
    p.table('Which play button?',[
        ('START   /   SEL','Load the two-line example. Press PLAY to hear the song.'),
        ('VOICE   /   SEL','Speak the line once. Tap again to stop the preview.'),
        ('VOICE   /   PLAY','Start or stop the song. Each row starts a fresh line.'),
        ('TEXT   /   PLAY','Preview the whole draft without stopping a running beat.'),
        ('TEXT   /   SEQ','Start a beat, queue this line over a running beat or stop its loop.'),
        ('TEXT   /   ARP','Append the line as a new bar. Check the row in SONG.')])
    return p.image


def mix_page():
    p=Sheet(8,'Mix & FX','Start a beat on A. Leave C empty.\nGLO opens MIX. PRESETS selects a channel.\nThe selected strip is the one you change.',
            'Use HOME to cancel a capture. REC finishes it early. The source takes remain.')
    for i,(src,n,name) in enumerate([('tour',81,'01    SOLO'),('showcase',1045,'02    DELAY'),
                                      ('showcase',1145,'03    PLATE'),('first',10,'04    RESAMPLE')]):
        p.still(i,capture(src,n),name)
    p.block(0,'01   Isolate a channel',
            'In MIX pick A. Tap SEL to mute it. Tap again\nto bring it back. Hold OCT+ and press SEL to\nsolo A. Hold OCT− and press SEL to clear all\nsolos. K1 sets level and K2 sets pan. At 100,\nthe pan sits in the centre. Raise K3 for delay\nand K4 for plate reverb.')
    p.block(1,'02   Set the repeats',
            'Press FX until DELAY appears. K1 sends the\nselected track to the delay. Hold OCT− and\nturn K2 to choose free, clock or comb timing.\nRelease OCT−. K2 now sets time. K3 sets\nfeedback and K4 changes the tone. The time\nand feedback affect every track using delay.')
    p.block(2,'03   Hold a tail',
            'Press FX to reach PLATE. Turn K1 up on a\nsounding track. Let a word ring, then tap SEL\nto freeze the tail. New sound stops feeding\nthe plate. Tap SEL to release it. K2 changes\ndecay. Hold OCT− and turn K4 to send delay\nrepeats into the shared plate.')
    p.block(3,'04   Record the mix',
            'Return to MIX with GLO. Choose empty C.\nCheck DRY VOICE: OCT+ with REC toggles it.\nPress REC alone on the downbeat. MIX + FX\nincludes the shared returns. At 120 BPM the\ntwo-second take holds one bar. Once CLIP\nappears, stop with PLAY. SEL auditions C.')
    p.table('Where does the recording come from?',[
        ('VOICE    REC','Print the selected text dry, without drums or effect returns.'),
        ('DRUMS    REC','Capture the running drums dry. Use MIX to include their effect tails.'),
        ('A / B / C    OCT+ + REC','Bake the playing instrument into a new take to keep a frozen sound.'),
        ('MIX    REC','Record the mix and returns in mono. Check dry voice inclusion first.'),
        ('MIX    EDIT','Select strips with SEL. K1 picks an outside destination. REC rebakes.'),
        ('REBAKE','Record selected strips after level, pan and filter, before shared effects.')])
    return p.image


def fixes():
    p=Sheet(16,'Recovery','Start with the symptom. Check the current\nscreen before changing a setting. Tap a page\nnumber to jump to the relevant controls.',
            'Panic: both octave buttons stop all sound and discard an unfinished recording.')
    issues=[
        ('I hear nothing on START.', 'Press EDIT, type a word and press PLAY. For the example, use SEL on START, then PLAY.\nIn the web player choose Enable sound. On the FM-1 check MASTER.',1),
        ('PLAY speaks one line instead of starting the song.', 'You are in TEXT or the character grid. Press EDIT to finish. On VOICE press PLAY.\nFor a beat made of recorded cuts, tap OCT− on stopped VOICE instead.',5),
        ('A sentence ends early in the song.', 'Each row retriggers speech. If LINE CUT appears, raise Rate with K1 or split the line.\nPreview with SEL on VOICE. Use REC there to print the full sentence.',9),
        ('My white keys are writing notes instead of playing them.', 'Check for STEPS. Press SEQ to return to the instrument. Use ALGO to choose the cut.\nOn DRUMS the white keys always edit the selected lane.',6),
        ('I wrote a step but hear a different pattern.', 'In STEPS check the track and pattern. SEL returns an active generator to written notes.\nIn SONG check the row assignment, offset and pauses before editing shared notes.',10),
        ('One track is missing, or I only hear one part.', 'Press GLO for MIX. Hold OCT− and press SEL to clear solos. Select the missing strip.\nIf muted, tap SEL. Raise K1. A solo does not move the editing focus.',8),
        ('REC asks me to replace a take.', 'Press HOME to cancel. Check A, B and C for an empty destination. An idle synth can\nstill occupy a track. A second REC on the prompt confirms replacement.',6),
        ('A save is waiting, interrupted or blocked.', 'Stop playback and let effects fade. Wait for PROJECT SAVED. After an interruption,\ncheck the reopened song. READ ONLY blocks saving. Avoid replacing a good backup.',13)]
    for i,(title,copy,target) in enumerate(issues):
        y=555+i*334
        p.rule(y);p.text(LEFT,y+92,title,62,1850,color=INK)
        p.draw.rectangle((2090,y+36,RIGHT,y+115),outline=MARK,width=3)
        p.text(2205,y+93,f'PAGE {target:02}',42,216,'ms',MARK)
        p.link((2070,y+15,RIGHT,y+135),target)
        for j,line in enumerate(copy.splitlines()):p.text(LEFT,y+186+68*j,line,48,2160,color=MUTED)
    return p.image


def song():
    p = Sheet(9, 'First song',
              'Start with the two-bar example. Change the\n'
              'reply, give the drums a bar to themselves,\n'
              'then bring the reply back to close the loop.',
              'From Deadpan turn ALGO left for Ellis, Mara or Rowan. Press SEL to listen.')
    p.still(0,capture('tour',1004),'01    VOICE')
    p.still(1,frame(110),'02    CHARACTERS')
    p.still(2,frame(176),'03    PHRASES')
    p.still(3,frame(1020),'04    SONG')
    p.block(0, '01   Start with speech',
            'On START press SEL to load the example.\n'
            'SEL now speaks a line. PLAY starts the song.\n'
            'Turn SELECT to focus 02. Turn ALGO to try\n'
            'another voice. K1–K4 adjust speed, pitch,\n'
            'tone and air for that line. In the text editor,\n'
            'PLAY previews the current line once.')
    p.block(1, '02   Edit the reply',
            'Press EDIT. Type at the cursor. The last key\n'
            'adds a space. PRESETS moves the cursor. Tap\n'
            'OCT− to erase. SELECT browses up to nine\n'
            'suggestions. SEL accepts the cyan word.\n'
            'LFO opens the grid. Pick “!” with K1 and K2.\n'
            'SEL inserts it. Press EDIT to finish.')
    p.block(2, '03   Check the phrase bank',
            'From VOICE press ARP for PHRASES. Turn\n'
            'SELECT to 02. PLAY loops just this phrase\n'
            'over the beat. Press PLAY again to stop.\n'
            'Each of the 8 lines holds up to 64 characters.\n'
            'Speech restarts each bar. If LINE CUT appears,\n'
            'shorten the line or raise K1 speed on VOICE.')
    p.block(3, '04   Arrange four rows',
            'Press SEQ for SONG. Set K2 to 4 bars. Turn\n'
            'SELECT to row 01 and set K4 to 2×. Leave\n'
            '02 as it is and 03 at REST. On row 04 set K1\n'
            'to line 02. Turn ALGO to label each section.\n'
            'Select row 01 and press PLAY. You hear five\n'
            'bars because the opening row plays twice.')
    p.table('Song controls', [
        ('PRESETS  /  SELECT', 'Choose one of five lanes and a row. K1 assigns a phrase or pattern 1–4.'),
        ('SEL   /   ENV', 'SEL edits a shared phrase or pattern. ENV makes a variation. EDIT returns.'),
        ('FX   /   OCT− + FX', 'Pause the selected part or the whole row. Repeat to restore assignments.'),
        ('OCT− + SEQ  /  K1', 'OCT− + SEQ inserts a silent bar. OCT− + K1 delays entry by sixteenths.'),
        ('OCT+  /  OCT− + ENV', 'Tap OCT+ to queue this row. OCT− + ENV undoes edits. LFO toggles loop.'),
        ('SAVE', 'Wait for PROJECT SAVED. If waiting for quiet, stop and let effects fade.'),
    ])
    return p.image


def sampling():
    p = Sheet(6, 'Sampling',
              'Print a line to the next free track. Play one\n'
              'word, freeze a vowel and stretch the take.\n'
              'The typed line stays editable.',
              'Live takes: 2 seconds. Longer line prints use compact audio and need V15.')
    for i,(src,n,title) in enumerate([('first',4,'01    PRINT LINE'),('first',6,'02    CHOP'),('relay',734,'03    GRAIN'),('relay',860,'04    STRETCH')]):
        p.still(i,capture(src,n),title)
    p.block(0, '01   Make a beat',
            'Type a few words. PLAY speaks them. SEQ\n'
            'loops them over drums. Press REC once to\n'
            'print the whole draft. HOME cancels. On a\n'
            'fresh CLIP press SEQ for a chopped beat or\n'
            'tap OCT+ for a drone. SELECT changes the\n'
            'texture. Tap OCT+ again for dry playback.')
    p.block(1, '02   Cut and play',
            'In STEPS choose a cut with ALGO. Tap a white\n'
            'key to place it. Hold OCT− and tap to erase.\n'
            'K2 pitches new hits. K3 changes the engine.\n'
            'K4 adds space. EDIT starts another line.\n'
            'Repeat REC then SEQ to layer it. SEQ goes\n'
            'back to the track for trimming and playback.')
    p.block(2, '03   Freeze and rebake',
            'Turn SELECT to GRAIN and press SEL to hear\n'
            'the same take. Move K1 to the vowel. SEL now\n'
            'freezes or releases the scan. Use K2–K4 for\n'
            'size, density and width. While it plays, hold\n'
            'OCT+ and press REC to bake the sound into\n'
            'a free track. REC finishes the take.')
    p.block(3, '04   Stretch the take',
            'On A or B select STRETCH. Set K1 to 8×,\n'
            '16× or 32×. SEL starts a stopped take. K2 sets\n'
            'quality. Tune with K3 in semitones and K4 in\n'
            'cents while the pad plays. The outline maps\n'
            'the recording. The two twisting lines follow\n'
            'the sound leaving this track.')
    p.table('Rhythm, mix and resampling', [
        ('DRUMS', 'SELECT picks kick, snare or hat. The 16 white keys toggle steps. K1 sets BPM.'),
        ('A / B / C    SEQ', 'K2 sets the note. Tap a white key to write the note and slice. SEL mutes the row.'),
        ('OCT−  +  SEQ', 'Cycle through EUCLID, ORBIT and GATE. OCT+ with SEL toggles activation.'),
        ('GLO    MIX', 'PRESETS picks the channel. K1–K4 set level, pan, delay send and plate send.'),
        ('SEL    IN MIX', 'Mute the channel. Hold OCT+ for solo or OCT− to clear solos. FX cycles effects.'),
        ('REC    IN MIX', 'Full mix with FX. OCT+ REC toggles dry voice. EDIT selects rebake inputs.'),
    ])
    return p.image


def instruments():
    p = Sheet(7, 'Band', 'Load a drum part, give a chord a pulse, then\nfreeze a moment and print it as a new take.\nUse SONG to vary one bar at a time.',
              'In the player: Projects opens 16 starter songs. Export unsaved edits first.')
    for i,(index,title) in enumerate([(20,'01    ONE-SHOT FILL'),(155,'02    SYNTH STEPS'),(281,'03    FREEZE'),(430,'04    DRUMS + B')]):
        p.still(i,capture('band',index),title)
    p.block(0,'01   Pick a groove',
            'On DRUMS turn K2 for style and K3 for part.\nBoth write the current pattern. K4 changes\nthe kit. SELECT picks kick, snare or hat. Tap\nwhite keys to edit. While playing, tap SEQ\nfor a one-shot fill. Tap again to cancel. Late\ncues wait for the next bar.')
    p.block(1,'02   Write a synth part',
            'Choose A, B or C. Turn SELECT one click\npast STRETCH. Press SEQ. K3 loads a bass,\nkeys or pad part. K4 picks the voice. Set K2\nto a pitch and tap a white key to edit a step.\nEDIT returns. A generative runner can take\npriority; SEL in STEPS returns to the notes.')
    p.block(2,'03   Hold a chord',
            'From the synth page hold OCT−. K1 chooses\na voice. K2 sets HIT, PAD or LOOP. K3 adds a\nchord. K4 sets the swell cycle for LOOP. Play\na note. OCT− with SEL freezes the sound.\nRepeat to thaw. Release OCT− and press SEL\nto stop a manually played pad.')
    p.block(3,'04   Combine tracks',
            'In MIX press EDIT. The focused strip is IN.\nTurn SELECT and press SEL to add or remove\ntracks. K1 picks a destination outside the\ngroup. K2 sets level. REC prints the selected\nparts before shared FX. Press REC to finish\nor HOME to cancel. Save to keep the take.')
    p.table('Arrange a variation',[
        ('SONG   /   PRESETS','Choose DRUMS or A, B or C. SELECT chooses a row; K1 assigns a pattern.'),
        ('ENV','Make a variation in a free slot before replacing shared notes or drums.'),
        ('SEL   /   EDIT','SEL opens the assigned pattern. EDIT returns to the same song cell.'),
        ('OCT−  +  ENV','Undo a pattern edit on DRUMS or STEPS.'),
        ('DRUMS   /   K3','A written FILL repeats on assigned rows. SEQ during play is one-shot.'),
        ('SYNTH   /   ALGO','Choose a sound. K1–K4 set tone, decay or rise, glide and gain.')])
    return p.image


def motion():
    p=Sheet(10,'Motion','Start with a synth on A. Keep the song running\nwhile you try these patterns. BROWSE lets you\nlook; ACTIVE means the pattern is in use.',
            'OCT+ with EDIT opens the stereo scope. HOME returns to the previous view.')
    for i,(n,title) in enumerate([(162,'01    EUCLID'),(443,'02    ORBIT'),(648,'03    ARP'),(1265,'04    MORPH')]):
        p.still(i,capture('showcase',n),title)
    p.block(0,'01   Spread the hits',
            'Hold OCT− and tap SEQ for EUCLID. K1 sets\nthe length. Turn K2 for seven hits, K3 to\nrotate them and K4 for probability. Press\nOCT+ with SEL to enable. On DRUMS, turn\nSELECT to choose a lane. On A, B or C, hold\nOCT− to set pitch and scale.')
    p.block(1,'02   Split a melody',
            'OCT− with SEQ again opens ORBIT. Play\na note row. SELECT moves the cursor; SEL\nclears one step. PRESETS picks A, B or C.\nUse K4 to enable each head. Set speed,\ndirection and transpose with K1–K3. Hold\nOCT− for length, tempo, swing and start.')
    p.block(2,'03   Play a chord',
            'On A, B or C press ARP. Enable with OCT+\nand SEL. Hold several keys. K1 changes rate,\nK2 order and K3 gate. K4 latches the chord.\nSEL clears it. ENV sets attack, duration and\nrelease for sequenced notes. Turn K4 on to\napply the envelope.')
    p.block(3,'04   Move a parameter',
            'Press LFO outside the text editor. PRESETS\npicks a track. SELECT picks a destination.\nSet endpoints with K1 and K2. K3 sets the\nround trip; K4 shapes the curve. Press SEL\nto enable. Hold OCT− and turn K3 to park\nthe position. OCT− with SEL resumes.')
    p.table('Performance shortcuts',[
        ('GATE','From ORBIT, OCT− with SEQ opens the speech gate. Empty passes all speech.'),
        ('FX   /   FILTER','K1 chooses the filter. K2 sets cutoff. K3 controls resonance.'),
        ('FX   /   DELAY','OCT− with K2 selects free, clock or comb. Release OCT− to set time.'),
        ('FX   /   PLATE','SEL freezes the tail. SEL again lets the reverb decay.'),
        ('OCT+  +  FX','Cycle local, USB and TRS clock. Check the clock label before starting.'),
        ('OCT−  +  OCT+','Panic cuts playback and discards an unfinished take.')])
    return p.image


def wireless():
    p = Sheet(12, 'Session log',
              'Experimental direct Wi-Fi. The session build\n'
              'has one host and four client slots. Each player\n'
              'runs a local song and hears local audio.',
              'Two-player simulation    /    Radio timing and capacity on FM-1 hardware are unverified.')
    pair = capture('handoff',128)
    p.still(0, pair.crop((0, 0, 240, 240)), 'HOST    /    BAR 01')
    p.still(1, pair.crop((240, 0, 480, 240)), 'CLIENT 01    /    QUEUED')
    p.text(COLUMN, 652, 'Answer a player', 76, 1040)
    p.lines(COLUMN, 757,
            'During play turn SELECT to a shared line.\n'
            'Press LFO to answer once on your next turn.\n'
            'K2 picks a voice. K3 changes its delivery.\n'
            'LFO cancels. PLAY identifies the performer;\n'
            'BY credits the writer. Your song stays intact.', leading=73)
    p.block(0, '01   Host a group',
            'Finish recording. On both units hold OCT−\n'
            'and press GLO to open SESSION. On the first\n'
            'unit turn SELECT to HOST and press SEL.\n'
            'Hold OCT+ to show the private key to the\n'
            'intended player. On the other unit choose\n'
            'JOIN. PLAY scans again if needed.')
    p.block(1, '02   Join as a client',
            'Pick the matching host and press SEL. Set\n'
            'each group of four characters with K1–K4.\n'
            'SEL advances. SELECT revisits a group.\n'
            'SEL on group three connects. Compare the\n'
            'four digits on both screens. If they match,\n'
            'both press SEL. EDIT resets a failed link.')
    p.block(2, '03   Trade bars',
            'The client presses PLAY to signal readiness.\n'
            'Host PLAY starts in two seconds. For a late\n'
            'entry, client PLAY requests a future bar.\n'
            'Host and clients trade alternate bars. Put\n'
            'the first reply on row 02. The host sets tempo\n'
            'with K1, FX cues DROP, SEQ a vocal break.')
    p.block(3, '04   Share one version',
            'Joining leaves drafts private. HOME returns\n'
            'to the panel. Focus a line on VOICE and reopen\n'
            'SESSION. REC previews the text. Check the\n'
            'line and group. SEL approves sharing that text\n'
            'and logging its audible plays. HOME cancels.\n'
            'Audio and project files stay on each unit.')
    p.table('Inside SESSION', [
        ('SELECT   /   SEL', 'Scroll to another author’s entry. SEL copies the text into a free, private phrase.'),
        ('ENV    BAND FILL', 'Call a shared turnaround. Each player hears their own kit on the cue bar.'),
        ('REC    UNSHARE', 'Stop future logging for this line. Past entries and other players’ copies remain.'),
        ('PERMISSION', 'A text edit or new client resets sharing. Review and approve again to share.'),
        ('PLAY   /   EDIT', 'PLAY stops locally and keeps pairing. EDIT leaves. HOME hides the log.'),
        ('HOST   /   ARP', 'Open roster. SELECT chooses a seat. ENV then SEL confirms removal.'),
    ])
    return p.image


def workflow():
    p=Sheet(11,'Sources','Find a sound while the song runs. Record it\nwithout changing the original. Make edits\nin a working copy before saving.',
            'Long prints and Drone use V15. Back up before switching versions.')
    with (BUILD/'workflow.rgb').open('rb') as raw:
        for i,name in enumerate(('01   BROWSE','02   MONITOR','03   WORKING COPY','04   JOIN')):
            p.still(i,Image.frombytes('RGB',(240,240),raw.read(115200),'raw','BGR;16'),name)
    p.block(0,'01   Browse by ear',
            'OCT+ with ARP opens SOURCES. SELECT\nbrowses. SEL plays a preview. Turn again\nto look ahead while it plays. EDIT stars\nthe selected item. LFO chooses a random\nitem in this bank. HOME stops the preview\nand goes back. The song can keep running.')
    p.block(1,'02   Catch a sound',
            'K1 limits the preview time. K2 filters by\ntype or favorite. K3 sets STOP, LOOP or\nNEXT. K4 sets the fade. Hold OCT− for level,\npan, plate send and monitor. REC restarts\nthe selection and captures it dry even if\nthe monitor is off. HOME cancels capture.')
    p.block(2,'03   Edit the working copy',
            'Stop and leave SESSION. Select a track.\nPress OCT+ with SAVE, then turn SELECT.\nSEL opens a review with CANCEL selected.\nTurn right to APPLY and press SEL. HOME\nbacks out. Reload Save discards unsaved\nedits. SAVE alone writes the working copy.')
    p.block(3,'04   Join a session',
            'Ask the host to hold OCT+ to show the key.\nCheck the name. K1 through K4 each set one\ncharacter in the highlighted group. SEL\nadvances. SELECT returns to a group.\nOn the last group SEL connects. Confirm\nthe matching digits as shown on page 12.')
    p.table('Working project',[
        ('CLEAR TAKE','Removes audio and slice references. Keeps settings and pitches.'),
        ('CLEAR STEPS','Clears the selected pattern, one drum row or the voice gate.'),
        ('CLEAR ORBIT','Clears the shared note row for all three heads.'),
        ('RESET TRACK','Resets A, B or C including all four patterns and the mixer strip.'),
        ('NEW SONG','Starts an empty song. Load Example restores the two-line demo.'),
        ('PLAYER','Use Sounds on Voice and Edit working project under Projects.')])
    return p.image


def panel(total=MANUAL):
    p=Sheet(1 if total==2 else 2,'FM-1 panel','Turn SELECT to browse. Press SEL to act.\nThe diagram shows TEXT with a beat running.\nRead the cyan labels for button actions.',
            'Panic: press both octave buttons together. This discards an unfinished take.',total)
    # Use the same physical layout as the movie, redrawn for print. The
    # letters follow key contacts, while steps count only the white keys.
    d=p.draw
    def xy(x,y):return LEFT+round((x-94)*2160/1732),530+round((y-32)*2160/1732)
    def box(rect):
        x,y,u,v=rect
        return (*xy(x,y),*xy(u,v))
    def label(x,y,s,size,width,color=INK):
        assert face(size).getlength(s)<=width,s
        p.text(x,y,s,size,width,'mm',color)
    shell='#040b12';steel='#7497ad'
    d.rounded_rectangle(box((94,32,1826,925)),radius=52,fill=shell,outline=steel,width=5)
    for x in (132,1788):
        for y in (70,887):
            a,b=xy(x,y);d.ellipse((a-8,b-8,a+8,b+8),outline=steel,width=2)
            d.line((a-5,b-5,a+5,b+5),steel,2)
    x,y=xy(815,310)
    d.rounded_rectangle((x-316,y-316,x+316,y+316),radius=18,fill=PAPER,outline=RULE,width=3)
    p.image.paste(capture('first',1).resize((600,600),Image.Resampling.NEAREST),(x-300,y-300))
    for i,(name,role) in enumerate(zip(DIALS+['MASTER'],['Word','Cursor','Voice','Rate','Pitch','Formant','Air','Volume'],strict=True)):
        a,b=dial_center(i);x,y=xy(a,b-6)
        d.arc((x-79,y-79,x+79,y+79),135,405,fill=steel,width=3)
        for j in range(19):
            t=radians(135+j*15);u,v=cos(t),sin(t)
            d.line((x+u*70,y+v*70,x+u*79,y+v*79),steel,3)
        d.ellipse((x-61,y-61,x+61,y+61),fill=PAPER,outline=INK,width=4)
        d.line((x,y-69,x,y-37),MARK,7)
        label(x,y+5,name,37 if len(name)<=4 else 29,117)
        label(x,y+85,role,36,185,MARK)
    roles=['Filter','Add','New','Grid','Done','Mix','Back','Store','Add bar','Queue','Speak','Print','Erase','Next line']
    for i,(name,role) in enumerate(zip(BUTTONS,roles,strict=True)):
        a,b,c,e=box(button_rect(i));x=(a+c)//2;y=(b+e)//2
        d.rectangle((a,b,c,e),fill=PAPER,outline=INK,width=3)
        d.rectangle((a,b,c,y),INK)
        label(x,(b+y)//2+2,name,36,c-a-8,PAPER);label(x,(y+e)//2-2,role,32,c-a-8,MARK)
    for k in range(27):
        a,b,c,e=box(key_rect(k));x=(a+c)//2
        white=k in WHITE
        d.rounded_rectangle((a,b,c,e),radius=13,outline=INK if white else steel,fill=ROW if white else PAPER,width=4)
        label(x,b+44,chr(65+k) if k<26 else 'SPACE',45 if k<26 else 34,c-a-10)
        if white:
            d.rounded_rectangle((a+17,e-73,c-17,e-16),radius=8,fill=MARK)
            label(x,e-45,str(WHITE.index(k)+1),41,c-a-35,PAPER)
    p.text(LEFT,1722,'TEXT   /   A–Z, then space',47,630)
    p.text(820,1722,'STEPS   /   White keys 1–16',47,700)
    p.text(1560,1722,'A  B  C   /   Play pitched notes',47,760)
    legends=[('Turn the knobs  ·  Tap the octaves',[
        ('MASTER','Set output volume.'),('SELECT','Line, suggestion, drum lane or engine.'),
        ('PRESETS','Change track. In TEXT move the cursor.'),('ALGO','Voice, cut, synth sound or song section.'),
        ('K1','Speech rate. In the grid, pick a symbol.'),('K2','Pitch. In the grid, change rows.'),
        ('K3','Formant: change the vowel colour.'),('K4','Air: add breath to the voice.'),
        ('OCT−','Erase a letter. Hold to keep erasing.'),('OCT+','Next line, queue a row or toggle Drone.'),
        ('Hold OCT−','Turn a knob for its second function.'),('Hold OCT+','Turn SELECT to browse the control map.')]),
        ('Press a button  ·  Top row first',[
        ('FX','Filter, delay, plate. In SONG pause a lane.'),('SEL','Speak, accept, audition or mute.'),
        ('ENV','New line, variation or note envelope.'),('LFO','Grid in TEXT, loop in SONG, else Morph.'),
        ('EDIT','Write, finish, edit a part or route a mix.'),('GLO','Open or close the five-channel mixer.'),
        ('HOME','Back or cancel. Stopped VOICE: New Song.'),('SAVE','Store the project. Wait for confirmation.'),
        ('ARP','Phrases, add a bar or play an arpeggio.'),('SEQ','Song, beat, chop, steps or drum fill.'),
        ('PLAY','Preview in TEXT. Start or stop the song.'),('REC','Print a line, capture a mix or finish.')])]
    for x,(heading,rows) in zip((LEFT,COLUMN),legends):
        p.draw.rectangle((x,1770,x+1039,1774),RULE)
        p.draw.rectangle((x,1770,x+112,1784),MARK)
        p.text(x,1861,heading,59,1040)
        for i,(key,what) in enumerate(rows):
            y=1900+109*i
            if i==(8 if x==LEFT else 6):d.line((x,y-8,x+1040,y-8),steel,2)
            turn=x==LEFT and i<8
            d.rounded_rectangle((x,y+8,x+221,y+86),radius=39 if turn else 3,
                                fill=ROW if turn else PAPER,outline=MARK if turn else INK,width=3)
            label(x+111,y+46,key,42,208,MARK if turn else INK)
            p.text(x+247,y+61,what,42,793)
    return p.image


def controls(total=MANUAL):
    p=Sheet(2 if total==2 else 3,'Knob chart','Find the active screen in the left column.\nFor a row marked OCT−, hold that button\nwhile turning the knob. Release to return.',
            'On START: EDIT to write, then PLAY to hear it. SEL loads the example.',total)
    columns=[LEFT,665,1085,1505,1925,RIGHT]
    groups=[
        ('SOUND',[
            ('VOICE / TEXT','Rate','Pitch','Formant','Air'),('Characters','Character','Row','—','—'),
            ('DRUMS','Tempo','Style','Part','Kit'),('Synth steps','Tempo','Note','Synth part','Synth voice'),
            ('Clip steps','Tempo','Note','Warp','Space'),('DRONE','Position','Pitch','Width','Space'),
            ('SYNTH / CHIME','Tone','Decay / rise¹','Glide','Gain¹'),('Synth  ·  OCT−','Voice','Hit / pad / loop','Chord','Cycle'),
            ('CLIP','Trim in','Trim out','Loop mode','Gain'),('Clip  ·  OCT−','Fine in','Fine out','Fade','Autoplay'),
            ('GRAIN','Position','Size','Density','Spread'),('Grain  ·  OCT−','Scan','Wet mix','Gap','Quality'),
            ('STRETCH','8 / 16 / 32×','Quality','Semitones','Cents')]),
        ('SEQUENCE',[
            ('SONG','Line / pattern','Rows','Tempo','Repeats'),('EUCLID','Steps','Hits','Rotation','Chance'),
            ('Euclid  ·  OCT−','Tempo','A–C pitch','A–C scale','—'),('ORBIT','Rate','Direction','Transpose','Head on / off'),
            ('Orbit  ·  OCT−','Length','Tempo','Swing','Start'),('GATE','Tempo','—','—','—'),
            ('ENV','Attack','Duration','Release','Enable'),('ARP','Rate','Order','Gate','Hold')]),
        ('MIX + PLAY',[
            ('MIX','Level','Pan','Delay send','Plate send'),('REBAKE','Destination','Strip level','—','—'),
            ('FILTER','Type','Cutoff','Resonance','—'),('DELAY','Send','Time','Feedback','Tone'),
            ('Delay  ·  OCT−','Routing','Mode','Width','Return'),('PLATE','Send','Decay','Damping','Pre-delay'),
            ('Plate  ·  OCT−','Return','Tone','Modulation','Delay feed'),('MORPH','Point A','Point B','Time','Curve'),
            ('Morph  ·  OCT−','Point A','Point B','Position','Hold'),('SOURCES','Time','Bank','End mode','Fade'),
            ('Sources  ·  OCT−','Level','Pan','Plate send','Monitor'),('SESSION','Host tempo','Reply voice','Contour','—'),
            ('Join  ·  key','Character 1','Character 2','Character 3','Character 4')])]
    y=530
    for group,rows in groups:
        p.draw.rectangle((LEFT,y,RIGHT,y+55),MARK)
        for x,label in zip(columns,(group,'K1','K2','K3','K4')):
            p.text(x+15,y+42,label,43,color=PAPER)
        y+=56
        for j,row in enumerate(rows):
            if not j%2:p.draw.rectangle((LEFT,y,RIGHT,y+47),ROW)
            for col,value in enumerate(row):
                p.text(columns[col]+15,y+38,value,41,columns[col+1]-columns[col]-25,color=MARK if col==0 and 'OCT' in value else INK)
            y+=48
        y+=10
    p.text(LEFT,y+35,'¹ Tape: K2 wear. Ondes: K2 vibrato, K4 expression.  •  Warp: Clip / Grain / Stretch. Space: plate send.',40,2160)
    y+=72
    buttons=[
        [('VOICE','EDIT to type. SEL speaks a stored line.'),('TEXT','PLAY speaks. SEQ loops with drums.'),
         ('REC','Print line. On a fresh CLIP, SEQ chops.'),('A / B / C','SELECT engine. ALGO slice or voice.'),
         ('STEPS','K2 pitch. OCT− + white key erases.'),('DRUMS','SEL adds a beat to an empty grid.'),
         ('OCT− + ENV','Undo text, song or pattern edits.'),('OCT− + SEL','Freeze synth. In MIX clear solos.'),
         ('OCT+ + SEL','Solo in MIX. Enable a pattern.')],
        [('OCT+ + REC','Live voice / bake A–C / dry voice in Mix.'),('OCT− + REC','Record incoming USB audio.'),
         ('OCT+ + SAVE','Project tools. Review before Apply.'),('OCT+ + ARP','Browse local phrases and sounds.'),
         ('OCT+ + EDIT','Master scope. HOME returns.'),('OCT+ + FX','Cycle local, USB and TRS clocks.'),
         ('OCT+ + HOME','USB role. Confirm with SEL.'),('OCT− + GLO','Open Session. HOME hides the log.'),
         ('OCT− + SEQ','Euclid, Orbit, Gate. SONG: insert rest.')]]
    for x,group in zip((LEFT,COLUMN),buttons):
        p.draw.rectangle((x,y,x+1039,y+8),MARK)
        for j,(label,body) in enumerate(group):
            p.text(x,y+60+58*j,label,42,270,color=MARK);p.text(x+288,y+60+58*j,body,42,752)
    assert y+60+58*8<3030
    p.rule(3030)
    p.text(LEFT,3096,'RECALL',43,265);p.text(LEFT+288,3096,'On stopped VOICE, tap OCT− for saved chops. PLAY starts the full arrangement.',43,1872)
    p.text(LEFT,3170,'RECORD',43,265);p.text(LEFT+288,3170,'Check the destination. REC finishes early. HOME cancels. SAVE stores the project.',43,1872)
    return p.image


def shortcuts():
    p=Sheet(14,'Shortcuts','A plus between controls means hold the first\nwhile pressing the second. For a tap, press\nand release the button on its own.',
            'First session: page 4   /   Save and USB: page 13   /   Screen map: page 15')
    groups=[('Speech and editing',[
        ('VOICE','ENV','Open a free line. Use SELECT to revisit a line.'),
        ('TEXT','PRESETS','Move the cursor. Tap OCT− to delete; hold to repeat.'),
        ('TEXT','SELECT / SEL','Browse suggestions, then accept the highlighted word.'),
        ('TEXT','LFO','Open the grid. K2 row, K1 symbol, SEL insert, LFO back.'),
        ('TEXT','PLAY / SEQ','PLAY previews. SEQ starts a beat or queues the line.'),
        ('TEXT','ARP','Append this line as a new bar and open Song.'),
        ('VOICE / TEXT','REC','Print the line from the start. OCT+ + REC catches it live.'),
        ('PHRASES','OCT− + SEL','Clear the selected line. OCT− + ENV undoes an edit.')]),
        ('Clips and patterns',[
        ('CLIP','SEQ','Chop an empty pattern. On written notes, open Steps.'),
        ('CLIP','OCT− + EDIT','Toggle auto gain. Hold OCT− for fine trim with K1 / K2.'),
        ('SAMPLE','Tap OCT+','Hold a drone. SELECT changes texture. Tap again for dry.'),
        ('GRAIN','SEL','Start, then freeze or release. OCT− + SEL toggles Flow.'),
        ('SYNTH','OCT− + SEL','Freeze a playing sound. Repeat to release it.'),
        ('CLIP STEPS','EDIT','Start a new line. SEQ returns to the track instead.'),
        ('A / B / C','OCT+ + REC','Bake the sounding part into another take.'),
        ('PATTERN','OCT+ + SEL','Toggle activation. EDIT returns to the track.')]),
        ('Song and mix',[
        ('VOICE','ARP / SEQ','ARP opens Phrases. SEQ opens Song.'),
        ('SONG','ENV','Copy a variation before changing shared material.'),
        ('SONG','OCT− + K1','Delay this part by 0–15 sixteenths.'),
        ('SONG','OCT− + SEQ','Insert a silent bar. OCT− + FX pauses the whole row.'),
        ('SONG','Tap OCT+','Queue the selected row. LFO toggles looping.'),
        ('MIX','SEL','Mute. OCT+ + SEL solos. OCT− + SEL clears solos.'),
        ('MIX','OCT+ + REC','Toggle dry voice inclusion before REC captures the mix.'),
        ('MORPH','EDIT','Set A. OCT− + EDIT sets B. OCT− + SEL holds or resumes.')])]
    for i,(name,rows) in enumerate(groups):
        y=555+890*i
        p.rule(y,5);p.draw.rectangle((LEFT,y,LEFT+112,y+14),MARK)
        p.text(LEFT,y+96,name,67,1350)
        for j,(view,key,action) in enumerate(rows):
            a=y+136+j*90
            if not j%2:p.draw.rectangle((LEFT,a,RIGHT,a+89),ROW)
            p.text(LEFT+14,a+60,view,43,360,color=MUTED);p.text(560,a+60,key,45,375,color=MARK)
            p.text(955,a+60,action,45,1352)
    return p.image


def first_session():
    p=Sheet(4,'First session','DEAD AIR   /   Start at 120 BPM. Use A for\nHELLO? and B for CAN YOU HEAR ME. Leave C\nfree to record the mix.',
            'Long prints and drones need RAMBLE 1.3 or later. Back up before switching.')
    for i,(src,n,title) in enumerate([('first',2,'01    ADD A MARK'),('first',7,'02    HOUSE BEAT'),('first',6,'03    PITCH WORDS'),('first',10,'04    RESAMPLE TO C')]):
        p.still(i,capture(src,n),title)
    p.block(0,'Type from scratch',
            'Set K1 to 120 on Drums. HOME then EDIT.\nType HELLO. PLAY speaks it. LFO opens the\ngrid. K2 picks a row, K1 a mark. SEL inserts.\nPLAY previews. OCT− erases. Try a period,\ncomma, exclamation and question mark.\nKeep HELLO? Press LFO. Turn ALGO to Mara.')
    p.block(1,'Build the pulse',
            'REC prints to A. SEQ chops it. OCT− with ENV\nundoes the pattern. ALGO selects HELLO 2.\nSet K2 to −19. Tap 3, 7, 11 and 15. Press ENV,\nSEL, then EDIT. Turn PRESETS to Drums. Tap\nSEL at 0:34. Set K4 to Jack and K2 to House.\nHOME then ENV opens a new line.')
    p.block(2,'Sequence the words',
            'Type C A. Press SEL for CAN, YOU, HEAR and\nME. OCT− erases the space. Pick Rowan with\nALGO. REC prints to B. Press SEQ. Select HEAR\nwith ALGO. Tap 1. Set K2 to +7 and tap 4. Pick\nME, set K2 to −5 and tap 11. GLO opens Mix.\nK3 adds delay and K4 adds reverb.')
    p.block(3,'Record one bar',
            'In Mix, turn PRESETS to empty C. Press REC\non the downbeat. Check MIX + FX and TO C.\nAt 120 BPM, two seconds hold one bar. PLAY\nstops the pattern. SEL plays the new clip.\nHOME then OCT− restarts the beat. On A, tap\nOCT+ to hold a vowel. Tap again to release.')
    p.table('Follow the performance',[
        ('0:20   /   MARA','Before REC, set Rate 41, Pitch 45, Formant 64 and Air 54.'),
        ('0:52   /   ROWAN','Set Rate 51 and Formant 76. In MIX set level 69, delay 33 and plate 41.'),
        ('1:25   /   DRONE','Lower A with K4. Tap OCT+ over the beat. Tap again at 1:30.'),
        ('1:43   /   TEXT','HOME then ENV. Type NO SIGNAL FROM EARTH. Press PLAY.'),
        ('2:06   /   SOLO','Use Hush for WE ARE NOT ALONE. In MIX solo A with OCT+ and SEL.'),
        ('2:18   /   RETURN','In MIX hold OCT− and press SEL to clear solos. Play the cuts on B.')])
    return p.image


def connections():
    p=Sheet(13,'Save & USB','SAVE writes the working song. HOME cancels\na recording or review. Press both octaves\nto stop and discard an unfinished take.',
            'Back up before changing firmware. Long prints and drones need V15 support.')
    for i,(src,n,title) in enumerate([('first',4,'01    PRINT'),('first',10,'02    MIX + FX'),
                                      ('tour',696,'03    NEW SONG'),('first',6,'04    BEAT')]):
        p.still(i,capture(src,n),title)
    p.block(0,'01   Choose the input',
            'REC on VOICE prints the selected line from\nthe start. OCT+ with REC records live speech.\nOn DRUMS, REC takes the dry beat. In MIX,\nREC includes the effect returns. Check TO A,\nB or C. REC finishes early. HOME cancels.\nAt a replace prompt, REC replaces the take.')
    p.block(1,'02   Record from USB',
            'In USB device mode, send audio from the\ncomputer to the FM-1. Hold OCT− and press\nREC. Check the source and destination on\nscreen. Live takes last up to two seconds.\nWhole-line prints can run longer by trading\nsome high frequencies for recording time.')
    p.block(2,'03   Save and start over',
            'Press SAVE. If the screen asks for quiet, stop\nplayback and let the tails fade. Wait for\nPROJECT SAVED. To start over, stop on VOICE\nand press HOME. Press SEL to review. Turn\nSELECT to APPLY and press SEL. This clears\nunsaved edits. SAVE replaces the stored song.')
    p.block(3,'04   Recall a beat',
            'The saved song reopens silently. On stopped\nVOICE tap OCT− for the saved chops or PLAY\nfor the song with speech. To go back to the\nlast save, stop and leave Session. Hold OCT+\nand press SAVE. Choose Reload Save, review\nwith SEL and confirm APPLY. HOME cancels.')
    p.table('Clock, MIDI and backups',[
        ('OCT+  +  FX','Cycle local, USB and TRS clock. For external clock, start the source.'),
        ('OCT+  +  HOME','Request USB host or device mode. Release both, then SEL to confirm.'),
        ('USB HOST','Power the controller separately. Return to device mode for computer audio.'),
        ('MIDI INPUT','Channel 1: speech. Channels 2, 3 and 4: A, B and C. Channel 10: drums.'),
        ('BROWSER','Projects exports and restores .rmb files for the web player only.'),
        ('SAVE INTERRUPTED','Check the reopened song before saving. READ ONLY blocks new saves.')])
    return p.image


def screen_map():
    p=Sheet(15,'Screen map','From stopped Voice, HOME opens New Song.\nReview with SEL. Turn SELECT to Apply and\npress SEL. SAVE writes the project separately.',
            'OCT+ with ARP: local sources. OCT+ with SAVE: working project. HOME cancels.')
    shots=[('tour',1004,'PREVIEW','SEL speaks one line.'),('first',1,'SUGGESTIONS','SEL accepts a word.'),
           ('demo',176,'PHRASES','PLAY loops this line.'),('demo',1020,'SONG','OCT+ queues a row.'),
           ('first',4,'PRINT LINE','REC ends early.'),('first',5,'CLIP','ALGO picks a slice.'),
           ('relay',734,'GRAIN','SEL freezes the scan.'),('relay',860,'STRETCH','K3 tunes the pad.'),
           ('first',9,'DRONE','SELECT sets texture.'),('first',7,'DRUMS','SEQ cues a fill.'),
           ('showcase',443,'ORBIT','K4 enables a head.'),('band',429,'REBAKE','Print selected strips.'),
           ('relay',485,'SCOPE','OCT+ with EDIT.'),('tour',696,'PROJECT','CANCEL is the default.'),
           ('handoff',128,'HOST','REC previews sharing.'),('handoff',128,'GUEST','LFO queues an answer.')]
    for i,(src,n,title,tip) in enumerate(shots):
        x=LEFT+560*(i%4);y=550+675*(i//4);im=capture(src,n)
        if im.width==480:
            a=240*(i%2);im=im.crop((a,0,a+240,240))
        p.draw.rectangle((x-7,y-7,x+486,y+486),outline=RULE,width=3)
        p.image.paste(im.resize((480,480),Image.Resampling.NEAREST),(x,y))
        p.draw.rectangle((x,y+510,x+12,y+548),MARK)
        p.text(x+30,y+547,title,48,450);p.text(x,y+604,tip,44,505)
    return p.image


def page_content(image,pages):
    # Preserve the exact LCD pixels and printed typography. The invisible
    # text layer follows the measured bounds of each line for Find and Copy.
    def rect(bounds):
        x,y,u,v=bounds
        return x*595.28/SIZE[0],(SIZE[1]-v)*841.89/SIZE[1],u*595.28/SIZE[0],(SIZE[1]-y)*841.89/SIZE[1]
    paint=['q 595.28 0 0 841.89 0 0 cm /Sheet Do Q','BT 3 Tr /F1 1 Tf']
    for bounds,text in image.info['words']:
        a,b,c,d=rect(bounds)
        data=text.replace('−','-').encode('cp1252')
        w=(c-a)/(.6*len(data));h=(d-b)/.8
        paint.append(f'{w:.3f} 0 0 {h:.3f} {a:.2f} {b+.18*h:.2f} Tm <{data.hex()}> Tj')
    paint.append('ET')
    links=[]
    for bounds,target in image.info['links']:
        coords=' '.join(f'{v:.2f}' for v in rect(bounds))
        links.append(f'<< /Type /Annot /Subtype /Link /Rect [{coords}] /Border [0 0 0] /Dest [{pages[target-1]} 0 R /Fit] >>')
    return '\n'.join(paint).encode(),' '.join(links)


def write_pdf(sections,name='RAMBLE.pdf',preview=False):
    pages = [3 + 3 * i for i in range(len(sections))]
    outline=pages[-1]+3
    objects = [f'<< /Type /Catalog /Pages 2 0 R /Outlines {outline} 0 R >>'.encode()]
    kids = ' '.join(f'{i} 0 R' for i in pages)
    objects.append(f'<< /Type /Pages /Count {len(pages)} /Kids [{kids}] >>'.encode())
    for page,(i,(title,make)) in enumerate(zip(pages,sections),1):
        image=make(len(sections)) if make in (panel,controls) else make()
        paint,links=page_content(image,pages)
        if preview or make in (panel,controls,first_session,screen_map):
            small=image.resize((868,1228),Image.Resampling.LANCZOS)
            if preview:small.save(BUILD / f'guide-{page}.png')
            alias={panel:'Panel',controls:'Controls',first_session:'Quick-keys',screen_map:'Screen-map'}.get(make)
            if alias:small.save(BUILD/(alias+'.png'))
        pixels = zlib.compress(image.tobytes())
        objects.extend([
            (f'<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595.28 841.89] '
              f'/Annots [{links}] /Resources << /Font << /F1 << /Type /Font /Subtype /Type1 '
              f'/BaseFont /Courier /Encoding /WinAnsiEncoding >> >> '
              f'/XObject << /Sheet {i+2} 0 R >> >> /Contents {i+1} 0 R >>').encode(),
            f'<< /Length {len(paint)} >>\nstream\n'.encode() + paint + b'\nendstream',
            (f'<< /Type /XObject /Subtype /Image /Width {image.width} /Height {image.height} '
             f'/ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /FlateDecode '
             f'/Length {len(pixels)} >>\nstream\n').encode() + pixels + b'\nendstream',
        ])
    # Bookmark the sections so a reader can jump straight to a control.
    objects.append((f'<< /Type /Outlines /First {outline+1} 0 R /Last {outline+len(pages)} 0 R '
                    f'/Count {len(pages)} >>').encode())
    for j,(page,(title,_)) in enumerate(zip(pages,sections),1):
        prev=f'/Prev {outline+j-1} 0 R ' if j>1 else ''
        following=f'/Next {outline+j+1} 0 R ' if j<len(pages) else ''
        objects.append((f'<< /Title ({j:02}   {title}) /Parent {outline} 0 R {prev}{following}'
                        f'/Dest [{page} 0 R /Fit] >>').encode('ascii'))
    pdf = bytearray(b'%PDF-1.4\n%\xe2\xe3\xcf\xd3\n')
    offsets = []
    for i, obj in enumerate(objects, 1):
        offsets.append(len(pdf))
        pdf.extend(f'{i} 0 obj\n'.encode() + obj + b'\nendobj\n')
    start, count = len(pdf), len(objects) + 1
    pdf.extend(f'xref\n0 {count}\n0000000000 65535 f \n'.encode())
    for pos in offsets:
        pdf.extend(f'{pos:010} 00000 n \n'.encode())
    pdf.extend(f'trailer\n<< /Size {count} /Root 1 0 R >>\nstartxref\n{start}\n%%EOF\n'.encode())
    return (BUILD / name).write_bytes(pdf)


SECTIONS=[('Start here',start_here),('FM-1 panel',panel),('Knob chart',controls),
          ('First session - Dead Air',first_session),('Voice and punctuation',speaking),
          ('Sampling',sampling),('Drums and synths',instruments),('Mix and effects',mix_page),
          ('First song',song),('Motion and sequencing',motion),('Sources and projects',workflow),
          ('Session log',wireless),('Save, MIDI and USB',connections),('Shortcuts',shortcuts),
          ('Screen map',screen_map),('Recovery',fixes)]


def build(preview=False):
    gallery()
    assert len(SECTIONS)==MANUAL
    for name,pages in [('RAMBLE.pdf',SECTIONS),('RAMBLE-Cheat-Sheet.pdf',SECTIONS[1:3])]:
        size=write_pdf(pages,name,preview and len(pages)==MANUAL)
        print(f'build/{name}: {len(pages)} pages, A4, {size:,} bytes')


if __name__ == '__main__':
    build(preview=True)
