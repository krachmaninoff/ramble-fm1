"""Link FM-1 firmware and optionally create a development or release package."""
import hashlib
import io
import os
import re
from pathlib import Path
from platform import machine
import subprocess
import sys
import tarfile
import urllib.request
import zipfile

VERSION = '23.1.8-5'
ASSET = f'pi32v2-llvm-{VERSION}-windows-x64.zip'
DIGEST = '4e83aa1ee27a476dcadaeb293aaf999e3b7954d74b9c4e69ff78d6b14cb7824f'
LINUX_ASSET = f'pi32v2-llvm-{VERSION}-linux-x64.tar.xz'
LINUX_DIGEST = '2263abc2e20d76c1050af14a5896f8b7d9e23c957fc85d4b1e3156a434d41567'
OUT = Path('build/target')


def compiler_archive(asset, digest):
    cache = OUT / asset
    if not cache.exists():
        url = f'https://github.com/tidelands/pi32v2-llvm/releases/download/pi32v2-{VERSION}/{asset}'
        with urllib.request.urlopen(url, timeout=90) as response:
            data = response.read(116000000)
    else:
        data = cache.read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise SystemExit('pi32v2 compiler archive checksum mismatch')
    if not cache.exists():
        cache.write_bytes(data)
    return data


def compiler():
    if os.name != 'nt':
        if os.environ.get('FM1B_OPEN_TC'):
            return Path(os.environ['FM1B_OPEN_TC']).expanduser() / 'clang'
        if sys.platform != 'linux' or machine() != 'x86_64':
            raise SystemExit('Set FM1B_OPEN_TC to the pi32v2 LLVM bin directory on this platform')
        data = compiler_archive(LINUX_ASSET, LINUX_DIGEST)
        with tarfile.open(fileobj=io.BytesIO(data), mode='r:xz') as archive:
            clang, = [name for name in archive.getnames() if name.endswith('/bin/clang')]
            archive.extractall(OUT, filter='data')
        return OUT / clang
    data = compiler_archive(ASSET, DIGEST)
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        clang, = [name for name in archive.namelist() if name.endswith('/bin/clang.exe')]
        archive.extractall(OUT)
    return OUT / clang


def loader_source(base, product):
    # Keep upstream pristine. Refuse to apply a partial overlay on API drift.
    original = base / 'bsp/loader/loader.c'
    text = original.read_text(encoding='utf-8')
    edits = [
        ('#include "fm1_flash.h"', '#include "fm1_flash.h"\n#include "flash_policy.h"'),
        ('if (ldr_session() == 0)', 'if (ramble_flash_known(fl_jedec_ram()) && ldr_session() == 0)'),
    ]
    if product:
        edits.append(('#define FELUCCA_ID "ota-FM-1_900"', f'#define FELUCCA_ID "ota-{product}"'))
    for before, after in edits:
        if text.count(before) != 1:
            raise SystemExit('Loader contract changed; inspect before building')
        text = text.replace(before, after)
    path = OUT / 'loader_checked.c'
    path.write_text('/* RAMBLE: added flash identity gate before update session. */\n' + text,
                    encoding='utf-8')
    return path


