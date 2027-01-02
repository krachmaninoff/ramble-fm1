const $=s=>document.querySelector(s)
const canvas=$('canvas'), ctx=canvas.getContext('2d',{alpha:false}), img=ctx.createImageData(240,240)
const worker=new Worker(URL.createObjectURL(new Blob([$('#worker').textContent],{type:'text/javascript'})))
const send=(key,delta=1)=>worker.postMessage({action:[key,delta]})
let state=[],context,setup,keys='',last=0,waiting=false,peak=0,feedback
function message(text){
  clearTimeout(feedback)
  $('#hint').textContent=text
  feedback=setTimeout(()=>{feedback=null;if(state.length)refresh(state)},4000)
}
worker.onerror=()=>message('Player unavailable. Reload the page.')

// Keep older generations read-only. Only a verified head may rotate
// into the recovery slot. A stale tab must not silently overwrite another one.
const slots=[9,8,7,5,1].flatMap(v=>[`ramble.v${v}.now`,`ramble.v${v}.prior`])
function saves(){try{return slots.map(k=>localStorage.getItem(k))}catch{return []}}
let initial=saves(),opened=-1
worker.postMessage({bytes:Uint8Array.from(atob(payload),x=>x.charCodeAt(0)),saves:initial})
function persist(data){
  const before=saves()
  if(!before.length || before.some((v,i)=>v!==initial[i])){
    message('Storage unavailable or changed in another tab. Export a backup.')
    return
  }
  if(opened<0 && (before[0]||before[1])){
    message('Cannot verify local data. Export a file to keep this project.')
    return
  }
  try{
    if(opened===0 && before[0]!==data){
      localStorage.setItem(slots[1],before[0])
      if(localStorage.getItem(slots[1])!==before[0])throw Error()
      initial[1]=before[0]
    }
    localStorage.setItem(slots[0],data)
    if(localStorage.getItem(slots[0])!==data)throw Error()
    initial[0]=data;opened=0
    worker.postMessage({notice:1});message('Saved in this browser.')
  }catch{worker.postMessage({notice:2});message('Save failed. Export a backup.')}
}
function cancelRestore(){
  $('#question').hidden=true
  worker.postMessage({cancel:true})
}
function panel(id){
  releaseNotes()
  cancelRestore()
  for(const b of document.querySelectorAll('[aria-controls]')){
    const pane=document.getElementById(b.getAttribute('aria-controls'))
    pane.hidden=pane.id!==id
    b.setAttribute('aria-expanded',!pane.hidden)
    if(!pane.hidden)pane.scrollIntoView({block:'nearest'})
  }
}
for(const b of document.querySelectorAll('[aria-controls]')){
  b.onclick=()=>panel(b.getAttribute('aria-expanded')==='true'?'':b.getAttribute('aria-controls'))
}
$('#save').onclick=()=>worker.postMessage({snapshot:'save'})
$('#export').onclick=()=>worker.postMessage({snapshot:'export'})
$('#import').onclick=()=>{cancelRestore();$('#file').click()}
$('#file').onchange=async e=>{
  const file=e.target.files[0];e.target.value=''
  if(!file)return
  if(file.size>134800){$('#status').textContent='Backup exceeds project capacity.';return}
  try{
    const bytes=new Uint8Array(await file.arrayBuffer())
    worker.postMessage({file:bytes},[bytes.buffer])
  }catch{$('#status').textContent='Cannot read file.'}
}
$('#restore').onclick=()=>{cancelRestore();worker.postMessage({load:saves()})}
$('#cancel').onclick=cancelRestore
$('#apply').onclick=()=>{releaseNotes();$('#question').hidden=true;worker.postMessage({restore:true})}
function download(file){
  const a=document.createElement('a')
  a.href=URL.createObjectURL(new Blob([file],{type:'application/octet-stream'}))
  a.download='RAMBLE.rmb';a.click()
  setTimeout(()=>URL.revokeObjectURL(a.href),30000)
}

// Ballistics only affect the lamps. Match the short attack to a new peak,
// then let the phosphor fall away while the measured signal decays.
function illuminate(el,amplitude){
  const level=Math.min(1,Math.sqrt(amplitude))
  if(level===el.signal)return
  el.classList.toggle('attack',level>(el.signal||0))
  el.style.setProperty('--signal',level)
  el.signal=level
}
const meter=$('#meter')
const filament=$('#filament'),samples=new Float32Array(512)
let analyser,outputGain,masterLevel=1
function trace(){
  if(!analyser)return
  if(!peak||state[31]||reduced.matches){
    filament.removeAttribute('d')
    return
  }
  analyser.getFloatTimeDomainData(samples)
  // Trigger on a rising crossing. Leave the master peak to the stereo meter.
  let start=0
  while(start<128&&!(samples[start]<=0&&samples[start+1]>0))start++
  let d='M0 16'
  for(let i=1;i<192;i++){
    const level=(samples[start+2*i]+samples[start+2*i+1])*.5
    d+='L'+i+' '+(16-14*Math.tanh(3*level)*Math.min(1,i/20,(192-i)/20)).toFixed(1)
  }
  filament.setAttribute('d',d+'L192 16')
}
async function sound(){
  if(!context){
    context=new AudioContext({sampleRate:44100,latencyHint:'interactive'})
    setup=context.audioWorklet.addModule('data:text/javascript;charset=utf-8,'+encodeURIComponent($('#pump').textContent)).then(()=>{
      const n=new AudioWorkletNode(context,'ramble-pump',{outputChannelCount:[2]}), link=new MessageChannel()
      n.port.onmessage=e=>{
        peak=e.data
        illuminate(meter,peak)
      }
      n.onprocessorerror=()=>message('Audio stopped. Save and reload.')
      analyser=context.createAnalyser();analyser.fftSize=samples.length;n.connect(analyser)
      outputGain=context.createGain();outputGain.gain.value=masterLevel
      worker.postMessage({link:link.port1},[link.port1]);n.port.postMessage(link.port2,[link.port2]);n.connect(outputGain).connect(context.destination)
    })
  }
  await Promise.all([setup,context.resume()]);soundIndicator()
}
const EUCLID=44, ORBIT=45, ENV=46, ARP=47, GATE=48, ACTIVATE=49, NOTE_OFF=50, LATCH_CLEAR=51, CONTINUOUS=52, MORPH=53, SCOPE_VIEW=62
let generation=0,seqOpen=false,register=0
$('#seq').onclick=()=>{
  if(!state.length)return
  releaseNotes()
  if(state[64])command(MORPH)
  else if(state[51])command(2)
  else{seqOpen=!seqOpen;refresh(state)}
}
async function command(k,d){
  if(k===68&&!$('#backup').hidden)$('[aria-controls="backup"]').click()
  if(k===6&&state[1]&&!state[5]){pickWord(offer,offer?.selected);return}
  if(k===SCOPE_VIEW||(k===11&&state[109])){send(k,d);return}
  if([2,11,12,13,23,27,28,31,32,33,37].includes(k)||k>=EUCLID){
    releaseNotes()
    if(seqOpen){seqOpen=false;refresh(state)}
  }
  if(k===1&&state[0])releaseNotes()
  if(k===28)generation++
  if(k===1 || k===70 || k===73 || k===74 || k===75 || (k===10&&(state[127]||d===3)) || (k===6&&state[127]&&!state[1]&&!state[132]) || (state[117]&&(k===6||k===10)) || (k===6 && state[3]>=2 && !state[11] && !state[12] && !state[51])){
    const token=generation
    try{await sound()}catch{message('Audio unavailable. Check browser audio permissions.');return}
    if(token!==generation || document.hidden)return
  }
  send(k,d)
}

