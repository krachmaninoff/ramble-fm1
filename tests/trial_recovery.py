# /// script
# requires-python = ">=3.12"
# dependencies = ["pillow==13.0.0"]
# ///
"""Offline virtual NOR trial. No options: pinned 0.5.2 RC1. --candidate: RMB3."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import io
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zipfile
import zlib

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
FW = ROOT / 'build/candidates/0.5.2-rc.1/RAMBLE-0.5.2-rc.1.fwsc'
FW_SHA = '8e7673d1a259dc76e96c89d9e7c8d434db94801143c4b760cc5ea8b89485b0f6'
ZIP = ROOT / 'build/boot/emu.zip'
ZIP_SHA = '14ca098ffc15d402d654a380d520bc8560607b62c71a336d8e29a52fe9aff7df'
A, BANK, PAGE = 0x97000, 33 * 4096, 256
B = A + BANK
# RC1 RGB footer crops (0,218)-(240,240), verified on the emulator LCD.
SAVED = 'f0d1bc5b7a8c016d7fd7b91307d2a9b1423b840c48fc6733da052755a0a359ce'
FAILED = 'e7fe3228d8391813d88c308e6c9ead473dd3ba1002095a90308931af8b101533'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def prepare(fw, digest):
    data = ZIP.read_bytes()
    require(sha(data) == ZIP_SHA, 'Cached emulator mismatch')
    require(sha(fw.read_bytes()) == digest, 'Firmware mismatch')
    root = ROOT / 'build/recovery'
    root.mkdir(exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix=digest[:12] + '-', dir=root))
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        member, = [p for p in archive.namelist() if Path(p).name == 'fm1-live.exe']
        (out / 'fm1-live.exe').write_bytes(archive.read(member))
    return out


def edit(note):
    return ','.join(event for i, key in enumerate(('EDIT', note, 'EDIT', 'SAVE'))
                    for event in (f'{1700+i*200}:{key}', f'{1790+i*200}:{key}^'))


def shot(out, fw, chip, rows, name, before=None, keys='', cut=None):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith('FM1_')}
    # Even on reboot use scripted input: otherwise --shot injects notes and PLAY.
    env.update(FM1_BENCH_KEYS=keys or '1700:HOME^', FM1_NO_PLAY='1')
    if cut is not None:
        env['FM1_FLASH_CUT'] = str(cut)
    # Leave cold boots untouched through the extended signature. Scripted
    # edits still skip it at 1700 ms; sample their transient SAVE result.
    # --shot starts at power-on, before app_ui_init starts the LCD clock.
    ms = 3000 if keys or fw == FW else 9200
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        (Path(tmp) / 'work').mkdir()
        flash = Path(tmp) / 'virtual.bin'
        if before is not None:
            flash.write_bytes(before)
        run = subprocess.run([out / 'fm1-live.exe', '--fwsc', fw, '--flash-chip', chip,
                              '--midi', 'none', '--flash', flash, '--shot', str(ms), '--lcd-only'],
                             cwd=tmp, env=env, capture_output=True, timeout=100, check=True)
        log = (run.stdout + run.stderr).decode(errors='replace')
        ops = re.search(r'flash: (\d+) erases / programs(?:, power cut at op (\d+))?', log)
        require(ops and 'halt:' not in log and 'virtual.bin:' not in log, log)
        after = flash.read_bytes()
        require(len(after) == 1 << 20, 'Invalid NOR size')
        with Image.open(Path(tmp) / 'work/lcd.ppm') as lcd:
            require(lcd.size == (240, 240), 'Invalid LCD')
            png = f'{chip}-{name}.png'
            lcd.save(out / png)
            # Cold boot and SAVE can fall on different scanlines. Compare
            # every glyph's RGB channel coverage across those exposures.
            # Retain exact RGB hashes for the pinned, static RC1 display.
            def label_hash(bounds):
                raw = lcd.crop(bounds).tobytes()
                return sha(raw if fw == FW else raw.translate(bytes([0]+[255]*255)))
            phrase = label_hash((8, 54, 233, 78))
            footer = label_hash((0, 218, 240, 240))
    observed = int(ops[2]) if ops[2] else None
    rows[name] = dict(ms=ms, keys=env['FM1_BENCH_KEYS'], cut=cut, observed_cut=observed,
                      ops=int(ops[1]), before=sha(before) if before else None, after=sha(after),
                      lcd=png, phrase=phrase, footer=footer)
    require(observed == cut, f'{name}: cut {cut} not confirmed: {ops[0]}')
    return after


def fingerprint(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def check_commit(nor, base, generation, current, parent):
    magic, seq, size, check = struct.unpack_from('<4I', nor, base)
    value = 2166136261
    for word in (magic, seq, size):
        value = ((value ^ word) * 16777619) & 0xffffffff
    require(magic == (0x33424d52 if current else 0x32424d52) and seq == generation and check == value,
            'Invalid commit')
    require(4 < size <= 134800, 'Invalid project size')
    payload = nor[base + PAGE:base + PAGE + size]
    crc = zlib.crc32(payload[:-4])
    require(crc == int.from_bytes(payload[-4:], 'little'), 'Bad project CRC')
    if current:
        intent = nor[base + 16:base + 176]
        words = struct.unpack('<40I', intent)
        require(words[:6] == (0x33504d52, base, seq, size, parent, crc) and
                fingerprint(intent[:-4]) == words[-1], 'Bad intent or lineage')
        stride = 128
        while stride * 33 < size:
            stride *= 2
        blocks = [fingerprint(payload[i:i+stride]) for i in range(0, size, stride)]
        require(list(words[6:-1]) == blocks + [0] * (33-len(blocks)), 'Intent differs from project')
    require(not (set(nor[base + (176 if current else 16):base + PAGE]) - {255}) and
            not (set(nor[base + PAGE + size:base + BANK]) - {255}), 'Nonempty slack')
    return size, crc


def interrupted(before, clean, base, operations, n):
    # This fixture fits in the first half-sector. Generation 3 recycles A;
    # the emulator erases/programs half of op n and ignores subsequent writes.
    expected = bytearray(before)
    for i, (kind, offset, length) in enumerate(operations[:n], 1):
        start = base + offset
        end = start + (length // 2 if i == n else length)
        expected[start:end] = b'\xff' * (end - start) if kind == 'erase' else clean[start:end]
    return expected


def trial(out, fw, current, chip, result):
    rows = result['shots']

    def run(*args):
        return shot(out, fw, chip, rows, *args)

    def reboot(name, nor, reference):
        same = run(name, nor) == nor and rows[name]['ops'] == 0
        require(same, f'{name}: modified NOR on boot')
        require(rows[name]['phrase'] == rows[reference]['phrase'], f'{name}: wrong LCD phrase')

    factory = before = run('factory')
    require(rows['factory']['ops'] == 0 and before[A:B+BANK] == b'\xff' * (2*BANK), 'Dirty baseline')
    phrases = {rows['factory']['phrase']}
    parent = 0
    for gen, base in enumerate((A, B, A), 1):
        control = f'gen{gen}'
        keys = edit(f'N{gen-1}')
        clean = run(control, before, keys)
        size, parent = check_commit(clean, base, gen, current, parent)
        require(clean[:base] == before[:base] and clean[base+BANK:] == before[base+BANK:],
                f'{control}: write outside target bank')
        # A new build may have new typography. Calibrate on a verified save;
        # keep the exact historical footer assertions for the pinned RC1.
        saved = rows['gen1']['footer'] if current else SAVED
        require(rows[control]['footer'] == saved != rows['factory']['footer'], f'{control}: save notice')
        require(rows[control]['phrase'] not in phrases, 'Indistinguishable control')
        phrases.add(rows[control]['phrase'])
        reboot(control + '-boot', clean, control)
        operations = [('erase', 0, 4096)] if gen == 3 else []
        if current:
            operations.append(('prepare', 16, 160))
        operations.extend(('page', PAGE + p, min(PAGE, size-p)) for p in range(0, size, PAGE))
        operations.append(('commit', 0, 16))
        require(rows[control]['ops'] == len(operations), f'{control}: unexpected flash operations')
        if gen == 1:
            require(PAGE + size <= 2048, 'Fixture no longer fits half an erase')
            first = before = clean
            continue

        for n, (kind, offset, length) in enumerate(operations, 1):
            name = f'{control}-cut{n}'
            case = dict(name=name, op=kind, address=hex(base+offset), length=length, prior=gen-1)
            result['cuts'].append(case)
            torn = run(name, before, keys, n)
            expected = interrupted(before, clean, base, operations, n)
            require(torn != before and torn == expected, f'{name}: unexpected torn NOR')
            reboot(name + '-boot', torn, f'gen{gen-1}')
            case['prior_recovered'] = True
            retry = name + '-retry'
            retried = run(retry, torn, keys)
            require(rows[retry]['phrase'] == rows[control]['phrase'], f'{name}: edit not applied')
            if retried == torn and rows[retry]['ops'] == 0 and rows[retry]['footer'] != saved:
                require(current or rows[retry]['footer'] == FAILED, 'Expected SAVE FAILED')
                case['retry'] = 'read-only' if current else 'read-only: SAVE FAILED'
            elif retried == clean and rows[retry]['footer'] == saved:
                reboot(retry + '-boot', retried, control)
                case['retry'] = 'saved and reopened'
            else:
                raise ValueError(f'{name}: unsafe or inconclusive retry')
            writable = kind != 'prepare' if current else kind == 'erase'
            require(writable == (retried == clean), f'{name}: unexpected retry policy')
        before = clean

    for name, seed, address, reference, target in (
        ('foreign-header', factory, A, 'factory', 'gen1'),
        ('foreign-tail', first, B + BANK - 1, 'gen1', 'gen2'),
    ):
        # Also test an apparently blank inactive bank with only its last byte occupied.
        foreign = seed[:address] + b'\x5a' + seed[address+1:]
        reboot(name + '-boot', foreign, reference)
        after = run(name, foreign, rows[target]['keys'])
        unchanged = after == foreign and rows[name]['ops'] == 0
        result['foreign'][name] = dict(address=hex(address), unchanged=unchanged)
        require(unchanged, f'{name}: foreign NOR modified')
        require(rows[name]['phrase'] == rows[target]['phrase'] and rows[name]['footer'] != saved and
                (current or rows[name]['footer'] == FAILED), f'{name}: edit missing or misleading notice')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--candidate', type=Path, help='local RMB3 .fwsc under build/')
    parser.add_argument('--sha256', help='expected candidate digest (default: pin at start)')
    args = parser.parse_args()
    current = args.candidate is not None
    fw = args.candidate.resolve() if current else FW
    require(fw.is_relative_to(ROOT / 'build') and fw.suffix == '.fwsc', 'Expected local build/*.fwsc')
    digest = sha(fw.read_bytes()) if current else FW_SHA
    require(not args.sha256 or args.sha256.lower() == digest, 'SHA-256 mismatch')
    out = prepare(fw, digest)
    evidence = out / 'results.json'
    print(evidence.relative_to(ROOT), flush=True)
    chips = {chip: dict(cuts=[], foreign={}, shots={}) for chip in ('p25q80', 'uc25hq80')}
    report = dict(firmware=fw.relative_to(ROOT).as_posix(), firmware_sha256=digest,
                  journal='RMB3' if current else 'RMB2',
                  emulator='fm1-live v0.6.1', archive_sha256=ZIP_SHA,
                  exe_sha256=sha((out / 'fm1-live.exe').read_bytes()), chips=chips)
    with ThreadPoolExecutor(max_workers=2) as pool:
        jobs = {chip: pool.submit(trial, out, fw, current, chip, result) for chip, result in chips.items()}
        for chip, job in jobs.items():
            result = chips[chip]
            try:
                job.result()
                result['checks_passed'] = True
            except Exception as exc:
                result.update(checks_passed=False, error=repr(exc))
            recovered = sum(c.get('prior_recovered', False) for c in result['cuts'])
            blocked = sum(c.get('retry', '').startswith('read-only') for c in result['cuts'])
            print(chip, result.get('error', 'checks passed'), 'recovered:', recovered,
                  'read-only:', blocked, 'foreign:', result['foreign'], flush=True)
    report['firmware_unchanged'] = sha(fw.read_bytes()) == digest
    evidence.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    return 0 if report['firmware_unchanged'] and all(c['checks_passed'] for c in chips.values()) else 1


if __name__ == '__main__':
    raise SystemExit(main())
