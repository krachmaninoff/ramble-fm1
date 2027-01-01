# /// script
# requires-python = ">=3.12"
# dependencies = ["ziglang==0.15.2", "pillow==13.0.0", "playwright"]
# ///
from pathlib import Path
import os,subprocess,sys,wave,hashlib

out=Path('build');out.mkdir(exist_ok=True)
cc=[sys.executable,'-m','ziglang','cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-Ibuild','-Isrc']
def run(*cmd):subprocess.run(cmd,check=True)
def native(test,*sources):
    exe=out/(test+('.exe' if os.name=='nt' else ''))
    run(*cc,*sources,f'tests/{test}.c','-o',exe);run(exe)
def wav(src):
    data=(out/(src+'.pcm')).read_bytes()
    with wave.open(str(out/(src+'.wav')),'wb') as f:
        channels=2 if src in ('demo','arrangement','relay','band','showcase','solo','tour') else 1
        f.setparams((channels,2,44100,0,'NONE',''));f.writeframes(data)
    print(src,len(data)//(2*channels),hashlib.sha256(data).hexdigest())
native('speech','src/speech.c');wav('voice')
native('intonation','src/speech.c');wav('Punctuation')
native('signature','src/speech.c')
core=['src/core.c','src/speech.c','src/sampler.c','src/mixer.c','src/pattern.c','src/morph.c','src/scope.c']
native('scope','src/scope.c')
native('lanes',*core)
native('sources',*core)
native('preview',*core);wav('Rowan');wav('Mara');wav('Ellis')
native('beats',*core)
native('instruments',*core)
native('morph',*core)
if '--board' in sys.argv:
    native('network','-DPLAT_HOST','-DRAMBLE_LINK','-Ibuild/fm1-base/include',*core,'src/duet.c')
    native('musical','-DBOARD','-DPLAT_HOST','-DRAMBLE_LINK','-DFM1B_USB_HOST=1','-DFM1B_TRS=1','-DFM1B_MIDI_STAMP=1','-Iboard','-Ibuild/fm1-base/include',*core,'src/duet.c')
native('performance',*core);wav('loop')
native('sampler',*core)
native('journal',*core)
native('mixer',*core)
native('pattern',*core)
native('duet','src/duet.c')
native('arrange',*core)
native('words',*core)
native('slices',*core)
native('language','src/speech.c')
import package, typeface
from PIL import Image
from array import array
typeface.build();core+=['src/screen.c']
native('layout','-DCHECK_LAYOUT','-DRAMBLE_LINK',*core,'src/duet.c')
show=out/('screengrab.exe' if os.name=='nt' else 'screengrab')
run(*cc,*core,'tests/screengrab.c','-o',show);run(show,'--stills')
native('tour','-DRAMBLE_LINK',*core,'src/duet.c');wav('tour')
native('afterimage',*core)
native('lens',*core);wav('lens')
native('catalog',*core);wav('band')
native('showcase',*core);wav('showcase');wav('solo')
native('ensemble',*core);wav('ensemble')
with (out/'ensemble.rgb').open('rb') as raw:
    sheet=Image.new('RGB',(4*246,4*246),'#121915')
    for j in range(16):
        raw.seek((j*60+17)*115200);panel=Image.frombytes('RGB',(240,240),raw.read(115200),'raw','BGR;16')
        sheet.paste(panel,(j%4*246,j//4*246))
    sheet.save(out/'Ensemble.png')
with (out/'band.rgb').open('rb') as raw:
    sheet=Image.new('RGB',(4*246,3*246),'#121915')
    for j,k in enumerate((20,44,80,155,204,258,281,361,401,430,456,565)):
        raw.seek(k*115200);panel=Image.frombytes('RGB',(240,240),raw.read(115200),'raw','BGR;16')
        sheet.paste(panel,(j%4*246,j//4*246))
    sheet.save(out/'Band.png')
native('relay',*core);wav('relay')
with (out/'relay.rgb').open('rb') as raw:
    strip=Image.new('RGB',(4*246,4*246),'#121915')
    for name,frames in [('Startup',(4,17,28,47,61,72,84,91,109,121,136,145,157,182,210,222)),
                        ('Relay',[240+i for i in (16,30,72,126,180,249,329,381,420,469,492,528,543,596,634,687)])]:
        for j,k in enumerate(frames):
            raw.seek(k*115200);panel=Image.frombytes('RGB',(240,240),raw.read(115200),'raw','BGR;16')
            strip.paste(panel,(j%4*246,j//4*246))
        strip.save(out/(name+'.png'))
native('performance_view',*core);wav('arrangement')
Image.frombytes('RGB',(240,150),(out/'power.rgb').read_bytes(),'raw','BGR;16').save(out/'Power-states.png')
with (out/'arrangement.rgb').open('rb') as raw:
    sheet=Image.new('RGB',(4*246,4*246),'#181818')
    for j,k in enumerate((8,16,24,31,57,70,83,98,161,205,284,337,403,456,525,600)):
        raw.seek(k*115200);panel=Image.frombytes('RGB',(240,240),raw.read(115200),'raw','BGR;16')
        sheet.paste(panel,(j%4*246,j//4*246))
    sheet.save(out/'arrangement.png')
native('demo',*core);wav('demo')
with (out/'demo.rgb').open('rb') as raw:
    def frame(i):
        raw.seek(i*115200);data=raw.read(115200)
        return Image.frombytes('RGB',(240,240),data,'raw','BGR;16')
    atlas=Image.new('RGB',(4*246,4*246),'#303738')
    for j,i in enumerate((12,29,59,87,110,164,207,289,345,418,508,562,645,753,1020,1179)):
        atlas.paste(frame(i),(j%4*246,j//4*246))
    atlas.save(out/'atlas.png')
    parts=Image.new('RGB',(720,480));
    for j,i in enumerate((584,645,710,753,805,846)):parts.paste(frame(i),(240*(j%3),240*(j//3)))
    parts.save(out/'parts.png')
    ver=package.version()
# The Hub cover is a curated native VOICE capture, independent of demo edits.
from preflight import validate
import json
card=Path('docs/card.png')
validate(json.loads(Path('fmhub.json').read_bytes()),card)
(out/'card.png').write_bytes(card.read_bytes())
pcm=array('h',(out/'compare.pcm').read_bytes());matched=array('h')
for j in range(4):
    a=pcm[j*97280:(j+1)*97280];rms=(sum(x*x for x in a)/len(a))**.5
    gain=1400/rms;assert max(map(abs,a))*gain<32767
    matched.extend(round(x*gain) for x in a)
(out/'voices.pcm').write_bytes(matched.tobytes());wav('voices')
import players
players.build(cc,core,ver)
run('node','tests/views.mjs')
views=Image.new('RGB',(4*246,3*246),'#202020')
with (out/'views.rgb').open('rb') as raw:
    for j in range(12):
        views.paste(Image.frombytes('RGB',(240,240),raw.read(115200),'raw','BGR;16'),(j%4*246,j//4*246))
views.save(out/'views.png')
if '--browser' in sys.argv:
    run(sys.executable,'tests/browser.py')
    run(sys.executable,'tests/panel.py')
if '--linked' in sys.argv:
    players.build(cc,core,ver,linked=True)
    run('node','tests/linked.mjs')
    run('node','tests/handoff.mjs')
    with wave.open(str(out/'handoff.wav'),'wb') as f:
        f.setparams((2,2,44100,0,'NONE',''));f.writeframes((out/'handoff.pcm').read_bytes())
    if '--browser' in sys.argv:run(sys.executable,'tests/rehearsal.py')
    with wave.open(str(out/'linked.wav'),'wb') as f:
        f.setparams((2,2,44100,0,'NONE',''));f.writeframes((out/'linked.pcm').read_bytes())
    with (out/'linked.rgb').open('rb') as raw:
        raw.seek(180*230400);Image.frombytes('RGB',(480,240),raw.read(230400),'raw','BGR;16').save(out/'linked.png')
    import guide
    guide.build()
