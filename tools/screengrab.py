# /// script
# requires-python = ">=3.12"
# dependencies = ["ziglang==0.15.2", "pillow==13.0.0"]
# ///
"""Capture the native 240-square instrument and its own stereo output, without overlays."""
from pathlib import Path
import json,os,subprocess,sys,tempfile
from PIL import Image
import package,typeface

BUILD=Path('build')
FRAMES=2700
SHOTS=[4,31,64,92,140,158,224,320,359,446,475,498,588,676,821,952,
       1101,1127,1188,1262,1328,1417,1516,1596,1728,1945,1998,2048,2230,2440,2511,2612]

def capture(folder):
    exe=folder/('screengrab.exe' if os.name=='nt' else 'screengrab')
    src=['src/'+name+'.c' for name in 'core speech sampler mixer pattern morph scope screen'.split()]
    subprocess.run([sys.executable,'-m','ziglang','cc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-ffp-contract=off','-Ibuild','-Isrc',*src,'tests/screengrab.c','-o',exe],check=True)
    proof=Image.new('RGB',(4*246,8*246),'#14283c')
    with subprocess.Popen([exe],stdout=subprocess.PIPE) as run, (folder/'display.rgb').open('wb') as v, (folder/'master.raw').open('wb') as a:
        for i in range(FRAMES):
            raw=run.stdout.read(115200);pcm=run.stdout.read(5880)
            if len(raw)!=115200 or len(pcm)!=5880:raise ValueError(f'Incomplete native capture at frame {i}')
            v.write(raw);a.write(pcm)
            if i in SHOTS:
                j=SHOTS.index(i)
                proof.paste(Image.frombytes('RGB',(240,240),raw,'raw','BGR;16'),(3+j%4*246,3+j//4*246))
        if run.stdout.read(1) or run.wait():raise ValueError('Native capture failed')
    proof.save(BUILD/'Screengrab-proof.png')

def encode(folder):
    movie=folder/'take.mp4'
    version=package.version()
    title=f'RAMBLE {version}'
    subprocess.run(['ffmpeg','-nostdin','-v','error','-f','rawvideo','-pix_fmt','rgb565le','-video_size','240x240',
        '-framerate','30','-i',folder/'display.rgb','-f','s16le','-ar','44100','-ac','2','-i',folder/'master.raw',
        '-vf','scale=960:960:flags=neighbor,setsar=1','-c:v','libx264','-preset','medium','-crf','13',
        '-pix_fmt','yuv420p','-af',f'loudnorm=I=-16:LRA=11:TP=-1.5,aresample=48000,atrim=end_sample={FRAMES*1600}',
        '-ar','48000','-c:a','aac','-b:a','224k','-metadata',f'title={title}','-movflags','+faststart',movie],check=True)
    v,a=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-of','json',movie]))['streams']
    assert v['width']==v['height']==960 and int(v['nb_frames'])==FRAMES and v['r_frame_rate']=='30/1'
    assert a['channels']==2 and abs(float(a['duration'])-FRAMES/30)<.03
    movie.replace(BUILD/f'RAMBLE-{version}.mp4')

if __name__=='__main__':
    BUILD.mkdir(exist_ok=True);typeface.build()
    with tempfile.TemporaryDirectory(dir=BUILD) as tmp:
        capture(Path(tmp))
        if '--proof' not in sys.argv:encode(Path(tmp))
