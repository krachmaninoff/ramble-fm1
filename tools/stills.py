"""Make the README strips and local release images from native test performances."""
import argparse
from io import BytesIO
from PIL import Image, ImageDraw, ImageFont
from screens import BUILD, SHOTS, VERSION, frame

STRIPS={'speech':('Preview','Suggestions','Characters','Grain','Stretch'),
        'performance':('Drums','Song','Voice solo','Morph')}
PLATES=[('Speech','Hear a line before the beat.',('Suggestions','Characters','Preview')),
        ('Sampler','One take, three instruments.',('Clip','Grain','Stretch')),
        ('Arrangement','Build a five-track song.',('Drums','Steps','Song')),
        ('Sound','Keep the words in front.',('Voice solo','Rebake','Scope')),
        ('Performance','Let the pattern move.',('Euclid','Orbit','Morph')),
        ('Session','Trade lines on the next bar.',('Join','Answer')),
        ('Voice','One line, or the whole song.',('Live preview','Voice solo','Drum mute'))]

def png(im):
    buf=BytesIO();im.save(buf,'PNG',optimize=True);return buf.getvalue()

def strip(images,names):
    out=Image.new('RGB',(252*len(names)-12,240),'#061322')
    for j,key in enumerate(names):out.paste(images[key],(252*j,0))
    return out

def plate(images,i,title,copy,names):
    out=Image.new('RGB',(1920,1080),'#02060d');d=ImageDraw.Draw(out)
    mono=ImageFont.truetype(str(BUILD/'IBMPlexMono-Medium.ttf'),30)
    display=ImageFont.truetype(str(BUILD/'BarlowSemiCondensed-Medium.ttf'),99)
    cyan='#52efff';ice='#eff8ff'
    with Image.open(BUILD/'signature.png') as mark:
        mark=mark.resize((321,60),Image.Resampling.LANCZOS);out.paste(mark,(96,64),mark)
    d.text((475,95),'FM-1   /   '+VERSION,fill=ice,font=mono,anchor='lm')
    d.text((1824,95),f'{i:02}   /   '+title.upper()+('   ·   SIMULATION' if title=='Session' else ''),fill=cyan,font=mono,anchor='rm')
    d.line((96,166,1824,166),'#215072',3)
    d.text((94,211),copy,fill=ice,font=display,anchor='lt')
    x=120
    for name in names:
        im=images[name];w=im.width*2
        if w==960:w+=120
        d.rectangle((x-13,368,x+w+12,873),outline='#215072',width=2)
        if w==480:out.paste(im.resize((480,480),Image.Resampling.NEAREST),(x,381))
        else:
            for h in range(2):
                tile=im.crop((240*h,0,240*(h+1),240))
                out.paste(tile.resize((480,480),Image.Resampling.NEAREST),(x+h*600,381))
        label='HOST   /   PLAY' if w==1080 else name.upper()
        d.text((x,925),label,font=mono,fill=cyan,anchor='lt')
        if w==1080:d.text((x+600,925),'GUEST   /   ANSWER',font=mono,fill=cyan,anchor='lt')
        x+=w+120
    assert x==1920
    return out

def build(update=False):
    # The gallery outlives the large raw frame buffers. When they are present
    # (including qualification builds), check each PNG against the capture.
    images={}
    for name,src,n,_ in SHOTS:
        slug=name.lower().replace(' ','-')+'.png'
        with Image.open(BUILD/'screens'/slug) as saved:
            if saved.format!='PNG' or saved.mode!='RGB' or saved.size not in ((240,240),(480,240)):
                raise ValueError(f'Invalid native view: {slug}')
            images[name]=saved.copy()
        if (BUILD/(src+'.rgb')).exists() and images[name]!=frame(src,n):
            raise ValueError(f'Stale native view: {slug}')
    docs=BUILD.parent/'docs'
    if update:docs.mkdir(exist_ok=True)
    for key,names in STRIPS.items():
        data=png(strip(images,names));target=docs/(key+'.png')
        if update:target.write_bytes(data)
        if target.read_bytes()!=data:raise ValueError(f'Update {target} with --readme')
    release=BUILD/'release-stills';release.mkdir(exist_ok=True)
    for i,(title,copy,names) in enumerate(PLATES,1):
        (release/f'{i:02}-{title.lower()}.png').write_bytes(png(plate(images,i,title,copy,names)))
    print(f'{len(images)} native PNGs, {len(PLATES)} local plates, {len(STRIPS)} README strips')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--readme',action='store_true',help='Refresh the two tracked documentation images')
    build(p.parse_args().readme)