def verify_link(base, cc, product):
    sys.path.insert(0, str(base / 'tools'))
    import build as platform
    platform.APP = Path('board').resolve()
    platform.OUT = OUT.resolve()
    platform.OPEN = True
    platform.LAYOUT = platform.memory_regions((base / 'device/app.ld').read_text(encoding='utf-8'))
    platform.CONF.update(usb_host=True, midi_stamp=True)

    def dump(name, *args):
        return subprocess.check_output([cc.with_name('llvm-objdump' + cc.suffix), *args,
                                        OUT / (name + '.elf')], text=True)

    def symbol(table, name):
        matches = re.findall(r'^([0-9a-f]+) .*\s' + name + r'$', table, re.M)
        if len(matches) != 1:
            raise SystemExit(f'Expected unique {name}')
        return int(matches[0], 16)

    loader = dump('loader', '-t')
    if (symbol(loader, '_start') != platform.LOADER_LOAD or
            symbol(loader, '_bss_end') > platform.LOADER_LOAD + 0x14000):
        raise SystemExit('Loader RAM bounds failed')
    for line in dump('loader', '-h').splitlines():
        fields = line.split()
        if len(fields) >= 4 and fields[1] in ('.symtab', '.strtab', '.shstrtab') and fields[3] == '00000000':
            continue
        if len(fields) >= 4 and fields[0].isdigit() and fields[1] not in ('.text', '.bss'):
            raise SystemExit(f'Unexpected loader section {line}')
    syms = dump('ramble', '-t')
    image = bytearray()
    for section, label in [('.text', '_start'), ('.ram_text', '_rt_load'), ('.data', '_data_load')]:
        offset = symbol(syms, label) - platform.APP_XIP
        if offset < len(image) or offset % 4 or offset >= platform.APP_SLOT:
            raise SystemExit(f'Bad section address {label}')
        blob = OUT / (section[1:] + '.section')
        subprocess.run([cc.with_name('llvm-objcopy' + cc.suffix), '-O', 'binary', '-j', section,
                        OUT / 'ramble.elf', blob], check=True)
        image.extend(b'\xff' * (offset - len(image)))
        image.extend(blob.read_bytes())
    image.extend(b'\xff' * (-len(image) % 4))
    def dis(*args):
        return platform.open_dis(dump('ramble', '-d', '--mcpu=r3', *args), syms)
    assembly = dis()
    errors, notes = platform.check(bytes(image), syms, assembly, dis('-j', '.ram_text'))
    if platform.mul64_near_loads(assembly):
        errors.append('Unsafe pi32v2 multiply/load sequence; inspect before packaging')
    print(*notes, sep='\n')
    if errors:
        raise SystemExit('\n'.join(errors))
    print('Validated application bytes:', len(image), hashlib.sha256(image).hexdigest())
    raw = OUT / 'loader.section'
    subprocess.run([cc.with_name('llvm-objcopy' + cc.suffix), '-O', 'binary', '-j', '.text',
                    OUT / 'loader.elf', raw], check=True)
    payload = raw.read_bytes()
    if product and b'ota-' + product.encode() + b'\0' not in payload:
        raise SystemExit('Wrong loader identity')
    if not payload or len(payload) != symbol(loader, '_image_end') - platform.LOADER_LOAD:
        raise SystemExit('Loader extraction does not match linked region')
    ota = platform.ldr_wrap(payload)
    print('Wrapped loader:', len(ota), hashlib.sha256(ota).hexdigest())
    return bytes(image), ota


