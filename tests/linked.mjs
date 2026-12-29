import assert from 'node:assert/strict'
import {readFileSync,openSync,writeSync,closeSync} from 'node:fs'
const mod=new WebAssembly.Module(readFileSync('build/linked.wasm'))
const [a,b]=[1,2].map(role=>{const c=new WebAssembly.Instance(mod).exports;c.setup(role);return c})
const wire=c=>new Uint8Array(c.memory.buffer,c.packet(),c.status(4))
const text=(c,i)=>new TextDecoder().decode(new Uint8Array(c.memory.buffer,c.line_text(i),65)).split('\0')[0]
assert.notEqual(a.memory,b.memory)
assert(!a.share()&&!b.share())
const phrase='CATCH THE LIGHT'
function latest(count,verb,creator,performer,bar,words=phrase){
  for(const c of [a,b]){
    assert(c.status(5)===count&&c.verb(0)===verb&&c.creator(0)===creator)
    assert(c.performer(0)===performer&&c.row(0)===bar&&text(c,0)===words)
  }
}
const rgb=openSync('build/linked.rgb','w'),pcm=openSync('build/linked.pcm','w')
let q=[],dropped=0,stale=0,serial=0
const buffer=new Int16Array(2*1470),screen=new Uint16Array(240*480)
for(let frame=0;frame<390;frame++){
  if(frame===20){a.approve();b.approve()}
  if(frame===32){
    assert(a.status(1)&&b.status(1)&&!a.status(5)&&!b.status(5))
    assert(a.status(6)===0&&b.status(6)===1&&a.status(7)===1&&b.status(7)===1)
    assert(a.share()&&a.status(8))
  }
  if(frame===40){
    latest(1,1,0,-1,-1)
    assert(!a.state(0)&&!b.state(0)&&a.cue())
  }
  if(frame===58){
    assert(b.reuse()===3&&!b.status(8)&&!b.state(0))
    assert(b.status(9)===1&&b.status(10)===12&&b.state(2)===2)
  }
  if(frame===76){assert(b.share()&&b.status(8));latest(1,1,0,-1,-1)}
  if(frame===110){latest(2,2,0,0,0);b.panel(0);b.action(23,1)} // SONG
  if(frame===120)b.action(5,1) // select row 2
  if(frame===132){b.action(14,1);assert(b.status(9)===2)} // explicitly assign copy
  if(frame===150){b.action(23,1);b.panel(1)}
  if(frame===180)latest(3,2,0,1,1)
  if(frame===205){assert(a.scroll(1)===1);b.panel(0);b.action(9,33);assert(!b.share()&&!b.status(8))}
  if(frame===230){assert(a.scroll(-1)===0);b.action(2,1);b.panel(1)}
  if(frame===254)latest(4,2,0,0,0)
  if(frame===260)assert(b.share()) // explicit permission for changed phrase
  if(frame===272)latest(5,1,1,-1,-1,phrase+'!')
  if(frame===324)latest(6,2,1,1,1,phrase+'!')
  if(frame%2===0&&frame<326){
    b.ping();serial++
    if(serial%8===0)dropped++
    else q.push([0,wire(b).slice(),serial%7===0?1530:147])
  }
  for(let offset=0;offset<1470;offset+=147){
    let packets=q;q=[]
    for(let [to,p,wait] of packets){
      if(wait>0){q.push([to,p,wait-147]);continue}
      const c=to?b:a;wire(c).set(p)
      if(!c.recv_pulse()){stale++;continue}
      if(!to){
        if(frame===32||frame===172||frame===260){dropped++;continue}
        q.push([1,wire(a).slice(),147]);q.push([1,wire(a).slice(),735])
      }
    }
    for(const [ch,c] of [a,b].entries()){
      const block=new Float32Array(c.memory.buffer,c.render(147),147)
      for(let j=0;j<147;j++)buffer[2*(offset+j)+ch]=block[j]*30000
    }
  }
  writeSync(pcm,buffer)
  for(const [ch,c] of [a,b].entries()){
    const image=new Uint16Array(c.memory.buffer,c.draw(Math.round(frame*1000/30)),57600)
    for(let y=0;y<240;y++)screen.set(image.subarray(y*240,(y+1)*240),y*480+ch*240)
  }
  writeSync(rgb,screen)
  if(frame===112||frame===254)assert(a.status(3)&&!b.status(3))
  if(frame===180||frame===320)assert(!a.status(3)&&b.status(3))
}
closeSync(pcm);closeSync(rgb)
for(const c of [a,b])assert(c.status(0)===1&&c.status(2)&&c.state(0)&&!c.share()&&c.status(5)===6)
assert(b.state(10)===16&&a.state(10)===15&&b.status(10)===12)
console.log(`Linked audio: two independent cores, ${dropped} drops, ${stale} stale, credited reuse, 2 creates and 4 speech onsets, both local after loss`)

// Separate interactive controls run, outside the fixed-length capture.
const [host,first,late]=[1,2,3].map(id=>{const c=new WebAssembly.Instance(mod).exports;c.setup(id);return c})
function pulse(c,ip){
  c.ping();wire(host).set(wire(c));assert(host.recv_from(ip))
  wire(c).set(wire(host));assert(c.recv_pulse())
}
for(let frame=0;frame<250;frame++){
  pulse(first,2)
  if(frame===1){host.pair_only();first.pair_only()}
  if(frame===10){assert(!host.cue());assert(first.ready(1))}
  if(frame===16)assert(host.cue())
  if(frame===77){assert(host.share());assert(first.status(5)===0)}
  if(frame===84){assert(first.answer());assert(first.status(20)>0)}
  if(frame>=90)pulse(late,3)
  if(frame===91){host.pair_only();late.pair_only()}
  if(frame===120){
    assert(late.status(1)&&late.status(13)&&!late.status(19)&&!late.state(0))
    assert(!first.status(20)&&!first.answer()&&!late.answer()&&!late.band_fill())
    assert(late.join_live()&&host.queue_drop())
  }
  for(const c of [host,first,late])for(let n=0;n<10;n++)c.render(147)
}
for(const c of [host,first,late])assert(c.status(0)===1&&c.status(11)&&c.status(12)===2)
assert(!late.status(5)&&host.status(5)===1&&first.status(5)===1)
assert(host.roster()&&host.seat_turn(1)===1&&host.peer(1,0)===late.status(6))
assert(host.remove_prompt());host.remove_cancel();assert(!host.remove_confirm())
assert(host.remove_prompt()===late.status(6)&&host.remove_confirm()===3)
wire(late).set(wire(host));assert(late.recv_pulse()&&late.status(2)&&late.state(0))
pulse(first,2);assert(host.status(7)===1&&first.status(11)&&host.status(11))
console.log('Stage: three independent cores, deliberate late entry, confirmed removal, local continuation')
