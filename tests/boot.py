# /// script
# requires-python = ">=3.12"
# dependencies = ["pillow==13.0.0", "websockets>=15,<17"]
# ///
"""Local packaged-byte tests in Joakim Eriksson's virtual FM-1 only."""
import base64, hashlib, io, json, os, socket, subprocess, sys, tempfile, time, urllib.request, zipfile
from pathlib import Path
from PIL import Image
from websockets.sync.client import connect

image=Path(sys.argv[1]).resolve();digest=hashlib.sha256(image.read_bytes()).hexdigest()
root=Path('build/boot').resolve();root.mkdir(exist_ok=True)
out=root/digest[:12];out.mkdir(exist_ok=True)
archive=root/'emu.zip'
if not archive.exists():
    url='https://github.com/joakimeriksson/fm1-emu/releases/download/v0.6.1/fm1-emu-0.6.1-windows-x86_64.zip'
    with urllib.request.urlopen(url,timeout=45) as r:data=r.read(3000000)
else:data=archive.read_bytes()
if hashlib.sha256(data).hexdigest()!='14ca098ffc15d402d654a380d520bc8560607b62c71a336d8e29a52fe9aff7df':raise ValueError('Emulator mismatch')
if not archive.exists():archive.write_bytes(data)
with zipfile.ZipFile(io.BytesIO(data)) as z:
    member,=(p for p in z.namelist() if Path(p).name=='fm1-live.exe')
    exe=root/member
    # Windows can still hold the executable after a preceding UI run.
    # Reuse only a byte-identical extraction of the pinned emulator.
    if not exe.exists():z.extract(member,root)
    if exe.is_symlink() or exe.resolve()!=exe or exe.read_bytes()!=z.read(member):
        raise ValueError('Unexpected emulator executable')

def bench(chip):
    stats=out/(chip+'.json');pcm=out/(chip+'.raw')
    keys='1450:SEL,1550:SEL^,1700:PLAY,1800:PLAY^,1900:REC,2000:REC^,2700:REC,2800:REC^,2950:EDIT,3050:EDIT^,3250:SEL,3350:SEL^'
    env=dict(os.environ,FM1_STRICT='1',FM1_BENCH_KEYS=keys,FM1_BENCH_JSON=str(stats),FM1_BENCH_WAV=str(pcm))
    subprocess.run([exe,'--fwsc',image,'--flash-chip',chip,'--bench','4000'],env=env,cwd=out,check=True,timeout=140)
    r=json.loads(stats.read_bytes());a=pcm.read_bytes()
    print(chip,r['audioFrames'],r['starvedHalves'],len(a),any(a[4*88200:]),flush=True)
    assert 4000<=r['emulatedMs']<=4006 and r['audioFrames']>=175000 and not r['starvedHalves']
    assert len(a)==4*r['audioFrames'] and not any(a[:44100*4]) and any(a[4*88200:])

