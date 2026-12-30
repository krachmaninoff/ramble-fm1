# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.6.0"]
# ///
"""Regenerate the embedded acoustic models. Not needed to build RAMBLE.

Run `uv run tools/tract.py` to check the committed tables, or --write to
regenerate them. The input is numeric Flite model data, never recorded audio.
See LICENSES/Flite.txt for the source terms and modifications.
"""
import hashlib
from pathlib import Path
import re
import sys
import urllib.request

import numpy as np

REV = '6c9f20dc915b17f5619340069889db0aa007fcdc'
BASE = f'https://raw.githubusercontent.com/festvox/flite/{REV}/lang/'
HASHES = {
    'cmu_us_rms_cg_f0_trees.c': '77a8fd8d32671f65a1dad1ec0941daeeac1a87c2f430c77843591449660d5856',
    'cmu_us_rms_cg_f0_trees.h': '05f29c1f5522d3c5674fd8f1ace4ac35afcca184144cd3163e0d4685e0b116a2',
    'cmu_us_slt_cg_f0_trees.c': '17e77fc09d4c697c0a81ce9107461756458e347a6f84cf76bdf28228a68420a6',
    'cmu_us_slt_cg_f0_trees.h': '34a1bcaa733c0c3556fcae4d9e94ffcf5a3c6dde997970cffd875d3023a68900',
    'cmu_us_awb_cg_f0_trees.c': '1a4563b4e3c9f945b91e96809f27c7ee80be8eee3c6af023b43116eb36b25963',
    'cmu_us_awb_cg_f0_trees.h': 'd548866a0f262f9598b7cd4cf6032fdc59a45d84dec8027d9ea0b00c9db45674',
    'us_phoneset.c': 'e9a395a1d4d52a600b4357435687565395096d0139f6921ba682149458439897',
    'cmu_us_rms_cg.c': '2410f968a94b21a98166bb1cfc63595bd11d77ae72503db51aa8aee33580d6e4',
    'cmu_us_rms_cg_durmodel.c': 'f9dbd47d5684b8611c95da92541ba16680984f9856bf919b27801d04284d23be',
    'cmu_us_rms_cg_single_mcep_trees.c': '1a59c713c08d189e0562a1a653c8518a400dd64fef8041f01b1cad434d2013c2',
    'cmu_us_rms_cg_single_mcep_trees.h': 'bc40ce06b2bced77f9bc8b10851c11e653686ed9db012d0a17ae8d4384a7706f',
    'cmu_us_rms_cg_single_params.c': '4c12a029a58b4e6c8ae1ac1243ebb5156a2060738630e04e25d591b5763d4c92',
    'cmu_us_slt_cg.c': 'd746f3c389d9c9f974f28c4e97d4aae31f4f19eafe4368e590435115041eb6f7',
    'cmu_us_slt_cg_durmodel.c': 'b7bd43744fdb7b36c5f3d5ae2a1e26e2065b11479fca750e4b10b1ed677e3ac0',
    'cmu_us_slt_cg_single_mcep_trees.c': 'ac15d441e8184131a7678782544657f2b5c739242b5d020ac4cbc64c20c22494',
    'cmu_us_slt_cg_single_mcep_trees.h': '772dece0e578ada6ce7f02f6c8ce5d0c88e7af1c7ada9df69f9de69e404628ed',
    'cmu_us_slt_cg_single_params.c': 'c45adb4d35448c46c766bd544dd2c3bd0b2332c900b19c37ac8ce3ab8165b4f3',
    'cmu_us_awb_cg.c': '7a27421a54ff5fa702d34d187195444134a8826eeba84a04c634e2c2dd2abb1d',
    'cmu_us_awb_cg_durmodel.c': '2a4bddc2a2f03354dcbd8a740902041d449947279a657c9d676769cf4bb054e1',
    'cmu_us_awb_cg_single_mcep_trees.c': '89c1ef8ad31f263916c6f087fbdeb328a23f63310a84d9fb080affb3d4bfeb02',
    'cmu_us_awb_cg_single_mcep_trees.h': 'afe7925bc2a1f552f865c942c28709d268c9776bf4025b0554d6d5ac9d126f36',
    'cmu_us_awb_cg_single_params.c': 'bc2b76c34943ea24c96d8ca4e46b049bb20a2866b4c39e985ad03704d96270e4',
}
ORDER = 18
PHONES = 'pau aa eh ih ao uh ae ey iy ow uw ax ah er r l w y m n ng hh s z sh zh f v th dh b p d t g k ay aw oy ch jh'.split()


def source(folder, name):
    path = Path('build/tract-data') / name
    if path.exists():
        data = path.read_bytes()
    else:
        with urllib.request.urlopen(BASE+folder+'/'+name, timeout=60) as response:
            data = response.read(24000000)
    if hashlib.sha256(data).hexdigest() != HASHES[name]:
        raise ValueError(f'Incorrect model input: {name}')
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open('xb') as f:
            f.write(data)
    return data.decode('ascii')