// Knob ranges are native units. The worker returns actual values, including
// clamped trims, section changes and undo, never a separate UI approximation.
const glyphs="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,?!'-:; ",glyphColumns=12
const glyphName=i=>glyphs[i]===' '?'Space':glyphs[i]
const voice=['Deadpan','Warm','Clear','Hush','Gravel','Glass','Pulse','Choir','Rowan','Mara','Ellis'], engine=['Clip','Grain','Stretch','Synth','Chime']
const section=['Intro','Verse','Chorus','Break','Bridge','Drop','Outro','End']
const two=n=>String(n+1).padStart(2,'0')
const timbres=['Sub','Reed','Acid','Rubber','Tines','Organ','Mallet','Pluck','Velvet','Choir','Strings','Haze','Lead','Bell','Flute','Static',
  'Deep','Reese','Fold','Slab','Halo','Tidal','Drone','Dark','Arp up','Arp dn','Bowed','Rhodes','Tape str','Tape ah','Tape fl','Ondes']
const toneChoice=['Voice',timbres.length-1,0,v=>timbres[v]]
const picker=$('#tone')
;['Bass','Keys','Pads and strings','Lead and color','Deep bass','Pads and drones','Arps and keys','Tape and Ondes'].forEach((label,g)=>{
  const group=document.createElement('optgroup');group.label=label
  for(let n=g*4;n<g*4+4;n++)group.append(new Option(timbres[n],n))
  picker.append(group)
})
picker.onchange=()=>{
  const delta=Number(picker.value)-state[112]
  if(delta)send(4,delta)
  picker.blur()
}
const scales=['Chromatic','Major','Minor','Maj pent','Min pent','Dorian']
const speeds=['¼×','½×','1×','2×','4×']
const onOff=v=>v?'On':'Off',percent=v=>v+'%',ms=v=>v+' ms',signed=v=>v>0?'+'+v:String(v)
const destinations=['Level','Pan','Cutoff','Delay','Plate','Position','Size','Density','Spread','Fine']
const routeUnits=[percent,v=>v===0?'C':Math.abs(v)+(v<0?' L':' R'),percent,percent,percent,percent,ms,v=>v+'/s',percent,v=>signed(v)+' ct']
function morphKnobs(s){
  const detail=s[13],param=s[65],unit=param===9&&!detail?10:1
  const ends=['A','B'].map(label=>[label,s[67],s[66],routeUnits[param],unit])
  return detail?[...ends,['Position',100,0,percent],['Hold',1,0,onOff]]:
    [...ends,['Time',255,1,v=>(v/10).toFixed(1)+' s'],['Curve',3,0,v=>['Linear','Smooth','In','Out'][v]]]
}
function patternKnobs(s){
  const page=s[51],detail=s[13],bpm=['BPM',180,50]
  if(page===GATE)return [bpm]
  if(page===EUCLID){
    if(detail)return s[3]<2?[bpm]:[bpm,['Pitch',24,-24,signed],['Scale',5,0,v=>scales[v]]]
    return [['Length',16,1],['Pulses',s[40]],['Rotate',s[40]-1],['Chance',100,0,percent]]
  }
  if(page===ORBIT)return detail?
    [['Length',16,1],bpm,['Swing',50,0,percent],['Start',s[56],1]]:
    [['Speed',4,0,v=>speeds[v]],['Direction',3,0,v=>['Forward','Reverse','Bounce','Particle'][v]],['Shift',24,-24,signed],['Head',1,0,onOff]]
  if(page===ENV)return [['Attack',255,0,ms],['Length',2550,10,ms,10],['Release',1275,0,ms,5],['Env',1,0,onOff]]
  if(page===ARP)return [['Rate',4,0,v=>speeds[v]],['Order',4,0,v=>['Up','Down','Up-down','Played','Random'][v]],['Gate',100,1,percent],['Hold',1,0,onOff]]
}
const sets={
  voice:[['Rate'],['Pitch'],['Formant'],['Air']],
  song:[['Line',8,0,v=>v===8?'Rest':two(v)],['Rows',16,1],['BPM',180,50],['Repeats',16,1]],
  grid:[['Glyph',glyphs.length-1,0,glyphName],['Row',Math.ceil(glyphs.length/glyphColumns)-1,0,v=>v+1]],
  drums:[['BPM',180,50],['Style',16,0,v=>['Custom','Breaks','Rock','House','Dub','Trip hop','Ambient','Deep','Electro','Jazz','Alt rock','Gaze','Garage','Jungle','Techno','Funk','Halftime'][v]],
    ['Part',5,0,v=>['Main','Lift','Break','Fill','Intro','Outro'][v]],['Kit',11,0,v=>['Pulse','Cellar','Arena','Jack','Tape','Brush','Glass','Dust','Steel','Bloom','Rim','Coil'][v]]],
  steps:[['BPM',180,50],['Note',24,-24]],
  Clip:[['In'],['Out'],['Mode',3,0,v=>['Once','Loop','Rev','Bounce'][v]],['Gain']],
  Grain:[['Position',100],['Size',200,12,v=>v+' ms'],['Density',64,1],['Spread',100]],
  Stretch:[['Ratio',2,0,v=>(8<<v)+'×'],['Quality',2,0,v=>['Auto','Eco','High'][v]],['Pitch',24,-24],['Cents',600,-600]],
  synth:[['Tone'],['Decay'],['Glide'],['Gain']],
  1:[['Level',100],['Pan',200,0,v=>v===100?'C':Math.abs(v-100)+(v<100?' L':' R')],['Delay',100],['Plate',100]],
  2:[['Type',3,0,v=>['Off','Low','High','Band'][v]],['Cut',100],['Res',100]],
  3:[['Send',100],['Time',100],['Feedback',90],['Tone',100]],
  4:[['Send',100],['Decay',100],['Damp',100],['Pre',80,0,v=>v+' ms']],
  5:[['Route',1,0,v=>v?'Ping':'Stereo'],['Mode',2,0,v=>['Free','Clock','Comb'][v]],['Width',100],['Return',100]],
  6:[['Return',100],['Tone',100],['Mod',100],['Feed',100]]
}
function makeDial(i){
  const el=document.createElement('div')
  el.className='dial';el.tabIndex=0;el.setAttribute('role','slider')
  // All traces share the same 270° sweep; the longer decay belongs to the tail only.
  el.innerHTML=`<i><svg viewBox="0 0 120 120" aria-hidden="true">
    <path d="M27.47 92.53 A46 46 0 1 1 92.53 92.53"/>
    <path class="tail" pathLength="1" d="M27.47 92.53 A46 46 0 1 1 92.53 92.53"/>
    <path class="sweep" pathLength="1" d="M27.47 92.53 A46 46 0 1 1 92.53 92.53"/>
    <path class="cursor" d="M60 2V20 M57 21H63"/>
  </svg><output></output></i><span></span>`
  el.style.gridColumn=i+1
  el.style.setProperty('--key',`"K${i+1}"`)
  el.title='K'+(i+1)+' · Drag up or right, scroll, or use arrow keys'
  $('#knobs').append(el)
  let drag,timer,span
  function turn(d){
    if(!d)return
    el.classList.add('turn');clearTimeout(timer);timer=setTimeout(()=>el.classList.remove('turn'),220)
    send(14+i,d)
  }
  el.onpointerdown=e=>{
    if(e.button!==0||drag)return
    el.setPointerCapture(e.pointerId)
    el.classList.add('grip')
    drag={id:e.pointerId,x:e.clientX,y:e.clientY,rest:0}
  }
  el.onpointermove=e=>{
    if(drag?.id!==e.pointerId || !el.hasPointerCapture(e.pointerId))return
    const scale=e.shiftKey ? Math.min(.14,Math.max(.024,span/330)) : Math.max(.055,span/165)
    drag.rest+=(e.clientX-drag.x+drag.y-e.clientY)*scale
    drag.x=e.clientX;drag.y=e.clientY
    const d=Math.trunc(drag.rest);drag.rest-=d;turn(d)
  }
  el.onlostpointercapture=()=>{drag=null;el.classList.remove('grip')}
  el.onwheel=e=>{e.preventDefault();turn(-Math.sign(e.deltaY))}
  el.onkeydown=e=>{
    const d={ArrowLeft:-1,ArrowDown:-1,ArrowRight:1,ArrowUp:1,PageUp:10,PageDown:-10}[e.key]
    if(d){e.preventDefault();e.stopPropagation();turn(d)}
  }
  return (config,v)=>{
    el.hidden=!config
    if(!config)return
    const [label,max=127,min=0,format=String,unit=1]=config
    el.classList.toggle('choice',['Style','Kit','Voice','Part','Play','Chord','Cycle'].includes(label))
    span=(max-min)/unit
    el.style.setProperty('--phase',(v-min)/Math.max(1,max-min))
    el.querySelector('span').textContent=label
    const out=el.querySelector('output'),text=String(format(v))
    out.className=text.length>5?'long':text.length>3?'medium':''
    out.textContent=text
    for(const [key,val] of Object.entries({label:`K${i+1} ${label}`,valuemin:min,valuemax:max,valuenow:v,valuetext:text}))el.setAttribute('aria-'+key,val)
  }
}
const dials=Array.from({length:4},(_,i)=>makeDial(i))
const examples=JSON.parse('@EXAMPLES@')
examples.forEach((encoded,i)=>{
  const b=document.createElement('button')
  b.textContent=({6:'Deep house',7:'Electronica',10:'Shoegaze'})[i]||sets.drums[1][3](i+1)
  b.onclick=()=>{
    cancelRestore()
    const file=Uint8Array.from(atob(encoded),ch=>ch.charCodeAt(0))
    worker.postMessage({file,example:b.textContent},[file.buffer])
  }
  $('#examples').append(b)
})
function pressed(el,on){el.setAttribute('aria-pressed',!!on)}
function pad(kind){
  if(keys===kind)return
  releaseNotes()
  register=0
  keys=kind
  const box=$('#keys');box.replaceChildren();box.className=kind
  function key(label,code,d){
    const b=document.createElement('button');b.textContent=label;b.dataset.a=[code,d].join(',');box.append(b)
  }
  if(kind==='letters'){
    for(const c of 'ABCDEFGHIJKLMNOPQRSTUVWXYZ')key(c,9,c.charCodeAt(0))
    key('',9,32);box.lastChild.setAttribute('aria-label','Space')
  }
  if(kind==='beat')for(let j=0;j<16;j++)key(j+1,22,j)
  if(kind==='pitch')for(let j=-4;j<=4;j++)key(signed(j),30,j)
}
const keyNames='ASDFGHJKL',notes=new Map(),ranges=[-20,-16,-8,0,8,16,20]
function showNotes(s){
  if(keys!=='pitch')return
  const down=new Set(notes.values())
  document.querySelectorAll('#keys button').forEach((el,i)=>{
    const n=register+i-4
    el.textContent=signed(n);el.dataset.a='30,'+n;el.dataset.key=keyNames[i];el.title=keyNames[i]+' · '+signed(n)
    el.classList.toggle('down',down.has(n))
    pressed(el,down.has(n)||!!(s[n<0?60:61] & (1<<(n<0?n+24:n))))
  })
  if(hardware&&register!==lastRegister)updateBed(s)
  $('#register span').textContent=signed(register-4)+' … '+signed(register+4)
  $('#register button:first-child').disabled=register===-20
  $('#register button:last-child').disabled=register===20
}
document.querySelectorAll('#register button').forEach((el,i)=>el.onclick=()=>{
  releaseNotes();register=ranges[ranges.indexOf(register)+(i?1:-1)];showNotes(state)
})
function noteOn(source,n){
  if(notes.has(source))return
  const first=![...notes.values()].includes(n)
  notes.set(source,n);showNotes(state)
  if(!first)return
  // Send in gesture order, even while the worklet is loading. A delayed
  // note-on must never overtake its release or land on a different track.
  if(state[51]!==ORBIT)sound().catch(()=>{command(28);message('Audio unavailable. Check browser audio permissions.')})
  send(30,n)
}
function noteOff(source){
  const n=notes.get(source)
  if(!notes.delete(source))return
  if(![...notes.values()].includes(n))send(NOTE_OFF,n)
  showNotes(state)
}
function releaseNotes(){
  if(!notes.size)return
  for(const n of new Set(notes.values()))send(NOTE_OFF,n)
  notes.clear();showNotes(state)
}
function patternControls(s,confirm,typing){
  const morph=!!s[64],page=morph?MORPH:s[51],track=s[3],part=track>=2,detail=s[13],runner=s[53]
  const arp=page===ARP,orbit=page===ORBIT,euclid=page===EUCLID
  const expanded=!!page||seqOpen
  $('#seq').hidden=!!typing
  $('#seq').setAttribute('aria-expanded',expanded)
  $('#patterns').hidden=!expanded||!!confirm
  for(const el of document.querySelectorAll('#patterns button')){
    const cmd=Number(el.dataset.a)
    pressed(el,cmd===page)
    el.classList.toggle('live',cmd===runner||(cmd===ENV&&cmd===page&&s[52])||(cmd===MORPH&&morph&&s[68]))
  }
  const scale=orbit||arp||(euclid&&part)
  $('#algo').classList.toggle('scale',scale)
  const clearArp=arp||(runner===ARP&&part&&!s[12]&&!s[11]&&!orbit)
  $('#runner').hidden=!!confirm||(!page&&!clearArp)
  $('#activate').hidden=!page
  $('#latch').hidden=morph||!clearArp
  $('#rest').hidden=!orbit
  $('#register').hidden=morph||!part
  $('#edit').dataset.a=morph?String(MORPH):'2'
  for(const el of document.querySelectorAll('#runner .capture,#hold,#morphValue'))el.hidden=!morph
  if(!page)return
  $('#edit').textContent='Back';$('#edit').disabled=false;pressed($('#edit'),false)
  $('#grid').hidden=$('#sample').hidden=$('#sel').hidden=true
  const enabled=morph?s[68]:s[52]
  $('#activate').textContent=enabled?'Disable':'Enable'
  pressed($('#activate'),enabled)
  const select=morph||orbit||arp||(euclid&&track!==0)
  $('#browse').hidden=!!confirm||(!select&&!euclid)
  $('#browse .line').hidden=!select
  $('#selection').textContent=morph?destinations[s[65]]:orbit?'Step '+two(s[55]):arp?'Scale':part?'Pitch '+signed(s[57]):['Kick','Snare','Hat'][s[22]]
  if(morph){
    $('#hold').textContent=s[69]?'Release':'Hold';pressed($('#hold'),s[69])
    $('#morphValue').title='Effective value · Base '+routeUnits[s[65]](s[72])
  }
  $('#algo').hidden=!scale
  $('#algo').textContent=scales[s[54]]+' +';$('#algo').title='Algo · Change scale'
  $('#option').hidden=!(euclid||orbit||morph)
  $('#option').textContent='Detail'
  $('#option').dataset.a='21,'+(1-detail);pressed($('#option'),detail)
}
function patternHint(s){
  const page=s[51],track=s[3]
  if(page===GATE)return 'Tap open steps · An empty gate lets the full voice through'
  if(page===ORBIT)return 'Enter pitches with A S D F G H J K L · Rest clears a step'
  if(track>=2&&s[27]<3&&!s[42+track])return 'No take · Back to choose Sub or Chime, or record a voice'
  if(page===ENV)return 'Shape attack, duration and release for sequenced notes'
  if(page===ARP)return s[52]?'Hold pads or A S D F G H J K L for a chord · K4 latches it':'Enable Arp, then hold two pads or keys A S D F G H J K L'
  if(page===EUCLID)return track===1?'Choose a drum lane · Enable its Euclidean rhythm':'Set pulses and rotation · Enable to use this rhythm'
}
const tracks=['Voice','Drums','A','B','C'],trackKeys=[...document.querySelectorAll('#tracks button')]
const reduced=matchMedia('(prefers-reduced-motion: reduce)')
function pulse(el,frames,duration=150){
  if(reduced.matches||state[31])return
  el.pulse?.cancel()
  el.pulse=el.animate(frames,{duration,easing:'ease-out'})
}
function scan(el){
  pulse(el,[{'--scan':'-5%',textShadow:'0 0 9px currentColor'},{'--scan':'140%'}],260)
}
function readout(el,text){
  if(el.textContent===text)return
  el.textContent=text
  if(text)pulse(el,[{filter:'brightness(1.7)',textShadow:'0 0 7px currentColor'},{}],220)
}
const words=$('#words')
let offer=null
function pickWord(list,index){
  if(!list||list!==offer||!list.words[index]||words.hidden)return
  worker.postMessage({pick:{token:list.revision,index}})
}
function displayWords(list){
  if(offer===list)return
  offer=list
  // Replace rather than relabel a held button: a pointer released across a
  // prediction change must never commit the word underneath its old target.
  words.replaceChildren()
  words.hidden=!list
  if(!list)return
  list.words.forEach((word,index)=>{
    const b=document.createElement('button')
    b.textContent=word;b.dataset.rank=index+1
    b.setAttribute('aria-keyshortcuts','Alt+'+(index+1))
    b.title='Insert · Alt+'+(index+1)
    if(index===list.selected)b.setAttribute('aria-current','true')
    b.onclick=()=>pickWord(list,index)
    words.append(b)
  })
}
function arrangementControls(s,confirm){
  const track=s[3],song=s[4],editor=s[73],ref=s[74],row=s[15],paused=!!(s[75]&(1<<track)),whole=!!s[76]
  const voiceRest=!track&&ref===8, name=track?'Pattern':'Line',busy=!!s[6]
  const label=voiceRest?'Rest':name+' '+two(ref)
  trackKeys.forEach((el,i)=>{
    pressed(el,i===track)
    el.classList.toggle('filled',i>=2 && s[42+i]>0)
    const recording=busy&&i===s[6]+1
    el.classList.toggle('recording',recording)
    const id=s[80+i],rest=!i&&id===8,cell=!!(s[75]&(1<<i))
    el.classList.toggle('paused',!!((song||editor)&&(cell||whole)))
    const assignment=rest?'Rest':(i?'P':'L')+two(id)
    readout(el.querySelector('span'),s[114]?(s[115]&(1<<i)?'IN':s[116]+2===i?'TO':''):song||editor?assignment:'')
    const info=song||editor?`${tracks[i]} · ${rest?'Rest':(i?'Pattern ':'Line ')+two(id)}${cell?' · Paused':''}${whole?' · Row paused':''}`:tracks[i]
    el.title=recording?info+' · Recording':info
    el.setAttribute('aria-label',el.title)
  })
  $('#assign').hidden=$('#silence').hidden=!song||!!confirm
  $('#laneInfo').hidden=!editor||!!confirm
  $('#clear').hidden=!!track
  $('#copy').disabled=busy||!!(song&&voiceRest)
  $('#copy').title=song?'Copy and assign an independent '+name.toLowerCase()+' to this row':'Copy to a free phrase'
  $('#clear').title=song?'Remove the line from this row':'Clear the shared phrase'
  $('#queue').textContent=s[18]===(song?row:16+s[2])?'Queued':'Queue'
  $('#loop').hidden=!song
  $('#queue').hidden=$('#copy').hidden=!!editor
  if(!song&&!editor)return
  $('#edit').textContent=editor?'Done':voiceRest?'New line':'Edit '+name
  $('#edit').disabled=false
  $('#edit').dataset.a='61'
  $('#target').textContent=`Row ${two(row)} · ${label}`
  $('#timing').textContent=(whole?'Row paused · ':paused?'Paused · ':'')+`Offset +${s[77]}/16`
  if(editor)return
  readout($('#reference'),label)
  readout($('#offset'),`Offset +${s[77]}/16`)
  for(const [cmd,v,max] of [[14,ref,track?3:8],[60,s[77],15]]){
    $(`[data-a="${cmd},-1"]`).disabled=!v||(cmd===60&&busy)
    $(`[data-a="${cmd},1"]`).disabled=v===max||(cmd===60&&busy)
  }
  $('#pauseCell').textContent=(paused?'Resume ':'Pause ')+tracks[track]
  $('#pauseRow').textContent=whole?'Resume row':'Pause row'
  pressed($('#pauseCell'),paused);pressed($('#pauseRow'),whole)
  $('#pauseCell').disabled=$('#pauseRow').disabled=busy
  $('#insert').disabled=busy||s[41]>=16
}
function songHint(s){
  if(s[76])return 'Row paused · Resume row keeps individual pauses'
  if(s[73]&&s[53])return s[3]===1?'Euclid is active on this drum · Disable it to hear the steps':'Use steps to switch from the active sequencer'
  if(s[73]&&s[3]>=2&&s[27]<3&&!s[42+s[3]])return 'No take · Choose Sub or Chime on the track, or record a take'
  if(s[78]>1)return `Shared by ${s[78]} rows · ${s[73]?'Done, then copy':'Copy'} before editing just this row`
  if(s[73])return s[3]===1?'Choose a drum · Tap steps · Done returns to Song':'Choose a pitch · Tap steps · Done returns to Song'
  if(s[75]&(1<<s[3]))return `${tracks[s[3]]} paused on row ${two(s[15])} · Its assignment is kept`
  return 'Offset delays by sixteenths · Insert silence adds a bar before this row'
}
function refresh(s){
  const [run,edit,id,track,song,grid,rec,,,,,steps,bus,detail,bank,bar,sectionId,loop,queued,undo,clear,pick,lane,profile,include,flags,hold,mode,active,frozen,enabled,reduce,,choice,count,replace,feed]=s
  const page=s[51],typing=edit && !track && !bus, part=track>=2 && !bus && !song, drums=track===1 && !bus && !song
  const confirm=clear || replace>=0, arrangement=bank || song, fine=part&&detail&&mode===0&&!steps
  const slice=s[48], sliceName=slice>36?'Word '+(slice-36):slice?'Cut '+slice:'Whole'
  const hear=s[127]&&!typing,preview=s[126]===id+1,editor=s[127]&&typing
  $('#play').textContent=editor?(preview?'Stop':'Speak'):run?'Stop':'Play';pressed($('#play'),editor?preview:run)
  $('#play').classList.toggle('speaking',!!editor)
  $('#rec').textContent=rec?'End rec':s[114]?'Rebake':bus===1?'Resample':drums?'Rec drums':s[127]?'Print line':'Rec';pressed($('#rec'),rec)
  $('#rec').dataset.a=s[127]||part&&!steps&&!page&&!s[64]&&!run&&!rec&&!s[117]?'10,3':'10'
  const projectShortcut=hear&&!run&&!preview&&!confirm&&!s[128]&&!s[7]
  $('#home').textContent=rec||confirm?'Cancel':s[109]?'Back':projectShortcut?'New…':'Home'
  $('#home').dataset.a=projectShortcut?'68,2':'11'
  pressed($('#scope'),s[109]);$('#scope').disabled=!!(rec||confirm)
  $('#save').disabled=!!rec
  $('#newLine').hidden=!s[127];$('#lineBeat').hidden=$('#addBar').hidden=!editor||!s[127]
  $('#lineBeat').textContent=run?s[131]===id+1?'Stop beat':queued===16+id?'Unqueue':'Queue line':'Loop with beat'
  $('#beatRecall').hidden=!hear||run||!s[130]
  $('#chop').hidden=!s[129]
  $('#drone').hidden=!s[134];$('#drone').textContent=s[134]>1?'Dry clip':'Drone'
  $('#motion').checked=!!reduce
  document.documentElement.classList.toggle('reduce',!!reduce)
  $('.deck').classList.toggle('song',!!song)
  $('.deck').classList.toggle('lane',!!s[73])
  $('.deck').classList.toggle('writing',!!typing&&!grid)
  $('#tracks').hidden=!!typing
  for(const [key,value] of Object.entries({phrases:bank,song,grid,mix:bus===1,fx:bus>=2,steps,loop,solo:flags&2,queue:queued===(song?bar:16+id)}))pressed($('#'+key),value)
  $('#edit').textContent=bus===1?s[114]?'Done':'Sources':typing?'Done':fine?'Gain':part&&!steps?'Mode':'Edit'
  pressed($('#edit'),fine?s[49]:typing)
  $('#edit').disabled=track===1&&!bus
  $('#grid').hidden=!!(bus||track||song)
  $('#arrange').hidden=!(arrangement||s[73])||!!confirm
  $('#typing').hidden=!typing||!!confirm
  $('#confirm').hidden=!confirm
  $('#sounds').hidden=!!(s[117]||track||edit||song||bank||bus||page||s[64]||s[109]||rec||seqOpen)
  $('#audition').hidden=!s[117]||!!(confirm||rec)
  $('#pages').hidden=!!s[117]
  $('#proceed').textContent=clear===1?'Clear phrase':clear===2?'Remove line':'Replace '+String.fromCharCode(65+replace)
  $('#proceed').dataset.a=clear?'40':'10'
  $('#browse').hidden=!!confirm
  if(s[117]||s[122]){
    $('#tracks').hidden=$('#scope').disabled=true
    $('#grid').hidden=$('#sample').hidden=$('#algo').hidden=picker.hidden=true
    $('#patterns').hidden=$('#runner').hidden=$('#option').hidden=$('#solo').hidden=true
    if(s[122]){
      $('#sounds').hidden=$('#pages').hidden=$('#arrange').hidden=$('#assign').hidden=$('#silence').hidden=$('#laneInfo').hidden=true
      $('#knobs').hidden=$('#play').disabled=$('#rec').disabled=$('#save').disabled=true
      $('.line').hidden=$('#sel').hidden=$('#sel').disabled=false;$('#sel').dataset.a='6'
      $('#sel').textContent=s[124]?s[125]?'Apply':'Cancel':'Review'
      readout($('#selection'),s[124]?s[125]?'Apply':'Cancel':['Take','Steps','Orbit','Track','New','Example'][s[123]])
      $('#home').textContent='Back';pad('');$('#hint').textContent='Working project only · Back cancels · Save separately'
      return
    }
    $('#browse').hidden=!!(confirm||rec);$('.line').hidden=false
    $('#sel').hidden=false;$('#sel').disabled=!s[121];$('#sel').dataset.a='6'
    $('#sel').textContent=s[119]===s[118]+1?'Stop cue':'Hear'
    $('#favorite').textContent=s[120]?'Unstar':'Star';$('#favorite').disabled=!s[121]
    $('#cueDetail').dataset.a='21,'+(1-detail);$('#cueDetail').textContent=detail?'Main':'More'
    $('#home').textContent=rec||confirm?'Cancel':'Back'
    readout($('#selection'),s[121]?'Source '+two(s[118]):'Empty')
    const controls=detail?[['Level',3,0,v=>percent(25*(1+v))],['Pan',2,0,v=>['Left','Mid','Right'][v]],['Plate',3,0,v=>percent(Math.floor(100*v/3))],['Monitor',1,0,onOff]]:
      [['Time',3,0,v=>[0.5,1,2,4][v]+' s'],['Bank',5,0,v=>['All','Voice','Takes','Synth','Drums','Fav'][v]],['End',2,0,v=>['Stop','Loop','Next'][v]],['Fade',2,0,v=>ms(35<<v)]]
    dials.forEach((update,i)=>update(controls[i],s[40+i]));pad('')
    $('#hint').textContent=confirm?'Replace the indicated take? Cancel keeps it.':rec?'Recording dry source · End rec to finish':'K2 filters sounds · Hear previews · Rec captures the selected sound'
    return
  }
  $('#play').disabled=$('#rec').disabled=false
  for(const b of document.querySelectorAll('[data-a="39"]'))b.disabled=!undo||!!rec
  if(!page&&!s[64])readout($('#selection'),bus?['','Mix','Filter','Delay','Plate'][bus]:song?'Row '+two(bar)+' / '+s[41]:grid?'Glyph '+glyphName(pick):typing?(count?`${choice+1} of ${count}`:'—'):steps?'Pitch '+signed(s[41]):fine?sliceName:part?engine[mode]:drums?['Kick','Snare','Hat'][lane]:'Phrase '+two(id))
  for(const button of document.querySelectorAll('#browse .line button'))button.disabled=!!(typing&&!grid&&count<2)
  $('.line').hidden=bus===1
  const fill=drums&&!page&&!s[64]&&(run||s[133])
  $('#sel').hidden=!bus&&!part&&!typing&&!fill&&!hear
  $('#sel').dataset.a=fill&&run&&!s[133]?'63':'6'
  let verb=grid?'Sel add':'Accept'
  if(s[132])verb='Example'
  else if(hear)verb=preview?'Stop line':'Speak'
  else if(fill&&s[133])verb='Add beat'
  else if(fill)verb=s[110]===2?'Fill live':s[110]?'Cancel fill':'Fill'
  else if(s[114])verb=s[115]&(1<<track)?'Remove':'Add'
  else if(bus===1)verb=flags&1?'Unmute':'Mute'
  else if(bus===4)verb=hold?'Release':'Freeze'
  else if(bus)verb=flags&4?'FX on':'Bypass'
  else if(steps)verb=s[53]?'Use steps':enabled?'Mute':'Enable'
  else if(part)verb=mode===3&&detail?(s[111]?'Thaw':'Freeze'):fine||!active?'Hear':mode===1?(frozen?'Release':'Freeze'):'Stop'
  if(s[134]>1){
    verb=active?'Stop drone':'Hear drone';$('#edit').textContent='Dry clip'
    readout($('#selection'),['Aura','Hollow','Static'][s[134]-2])
  }
  $('#sel').textContent=verb
  $('#sel').disabled=!!(typing&&!grid&&(!count||s[109]))
  const bankTone=part&&mode===3&&!page&&!s[64]
  $('#algo').hidden=!song&&!!(track||bus)
  $('#algo').textContent=(song?section[sectionId]:voice[profile])+' +'
  $('#algo').title=song?'Change section':'Algo · Change voice'
  picker.hidden=!bankTone||!!(steps||detail)
  if(!picker.hidden&&document.activeElement!==picker)picker.value=s[112]
  $('#sample').hidden=!part||!!confirm||!!(s[73]&&mode>=3)
  $('#steps').hidden=!!s[73]
  $('#slice').hidden=mode>=3||!!fine
  $('#cut').textContent=sliceName
  $('#bake').hidden=!!steps
  $('#flow').hidden=!!steps||(mode!==1&&s[53]!==CONTINUOUS)
  $('#flow').title='Continuous grain playback';pressed($('#flow'),s[53]===CONTINUOUS)
  $('#solo').hidden=bus!==1||!!s[114]
  $('#option').hidden=bus?bus===2||!!s[114]:!part||!!steps||(mode>=2&&mode!==3&&!detail)
  $('#option').textContent=bus===1?'Dry voice':detail?'Back':'More'
  $('#option').dataset.a=bus===1?'36':'21,'+(1-detail);pressed($('#option'),bus===1?include:detail)
  patternControls(s,confirm,typing)
  arrangementControls(s,confirm)
  const set=bus?bus+(detail&&bus>=3?2:0):grid?'grid':steps?'steps':song?'song':drums?'drums':part?(mode>=3?'synth':engine[mode]):'voice'
  $('#knobs').hidden=!set
  let knobs=sets[set]
  if(steps&&mode<3)knobs=[...sets.steps,['Warp',2,0,v=>engine[v]],['Space',100,0,v=>flags&4?'Bypass':v+'%']]
  if(bankTone&&(s[113]||s[112]>=28)){
    knobs=knobs.slice();knobs[1]=[s[112]===31?'Vibrato':s[112]>=28?'Wear':'Rise']
    if(s[112]===31)knobs[3]=['Express']
  }
  if(bankTone&&steps)knobs=[...sets.steps,['Part',48,0,v=>v?sets.drums[1][3](1+Math.floor((v-1)/3))+' '+['Bass','Keys','Pad'][(v-1)%3]:'Custom'],toneChoice]
  if(bankTone&&detail&&!steps)knobs=[toneChoice,['Play',2,0,v=>['Hit','Pad','Loop'][v]],['Chord',3,0,v=>['One','Min','Maj','Sus'][v]],['Cycle',3,0,v=>['2 bar','1 bar','1/2','1/4'][v]]]
  if(song&&track)knobs=[['Pattern',3,0,two],...sets.song.slice(1)]
  else if(s[64])knobs=morphKnobs(s)
  else if(page)knobs=patternKnobs(s)
  else if(fine){
    const n=s[42+track]||1
    knobs=[['Fine in',n],['Fine out',n],['Fade',140,0,v=>v+' ms'],['Auto play',1,0,v=>v?'On':'Off']]
  }else if(detail&&set==='Grain')knobs=[['Scan',100,-100],['Mix',100],['Interval',200,0,v=>v+' ms'],['Quality',2,0,v=>['Auto','22 kHz','44 kHz'][v]]]
  else if(s[49]&&set==='Clip'){
    knobs=knobs.slice();knobs[3]=['Gain',127,0,()=>'Auto '+s[50]]
  }
  if(s[134]>1)knobs=[['Pos',100],['Pitch',24,-24],['Width',100],['Space',100]]
  if(s[114])knobs=[['To',2,-1,v=>['None','A','B','C'][v+1]],['Level',100]]
  dials.forEach((update,i)=>update(knobs?.[i],s[40+i]))
  pad(s[64]?'':page===GATE?'beat':page&&!part?'':bus||grid?'':typing?'letters':steps||drums?'beat':part?'pitch':'')
  showNotes(s)
  if(!feedback || rec || confirm || page || s[64]){
    const hint=
    rec?(feed===-2?'Mix':feed===-1?'Voice':feed===-4?'Drums':'Bake')+' → '+String.fromCharCode(64+rec)+' · End Rec to keep the take':
    s[114]?'Pick tracks · Add source · K1 destination · Rebake records selected strips before shared FX':
    confirm?clear===1?'Clear this phrase everywhere it is used?':clear===2?'Remove the line from this row only?':'Confirm replacement or cancel to keep the original.':
    s[109]?'Stereo master · Back returns to your edit':
    s[64]?(detail?'K3 sets and holds position · K4 releases or holds': 'Select a destination · Set A and B · Enable and play to move'):
    page?patternHint(s):seqOpen?'Choose a page · Enable switches on the selected pattern':
    bus===1?'Resample = MIX → REC · Dry voice adds direct speech':bus?'FX cycles Filter, Delay and Plate · Select a track above':
    grid?'K1 glyph · K2 row · SEL inserts · Enter speaks the line':typing?'Tap a word or Alt + 1–9 · Tab accepts · Enter speaks the line':
    song||s[73]?songHint(s):bank?'Play loops the phrase · Queue for the next bar':
    bankTone?steps?'K3 loads bass, keys or pad · K4 voice · Ctrl+Z undo':detail?'Hit, Pad or Loop on next note · Freeze holds recent audio':'Choose a voice, then play a note · More for chords, pads and freeze':
    fine?'Gain toggles auto gain · Fine trim adjusts individual samples':steps&&mode<3?'ALGO picks a cut · Tap a white key to place it · K3 warps the beat · K4 adds space':steps?'Set pitch with K2 · Tap a step to add or remove a note':drums?'Style + Part replace this pattern · Ctrl+Z undoes · Fill plays once':
    part?'Choose an engine · Hear it, then Bake to a free track':hear?'Speak previews this line once · Play controls the song · Edit to type':run?'Rec captures voice · Mix → Resample captures the mix':'Play the song · Edit to type · Drag knobs up or right'
    if($('#hint').textContent!==hint)$('#hint').textContent=hint
  }
}
function frame(m){
  waiting=false
  const p=img.data
  for(let j=0;j<m.frame.length;j++){
    const v=m.frame[j];p[j*4]=(v>>11)*255/31;p[j*4+1]=((v>>5)&63)*255/63;p[j*4+2]=(v&31)*255/31;p[j*4+3]=255
  }
  ctx.putImageData(img,0,0)
  const s=m.state
  if(s[3]!==state[3])$('#tracks').style.setProperty('--active',s[3])
  if(s[32]!==state[32])$('#play').style.setProperty('--step',s[32])
  if(m.offer!==undefined)displayWords(m.offer)
  if(state.length&&(s[3]!==state[3]||s[51]!==state[51]||(!s[0]&&state[0])))releaseNotes()
  // Live modulation is sampled by the core. Only repaint the moving value
  // and position dial between control changes, not every button on the deck.
  const moving=s[64]&&s[13]
  const changed=s.some((v,i)=>(i<104||i>=109)&&i!==8&&i!==32&&i!==70&&i!==71&&i!==79&&!(moving&&i===42)&&state[i]!==v)
  if(changed)refresh(s)
  else if(moving&&s[42]!==state[42])dials[2](morphKnobs(s)[2],s[42])
  trackKeys.forEach((el,i)=>{
    const level=s[i+104]
    if(level!==state[i+104])illuminate(el,level/1000)
  })
  if(s[64]){
    const value=$('#morphValue')
    if(!state[64]||s[65]!==state[65]||s[70]!==state[70])value.textContent=routeUnits[s[65]](s[70])
    value.style.setProperty('--pos',s[71]+'%')
  }
  if(keys==='beat'&&([79,47,11,3,12,51,4,74].some(i=>s[i]!==state[i])||s.slice(85,101).some((n,i)=>state[85+i]!==n))){
    document.querySelectorAll('#keys button').forEach((b,i)=>{
      pressed(b,s[47]&(1<<i));b.classList.toggle('now',s[79]===i)
      const pitch=s[85+i]?signed(s[85+i]-25):''
      b.dataset.pitch=pitch;b.setAttribute('aria-label','Step '+(i+1)+(pitch?', pitch '+pitch:''))
    })
  }
  const panelChanged=changed||state[32]!==s[32]||state[79]!==s[79]||(moving&&s[42]!==state[42])
  state=s
  if(panelChanged)updatePanel(s)
}
worker.onmessage=({data:m})=>{
  if(m.frame)return frame(m)
  if(m.save)return persist(m.save)
  if(m.file)return download(m.file)
  if(m.opened!==undefined){
    opened=m.opened
    if(!initial.length)message('Browser storage unavailable. Use Projects to export.')
    else if(opened<0 && initial.some(Boolean))message('Local data unreadable. Started blank without saving.')
    else if(opened>0)message('Recovered a previous save. Export a backup to keep a copy.')
    return
  }
  $('#status').textContent=m.error||''
  if(m.error)message(m.error)
  if(m.ready){
    $('#question p').textContent=`Validated ${m.ready}. Replace current work? Unsaved edits will be lost. The local save stays unchanged until you Save.`
    $('#question').hidden=false;$('#cancel').focus()
  }
  if(m.restored){panel('');message('Restored. Save to keep this version.');canvas.scrollIntoView({block:'nearest'})}
}
function paint(t){
  if(!waiting && t-last>(state[31]?28:14)){waiting=true;last=t;worker.postMessage({tick:1});trace()}
  requestAnimationFrame(paint)
}
requestAnimationFrame(paint)

