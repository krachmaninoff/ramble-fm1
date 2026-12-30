"""Assemble the offline two-core rehearsal from a built linked WASM."""
import argparse
import base64
import package
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build'
WEB = ROOT / 'web'


def build(wasm):
    data = wasm.read_bytes()
    if not data.startswith(b'\0asm') or any(name not in data for name in (b'recv_pulse', b'share', b'reuse', b'line_text')):
        raise ValueError('Expected the linked Session Log WASM')
    font = (BUILD / 'BarlowSemiCondensed-Medium.ttf').read_bytes()
    page = (WEB / 'rehearsal.html').read_text(encoding='utf-8')
    for token, value in {
        '@VERSION@': package.version(),
        '@WASM@': base64.b64encode(data).decode('ascii'),
        '@LOGO@': base64.b64encode((BUILD/'signature.png').read_bytes()).decode('ascii'),
        '@FONT@': base64.b64encode(font).decode('ascii'),
        '@MONO@': base64.b64encode((BUILD/'IBMPlexMono-Medium.ttf').read_bytes()).decode('ascii'),
        '@PUMP@': (WEB / 'pump.js').read_text(encoding='utf-8'),
        '@MAIN@': (WEB / 'rehearsal.js').read_text(encoding='utf-8')+'\n'+(WEB/'decay.js').read_text(encoding='utf-8'),
        '@OFL@': (BUILD / 'OFL.txt').read_text(encoding='utf-8').replace('-->', '-- >'),
    }.items():
        if page.count(token) != 1:
            raise ValueError(f'Expected one {token} in rehearsal template')
        page = page.replace(token, value)
    page+='\n<script type="text/plain">'+(BUILD/'Plex-OFL.txt').read_text(encoding='utf8')+'</script>\n'
    page+='\n<script type="text/plain">'+(BUILD.parent/'LICENSES/Flite.txt').read_text(encoding='utf8')+'</script>\n'
    target = BUILD / 'session' / 'index.html'
    target.parent.mkdir(exist_ok=True)
    target.write_bytes(page.encode('utf-8'))
    return target


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('wasm', type=Path, nargs='?', default=BUILD / 'linked.wasm')
    print(build(parser.parse_args().wasm).relative_to(ROOT))
