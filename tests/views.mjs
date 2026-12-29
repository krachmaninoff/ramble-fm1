import {readFileSync,writeFileSync} from 'node:fs'
import assert from 'node:assert/strict'
const c=new WebAssembly.Instance(new WebAssembly.Module(readFileSync('build/core.wasm'))).exports
const frames=[]
function show(){
  for(let i=0;i<64;i++)c.render(256)
  const raw=new Uint16Array(c.memory.buffer,c.draw(2000+frames.length*372),57600)
  assert(raw[0]===0&&raw.filter(v=>v===0).length>30000)
  frames.push(Buffer.from(raw.slice().buffer))
}
const a=(k,d=1)=>c.action(k,d)
c.init();a(13,2);a(5,-2);a(1);a(44);a(49);show()
a(45);for(const n of [0,5,12,7,-4,4,0,9])a(30,n)
a(49);show();a(21,1);show();a(21,0);a(46);a(49);show()
a(47);a(49);for(const n of [-5,0,3,7])a(30,n);show()
for(const n of [-5,0,3,7])a(50,n)
a(48);a(22,0);a(22,4);a(22,7);a(49);show()
a(53);a(14,-75);a(17);a(49);show();a(21,1);a(16,54);show()
a(11);a(37);a(5,4);a(41);show();a(23);a(15,14);a(5,15);a(17,15);a(41);show()
a(11);a(2);for(let i=0;i<49;i++)a(9,87);show();a(12);a(14,44);show()
writeFileSync('build/views.rgb',Buffer.concat(frames))
