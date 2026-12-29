// Offline compatibility check. Only the format module is used; no device APIs.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFileSync} from 'node:fs';
import {basename} from 'node:path';
import {createHash} from 'node:crypto';

const git = (...args) => execFileSync('git', ['-C','build/m-flasher',...args], {encoding:'utf8'}).trim();
assert.equal(git('rev-parse','HEAD'), '018e3de02f7395f576a5b49f183102e045d09535');
assert.equal(git('status','--porcelain'), '');
const {parsePackage, packageFlash, crc16, appFilesStatus, appTable, appRead, BOOT_AREA} =
    await import('../build/m-flasher/web/lib/formats.js');
const {identify} = await import('../build/m-flasher/web/lib/firmware.js');
const raw = new Uint8Array(readFileSync(process.argv[2]));
const digest = createHash('sha256').update(raw).digest('hex');
const version = process.env.RAMBLE_RELEASE_TAG?.slice(1) ?? readFileSync('VERSION','utf8').trim();
if (process.argv.length === 3) {
    assert.equal(basename(process.argv[2]), `RAMBLE-development-${digest.slice(0,12)}.fwsc`);
} else {
    assert.equal(process.argv.length, 5);
    assert.equal(process.argv[3], '--expected-sha256');
    assert.equal(basename(process.argv[2]), `RAMBLE-${version}.fwsc`);
    assert.equal(digest, process.argv[4], 'Package differs from the tested firmware');
}
const parsed = parsePackage(raw);
assert.equal(parsed.identity, 'FM-1_62873104');
assert.equal(parsed.model, 'FM-1');
assert.deepEqual(Object.keys(parsed.files), ['flash.bin','ota.bin']);
assert.equal(parsed.resources.length, 0);
const flash = packageFlash(parsed);
assert.equal(flash.length, 0x93000);
// Published packing constant in the pinned fm1pkg_make.py; no device access.
const packing = 0x980f;
assert.equal(appFilesStatus(flash, packing), 'OK');
const application = appTable(flash, packing).find(entry => entry.name === 'app.bin');
assert.equal(application.addr, 0x120);
assert.equal(application.len, 0x8dfbc);
const image = appRead(flash, BOOT_AREA, application.addr, application.len, packing);
assert.deepEqual([...image.slice(0,4)], [4,129,128,0]);
const detected = identify(image, flash.length, ['FM-1']);
assert.deepEqual(detected.firmwareModels, ['FM-1']);
assert.equal(detected.firmwareText, 'RAMBLE '+version);
assert.ok(Buffer.from(image).includes(`${parsed.identity}\0`));
console.log(detected);
const loader = parsed.files['ota.bin'];
assert.equal(loader.type, 100);
assert.equal(crc16(loader.data), loader.crc);
assert.ok(loader.data.length > 64);
const header = new DataView(loader.data.buffer, loader.data.byteOffset, loader.data.byteLength);
for (const base of [0,32]) {
    assert.equal(header.getUint16(base,true), crc16(loader.data.subarray(base+2,base+32)));
    assert.equal(Buffer.from(loader.data.slice(base+16,base+31)).toString(), 'usb_hid_ota.bin');
}
assert.equal(header.getUint16(2,true), crc16(loader.data.subarray(32)));
assert.equal(header.getUint32(4,true), 32);
assert.equal(header.getUint32(8,true), loader.data.length-32);
assert.equal(header.getUint32(40,true), 0x1c0a800);
assert.ok(header.getUint32(36,true) <= 0x14000);
const broken = raw.slice();
broken[0x420] ^= 1;
assert.throws(() => packageFlash(parsePackage(broken)), /CRC/);
console.log(`M-Flasher format check: ${parsed.identity}, ${flash.length} flash bytes, ${loader.data.length} loader bytes, SHA-256 ${digest}`);