def boot(chip,flash,reopen):
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    proc=subprocess.Popen([exe,'--fwsc',image,'--headless','--remote',str(port),'--flash-chip',chip,'--flash',flash],cwd=out)
    try:
        for i in range(120):
            try:ws=connect(f'ws://127.0.0.1:{port}',open_timeout=2,close_timeout=1,proxy=None);break
            except OSError:time.sleep(.05)
        else:raise TimeoutError('No virtual FM-1')
        with ws:
            def call(method,**params):
                ws.send(json.dumps(dict(jsonrpc='2.0',id=1,method='FM1.'+method,params=params)))
                return json.loads(ws.recv(timeout=8))['result']
            def wait(n):
                end=call('getInfo')['uptime_ms']+n;start=time.monotonic()
                while call('getInfo')['uptime_ms']<end:
                    if time.monotonic()-start>35:raise TimeoutError('no progress')
                    time.sleep(.04)
            def press(i):call('pressButton',id=i,ms=90);wait(210)
            def lcd():
                s=call('getLcd');return Image.frombytes('RGBA',(240,240),base64.b64decode(s['data']))
            def shot(name):
                im=lcd()
                im.save(out/(chip+'-'+name+'.png'));assert len(im.getcolors(65536))>5
                if name in ('grain','frozen','stretch','stretch-moving'):
                    # Saturated cyan running status; inactive type is neutral.
                    status=im.crop((158,5,234,21))
                    assert sum(b>190 and g>174 and b>r*1.5 and b>=g for r,g,b,_ in status.get_flattened_data())>10, name+' stopped'
                    # The moving raster preserves channel coverage.
                    # Compare the actual character shapes, not their brightness.
                    def ink(region):return region.convert('RGB').point(([0]+[255]*255)*3).tobytes()
                    return ink(status),ink(im.crop((151,150,234,165)))
                def stationary(bounds):
                    # The beam only adds light. Each row returns to its
                    # native RGB during the sweep; sample in emulated time.
                    frames=[im.crop(bounds).tobytes()];start=call('getInfo')['uptime_ms']
                    for j in range(1,7):
                        wait(max(0,start+j*2560//7-call('getInfo')['uptime_ms']))
                        frames.append(lcd().crop(bounds).tobytes())
                    return bytes(map(min,zip(*frames)))
                if name in ('saved-wave','restored-clip'):
                    wave=im.crop((10,70,230,149))
                    assert sum(1 for r,g,b,_ in wave.get_flattened_data() if g>120 and g>r*1.25)>180,'no waveform'
                    return stationary((10,70,230,149))
                if name in ('edited','reopened','home'):return stationary((8,62,233,86))
                return im.crop((8,62,233,86)).tobytes()
            wait(7800);assert call('getAudioMetrics')['peak']==0
            if reopen==2:
                call('turnEncoder',encoder=6,clicks=2);wait(410);changed=shot('restored-clip');press(3);wait(60)
                assert call('getAudioMetrics')['peak']>0,'no saved take'
            elif not reopen:
                empty=shot('blank');press(3);initial=shot('home');assert empty!=initial
                press(10);bank=shot('phrases');press(11);song=shot('song');press(8)
                assert initial!=bank and bank!=song
                press(6);press(5);shot('picker');press(5);press(14);press(6);wait(140);changed=shot('edited')
                assert initial!=changed;press(9);wait(300);shot('save')
            else:
                changed=shot('reopened');press(12);wait(240);shot('play')
                peak=call('getAudioMetrics')['peak'];assert 0<peak<32768,peak
                press(13);wait(320);shot('capture');press(13);wait(230);shot('clip')
                press(12)  # isolate the take from transport, speech and drums
                press(6);press(3);playing,_=shot('grain')
                press(3);frozen,_=shot('frozen');assert frozen!=playing
                press(6)  # live GRAIN -> STRETCH; another SEL would stop it
                status,before=shot('stretch');wait(180);moving,after=shot('stretch-moving')
                assert status==moving==playing and before!=after,'stretch output clock did not advance'
                press(3);press(6);press(6);press(6);press(9);wait(380);shot('save-audio')
                changed=(changed,shot('saved-wave'))
            call('quit')
        assert proc.wait(timeout=6)==0
        return changed
    finally:
        if proc.poll() is None:proc.terminate();proc.wait(timeout=5)
print(digest,flush=True)
if '--load' in sys.argv:
    from array import array
    missed=[]
    with tempfile.TemporaryDirectory(dir=out) as d:
        flash=Path(d)/'simulation.bin'
        subprocess.run([exe,'--fwsc',image,'--bench','300','--flash',flash],cwd=out,check=True,timeout=60)
        baseline=flash.read_bytes();assert len(baseline)==1048576
        modes=('mixed','clouds','long','chords')+ (('rowan','mara','ellis','drones') if '--voices' in sys.argv else ())
        for mode in modes:
            bank=Path('build',mode+'.nor').read_bytes();assert len(bank)==33*4096
            flash.write_bytes(baseline[:0x97000]+bank+baseline[0xb8000:])
            stats=out/(mode+'.json');pcm=out/(mode+'.raw')
            env=dict(os.environ,FM1_STRICT='1',FM1_BENCH_KEYS='1700:PLAY,1800:PLAY^,2300:GLO,2400:GLO^',FM1_BENCH_JSON=str(stats),FM1_BENCH_WAV=str(pcm))
            subprocess.run([exe,'--fwsc',image,'--flash',flash,'--flash-chip','p25q80','--bench','4000'],env=env,cwd=out,check=True,timeout=150)
            r=json.loads(stats.read_bytes());a=array('h',pcm.read_bytes())[2*90000:]
            nonmono=sum(l!=r for l,r in zip(a[::2],a[1::2]));print(mode,r['starvedHalves'],nonmono,flush=True)
            assert nonmono>20000,'stereo fixture did not sound'
            if mode=='drones':assert bank[256:260]==b'RMB\x0f'
            if mode in ('rowan','mara','ellis'):
                assert bank[256:260]==b'RMB\x0e'
                assert pcm.read_bytes()!=(out/'chords.raw').read_bytes(), 'voice did not change the mix'
            if r['starvedHalves'] or r['audioFrames']<175000:missed.append(mode)
    if missed:raise RuntimeError('Missed audio deadline: '+', '.join(missed))
    sys.exit(0)
for chip in ['p25q80','uc25hq80']:
    if '--bench-only' not in sys.argv:
        with tempfile.TemporaryDirectory(dir=out) as d:
            flash=Path(d)/'state.bin'
            expected=boot(chip,flash,False);text,wave=boot(chip,flash,True)
            assert expected==text,'saved display differs'
            assert boot(chip,flash,2)==wave,'saved waveform differs'
    if '--ui-only' not in sys.argv:bench(chip)
