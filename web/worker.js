let core, start, link, staged
const capacity=134800
const decoder=new TextDecoder()
let revision=0, offered

function candidate(i){
  const p=core.suggestion(i)
  return p?decoder.decode(new Uint8Array(core.memory.buffer,p,12)).split('\0',1)[0]:''
}
function suggestions(s){
  if(!s[1]||s[5]||s[109]||s[20]||s[35]>=0)return null
  if(offered)return offered
  const words=[]
  for(let i=0;i<Math.min(9,s[34]);i++){
    const word=candidate(i)
    if(!word)break
    words.push(word)
  }
  return {revision,words,focus:s[2],caret:s[37],selected:s[33]}
}
function invalidate(){revision++;offered=null}

// Match the exact frame that was tapped. Even moving away and back to the
// same caret invalidates it. SELECT and ACCEPT run in one worker turn.
function accept({token,index}){
  if(!offered||token!==revision||!Number.isInteger(index)||!offered.words[index]||
     offered.focus!==core.state(2)||offered.caret!==core.state(37)||
     offered.selected!==core.state(33)||offered.words[index]!==candidate(index))return
  invalidate()
  core.action(5,index-core.state(33))
  if(core.state(33)===index)core.action(6,1)
}

function show(){
  const p=core.draw(performance.now()-start)
  const frame=new Uint16Array(core.memory.buffer,p,240*240).slice()
  const state=Array.from({length:135},(_,i)=>core.state(i))
  const previous=offered
  offered=suggestions(state)
  postMessage({frame,state,offer:offered&&offered===previous?undefined:offered},[frame.buffer])
}
function valid(data){
  if(!data?.length || data.length>capacity)return false
  new Uint8Array(core.memory.buffer,core.storage(),data.length).set(data)
  return core.validate(data.length)
}
function snapshot(kind){
  const n=core.pack()
  if(!n || !core.validate(n))return postMessage({error:'Cannot save. Finish recording first.'})
  const bytes=new Uint8Array(core.memory.buffer,core.storage(),n)
  if(kind==='export'){
    const file=bytes.slice()
    return postMessage({file},[file.buffer])
  }
  let s=''
  for(let j=0;j<n;j+=4096)s+=String.fromCharCode(...bytes.subarray(j,j+4096))
  postMessage({save:btoa(s)})
}
function local(saves){
  for(const [index,s] of saves.entries()){
    if(!s || s.length>4*Math.ceil(capacity/3))continue
    try{
      const data=Uint8Array.from(atob(s),x=>x.charCodeAt(0))
      if(valid(data))return {data,index}
    }catch{}
  }
  return {index:-1}
}
function restore(data){
  if(!valid(data) || !core.unpack(data.length))return false
  invalidate()
  link?.postMessage('flush')
  return true
}
function fill({data:buf}){
  for(let j=0;j<512;j+=256){
    buf.set(new Float32Array(core.memory.buffer,core.render(256),256),j)
    buf.set(new Float32Array(core.memory.buffer,core.right_output(),256),j+512)
  }
  link.postMessage(buf,[buf.buffer])
}
onmessage=({data:m})=>{
  if(m.bytes){
    core=new WebAssembly.Instance(new WebAssembly.Module(m.bytes)).exports
    core.fresh()
    const {index,data}=local(m.saves)
    if(data)restore(data)
    postMessage({opened:index})
    start=performance.now()
    show()
  }else if(m.link){
    link=m.link
    link.onmessage=fill
  }else if(m.tick)show()
  else if(m.trackDelta){
    // Encoders are relative. Resolve consecutive detents in the worker,
    // not against a possibly stale track number in the last painted frame.
    invalidate();core.action(13,m.trackDelta)
  }
  else if(m.pick)accept(m.pick)
  else if(m.action){
    const [key,d]=m.action
    // A delayed non-text SEL (e.g. grid insert) must not accept a word.
    if(key===6&&core.state(1)&&!core.state(5))return
    invalidate()
    // Bank PLAY can cue another phrase. The browser has separate STOP and QUEUE.
    const stop=key===1 && core.state(0) && core.state(14) && !core.state(6) && !core.state(109)
    if(stop)core.action(37,1)
    const page=core.state(51)
    // Absolute track buttons leave a page that cannot target that track.
    if(key===13 && (page===48?d!==0:page>=45&&d<2))core.action(2,1)
    if(core.state(13) && !core.state(12) && ((key===13&&!page&&!core.state(64))||key===31))core.action(21,0)
    core.action(key,key===13?d-core.state(3):d)
    if(stop)core.action(37,1)
    if(key===28)link?.postMessage('flush')
  }else if(m.notice)core.notice(m.notice)
  else if(m.snapshot)snapshot(m.snapshot)
  else if(m.file || m.load){
    staged=m.file || local(m.load).data
    if(!valid(staged)){
      staged=null
      postMessage({error:m.file?'Invalid or incompatible backup.':'No valid local save.'})
    }else postMessage({ready:m.example|| (m.file?'backup':'local save')})
  }else if(m.cancel)staged=null
  else if(m.restore){
    if(restore(staged))postMessage({restored:true})
    else postMessage({error:'Stop transport and all takes before restoring.'})
    staged=null
  }
}