if __name__ == '__main__':
    import argparse
    import package, typeface
    parser = argparse.ArgumentParser()
    parser.add_argument('--probe',choices=['wifi','ble'],help='link and measure only, no installable artifact')
    parser.add_argument('--session',action='store_true',help='local experimental WLAN package for simulation')
    parser.add_argument('--release', action='store_true', help='stage the tagged Session firmware for attestation')
    args=parser.parse_args()
    if args.release:
        package.release_version(os.environ.get('RAMBLE_RELEASE_TAG', ''))
        args.session = True
    if args.session and args.probe:parser.error('choose one profile')
    probe='wifi' if args.session else args.probe
    product=package.PRODUCT
    if probe:OUT=OUT/probe
    OUT.mkdir(parents=True, exist_ok=True)
    defines = []
    if product:
        package.privacy_check()
        package.check_id(product, package.catalog())
        defines = [f'-DFELUCCA_ID="{product}"', '-DFELUCCA_USB_PRODUCT="RAMBLE FM-1"',
                   '-DFELUCCA_USB_MANUFACTURER="RAMBLE"']
    base = Path('build/fm1-base')
    link=['-DRAMBLE_LINK=1'] if probe=='wifi' else []
    if link:defines.extend([*link,'-DFM1B_WIFI=1','-DFM1B_WIFI_OWN=1','-DFM1_RF_WIFI_IQ=1','-DFM1B_WIFI_AP=1',f'-I{base}/wifi'])
    if probe:defines.extend(['-DFM1B_BLE=1','-DFM1B_BLE_OWN=1',f'-I{base}/bt/ble',f'-I{base}/bt/br'])
    if probe=='ble':defines.extend(['-DFM1B_BLE_CENTRAL=1','-DFM1B_BLE_MIDI_TIME=1','-DBLE_LL_ENC=1','-DBLE_SMP_LEGACY=1'])
    for repo, pin in [(base, '866a9008dd8782e75dfed58e2577154357c6cc44'),
                      (base / 'bsp', 'c29b16931fa017a0ec4ede14c96d4176b1fa294f')]:
        git = ['git', '-C', repo]
        if subprocess.check_output(git + ['rev-parse', 'HEAD'], text=True).strip() != pin:
            raise SystemExit(f'Expected {pin} in {repo}')
        if subprocess.check_output(git + ['status', '--porcelain']):
            raise SystemExit(f'Unexpected changes in {repo}')
    if probe:
        (OUT/'ble_rf_tables.h').write_bytes((base/'bsp/chip/ble_rf_tables_v15.h').read_bytes())
        nested=OUT;OUT=Path('build/target');cc=compiler();OUT=nested
    else:cc = compiler()
    typeface.build()
    subprocess.run([cc, '--version'], check=True)

    sources=['speech','core','screen','sampler','mixer','pattern','morph','scope']+(['duet'] if link else [])
    for source in sources:
        subprocess.run([cc, '-target', 'pi32v2', '-mcpu=r3', '-std=c11', '-O2' if source in ('speech','sampler','mixer') else '-Os',
                        '-ffreestanding', '-ffp-contract=off', '-ffunction-sections', '-Wall', '-Wextra', '-Werror',
                        '-DBOARD=1', *link, '-Ibuild','-Isrc','-Iboard',f'-I{base}/include','-DFM1B_USB_HOST=1','-DFM1B_TRS=1','-DFM1B_MIDI_STAMP=1', f'-I{OUT}', '-c', f'src/{source}.c', '-o', OUT / f'{source}.o'], check=True)
    subprocess.run([sys.executable, base / 'tools/gen_font.py', OUT / 'felucca_font.h'],
                   env=dict(os.environ, X0X_FONTSET='terminus'), check=True)
    includes = [base / d for d in ('bsp/chip', 'bsp/boards/fm1', 'device', 'include', 'lib')]
    # Keep upstream untouched. Use black on the platform's fault page as well.
    main=(base/'device/main_fm1.c').read_text(encoding='utf8')
    fault='lcd_fill(0, 0, 240, 240, RGB(160, 0, 0));'
    if main.count(fault)!=1:raise SystemExit('Inspect platform fault screen before building')
    (OUT/'main_fm1.c').write_text(main.replace(fault,'lcd_fill(0, 0, 240, 240, C_BLACK);'),encoding='utf8')
    (OUT/'unity.c').write_bytes((base/'device/unity.c').read_bytes())
    subprocess.run([cc, '-target', 'pi32v2', '-mcpu=r3', '-Os', '-ffunction-sections',
                    '-ffreestanding', '-fno-builtin', '-ffp-contract=off', '-Wall', '-Wno-unused-function',
                    *defines, '-DBOARD=1', '-DAPP_VERSION="'+package.version()+'"', '-DFM1B_USB_HOST=1', '-DFM1B_MIDI_STAMP=1',
                    '-Iboard', '-Isrc', f'-I{OUT}', *[f'-I{p}' for p in includes],
                    '-c', OUT/'unity.c', '-o', OUT / 'unity.o'], check=True)
    subprocess.run([cc, '-target', 'pi32v2', '-mcpu=r3', '-Os', '-ffunction-sections',
                    '-ffreestanding', '-fno-builtin', '-Wall', '-Wno-unused-function',
                    '-DLDR_SLOT_SWITCH=1', '-Isrc', f'-I{base}/bsp/loader',
                    *[f'-I{p}' for p in includes[:2]], '-c', loader_source(base, product),
                    '-o', OUT / 'loader_checked.o'], check=True)
    for asm in ('chip/crt0', 'chip/fm1_vec', 'chip/fm1_isr', 'loader/crt0_ldr'):
        subprocess.run([cc, '-target', 'pi32v2', '-c', base / 'bsp' / (asm + '.S'),
                        '-o', OUT / (Path(asm).name + '.o')], check=True)
    for image, script, objects in [
        ('loader', 'bsp/loader/loader.ld', ['crt0_ldr', 'loader_checked']),
        ('ramble', 'device/app.ld', ['crt0', 'fm1_vec', 'fm1_isr', 'unity', *sources]),
    ]:
        elf = OUT / (image + '.elf')
        subprocess.run([cc.with_name('ld.lld' + cc.suffix), '--gc-sections', '-e', '_start',
                        '-T', base / script, *[OUT / (obj + '.o') for obj in objects],
                        '-Map', elf.with_suffix('.map'), '-o', elf], check=True)
        subprocess.run([cc.with_name('llvm-size' + cc.suffix), '-A', '-x', elf], check=True)
    image, ota = verify_link(base, cc, product)
    if product and not args.probe:
        import build as platform
        artifact = package.make(platform, product, image, ota)
        subprocess.run(['node', 'tests/mflasher.mjs', artifact], check=True)
        if args.release:
            package.stage_release(artifact)
