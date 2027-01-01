"""Qualify a local FM-1 trial candidate against a clean source rebuild.

Run after the native, browser and packaged emulator checks. No creation of
branches, tags or releases. The receipt is bound to the exact source bytes.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from package import PRODUCT, privacy_check
from verify_trial import recovery_checks

root=Path.cwd()
build=root/'build'
allowed={'.gitflow','.gitignore','.gitattributes','CONTRIBUTING.md','README.md','NOTICES.md','VERSION','flow.cmd',
         'fmhub.json','LICENSE','LICENSES/Apache-2.0.txt','LICENSES/BSD-2-Clause-micro-ecc.txt',
         'LICENSES/fm1-base-NOTICE.txt','LICENSES/felucca-bsp-NOTICE.txt',
         'LICENSES/Barlow.txt','LICENSES/Plex.txt','LICENSES/Terminus.txt','LICENSES/Flite.txt'}
extensions={'board':{'.c','.h'},'src':{'.c','.h'},'web':{'.js','.html'},'tests':{'.c','.py','.mjs'},'tools':{'.py'}}
illustrations={'docs/speech.png','docs/performance.png','docs/card.png','docs/ramble.png'}
release_files={
    'docs/RAMBLE-1.3.0.mp4':'f211d78f8c69eadb8791daf497da9a8b357801a4f7ad0e8a66da1502ae7b638f',
    'docs/RAMBLE-1.2.0.mp4':'d3455f877feee38a4fd3019f694097a5cc00ad3c4a1af58d209a0e6d01d8a8c7',
    'docs/RAMBLE-1.1.2.mp4':'ca5567806ea136a1de0ae6e3a43c8cff096c0835d1e4e9c09b9c730ecb0deee1',
    'docs/RAMBLE-1.1.1.mp4':'53556e358c6be4da5207d136383913a1f2d771489e0603cc2f33efb29df2ada2',
    'docs/RAMBLE-1.1.0.mp4':'c04946309998cd349ce11a26392da029ea29620cf1c9d62609a1cb0e8eb15f91',
    'docs/RAMBLE-Trailer.mp4':'326a4b48b45a49e815e1b1dba01c6e8f224cf906397130b67cb197f1c254baeb',
    'firmware/RAMBLE-1.0.0.fwsc':'af14ac2a03e4e2e5cba5165f64989b0b5bb6e0f927a3dcae3f33fdfcb19c6ba6',
    'docs/RAMBLE-Cheat-Sheet.pdf':'38789663a75f4286b556f88e0407fa02d13722d799cf717afb8a0bbf7ba99511',
    'docs/RAMBLE.pdf':'78cb4e341c8c1a16b5e11a43c0664d1a28e65b79748fcf1ab1da30afdf152e76',
}
allowed.update({'firmware/SHA256SUMS','.github/workflows/release.yml','.github/workflows/pages.yml','web/panel.css'})

def require(value,reason):
    if not value:raise SystemExit(reason)

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def review_text(name,text):
    # Only the public proof supplied by the maker belongs in this field.
    if name=='fmhub.json':
        meta=json.loads(text)
        if 'verify' in meta:
            code=meta['verify']
            require(isinstance(code,str) and re.fullmatch(r'hub-[a-z0-9]{8,}',code) and text.count(code)==1,'Invalid Hub verification field')
            text=text.replace(code,'')
    require(not re.search(r'(?i)-----BEGIN [A-Z0-9 ]*PRIVATE KEY|github_pat_[a-z0-9_]+|gh[pousr]_[a-z0-9]{20,}|[A-Z]:[\\/]Users[\\/]|hub-[a-z0-9]{8,}\b',text),f'Review source: {name}')

def sources():
    listing=subprocess.check_output(['git','ls-files','--cached','--others','--exclude-standard','-z']).decode().split('\0')
    files={}
    for name in sorted(set(listing)-{''}):
        path=Path(name)
        require(name in allowed|illustrations or name in release_files or (len(path.parts)==2 and path.suffix in extensions.get(path.parts[0],set())),f'Unexpected path: {name}')
        require(path.is_file() and not path.is_symlink() and path.resolve()==root/path,f'Unsafe source: {name}')
        if name in release_files:
            data=path.read_bytes()
            require(hashlib.sha256(data).hexdigest()==release_files[name],f'Unreviewed release file: {name}')
            files[name]=data;continue
        if name in illustrations:
            require(path.stat().st_size<=300000,'Oversized README image')
            files[name]=path.read_bytes();continue
        text=path.read_text(encoding='utf8')
        review_text(name,text)
        files[name]=text.replace('\r\n','\n').encode()
    require((allowed|illustrations|set(release_files))<=files.keys(),'Missing source inputs')
    require(files['firmware/SHA256SUMS'].decode().splitlines()==[release_files['firmware/RAMBLE-1.0.0.fwsc']+'  RAMBLE-1.0.0.fwsc'],'Incorrect firmware checksum file')
    return files

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('candidate',type=Path)
    parser.add_argument('--number',type=int,required=True)
    parser.add_argument('--recovery',type=Path,required=True,help='results.json for this exact development package')
    args=parser.parse_args()
    require(args.number>0,'Expected a positive candidate number')
    privacy_check()
    files=sources()
    version=files['VERSION'].decode().strip()
    require(re.fullmatch(r'\d+\.\d+\.\d+',version),'Bad version')
    candidate=args.candidate.resolve()
    digest=sha(candidate)
    report=args.recovery.resolve()
    require(report.is_relative_to(build/'recovery') and report.name=='results.json','Expected local recovery evidence')
    evidence=report.read_bytes()
    recovery_checks(json.loads(evidence),digest)
    require(candidate==build/'candidates'/f'RAMBLE-development-{digest[:12]}.fwsc','Wrong candidate')
    out=build/'candidates'/f'{version}-rc.{args.number}'
    require(not out.exists(),'Candidate number already used')
    print('Audited',len(files),'source files',flush=True)
    subprocess.run([sys.executable,'-B','tools/preflight.py','--candidate',candidate],check=True)
    checks={}
    for name in ('p25q80','uc25hq80','mixed','clouds','long','chords'):
        checks[name]=json.loads((build/'boot'/digest[:12]/(name+'.json')).read_bytes())
        require(4000<=checks[name]['emulatedMs']<=4006,'Incomplete emulator run')
    tmp=Path(tempfile.mkdtemp(prefix='clean-',dir=build))
    for name,data in files.items():
        if name in release_files:continue  # shipped binaries are not inputs to a clean rebuild
        dest=tmp/name;dest.parent.mkdir(exist_ok=True,parents=True);dest.write_bytes(data)
    print('Isolated source tree:',tmp.relative_to(root),flush=True)
    def run(*cmd):subprocess.run(cmd,cwd=tmp,check=True)
    run(sys.executable,'-B','tools/deps.py')
    run('uv','run','--offline','tools/check.py','--browser','--linked','--board')
    run(sys.executable,'-B','tools/stills.py')
    run(sys.executable,'-B','tools/device.py','--session')
    fresh=tmp/'build'
    require(sha(fresh/'candidates'/candidate.name)==digest,'Clean firmware differs')
    artifacts={}
    for item in ('card.png','core.wasm','demo.wav','relay.wav','voices.wav','linked.wav','arrangement.wav','player/index.html','session/index.html','RAMBLE.pdf',
                 'RAMBLE-Cheat-Sheet.pdf','linked.wasm','screens/index.html','Screens.png'):
        artifacts[item]=sha(build/item)
        require(sha(fresh/item)==artifacts[item],f'Clean output differs: {item}')
    require(sources()==files,'Source changed during qualification')
    receipt={'scope':'local hardware trial','physical':False,'version':version,'rc':args.number,
             'product':PRODUCT,'bytes':candidate.stat().st_size,'sha256':digest,
             'clean_rebuild':True,'emulator':checks,'outputs':artifacts,
             'recovery_sha256':hashlib.sha256(evidence).hexdigest(),
             'source_lf_sha256':{k:hashlib.sha256(v).hexdigest() for k,v in files.items()}}
    out.mkdir();binary=out/f'RAMBLE-{version}-rc.{args.number}.fwsc'
    binary.write_bytes(candidate.read_bytes());require(sha(binary)==digest,'Candidate readback mismatch')
    (out/'recovery.json').write_bytes(evidence)
    (out/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf8')
    print('Qualified',binary.relative_to(root),digest)

if __name__=='__main__':main()
