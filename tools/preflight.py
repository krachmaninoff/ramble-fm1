"""Local artifact checks. Never invokes a release workflow or device."""
import argparse,base64,hashlib,json,os,re,subprocess
from pathlib import Path
from PIL import Image
from package import privacy_check,PRODUCT,check_id,catalog,version as build_version

def require(ok,reason):
    if not ok: raise SystemExit(reason)

def validate(meta,picture):
    require(set(meta)<=set('what author kinds image devices play cheat color sounds verify editor video'.split()),'Unexpected fields')
    require(set('what author kinds devices image color sounds'.split())<=meta.keys(),'Missing RAMBLE card fields')
    for field,low,high in [('what',20,300),('author',2,60)]:
        value=meta[field]
        require(isinstance(value,str) and low<=len(value)<=high and value.isprintable() and
                not re.search(r'[<>{}`]|https?:|www\.|\b\w+\.[a-z]{2,}\b',value,re.I),f'Card {field}')
    require(meta['sounds']=='none – all synthesised','Check sound provenance against the approved declaration')
    if 'verify' in meta:
        require(isinstance(meta['verify'],str) and re.fullmatch(r'hub-[a-z0-9]{8,}',meta['verify']),'Invalid Hub verification field')
    for field in ('play','video','cheat','editor'):
        if field in meta:require(re.fullmatch(r'https://[^/\s]+/\S*',meta[field]),f'Invalid {field} URL')
    require(meta['kinds']==['groove','other'] and meta['devices']==['m-vave-fm-1'],'Expected Groove first, then Other for FM-1')
    require(meta['image']=='docs/card.png' and re.fullmatch('#[0-9a-fA-F]{6}',meta['color']),'Image or color')
    with Image.open(picture) as im:
        require(im.format=='PNG' and im.mode=='RGB' and im.size==(240,240) and not im.is_animated and
                picture.stat().st_size<=300000,'Native card expected')
        im.verify()

def check_player(folder,module,version):
    require([x.name for x in folder.iterdir()]==['index.html'],'Player allowlist')
    html=(folder/'index.html').read_bytes()
    wasm=module.read_bytes()
    require(wasm.startswith(b'\0asm') and html.count(base64.b64encode(wasm))==1,'Player module mismatch')
    require(version.encode() in html and not any(s in html for s in [b'.ramble-local',b'MASTER_PROMPT',b'AGENTS.md',b'@WASM@']),'Player provenance')
    # A text scan of HTML alone misses paths in base64-encoded DWARF data.
    for data in (html,wasm):
        require(not re.search(rb'(?i)\.debug_(?:info|line|str|abbrev)|[a-z]:[\\/]+users[\\/]|/(?:home|users)/',data),
                f'Local paths or debug data in {folder.name}')

def check_release(out,version):
    folder=out/'release'
    path=folder/f'RAMBLE-{version}.fwsc'
    require(not folder.is_symlink() and list(folder.iterdir())==[path] and
            path.is_file() and not path.is_symlink(),'Expected only the new release package')
    digest=(out/'release.sha256').read_text(encoding='ascii')
    subprocess.run(['node','tests/mflasher.mjs',path,'--expected-sha256',digest],check=True)

def main():
    p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path);args=p.parse_args()
    privacy_check();check_id(PRODUCT,catalog())
    version=build_version();require(re.fullmatch(r'\d+\.\d+\.\d+',version),'Bad version')
    out=Path('build');player=out/'player';dev=args.candidate is not None
    check_player(player,out/'core.wasm',version)
    check_player(out/'session',out/'linked.wasm',version)
    require((out/'RAMBLE.pdf').read_bytes().startswith(b'%PDF-'),'Guide missing')
    meta=json.loads(Path('fmhub.json').read_bytes())
    validate(meta,Path('docs/card.png'))
    require((out/'card.png').read_bytes()==Path(meta['image']).read_bytes(),'Stale card in build/')
    if dev:
        path=args.candidate;require(path.resolve().parent==(out/'candidates').resolve(),'Not a candidate path')
        subprocess.run(['node','tests/mflasher.mjs',path],check=True)
        digest=hashlib.sha256(path.read_bytes()).hexdigest();boot=out/'boot'/digest[:12]
        for chip in ('p25q80','uc25hq80','mixed','clouds','long','chords'):
            data=json.loads((boot/(chip+'.json')).read_bytes());require(data['starvedHalves']==0 and data['audioFrames']>=175000,'Missed deadline: '+chip)
            if chip in ('p25q80','uc25hq80'):require((boot/(chip+'-restored-clip.png')).is_file(),'Take recall missing')
        receipt={'version':version,'product':PRODUCT,'sha256':digest,'bytes':path.stat().st_size,'physical':False,'stage':'development'}
        (boot/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(receipt)
    else:
        require('RAMBLE_RELEASE_TAG' in os.environ,'Use tools/release.py test with the release tag')
        require(Path('LICENSE').is_file() and all(meta.get(k) for k in ('author','verify','sounds')),'Owner metadata incomplete')
        check_release(out,version)
if __name__=='__main__':main()
