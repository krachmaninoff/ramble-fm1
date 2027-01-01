"""Precompute OFL lettering for the native black phosphor terminal."""
import hashlib, math, urllib.request
from pathlib import Path
import package
from PIL import Image,ImageFont,ImageDraw

base='https://raw.githubusercontent.com/google/fonts/d50d12f162efc7bde4ce60f64b03949c56c9f317/ofl/barlowsemicondensed/'
face=Path('build/BarlowSemiCondensed-Medium.ttf');license_file=Path('build/OFL.txt')
mono=Path('build/IBMPlexMono-Medium.ttf');mono_license=Path('build/Plex-OFL.txt')
def get_mono():
    for p,file in [(mono,mono.name),(mono_license,'OFL.txt')]:
        raw=p.read_bytes() if p.exists() else urllib.request.urlopen(base.replace('barlowsemicondensed','ibmplexmono')+file,timeout=30).read(500000)
        expected='a9b4c49bb299e05b5f6c481e7fb5e78943d2793249a0c8874ab574a2d1ea6755' if p==mono else '7e6b2818edbd8f6a01ae80641cc8f16a51080d08fb4e532be3a0b6f74adb07da'
        if hashlib.sha256(raw).hexdigest()!=expected:raise SystemExit('Plex input mismatch')
        if not p.exists():p.write_bytes(raw)
def get(p):
    raw=p.read_bytes() if p.exists() else urllib.request.urlopen(base+p.name,timeout=30).read(500000)
    want='4998b693a190b76f2b11315844345a8546c1e2e6a320905507a9eed04edf8b48' if p==face else '186d750eb496a4c17a76385f82be6aea2ac1cf2de074a811d63786cf374ea73f'
    if hashlib.sha256(raw).hexdigest()!=want:raise SystemExit('Typeface provenance mismatch')
    if not p.exists():p.write_bytes(raw)
def build():
    get(face);get(license_file);get_mono()
    data=['#define VERSION "'+package.version()+'"']
    for level,size in enumerate((11,14,21)):
        f=ImageFont.truetype(str(mono),size*4)
        ink=[];desc=[]
        for code in range(32,96):
            ch=chr(code);w=(6,8,12)[level]
            h=[12,15,21][level];im=Image.new('L',(4*w+4,4*h))
            ImageDraw.Draw(im).text((2*w+2,4*(h-2)),ch,fill=255,font=f,anchor='ms',stroke_width=int(level==2))
            pix=im.resize((w,h),Image.Resampling.LANCZOS).tobytes()
            desc.append('{%d,%d}'%(len(ink),w));ink.extend(min(15,(v+6)//15) for v in pix)
        data.append('static const Letter type%d[64]={%s};'%(level,','.join(desc)))
        data.append('static const unsigned char ink%d[]={%s};'%(level,','.join(map(str,ink))))
    data.append('static const short sine[512]={'+','.join(str(round(1024*math.sin(math.tau*i/512))) for i in range(512))+'};')
    im=Image.new('L',(856,160));pen=ImageDraw.Draw(im)
    # Upright bowls and narrow counters. The same falling stroke forms
    # the R's leg and the central notch of the M. End on a writing caret.
    def rect(x,y,r,b,rad=0,ink=255):
        pen.rounded_rectangle((x*4,y*4,r*4-1,b*4-1),radius=rad*4,fill=ink)
    def poly(*points):pen.polygon([(x*4,y*4) for x,y in points],255)
    def bowl(x,y,w,h):
        rect(x,y,x+w,y+h,h//2);rect(x,y,x+12,y+h)
        rect(x+7,y+6,x+w-7,y+h-6,(h-12)//2,0)
        rect(x+7,y+6,x+14,y+h-6,0,0)
    bowl(0,2,30,22);rect(0,19,7,38);poly((12,21),(21,21),(31,38),(22,38))
    rect(35,2,65,38,14);rect(35,17,65,38);rect(42,8,58,40,8,0);rect(42,23,58,40,0,0);rect(41,22,59,28)
    poly((71,38),(71,2),(79,2),(89,21),(99,2),(107,2),(107,38),(100,38),(100,15),(91,32),(87,32),(78,15),(78,38))
    bowl(113,2,28,21);bowl(113,17,30,21)
    rect(148,2,155,38);rect(148,32,173,38)
    rect(177,2,184,38);rect(177,2,203,8);rect(177,17,199,23);rect(177,32,203,38)
    rect(209,2,212,38)
    badge=Image.new('RGBA',im.size,(239,247,255,0));badge.putalpha(im)
    ImageDraw.Draw(badge).rectangle((836,8,847,151),(82,239,255,255))
    badge.save('build/signature.png')
    mask=im.resize((214,40),Image.Resampling.LANCZOS)
    from PIL import ImageFilter
    inner=mask.filter(ImageFilter.MinFilter(3))
    for key,pixels in [('mark',mask.tobytes()),('outline',[a-b for a,b in zip(mask.tobytes(),inner.tobytes())])]:
        data.append('static const unsigned char '+key+'[]={'+','.join(map(str,pixels))+'};')
    Path('build/type.h').write_text('\n'.join(data)+'\n')
if __name__=='__main__':build()
