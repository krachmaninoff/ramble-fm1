# /// script
# requires-python = ">=3.12"
# dependencies = ["ziglang==0.15.2", "pillow==13.0.0"]
# ///
"""Film the shared LCD and stereo mix inside a gesture-driven FM-1 diagram."""
from pathlib import Path
import json,os,struct,subprocess,sys,tempfile
from PIL import Image
import package,typeface
from panel_movie import Diagram,SIZE,CUES

BUILD=Path('build')
FRAMES=206*30
EVENT=struct.Struct('<13i')
SHOTS=[18,83,261,405,601,1101,1225,1575,1718,1940,2013,2120,2337,2466,2592,2772,
       2873,3040,3234,3320,3501,3750,3986,4065,4160,4536,4784,5044,5182,5405,5651,5930]

def capture(folder):
    exe=folder/('screengrab.exe' if os.name=='nt' else 'screengrab')
    src=['src/'+name+'.c' for name in 'core speech sampler mixer pattern morph scope screen'.split()]
    subprocess.run([sys.executable,'-m','ziglang','cc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-ffp-contract=off','-Ibuild','-Isrc',*src,'tests/screengrab.c','-o',exe],check=True)
    with subprocess.Popen([exe],stdout=subprocess.PIPE) as run, (folder/'display.rgb').open('wb') as v, (folder/'master.raw').open('wb') as a, (folder/'events.bin').open('wb') as e:
        for i in range(FRAMES):
            raw=run.stdout.read(115200);pcm=run.stdout.read(5880);ev=run.stdout.read(EVENT.size)
            if len(ev)!=EVENT.size:raise ValueError(f'Incomplete native capture at frame {i}')
            v.write(raw);a.write(pcm);e.write(ev)
        if run.stdout.read(1) or run.wait():raise ValueError('Native capture failed')

def frames(folder):
    panel=Diagram()
    with (folder/'display.rgb').open('rb') as raw,(folder/'events.bin').open('rb') as events:
        for i in range(FRAMES):
            lcd=Image.frombytes('RGB',(240,240),raw.read(115200),'raw','BGR;16')
            yield panel.draw(i,lcd,EVENT.unpack(events.read(EVENT.size)))
    assert panel.cue==len(CUES)-1

def encode(folder,proof_only):
    movie=folder/'take.mp4';version=package.version();title=f'RAMBLE {version}'
    sheet=Image.new('RGB',(4*488,8*278),'#172636')
    # One constant gain for the whole performance: preserve the build,
    # near silence and the impact of bringing the rhythm section back.
    audio=['-f','s16le','-ar','44100','-ac','2','-i',folder/'master.raw']
    report=subprocess.run(['ffmpeg','-nostdin','-hide_banner','-nostats',*audio,'-af',
        'loudnorm=I=-16:LRA=12:TP=-1.5:print_format=json','-f','null','-'],capture_output=True,text=True,check=True).stderr
    measures=json.loads(report[report.rindex('{'):report.rindex('}')+1])
    gain=min(-16-float(measures['input_i']),-1.8-float(measures['input_tp']))
    print('Constant gain',round(gain,2),'dB',flush=True)
    cmd=['ffmpeg','-nostdin','-v','error','-f','rawvideo','-pix_fmt','rgb24','-video_size','1920x1080',
         '-framerate','30','-i','pipe:0',*audio,'-c:v','libx264','-preset','veryfast','-crf','15','-threads','6',
         '-pix_fmt','yuv420p','-af',f'volume={gain:.2f}dB,aresample=48000',
         '-ar','48000','-c:a','aac','-b:a','224k','-metadata',f'title={title}','-movflags','+faststart',movie]
    proc=None if proof_only else subprocess.Popen(cmd,stdin=subprocess.PIPE)
    try:
        for i,image in enumerate(frames(folder)):
            if i in SHOTS:
                j=SHOTS.index(i);sheet.paste(image.resize((480,270),Image.Resampling.LANCZOS),(4+j%4*488,4+j//4*278))
            if proc:proc.stdin.write(image.tobytes())
    finally:
        if proc:
            proc.stdin.close()
            if proc.wait():raise RuntimeError('Movie encoder failed')
    sheet.save(BUILD/'Screengrab-proof.png')
    if not proc:return
    v,a=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-of','json',movie]))['streams']
    assert (v['width'],v['height'])==SIZE and int(v['nb_frames'])==FRAMES and v['r_frame_rate']=='30/1'
    assert a['channels']==2 and abs(float(a['duration'])-FRAMES/30)<.03
    movie.replace(BUILD/f'RAMBLE-{version}.mp4')

if __name__=='__main__':
    BUILD.mkdir(exist_ok=True);typeface.build()
    with tempfile.TemporaryDirectory(dir=BUILD) as tmp:
        capture(Path(tmp));encode(Path(tmp),'--proof' in sys.argv)