def phone_features():
    text = source('usenglish','us_phoneset.c')
    def strings(name):
        return re.findall('"(.*?)"',text.split('us_'+name+'[] = {')[1].split('NULL')[0])
    keys, phones = strings('featnames'), strings('phonenames')
    vals = re.findall(r'featval_\d+,"(.*?)"',text)
    result = {}
    for phone, row in zip(phones,re.findall(r'us_fv_\d+\[\] = \{(.*?)\}',text)):
        nums = list(map(int,re.findall(r'\d+',row)))[:len(keys)]
        result[phone] = {'ph_'+k:vals[n] for k,n in zip(keys,nums)}
    return result


def carts(read, kind, frames=None):
    tree,defs = read('_'+kind+'_trees.c'),read('_'+kind+'_trees.h')
    values = {k:v.strip('"') for k,v in re.findall(r'VAL_\w+\((val_\d+),([^\)]+)\)',defs)}
    jumps = dict(re.findall(r'#define (CTNODE_\w+) (\d+)',defs))
    states={}
    for key,body in re.findall(kind+r'_(\w+)_cart_nodes\[\] = \{(.*?)NULL \};',tree,re.S):
        names=re.findall('"(.*?)"',body)
        nodes=[]
        for i,op,j,v in re.findall(r'\{ (\d+), CST_CART_OP_(\w+), (\w+), .*?&(val_\d+)',body):
            if op=='NONE':
                leaf=float(values[v]);nodes.append((None,0,leaf if frames is None else frames[int(leaf)]))
            else:nodes.append((names[int(i)],int(jumps[j]),float(values[v]) if op=='LESS' else values[v]))
        states[key]=nodes
    def predict(nodes, known, pos=0):
        while True:
            name, other, value=nodes[pos]
            if not name:return value
            part=name.split('segstate.parent.')[-1]
            if part not in known:
                # Integrate out the opposite neighbor and syntactic questions
                # that aren't available in the instrument's phone stream.
                return .5*(predict(nodes,known,pos+1)+predict(nodes,known,other))
            yes=known[part]<value if isinstance(value,float) else str(known[part])==value
            pos=pos+1 if yes else other
    return states,predict


def model(voice):
    folder = 'cmu_us_'+voice
    def read(suffix):return source(folder, folder+'_cg'+suffix)
    params, spec = read('_single_params.c'), read('.c')
    def vector(name):
        block=spec.split('model_'+name+'[] = {')[1].split('}')[0]
        return np.fromstring(block.strip().rstrip(','),sep=',')
    frames=np.array([np.fromstring(line.strip().rstrip(','),sep=',') for line in
                     re.findall(r'param_frame_\d+\[\] = \{([^}]+)',params)])
    assert frames.shape[1]==114
    frames=vector('min')+frames*vector('range')/65535
    states,predict=carts(read,'single_mcep',frames)
    melody,f0=carts(read,'f0')
    durations = {s:float(d) for s,d in re.findall(r'dur_state_(\w+) = \{ ".*?", ([0-9.]+),',read('_durmodel.c'))}
    features=phone_features()
    output=[];timing=[];pitch=[]
    for phone in PHONES[1:]:
        keys=sorted(k for k in states if k.startswith(phone+'_'))
        assert len(keys)==3,(phone,keys)
        lengths=np.array([durations[k] for k in keys]);total=sum(lengths)
        # Extract entry, body and release F0 for vowels in nine clause
        # positions, both accented and unaccented. Preserve speaker differences.
        if features[phone]['ph_vc']=='+':
            for accented in (0,1):
                values=[]
                for point in range(9):
                    for j,key in enumerate(keys):
                        known={'lisp_cg_position_in_phrasep':(point+.5)/9,
                               'R:SylStructure.parent.accented':accented,
                               'R:SylStructure.parent.stress':accented,
                               'R:SylStructure.parent.lisp_cg_break':3 if point==8 else 1,
                               'R:mcep_link.parent.lisp_cg_duration':lengths[j],
                               'lisp_cg_phone_place':(j+.5)/3,'lisp_cg_state_place':.5}
                        values.append(round(f0(melody[key],known)))
                pitch.append(values)
        # Six positions, three conditioned on the preceding segment and
        # three on the following one. Keep each voice's state boundaries.
        times=[]
        for i,key in enumerate(keys):
            length=lengths[i]
            for position in (.21,.79):
                t=sum(lengths[:i])+length*position
                times.append(round(255*t/total))
                side='p.' if len(times)<=3 else 'n.'
                for neighbor in PHONES:
                    known={side+k:v for k,v in features[neighbor].items()}
                    known.update({side+'name':neighbor,side+'lisp_is_pau':int(neighbor=='pau'),
                        'lisp_cg_phone_place':t/total,'lisp_cg_phone_index':t/.005,
                        'lisp_cg_phone_rindex':(total-t)/.005,'lisp_cg_state_place':position,
                        'lisp_cg_state_index':length*position/.005,'lisp_cg_state_rindex':length*(1-position)/.005,
                        'R:mcep_link.parent.lisp_cg_duration':length})
                    output.append(predict(states[key],known))
        timing.append([round(1000*total),*times])
    return np.array(output),timing,np.array(pitch)


