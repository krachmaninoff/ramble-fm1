"""Precompute OFL lettering for the native black phosphor terminal."""
import hashlib, math, urllib.request
from pathlib import Path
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
    data=['#define VERSION "'+Path('VERSION').read_text().strip()+'"']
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
    # Forward rake shared by the R, the A's crosscut and the E's three
    # transmission strokes. Emit the R contours for the vector fly-through.
    def poly(x,*points,fill=255):
        coords=[(round((x+a+(38-b)*.17)*4),b*4) for a,b in points]
        pen.polygon(coords,fill)
        if not x:data.append('static const unsigned char initial1[][2]={'+','.join('{%d,%d}'%p for p in coords)+'};')
    poly(0,(0,2),(24,2),(32,10),(32,17),(25,24),(20,24),(33,38),(21,38),(9,24),(9,38),(0,38),(0,17),(20,17),(23,14),(23,12),(20,9),(0,9))
    poly(1,(0,11),(8,11),(4,15),(0,15))
    # Run-length endpoints of the large R. No upscaled pixel edges and no
    # full-screen temporary image required on the device.
    spans=[]
    for y in range(160):
        row=im.crop((0,y,156,y+1)).tobytes()
        edges=[i for i in range(len(row)) if bool(row[i])!=bool(row[i-1] if i else 0)]
        assert len(edges)<=4 and not len(edges)%2
        spans.extend(edges+[0]*(4-len(edges)))
    data.append('static const unsigned char initial_fill[]={'+','.join(map(str,spans))+'};')
    poly(34,(0,38),(0,16),(14,2),(32,2),(32,38),(23,38),(23,26),(9,26),(9,38))
    poly(34,(9,19),(19,9),(23,9),(23,19),fill=0)
    poly(70,(0,38),(0,2),(9,2),(20,18),(31,2),(40,2),(40,38),(31,38),(31,16),(20,32),(9,16),(9,38))
    poly(114,(0,2),(24,2),(31,9),(31,15),(26,20),(32,25),(32,31),(25,38),(0,38))
    poly(114,(9,9),(20,9),(23,12),(23,14),(20,17),(9,17),fill=0)
    poly(114,(9,23),(20,23),(23,26),(23,28),(20,31),(9,31),fill=0)
    poly(150,(0,2),(9,2),(9,30),(28,30),(21,38),(0,38))
    poly(178,(0,2),(30,2),(23,10),(0,10))
    poly(178,(0,13),(8,13),(8,17),(26,17),(20,24),(8,24),(8,30),(29,30),(22,38),(0,38))
    # The logo slits form a common angled seam, not a second alphabet.
    for x in (34,70,114,150):poly(x,(0,30),(9,21),(9,23),(0,32),fill=0)
    badge=Image.new('RGBA',im.size,(239,247,255,0));badge.putalpha(im)
    rmask=Image.new('L',im.size);ImageDraw.Draw(rmask).polygon([(0,0),(156,0),(132,160),(0,160)],255)
    from PIL import ImageChops
    badge.paste((82,239,255,255),(0,0,*im.size),ImageChops.multiply(im,rmask))
    badge.save('build/signature.png')
    mask=im.resize((214,40),Image.Resampling.LANCZOS)
    from PIL import ImageFilter
    inner=mask.filter(ImageFilter.MinFilter(3))
    for key,pixels in [('mark',mask.tobytes()),('outline',[a-b for a,b in zip(mask.tobytes(),inner.tobytes())])]:
        data.append('static const unsigned char '+key+'[]={'+','.join(map(str,pixels))+'};')
    Path('build/type.h').write_text('\n'.join(data)+'\n')
if __name__=='__main__':build()
