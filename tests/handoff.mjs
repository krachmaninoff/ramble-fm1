/* Two independently rendered instruments; neither has a copy of the
   other's bank. Test reply timing against the real audio sample clock. */
import assert from 'node:assert/strict'
import {readFileSync,openSync,writeSync,closeSync} from 'node:fs'
const mod=new WebAssembly.Module(readFileSync('build/linked.wasm'))
const units=[1,2].map(role=>{const c=new WebAssembly.Instance(mod).exports;c.setup(role);return c})
const [a,b]=units
b.color_reply(-2,0);assert.equal(b.status(22),10)
b.color_reply(2,0);assert.equal(b.status(22),1)
const wire=c=>new Uint8Array(c.memory.buffer,c.packet(),c.status(4))
const save=c=>{const n=c.pack();return new Uint8Array(c.memory.buffer,c.storage(),n).slice()}
const before=units.map(save)
const rgb=openSync('build/handoff.rgb','w'),pcm=openSync('build/handoff.pcm','w')
let drops=0,duplicates=0,turns=[],fills=[],duration=[0,0]
const buffer=new Int16Array(2940),screen=new Uint16Array(240*480)
for(let f=0;f<600;f++){
  if(f===9){a.approve();b.approve()}
  if(f===20){assert(a.share());assert(!a.band_fill());b.action(3,1)}
  if(f===30){assert(!b.answer());assert(a.cue())}
  if(f===110){
    assert(!a.answer()&&b.answer());assert(b.answer()&&!b.status(20));assert(b.answer())
    b.color_reply(1,1);assert(b.status(22)===2&&b.status(23)===1)
    assert(b.band_fill()&&!b.band_fill());assert(b.status(26)===3)
  }
  if(f===125)assert(units.every(c=>c.status(25)===3)&&!b.status(26))
  if(f===176)for(const c of units){assert.equal(c.creator(0),0);assert.equal(c.performer(0),1);assert.equal(c.row(0),1)}
  if(f===180)assert(b.share())
  if(f===200){assert(a.answer());a.color_reply(2,2)}
  if(f===250){
    for(const c of units){assert.equal(c.creator(0),1);assert.equal(c.performer(0),0);assert.equal(c.row(0),0)}
    assert(a.queue_break());assert(a.answer());a.color_reply(-1,1)
  }
  if(f===390)assert(a.status(20)&&!a.status(3)&&!b.status(3))
  if(f===540){assert(!a.status(20));assert.equal(a.status(21),4);assert(b.band_fill())}
  if(f<546){
    b.ping()
    if(f%7===0||f===110||f===111)drops++
    else{
      wire(a).set(wire(b));assert(a.recv_from(2));
      if(f%11===0)drops++
      else {wire(b).set(wire(a));assert(b.recv_pulse());assert(!b.recv_pulse());duplicates++}
    }
  }
  for(const [ch,c] of units.entries()){
    for(let i=0;i<1470;i+=147){const block=new Float32Array(c.memory.buffer,c.render(147),147)
      for(let j=0;j<147;j++)buffer[2*(i+j)+ch]=block[j]*30000}
    if(c.status(27)===2){
      assert.equal(c.status(12),2);assert(c.state(32)>=8||c.state(32)===0)
      duration[ch]++;if(!fills.includes(ch))fills.push(ch)
    }
    if(c.status(21)&&c.status(3)&&f<546){const id=c.status(12)+':'+ch+':'+c.status(28);if(!turns.includes(id))turns.push(id)}
    const p=new Uint16Array(c.memory.buffer,c.draw(Math.round(f*1000/30)),57600)
    for(let y=0;y<240;y++)screen.set(p.subarray(y*240,(y+1)*240),y*480+ch*240)
  }
  writeSync(rgb,screen);writeSync(pcm,buffer)
}
closeSync(rgb);closeSync(pcm)
assert.deepEqual(turns,['1:1:2','2:0:3','6:0:2']);assert.deepEqual(fills,[0,1])
assert(duration.every(n=>n>=35&&n<=37))
for(const [ch,c] of units.entries()){
  assert(c.status(2)&&c.state(0)&&!c.status(20)&&!c.status(25)&&!c.status(26))
  assert.deepEqual(save(c),before[ch]);assert(!c.answer()&&!c.band_fill())
}
console.log(`Reply relay: ${turns.join(', ')}, both fills, break held, ${drops} drops, ${duplicates} duplicates; projects identical`)
