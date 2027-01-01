"""One frame source for the film, gallery and printed player reference."""
from pathlib import Path
from html import escape
import package
from PIL import Image, ImageDraw, ImageFont

BUILD=Path(__file__).resolve().parents[1]/'build'
VERSION=package.version()
LENGTH={'afterimage':960,'tour':1320,'relay':1020,'demo':1260,'arrangement':720,'showcase':1620,'solo':768,
         'linked':390,'handoff':600,'band':600,'ensemble':960,'lens':225,'first':12}

def frame(src,index):
    width=480 if src in ('linked','handoff') else 240
    stride=width*240*2
    path=BUILD/(src+'.rgb')
    if not 0<=index<LENGTH[src] or path.stat().st_size!=stride*LENGTH[src]:
        raise ValueError(f'Check {path.name} and frame {index}')
    with path.open('rb') as raw:
        raw.seek(index*stride)
        return Image.frombytes('RGB',(width,240),raw.read(stride),'raw','BGR;16')

SHOTS=[
    ('Signature','relay',69,'Press any key to skip the silent opening.'),
    ('Start','first',0,'To follow the lesson, type HELLO? on a blank line and press EDIT to finish.'),
    ('Voice','band',80,'SEL previews one line. PLAY starts the song. While typing, PLAY previews.'),
    ('Suggestions','relay',312,'Type at the cursor. Turn SELECT to browse. SEL accepts the highlighted word.'),
    ('Characters','relay',366,'K1 picks a character. K2 moves a row. SEL inserts. LFO returns to suggestions.'),
    ('Phrases','demo',176,'ARP on VOICE opens the eight phrase slots.'),
    ('Song','demo',1020,'OCT+ queues the selected row for the next bar.'),
    ('Drums','band',44,'SEQ plays a one-shot fill during playback.'),
    ('Steps','band',155,'K3 writes a part. White keys edit the notes.'),
    ('Print','first',4,'REC on Voice prints the selected line from the start.'),
    ('Record','relay',559,'OCT+ with REC on Voice catches live speech.'),
    ('Clip','first',5,'K1 and K2 set the edges. K3 sets loop mode.'),
    ('Chop','first',6,'ALGO chooses a word. K2 sets the pitch stored by the next white key.'),
    ('Drone','first',9,'Tap OCT+ on a clip. SELECT changes the sustained texture.'),
    ('Grain','relay',734,'SEL pins the read position. The grains keep playing.'),
    ('Stretch','relay',860,'K1 sets time. K3 and K4 tune independently.'),
    ('Synth','ensemble',275,'Turn ALGO to choose one of 32 voices.'),
    ('Hold','band',281,'OCT− + SEL freezes a sounding synth.'),
    ('Mix','band',350,'PRESETS selects the strip. SEL toggles mute.'),
    ('Rebake','band',429,'In MIX, EDIT selects sources. Here DRUMS and B feed A.'),
    ('Euclid','showcase',162,'K2 sets hit count. K3 rotates the pattern.'),
    ('Orbit','showcase',443,'Each of A, B and C reads the same note row at its own speed.'),
    ('Envelope','showcase',545,'Shape the attack, duration and release of sequenced notes.'),
    ('Arp','showcase',648,'Hold several keys. K2 chooses their order.'),
    ('Gate','showcase',790,'An empty row passes speech. Add steps to chop it.'),
    ('Filter','showcase',890,'FX opens the filter. K2 sweeps the cutoff.'),
    ('Comb','showcase',1045,'On DELAY hold OCT− and turn K2 to COMB.'),
    ('Plate','showcase',1145,'SEL freezes the reverb tank. Press again to release.'),
    ('Morph','showcase',1265,'Here the pan position sweeps between two endpoints.'),
    ('Scope','relay',485,'OCT+ + EDIT shows the stereo master.'),
    ('Resample','first',10,'In MIX select empty C, then press REC to capture the mix with its effect returns.'),
    ('Recall','showcase',1454,'The restored project waits for PLAY.'),
    ('Voice solo','tour',81,'MIX: select Voice with PRESETS, then OCT+ and SEL for solo.'),
    ('Sources','tour',362,'Browse a second line while auditioning the first.'),
    ('Project','tour',696,'Review working-copy changes. Cancel is selected by default.'),
    ('Join','tour',907,'Simulated entry: each knob sets one character in the highlighted group.'),
    ('Preview','tour',1004,'On VOICE, SEL speaks the selected line once without starting the drums.'),
    ('Draft','tour',1122,'While editing, PLAY previews the draft. Tap again to stop the voice.'),
    ('Live preview','tour',1252,'With the beat running, SEL takes over the voice without resetting the clock.'),
    ('Drum mute','tour',259,'In MIX, choose DRUMS with PRESETS and tap SEL to mute just the beat.'),
    ('Answer','handoff',128,'Simulation: the guest queues the host’s line in a new voice.'),
    ('Band fill','handoff',274,'Simulation: both players play their local fill on the cue bar.')]

def gallery():
    folder=BUILD/'screens';folder.mkdir(exist_ok=True)
    body=[]
    cells=sum(2 if s in ('linked','handoff') else 1 for _,s,_,_ in SHOTS)
    sheet=Image.new('RGB',(4*268,292*((cells+3)//4)),'#030912')
    draw=ImageDraw.Draw(sheet);font=ImageFont.truetype(str(BUILD/'IBMPlexMono-Medium.ttf'),14)
    cell=0
    for i,(name,src,n,caption) in enumerate(SHOTS):
        image=frame(src,n);slug=name.lower().replace(' ','-')+'.png'
        image.save(folder/slug)
        x,y=14+268*(cell%4),14+292*(cell//4)
        cell+=image.width//240
        sheet.paste(image,(x,y));draw.text((x,y+248),f'{i+1:02}   {name.upper()}',font=font,fill='#52efff')
        body.append(f'<figure class="{"pair" if image.width==480 else "single"}"><a href="{slug}"><img width="{image.width}" height="240" alt="{name}" src="{slug}"></a><figcaption><b>{i+1:02} / {name}</b>{escape(caption)}</figcaption></figure>')
    sheet.save(BUILD/'Screens.png')
    page='''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>RAMBLE • Screen guide</title><style>
body{background:#000;color:#b9d1e7;font:14px/1.6 monospace;margin:4vw auto;max-width:1120px;padding:0 12px}a,b{color:#52efff}h1{color:#eff7ff;letter-spacing:.08em}main{display:grid;grid-template-columns:repeat(4,1fr);gap:30px 16px}figure{margin:0;min-width:0}b{display:block;text-transform:uppercase;letter-spacing:.05em;margin:10px 0 4px}img{display:block;width:100%;height:auto;image-rendering:pixelated;outline:1px solid #163254}header{margin-bottom:36px}.pair{grid-column:span 2}@media(max-width:980px){main{grid-template-columns:1fr 1fr}}@media(max-width:580px){main{display:block}figure{margin-bottom:32px}.single img{max-width:360px}}
</style>'''
    page+=f'<header><h1>RAMBLE / {VERSION}</h1>Native 240 × 240 captures · <a href="../player/index.html">Play</a> · <a href="../RAMBLE.pdf">Guide</a> · <a href="../session/index.html">Rehearse</a></header><main>'
    (folder/'index.html').write_text(page+''.join(body)+'</main></html>',encoding='utf8')
    print(f'{len(body)} native views in {folder}')

if __name__=='__main__':gallery()
