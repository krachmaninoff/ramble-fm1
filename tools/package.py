"""Build and validate FM-1 packages. No device or publishing operations."""
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import urllib.request

PRODUCT = 'FM-1_62873104'
SDK_COMMIT = 'd179b4484759423312073f5fbb232501aa491047'
SDK_ROOT = f'https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK/raw/{SDK_COMMIT}/cpu/wl82/tools/'
HUB = 'https://thefirmwarehub.com/catalog.json'


def release_version(tag):
    number = r'(?:0|[1-9][0-9]*)'
    if not re.fullmatch(rf'v{number}\.{number}\.{number}', tag):
        raise SystemExit('Expected a stable vMAJOR.MINOR.PATCH tag')
    version = tag[1:]
    if tuple(map(int, version.split('.'))) <= (1, 0, 0):
        raise SystemExit('Automated releases must be newer than v1.0.0')
    return version


def version():
    if 'RAMBLE_RELEASE_TAG' in os.environ:
        return release_version(os.environ['RAMBLE_RELEASE_TAG'])
    return (Path(__file__).resolve().parents[1] / 'VERSION').read_text(encoding='ascii').strip()


def privacy_check():
    private = ['AGENTS.md', 'RAMBLE_MASTER_PROMPT.md', '.ramble-local/']
    for args in (['ls-files', '--', *private], ['diff', '--cached', '--name-only'],
                 ['log', '--all', '--oneline', '--', *private]):
        if subprocess.check_output(['git', *args]):
            raise SystemExit('Packaging requires an empty index diff and a clean privacy audit')
    # CI must work without any private files.
    ignored = subprocess.check_output(['git', 'check-ignore', '--', *private], text=True)
    if set(ignored.splitlines()) != set(private):
        raise SystemExit('Missing local ignore rule')


def catalog():
    date = datetime.now(timezone.utc).date().isoformat()
    path = Path('build') / f'hub-{date}.json'
    if not path.exists():
        req = urllib.request.Request(f'{HUB}?{date}', headers={'User-Agent': 'RAMBLE FM-1 identity check'})
        with path.open('xb') as f, urllib.request.urlopen(req, timeout=30) as reply:
            f.write(reply.read(8_000_000))
    return json.loads(path.read_bytes())


def check_id(product, listing):
    if not re.fullmatch(r'FM-1_[0-9]{8}', product):
        raise ValueError('This build requires eight product digits')
    if not listing['firmwares']:
        raise ValueError('Empty registry')
    for item in listing['firmwares']:
        if item['product'] == product:
            if product == PRODUCT and item.get('repo') == 'krachmaninoff/ramble-fm1':
                continue  # Our own installed identity after the Hub lists RAMBLE.
            raise ValueError('Identity already used')
        pattern = item['ident']
        if pattern != r'FM-1_\d{3,8}' and re.fullmatch(pattern, product):
            raise ValueError('Identity in use by another version family')
    for item in listing['reserved']:
        if re.fullmatch(item['ident'], product):
            raise ValueError('Identity reserved')


def sdk(platform):
    supplied = os.environ.get('AC79_SDK')
    root = Path(supplied).expanduser().resolve() if supplied else Path('build/ac79-sdk')
    for rel, expected in platform.SDK_SHA256.items():
        path = root / 'cpu/wl82/tools' / rel
        if path.exists():
            data = path.read_bytes()
        elif supplied:
            raise SystemExit(f'AC79_SDK is missing cpu/wl82/tools/{rel}')
        else:
            with urllib.request.urlopen(SDK_ROOT + rel, timeout=30) as response:
                data = response.read(1_048_576)
        if hashlib.sha256(data).hexdigest() != expected:
            raise ValueError(f'Unrecognized SDK input: {rel}')
        if not path.exists():
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
    platform.fm1pkg_make.SDK = root


def verify(raw, product, flash, ota, fmt):
    if len(raw) < 1044 or not flash or not ota:
        raise ValueError('Missing segments')
    markers = bytes(ord(ch)+i+1 for i, ch in enumerate(product)).ljust(20, b'\x7d')
    if raw[47:960:48] != markers:
        raise ValueError('Package identity mismatch')
    body = b''.join(raw[i:i+47] for i in range(0, 960, 48)) + raw[960:]
    header = bytearray(body[:64])
    fmt.enc(header, 0, len(header))
    hcrc, dcrc, total, count = struct.unpack_from('<HHIH', header)
    if count != 2 or total != len(body) or hcrc != fmt.crc16(header[2:]):
        raise ValueError('Invalid package header')
    if dcrc != fmt.crc16(body[64:224]):
        raise ValueError('Invalid section table')
    end = 1024
    for i, (kind, name, reference) in enumerate([(0, b'flash.bin', flash), (100, b'ota.bin', ota)]):
        entry = bytearray(body[64+i*80:144+i*80])
        fmt.enc(entry, 0, 80)
        tag, index, crc, flags, offset, size, padded = struct.unpack_from('<HHHHIII', entry)
        if ((tag, index, flags) != (kind, i, 0) or entry[64:].rstrip(b'\0') != name or
                offset != (end+255)&~255 or padded != (size+31)&~31 or size != len(reference)):
            raise ValueError('Invalid segment metadata')
        if body[end:offset] != b'\xff'*(offset-end):
            raise ValueError('Invalid segment padding')
        end = offset + size
        if body[offset:end] != reference or fmt.crc16(reference) != crc:
            raise ValueError('Segment mismatch')
    if end != len(body):
        raise ValueError('Trailing bytes')


def make(platform, product, image, ota):
    sdk(platform)
    fmt = platform.fm1pkg_make
    if product.encode() + b'\0' not in image:
        raise ValueError('USB identity missing in application')
    flash = fmt.flash_image(image, fmt.KEY, platform.APP_END)
    raw = fmt.ufw(flash, ota, product)
    verify(raw, product, flash, ota, fmt)
    digest = hashlib.sha256(raw).hexdigest()
    folder=Path('build/candidates')
    folder.mkdir(exist_ok=True)
    path = folder / f'RAMBLE-development-{digest[:12]}.fwsc'
    if not path.exists():
        path.write_bytes(raw)
    if path.read_bytes() != raw:
        raise ValueError('Artifact readback failure')
    print(path, digest)
    return path


def stage_release(candidate):
    # Only the path returned by this invocation of make(), never a candidate glob.
    release = release_version(os.environ.get('RAMBLE_RELEASE_TAG', ''))
    raw = candidate.read_bytes()
    digest = hashlib.sha256(raw).hexdigest()
    if candidate != Path('build/candidates') / f'RAMBLE-development-{digest[:12]}.fwsc':
        raise SystemExit('Unexpected release candidate')
    folder = Path('build/release')
    folder.mkdir()  # A release build requires a fresh output directory.
    path = folder / f'RAMBLE-{release}.fwsc'
    path.write_bytes(raw)
    Path('build/release.sha256').write_text(digest, encoding='ascii')
    print(path, digest)
