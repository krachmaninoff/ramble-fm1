"""Build standalone players without embedding the compiler's local debug paths."""
import base64, json, subprocess
from pathlib import Path
import rehearsal, typeface
from preflight import check_player


def build(cc,core,version,linked=False):
    out=Path('build');web=Path('web')
    target=out/('linked.wasm' if linked else 'core.wasm')
    exports='init action draw render right_output pack unpack storage state notice'.split()
    sources=[*core,'src/wasm.c']
    if linked:
        exports+='setup approve panel cue packet ping recv_pulse status'.split()
        sources.extend(['-DRAMBLE_LINK','src/duet.c','tests/linked.c'])
    subprocess.run([*cc,'-target','wasm32-freestanding','-nostdlib','-fno-builtin','-g0',
                    '-Wl,--strip-all','-Wl,--no-entry','-Wl,--export-memory',
                    *['-Wl,--export='+k for k in exports],*sources,'-o',target],check=True)
    if linked:
        rehearsal.build(target)
    else:
        def encoded(path):return base64.b64encode(path.read_bytes()).decode('ascii')
        player=out/'player';player.mkdir(exist_ok=True)
        html=(web/'index.html').read_text(encoding='utf8')
        for part in ['worker','pump','main']:
            source=(web/(part+'.js')).read_text(encoding='utf8')
            if part=='main':
                for module in ('panel.js','decay.js'):
                    source+='\n'+(web/module).read_text(encoding='utf8')
            html=html.replace('@'+part.upper()+'@',source)
        html=html.replace('@PANEL_CSS@',(web/'panel.css').read_text(encoding='utf8'))
        html=html.replace('@VERSION@',version).replace('@WASM@',encoded(target))
        html=html.replace('@LOGO@',encoded(out/'signature.png'))
        html=html.replace('@EXAMPLES@',json.dumps([encoded(out/f'Example-{j:02}.rmb') for j in range(1,17)]))
        for path,lic,token in [(typeface.face,typeface.license_file,'@FONT@'),(typeface.mono,typeface.mono_license,'@MONO@')]:
            html=html.replace(token,encoded(path))+'\n<script type="text/plain">'+lic.read_text(encoding='utf8')+'</script>\n'
        html+='\n<script type="text/plain">'+Path('LICENSES/Flite.txt').read_text(encoding='utf8')+'</script>\n'
        (player/'index.html').write_text(html,encoding='utf8')
    check_player(out/('session' if linked else 'player'),target,version)
