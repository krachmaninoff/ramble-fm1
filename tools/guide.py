"""Print reference from the native demo and two-player simulation captures."""

from functools import lru_cache
from pathlib import Path
import zlib

from PIL import Image, ImageDraw, ImageFont
from screens import VERSION, frame as capture, gallery


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build'
PAPER, INK, MARK = '#f6faff', '#000000', '#70ddff'
SIZE = (2480, 3508)  # A4 at 300 dpi
LEFT, RIGHT, COLUMN = 160, 2320, 1280


@lru_cache(None)
def face(size):
    return ImageFont.truetype(str(BUILD / 'BarlowSemiCondensed-Medium.ttf'), size)


def frame(index, linked=False):
    return capture('linked' if linked else 'demo',index)


class Sheet:
    def __init__(self, number, title, lead, footer, total=6):
        self.image = Image.new('RGB', SIZE, PAPER)
        self.draw = ImageDraw.Draw(self.image)
        with Image.open(BUILD/'signature.png') as logo:
            alpha=logo.getchannel('A').resize((428,80),Image.Resampling.LANCZOS)
            self.image.paste(INK,(LEFT,117,LEFT+428,197),alpha)
        self.text(720, 189, 'M-VAVE FM-1', 46)
        self.text(COLUMN, 189, 'PLAYER REFERENCE', 46)
        self.draw.rectangle((2110, 112, RIGHT, 215), MARK)
        self.text(2215, 184, f'{number:02} / {total:02}', 56, 205, anchor='ms')
        self.rule(249, 7)
        self.text(LEFT - 6, 468, title, 203, 1080)
        self.lines(COLUMN, 352, lead, 50, 64, 3)
        self.rule(3250, 5)
        self.text(LEFT, 3334, f'RAMBLE   {VERSION}', 43, 500)
        self.text(RIGHT, 3334, footer, 43, 1580, anchor='rs')

    def text(self, x, y, string, size, width=480, anchor='ls'):
        font = face(size)
        if font.getlength(string) > width:
            raise ValueError(f'Layout overflow ({width}px): {string}')
        self.draw.text((x, y), string, font=font, anchor=anchor, fill=INK)

    def lines(self, x, y, copy, size=51, leading=64, limit=6):
        rows = copy.splitlines()
        if len(rows) > limit:
            raise ValueError(f'Too many lines: {copy}')
        for i, line in enumerate(rows):
            self.text(x, y + leading * i, line, size, 1040)

    def rule(self, y, thickness=3):
        self.draw.rectangle((LEFT, y, RIGHT, y + thickness - 1), INK)

    def still(self, column, image, caption):
        x = LEFT + 560 * column
        self.image.paste(image.resize((480, 480), Image.Resampling.NEAREST), (x, 575))
        self.text(x, 1127, caption, 45)

    def strip(self, *shots):
        for i, (index, label) in enumerate(shots):
            self.still(i, frame(index), label)

    def block(self, i, title, copy):
        x = LEFT if i % 2 == 0 else COLUMN
        y = 1210 + 566 * (i // 2)
        self.draw.rectangle((x, y, x + 1039, y + 3), INK)
        self.draw.rectangle((x, y, x + 112, y + 13), MARK)
        self.text(x, y + 103, title, 76, 1040)
        self.lines(x, y + 184, copy)

    def table(self, title, rows):
        self.rule(2352, 7)
        self.text(LEFT, 2454, title, 69, 2160)
        for i, (label, action) in enumerate(rows):
            y = 2506 + i * 115
            self.rule(y, 2)
            self.text(LEFT, y + 74, label, 47, 520)
            self.text(720, y + 74, action, 49, 1600)


def song():
    p = Sheet(1, 'First song',
              'Start with the two-bar example. Change the\n'
              'reply, give the drums a bar to themselves,\n'
              'then bring the reply back to close the loop.',
              'From Deadpan turn ALGO left for Ellis, Mara or Rowan. Press SEL to listen.')
    p.still(0,capture('first',0),'01    BLANK OR EXAMPLE')
    p.still(1,frame(110),'02    CHARACTERS')
    p.still(2,frame(176),'03    PHRASES')
    p.still(3,frame(1020),'04    SONG')
    p.block(0, '01   Start with speech',
            'Start blank with EDIT or load the example\n'
            'with SEL. Then SEL speaks and PLAY starts.\n'
            'Turn SELECT to focus 02. Turn ALGO to try\n'
            'another voice. K1–K4 adjust speed, pitch,\n'
            'tone and air for that line. In the text editor,\n'
            'PLAY previews the current line once.')
    p.block(1, '02   Edit the reply',
            'Press EDIT. Type at the cursor. The last key\n'
            'adds a space. PRESETS moves the cursor. Hold\n'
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
    p = Sheet(2, 'Sampling',
              'Type HELLO on an empty line. Record it on A,\n'
              'freeze the vowel and stretch the same take.\n'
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
            'size, density and width. While A sounds, hold\n'
            'OCT+ and press REC to bake A into a free\n'
            'track. Check for B. REC finishes the take.')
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
    p = Sheet(4, 'Band', 'Load a drum part, give a chord a pulse, then\nfreeze a moment and print it as a new take.\nUse SONG to vary one bar at a time.',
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
    p=Sheet(5,'Motion','Start with a synth on A. Keep the song running\nwhile you try these patterns. BROWSE lets you\nlook; ACTIVE means the pattern is in use.',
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
    p = Sheet(3, 'Session log',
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
    p=Sheet(6,'Sources','Find a sound while the song runs. Record it\nwithout changing the original. Make edits\nin a working copy before saving.',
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
            'Ask the host to hold OCT+ to show the key.\nCheck the name. K1 through K4 each set one\ncharacter in the highlighted group. SEL\nadvances. SELECT returns to a group.\nOn the last group SEL connects. Confirm\nthe matching digits as shown on page 3.')
    p.table('Working project',[
        ('CLEAR TAKE','Removes audio and slice references. Keeps settings and pitches.'),
        ('CLEAR STEPS','Clears the selected pattern, one drum row or the voice gate.'),
        ('CLEAR ORBIT','Clears the shared note row for all three heads.'),
        ('RESET TRACK','Resets A, B or C including all four patterns and the mixer strip.'),
        ('NEW SONG','Starts an empty song. Load Example restores the two-line demo.'),
        ('PLAYER','Use Sounds on Voice and Edit working project under Projects.')])
    return p.image


def controls():
    p=Sheet(1,'Controls','START BLANK   /   EDIT to write. PLAY speaks.\nREC prints the line. On the new clip, press\nSEQ for a beat or tap OCT+ for a drone.',
            'Hold OCT+ for the map. Hold OCT− for detail. Both octaves together: panic.',total=3)
    columns=[LEFT,665,1085,1505,1925,RIGHT]
    groups=[
        ('SOUND',[
            ('VOICE','Rate','Pitch','Formant','Air'),('Characters','Character','Row','—','—'),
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
        p.draw.rectangle((LEFT,y,RIGHT,y+55),INK)
        for x,label in zip(columns,(group,'K1','K2','K3','K4')):
            p.draw.text((x+15,y+42),label,font=face(43),anchor='ls',fill=MARK)
        y+=56
        for j,row in enumerate(rows):
            if not j%2:p.draw.rectangle((LEFT,y,RIGHT,y+47),'#e4f0f7')
            for col,value in enumerate(row):
                p.text(columns[col]+15,y+38,value,41,columns[col+1]-columns[col]-25)
            y+=48
        y+=10
    p.text(LEFT,y+35,'¹ Tape: K2 wear. Ondes: K2 vibrato, K4 expression.  •  Warp: Clip / Grain / Stretch. Space: plate send.',40,2160)
    y+=72
    buttons=[
        [('MASTER','Output volume'),('PRESETS','Track / cursor while typing'),('ALGORITHM','Voice, slice or section'),
         ('SELECT','Browse, choose lane or engine'),('SEL','Speak on Voice; confirm or mute'),('PLAY','Song; preview when editing text'),
         ('REC','Print line / finish / resample Mix'),('HOME','Back / cancel / new on Voice'),('SAVE','Write project; OCT+ opens tools')],
        [('EDIT','Type, switch engine or route Mix'),('GLO','Mix; OCT− opens Session'),('FX','Filter, delay, plate; pause in Song'),
         ('SEQ','Beat / chop / song / fill / steps'),('ARP','Phrases / add bar / arpeggio'),('ENV','New line / copy / envelope'),
         ('LFO','Morph, character grid or song loop'),('OCT− / OCT+','Detail or erase / drone or queue'),('KEYS','Type, play notes or toggle steps')]]
    for x,group in zip((LEFT,COLUMN),buttons):
        p.draw.rectangle((x,y,x+1039,y+8),MARK)
        for j,(label,body) in enumerate(group):
            p.text(x,y+60+58*j,label,42,270);p.text(x+288,y+60+58*j,body,42,752)
    assert y+60+58*8<3030
    p.rule(3030)
    p.text(LEFT,3096,'OCT−   +',43,265);p.text(LEFT+288,3096,'SEQ   Euclid / Orbit / Gate      •      REC   USB input      •      GLO   Session      •      ENV   Undo',43,1872)
    p.text(LEFT,3170,'OCT+   +',43,265);p.text(LEFT+288,3170,'ARP   Sources      •      EDIT   Scope      •      FX   Clock      •      HOME   USB role      •      REC   Bake',43,1872)
    return p.image


def cheat():
    p=Sheet(2,'First beat','LAST SIGNAL   /   Follow the video from an\nempty project. Turn a single word into a\ndrone, then build a beat around it.',
            'Long prints and drones need RAMBLE 1.3 or later. Back up before switching.',total=3)
    for i,(src,n,title) in enumerate([('first',3,'01    HEAR THE LINE'),('first',9,'02    HOLD A WORD'),('first',6,'03    CHOP ON B'),('first',7,'04    ADD DRUMS')]):
        p.still(i,capture(src,n),title)
    p.block(0,'Write and speak',
            'Press EDIT. Type C A and turn SELECT to CAN.\nSEL accepts it. Add YOU, HEAR and ME. Erase\nthe final space with OCT−. LFO opens the grid.\nK1 and K2 choose ?. SEL inserts. LFO returns.\nPLAY speaks. Turn ALGO left twice for Mara.\nEDIT finishes. ARP opens the phrase bank.')
    p.block(1,'Hold the last word',
            'SELECT a blank slot. SEL opens it. Write WE\nTAUGHT THE DARK TO SING. Press REC to print\nthe line to A. Turn ALGO to SING. Play the cut\non the keys. Tap OCT+ to hold a drone. Turn\nSELECT for Aura, Hollow or Static. K2 changes\npitch and K4 adds space. HOME leaves it on.')
    p.block(2,'Chop the reply',
            'Press ENV. Type GIVE IT A HEARTBEAT! Turn\nALGO to Ellis. Press REC to print to B. Press\nSEQ for six hits. Turn ALGO to a syllable and\nK2 for pitch. Tap white keys to place it. Hold\nOCT− and tap to erase. K3 moves from Clip\nto Grain and Stretch. K4 adds space.')
    p.block(3,'Bring in the drums',
            'Set K1 to 120 BPM. Turn PRESETS to DRUMS.\nStart with kick steps 1, 7 and 11. Turn SELECT\nto snare and tap 5 and 13. Select hats and tap\n3, 7, 11 and 15. SEQ calls a fill. On C, turn\nSELECT past Stretch to the synth bank. Pick\nReese with ALGO and play the bass live.')
    p.table('On stage',[
        ('SONG','K1 part, K2 rows, K3 tempo, K4 repeats. ENV copies. OCT+ queues a row.'),
        ('OCT− + SEQ','Cycle EUCLID, ORBIT and GATE outside SONG. OCT+ with SEL enables.'),
        ('GLO   /   MIX','K1 level, K2 pan, K3 delay, K4 plate. SEL mutes. OCT+ with SEL solos.'),
        ('REC   /   IN MIX','Full mix with returns. For a group, EDIT then SEL adds strips; K1 picks target.'),
        ('FX','Cycle filter, delay and plate. SEL freezes the plate. Press again to thaw.'),
        ('OCT− + GLO','SESSION. REC previews a share. LFO answers once. ENV calls a group fill.')])
    return p.image


def screen_map():
    p=Sheet(3,'Screen map','From stopped Voice, HOME opens New Song.\nReview with SEL. Turn SELECT to Apply and\npress SEL. SAVE writes the project separately.',
            'OCT+ with ARP: local sources. OCT+ with SAVE: working project. HOME cancels.',total=3)
    shots=[('tour',1004,'PREVIEW','SEL speaks one line.'),('relay',312,'SUGGESTIONS','SEL accepts a word.'),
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
        p.image.paste(im.resize((480,480),Image.Resampling.NEAREST),(x,y))
        p.draw.rectangle((x,y+510,x+12,y+548),MARK)
        p.text(x+30,y+547,title,48,450);p.text(x,y+604,tip,44,505)
    return p.image


def write_pdf(images,name='RAMBLE.pdf'):
    # Use lossless RGB streams instead of Pillow's default JPEG for RGB PDFs.
    # Each page has one image, no external resources or machine metadata.
    objects = [b'<< /Type /Catalog /Pages 2 0 R >>']
    pages = [3 + 3 * i for i in range(len(images))]
    kids = ' '.join(f'{i} 0 R' for i in pages)
    objects.append(f'<< /Type /Pages /Count {len(pages)} /Kids [{kids}] >>'.encode())
    paint = b'q 595.28 0 0 841.89 0 0 cm /Sheet Do Q'
    for i, image in zip(pages, images):
        pixels = zlib.compress(image.tobytes())
        objects.extend([
            (f'<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595.28 841.89] '
             f'/Resources << /XObject << /Sheet {i+2} 0 R >> >> /Contents {i+1} 0 R >>').encode(),
            f'<< /Length {len(paint)} >>\nstream\n'.encode() + paint + b'\nendstream',
            (f'<< /Type /XObject /Subtype /Image /Width {image.width} /Height {image.height} '
             f'/ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /FlateDecode '
             f'/Length {len(pixels)} >>\nstream\n').encode() + pixels + b'\nendstream',
        ])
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


def build(preview=False):
    gallery()
    pages = [song(), sampling(), wireless(), instruments(), motion(), workflow()]
    size = write_pdf(pages)
    quick=[controls(),cheat(),screen_map()]
    write_pdf(quick,'RAMBLE-Cheat-Sheet.pdf')
    for image,name in zip(quick,('Controls','Quick-keys','Screen-map')):
        image.resize((868,1228),Image.Resampling.LANCZOS).save(BUILD/(name+'.png'))
    if preview:
        for i, page in enumerate(pages, 1):
            page.resize((868, 1228), Image.Resampling.LANCZOS).save(BUILD / f'guide-{i}.png')
    print(f'build/RAMBLE.pdf: {len(pages)} pages, A4, {size:,} bytes')


if __name__ == '__main__':
    build(preview=True)
