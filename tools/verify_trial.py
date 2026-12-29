"""Check a frozen local trial against a specific Git tree and its build receipt."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess


def require(ok, reason):
    if not ok:
        raise SystemExit(reason)


def recovery_checks(report, digest):
    require(report['firmware_sha256']==digest and report['firmware_unchanged'] is True and
            report['journal']=='RMB3','Recovery evidence belongs to another build')
    for chip in ('p25q80','uc25hq80'):
        r=report['chips'][chip]
        cuts=r['cuts']
        require(r['checks_passed'] is True and len(cuts)==13 and len({c['name'] for c in cuts})==13,
                f'{chip}: incomplete recovery run')
        require(sum(c['op']=='prepare' for c in cuts)==2 and all(c['prior_recovered'] is True and
                c['retry']==('read-only' if c['op']=='prepare' else 'saved and reopened') for c in cuts),
                f'{chip}: unexpected recovery policy')
        require(all(r['foreign'][k]['unchanged'] is True for k in ('foreign-header','foreign-tail')),
                f'{chip}: foreign data changed')


def git(*args):
    return subprocess.check_output(['git', *args])


def committed_inputs(revision):
    commit = git('rev-parse', '--verify', '--end-of-options', revision+'^{commit}').decode().strip()
    entries = git('ls-tree', '-rz', commit).split(b'\0')
    source = {}
    for entry in entries:
        if not entry:
            continue
        meta, name = entry.split(b'\t', 1)
        mode, kind, oid = meta.split()
        require(kind == b'blob' and mode in (b'100644', b'100755'), 'Unexpected non-source entry')
        source[name.decode('utf8')] = oid
    contents = subprocess.run(['git', 'cat-file', '--batch'], input=b'\n'.join(source.values())+b'\n',
                              stdout=subprocess.PIPE, check=True).stdout
    cursor = 0
    hashes = {}
    for name, oid in source.items():
        end = contents.index(b'\n', cursor)
        got, kind, size = contents[cursor:end].split()
        require(got == oid and kind == b'blob', 'Git object order mismatch')
        cursor = end + 1 + int(size)
        body = contents[end+1:cursor]
        if not name.endswith(('.png','.pdf','.fwsc','.mp4')):body=body.replace(b'\r\n', b'\n')
        hashes[name] = hashlib.sha256(body).hexdigest()
        cursor += 1
    return commit, hashes


def verify(folder, revision, artifacts=Path('build')):
    receipt = json.loads((folder/'receipt.json').read_bytes())
    require(receipt['scope'] == 'local hardware trial' and receipt['clean_rebuild'] is True,
            'Missing clean rebuild evidence')
    commit, contents = committed_inputs(revision)
    expected = receipt['source_lf_sha256']
    mismatch = [s for s in sorted(contents.keys() | expected.keys()) if contents.get(s) != expected.get(s)]
    require(not mismatch, 'Source mismatches: '+', '.join(mismatch))
    version = receipt['version']
    require(re.fullmatch(r'\d+\.\d+\.\d+',version) and type(receipt['rc']) is int,'Bad version')
    require(git('show', commit+':VERSION').decode().strip() == version,'Version mismatch')
    package = folder / f"RAMBLE-{version}-rc.{receipt['rc']}.fwsc"
    require(list(folder.glob('*.fwsc')) == [package], 'Expected exactly one trial package')
    require(not package.is_symlink() and package.stat().st_size == receipt['bytes'] and
            hashlib.sha256(package.read_bytes()).hexdigest() == receipt['sha256'], 'Trial firmware mismatch')
    checks=['p25q80','uc25hq80','mixed','clouds','long']
    if tuple(map(int,version.split('.')))>=(0,5,4):checks.append('chords')
    for name in checks:
        result = receipt['emulator'][name]
        require(result['starvedHalves'] == 0 and result['audioFrames'] >= 175000 and
                4000 <= result['emulatedMs'] <= 4006, f'Invalid emulator evidence: {name}')
    outputs = {'card.png','core.wasm','demo.wav','relay.wav','voices.wav','linked.wav','arrangement.wav',
               'player/index.html','session/index.html','RAMBLE.pdf'}
    if tuple(map(int,version.split('.')))>=(1,0,0):
        outputs.update({'RAMBLE-Cheat-Sheet.pdf','linked.wasm','screens/index.html','Screens.png'})
        report=(folder/'recovery.json').read_bytes()
        require(hashlib.sha256(report).hexdigest()==receipt['recovery_sha256'],'Changed recovery evidence')
        recovery_checks(json.loads(report),receipt['sha256'])
    require(set(receipt['outputs']) == outputs, 'Unexpected output inventory')
    for name, digest in receipt['outputs'].items():
        path = artifacts/name
        require(path.resolve().is_relative_to(artifacts.resolve()) and path.is_file() and
                hashlib.sha256(path.read_bytes()).hexdigest() == digest, f'Changed artifact: {name}')
    print(f"Verified {commit}: {len(contents)} source entries, {len(outputs)} generated files, "
          f"{package.name} SHA-256 {receipt['sha256']}")
    return receipt


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder',type=Path)
    parser.add_argument('--source',default='HEAD',help='Exact revision from which this candidate was built')
    parser.add_argument('--artifacts',type=Path,default=Path('build'),help='Output directory from the matching clean rebuild')
    args = parser.parse_args()
    verify(args.folder,args.source,args.artifacts)