def lattice(frames):
    # Sample the 25 static mel cepstra on the 16 kHz linear-frequency grid.
    # Slight spectral contrast restores detail lost by pooling contexts.
    w=np.linspace(0,np.pi,257)
    mel=w+2*np.arctan2(.42*np.sin(w),1-.42*np.cos(w))
    cepstra=frames[:,2:52:2]
    shape=cepstra[:,1:] @ np.cos(np.arange(1,25)[:,None]*mel)
    level=np.exp(cepstra[:,0]) * np.sqrt(np.mean(np.exp(2*shape),axis=1))
    power=np.exp(2.26*shape)
    ac=np.fft.irfft(power,axis=1)[:,:ORDER+1]
    ac/=ac[:,0,None];ac[:,0]+=1e-6
    error=ac[:,0].copy();coeff=np.zeros_like(ac);coeff[:,0]=1
    out=[]
    for n in range(1,ORDER+1):
        k=-np.sum(coeff[:,:n]*ac[:,n:0:-1],axis=1)/error
        assert np.all(abs(k)<1)
        coeff[:,1:n+1]+=k[:,None]*coeff[:,n-1::-1]
        error*=1-k*k
        out.append(np.arcsin(k)*256/np.pi)
    # Log amplitude and periodic excitation probability accompany each
    # stable lattice vector. The renderer creates its own pulse and noise.
    out.extend([np.log2(level)*16,frames[:,112]*25.5,frames[:,106:112:2].mean(axis=1)*255])
    return np.array(out).T


def generate():
    result=['/* Generated by tools/tract.py. Modified Flite acoustic parameters.',
            '   Carnegie Mellon University and University of Edinburgh; see LICENSES/Flite.txt. */',
            '#pragma once', 'enum { TRACT_PHONES=41 };',
            '_Static_assert(TRACT_ORDER==18,"regenerate acoustic parameters");']
    result.append('enum { '+', '.join('PH_'+p.upper() for p in PHONES)+' };')
    # Unit-circle lattice rotations; table lookup rather than trigonometry
    # or a square root on the FM-1. Include the endpoint for interpolation.
    result.append('static const float tract_sin[129]={')
    for i in range(0,129,8):
        result.append('    '+','.join('%.9ff'%np.sin(j*np.pi/256) for j in range(i,min(i+8,129)))+',')
    result.append('};')
    for voice in ('rms','slt','awb'):
        f,timing,pitch=model(voice);raw=lattice(f)
        codes,ix=np.unique(np.rint(raw).astype(int),axis=0,return_inverse=True)
        assert pitch.shape==(32,27) and 40<pitch.min()<=pitch.max()<256
        print(voice,len(codes),'unique shapes; F0 range',pitch.min(),pitch.max(),pitch.mean(axis=0).round().astype(int))
        if '--stats' in sys.argv:
            for i,phone in enumerate(PHONES[1:]):
                v=raw.reshape(-1,6,41,ORDER+3)[i].mean(axis=1)
                print(phone,timing[i][0],np.rint(v[:,-3]).astype(int),np.rint(v[:,-2]).astype(int))
        assert np.all(abs(codes[:,:ORDER])<128)
        assert all(0<row[0]<=255 and all(a<b for a,b in zip(row[1:],row[2:])) for row in timing)
        assert np.all((codes[:,ORDER:]>=0)&(codes[:,ORDER:]<=255))
        def lines(rows):return ['    {'+','.join(map(str,row))+'},' for row in rows]
        result+=['static const TractFrame '+voice+'_frames[]={']
        for row in codes:
            result.append('    {{'+','.join(map(str,row[:ORDER]))+'},'+','.join(map(str,row[ORDER:]))+'},')
        result+=['};','static const uint16_t '+voice+'_paths[][TRACT_PHONES]={',*lines(ix.reshape(-1,41)),'};',
                 'static const uint8_t '+voice+'_timing[][7]={',*lines(timing),'};',
                 'static const uint8_t '+voice+'_pitch[][27]={',*lines(pitch),'};']
    return ('\n'.join(result)+'\n').encode('ascii')


if __name__=='__main__':
    data=generate();target=Path('src/tract.h')
    if '--write' in sys.argv:target.write_bytes(data)
    elif '--stats' not in sys.argv and target.read_bytes()!=data:raise SystemExit('Model differs')
    print(len(data),hashlib.sha256(data).hexdigest())
