"""Stage both standalone players, references and notices for GitHub Pages."""
import json
from pathlib import Path
import tempfile

from package import version
from preflight import check_player


def stage():
    build = Path('build')
    site = build / 'pages'
    meta = json.loads(Path('fmhub.json').read_bytes())
    if meta.get('play') != 'https://krachmaninoff.github.io/ramble-fm1/':
        raise SystemExit('Check the public player address against the Pages project')
    for folder, module in [('player','core'), ('session','linked')]:
        check_player(build / folder, build / (module + '.wasm'), version())
    player = (build / 'player/index.html').read_bytes()
    link = b'href="../session/index.html"'
    if player.count(link) != 1 or b'id="keybed"' not in player or b'@PANEL_CSS@' in player:
        raise SystemExit('Rebuild the FM-1 player with the Session link')
    # The online instrument lives at the project root instead of in player/.
    references={}
    for name in ('RAMBLE.pdf','RAMBLE-Cheat-Sheet.pdf'):
        href=('href="../'+name).encode()
        if href not in player:raise SystemExit('Missing guide link: '+name)
        player=player.replace(href,('href="'+name).encode())
        references[name]=(Path('docs')/name).read_bytes()
    public = {
        **references,
        'index.html': player.replace(link, b'href="session/index.html"'),
        'session/index.html': (build / 'session/index.html').read_bytes(),
        'LICENSE': Path('LICENSE').read_bytes(),
        'NOTICES.md': Path('NOTICES.md').read_bytes(),
    }
    for name in ('Plex.txt', 'Barlow.txt', 'Flite.txt'):
        public['LICENSES/'+name] = (Path('LICENSES') / name).read_bytes()
    if site.is_symlink() or site.resolve() != Path.cwd() / site:
        raise SystemExit('Unexpected Pages output path')
    if site.exists():
        for path in site.rglob('*'):
            name = path.relative_to(site).as_posix()
            if (path.is_symlink() or path.resolve()!=Path.cwd()/path or
                    name not in public.keys() | {'session','LICENSES'} or
                    (path.is_file() and path.stat().st_nlink!=1)):
                raise SystemExit(f'Unexpected file in Pages output: {name}')
    site.mkdir(exist_ok=True)
    for name, data in public.items():
        path = site / name
        path.parent.mkdir(exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
            f.write(data)
        Path(f.name).replace(path)
    print(f'RAMBLE {version()}: {len(public)} public files in {site} for {meta["play"]}')


if __name__ == '__main__':
    stage()