let repeat,held,repeated,heldOffer
function release(){clearTimeout(held);clearInterval(repeat)}
document.addEventListener('pointerdown',e=>{
  repeated=null;release()
  const el=e.target.closest('button[data-a]')
  if(!el||el.disabled)return
  if(el.id==='sel')heldOffer=offer
  const [k,d]=el.dataset.a.split(',').map(Number)
  if(k===30){
    if(e.button!==0)return
    e.preventDefault();el.setPointerCapture(e.pointerId)
    noteOn(e.pointerId,d);return
  }
  if(![7,8,43,60].includes(k))return
  el.setPointerCapture(e.pointerId)
  held=setTimeout(()=>{repeated=el;send(k,d);repeat=setInterval(()=>send(k,d),75)},350)
})
for(const name of ['pointerup','pointercancel','lostpointercapture'])window.addEventListener(name,e=>{
  noteOff(e.pointerId);release()
},true)
for(const name of ['blur','pagehide'])window.addEventListener(name,()=>{release();releaseNotes()})
document.addEventListener('click',e=>{
  const keycap=e.target.closest('button:enabled')
  if(keycap)scan(keycap)
  const el=e.target.closest('button[data-a]')
  if(el && e.detail)el.blur()
  if(el && el!==repeated){
    const [key,d]=el.dataset.a.split(',').map(Number)
    if(el.id==='sel'&&e.detail&&heldOffer!==offer)return
    if(key!==30)command(key,d)
    else if(!e.detail){noteOn('assist',d);noteOff('assist')}
  }
  repeated=null
})
$('#motion').onchange=()=>send(26)
document.addEventListener('keydown',e=>{
  if(e.defaultPrevented)return
  if(e.target===picker)return
  if(e.target.matches('input,select,textarea') || e.target.isContentEditable || e.target.closest('#guide') || e.isComposing)return
  if(!$('#question').hidden){if(e.key==='Escape')cancelRestore();return}
  const typing=state[1]&&!state[3],grid=state[5]
  if(e.altKey){
    if(offer&&!e.ctrlKey&&!e.metaKey&&/^Digit[1-9]$/.test(e.code)){
      e.preventDefault()
      if(!e.repeat)pickWord(offer,Number(e.code[5])-1)
    }
    return
  }
  if(e.ctrlKey||e.metaKey){
    if(e.key.toLowerCase()==='z'&&!state[12]&&!state[51]&&!state[64]&&(!state[3]||state[4]||state[73]||state[11]||state[3]===1)){e.preventDefault();send(39)}
    return
  }
  if(keys==='pitch'){
    const pad=e.target.closest('#keys button')
    const index=keyNames.indexOf(e.key.toUpperCase())
    if(index>=0 || (pad && (e.key===' '||e.key==='Enter'))){
      e.preventDefault()
      if(!e.repeat)noteOn(e.code,index>=0?register+index-4:Number(pad.dataset.a.split(',')[1]))
      return
    }
  }
  // Once typing starts, Space and Enter belong to the line, not to the
  // last toolbar button clicked (for example Enable sound).
  const letter=(typing||canWrite(state))&&/^[a-z0-9 .,!?':;\-]$/i.test(e.key)
  if(letter&&e.key!==' '&&e.target.matches('button,[role="spinbutton"]'))e.target.blur()
  if((e.key===' '||e.key==='Enter') && e.target.matches('button:focus-visible'))return
  let a={Escape:[11],ArrowLeft:[typing&&!grid?8:5,-1],ArrowRight:[typing&&!grid?8:5,1],Enter:[1]}[e.key]
  if(grid && ['ArrowDown','ArrowUp'].includes(e.key))a=[15,e.key==='ArrowDown'?1:-1]
  if(offer && ['ArrowDown','ArrowUp'].includes(e.key))a=[5,e.key==='ArrowDown'?1:-1]
  if(typing && e.key==='Backspace')a=[7]
  if(typing && e.key==='Delete')a=[43]
  if(typing && (grid||offer?.words.length) && e.key==='Tab'&&!e.shiftKey&&!e.target.matches(':focus-visible'))a=[6]
  if(letter)a=[9,e.key.charCodeAt(0)]
  else if(!typing && e.key===' ')a=[1]
  if(!a)return
  e.preventDefault()
  if(e.repeat&&![5,7,8,9,15,43].includes(a[0]))return
  const cap=$(`button[data-a="${a[0]===9?'9,'+e.key.toUpperCase().charCodeAt(0):a.join(',')}"]`)
  if(cap)scan(cap)
  command(...a)
})
document.addEventListener('keyup',e=>noteOff(e.code))
document.addEventListener('visibilitychange',()=>{
  if(document.hidden){release();releaseNotes();command(28);context?.suspend();illuminate(meter,0)}
})
