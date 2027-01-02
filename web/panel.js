/* Physical view of the same instrument. The LCD, parameter controls, word
   offers and track buttons move between views without restarting the core. */
const instrument=$('#instrument'),monitor=$('.monitor'),large=$('#large')
let studio=location.hash==='#studio',hardware=false
function arrangePanel(){
  if(large.open)large.close()
  releaseNotes()
  hardware=!studio
  document.body.classList.toggle('hardware',hardware)
  instrument.hidden=!hardware
  $('#switchView').textContent=hardware?'Studio':'FM-1'
  $('#switchView').title=hardware?'Open the expanded editing controls':'Show the FM-1 panel'
  $('#map').hidden=!hardware
  if(hardware){
    $('#zoom').append(monitor);$('#pots').append($('#knobs'));$('#fast').append($('#tracks'),words)
  }else{
    $('.surface').prepend(monitor);$('#pages').before($('#tracks'));$('#keys').before(words,$('#knobs'))
  }
  if(state.length)updatePanel(state)
}
$('#switchView').onclick=()=>{studio=!studio;arrangePanel()}
$('#zoom').onclick=()=>{large.append(monitor);large.showModal();$('#closeLarge').blur()}
$('#closeLarge').onclick=()=>large.close()
large.onclose=()=>{if(hardware)$('#zoom').append(monitor)}
function soundIndicator(){
  const live=context?.state==='running'
  $('#audioOn').classList.toggle('on',live)
  $('#audioOn').textContent=live?'Sound on':'Enable sound'
  if(context)context.onstatechange=soundIndicator
}
$('#audioOn').onclick=async()=>{
  try{
    if(context?.state==='running'){releaseNotes();await command(28);await context.suspend()}
    else await sound()
  }catch{message('Check this browser’s audio permissions.')}
}
function lightKey(el){
  if(!el)return
  el.classList.add('hit');clearTimeout(el.timer)
  el.timer=setTimeout(()=>el.classList.remove('hit'),180)
}
const knobsByName={},panelButtons={},keyRows={}
const modeNames={44:'Euclid',45:'Orbit',46:'Envelope',47:'Arp',48:'Gate'}
function panelMode(s){
  return s[109]?'Scope':s[122]?'Project':s[117]?'Sources':s[6]?'Record':s[64]?'Morph':modeNames[s[51]]||
    (s[114]?'Rebake':['','Mix','Filter','Delay','Plate'][s[12]])||
    (s[4]?'Song':s[14]?'Phrases':s[5]?'Characters':s[1]&&!s[3]?'Text':s[11]?'Steps':s[3]<2?tracks[s[3]]:engine[s[27]])
}
function navTurn(name,d){
  if(!state.length||!d)return
  const s=state,el=knobsByName[name]
  if(el.getAttribute('aria-disabled')==='true')return
  if(name==='MASTER'){
    masterLevel=Math.max(0,Math.min(1,masterLevel+d/100))
    outputGain?.gain.setTargetAtTime(masterLevel,context.currentTime,.01)
    el.querySelector('output').textContent=Math.round(100*masterLevel)+'%'
    el.setAttribute('aria-valuetext',el.querySelector('output').textContent)
    mapping('MASTER','Output volume',el.querySelector('output').textContent)
    el.angle=270*masterLevel-135
  }else{
    el.angle+=d*18
    if(name==='SELECT')command(5,d)
    if(name==='PRESETS'){
      if(s[1]&&!s[3])command(8,d)
      else {releaseNotes();worker.postMessage({trackDelta:d})}
    }
    if(name==='ALGO')command(4,d)
  }
  el.setAttribute('aria-valuenow',name==='MASTER'?Math.round(masterLevel*100):(el.angle/18))
  el.style.setProperty('--angle',el.angle+'deg');lightKey(el);lightKey(keyRows[name])
}
for(const name of ['MASTER','SELECT','PRESETS','ALGO']){
  const el=document.createElement('div');knobsByName[name]=el
  el.className='encoder';el.tabIndex=0;el.setAttribute('role','spinbutton');el.setAttribute('aria-label',name)
  el.setAttribute('aria-valuenow',name==='MASTER'?100:0)
  el.innerHTML=name+'<i><output></output></i>';el.angle=name==='MASTER'?135:0
  el.style.setProperty('--angle',el.angle+'deg')
  if(name==='MASTER')el.querySelector('output').textContent='100%'
  $('#encoders').append(el)
  let drag
  el.onpointerdown=e=>{
    if(e.button||drag||el.getAttribute('aria-disabled')==='true')return
    el.setPointerCapture(e.pointerId);drag={id:e.pointerId,pos:e.clientX-e.clientY}
  }
  el.onpointermove=e=>{
    if(e.pointerId!==drag?.id)return
    const unit=(name==='MASTER'?2:12)*(e.shiftKey?2:1)
    const delta=Math.trunc((e.clientX-e.clientY-drag.pos)/unit)
    drag.pos+=delta*unit;navTurn(name,delta)
  }
  el.onlostpointercapture=()=>{drag=null}
  el.onwheel=e=>{e.preventDefault();navTurn(name,-Math.sign(e.deltaY))}
  el.onkeydown=e=>{
    const d={ArrowLeft:-1,ArrowDown:-1,ArrowUp:1,ArrowRight:1}[e.key]
    if(d){e.preventDefault();e.stopPropagation();navTurn(name,d)}
  }
}
const panelNames=['FX','SEL','ENV','LFO','EDIT','GLO','HOME','SAVE','ARP','SEQ','PLAY','REC','OCT−','OCT+']
const hotkeys={FX:'F',SEL:'G',ENV:'V',LFO:'L',EDIT:'E',GLO:'M',HOME:'Esc',SAVE:'Ctrl S',ARP:'[',SEQ:']',PLAY:'Enter',REC:'R','OCT−':'−','OCT+':'+'}
const panelAction={}
for(const name of panelNames){
  const el=document.createElement('button');panelButtons[name]=el
  el.dataset.panel=name;el.textContent=name
  $(name.startsWith('OCT')?'#octaves':'#switches').append(el)
  el.onclick=()=>{
    if(el.disabled)return
    el.blur();lightKey(el);lightKey(keyRows[name]);panelAction[name]?.()
  }
}
const white=[0,2,4,6,7,9,11,12,14,16,18,19,21,23,24,26]
const letters='ABCDEFGHIJKLMNOPQRSTUVWXYZ ',pitchNames=['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B']
let keyMode='',lastRegister=0,lastEngine=-1
const touches=Array.from(letters,(letter,i)=>{
  const el=document.createElement('button'),step=white.indexOf(i)
  if(step<0){
    el.className='accidental'
    el.style.left=(1.5+white.indexOf(i-1)*6.06+5.73)+'%'
  }
  $('#keybed').append(el)
  function start(id){
    if(el.disabled)return
    if(keyMode==='pitch')noteOn(id,Math.max(-24,Math.min(24,i-12+register)))
    if(keyMode==='letters')command(9,letter.charCodeAt(0))
    if(keyMode==='beat'&&step>=0)command(22,step)
    lightKey(el)
  }
  el.onpointerdown=e=>{if(!e.button){e.preventDefault();el.setPointerCapture(e.pointerId);start(e.pointerId)}}
  el.onlostpointercapture=e=>noteOff(e.pointerId)
  el.onclick=e=>{if(!e.detail){start('assist');noteOff('assist')}}
  return el
})
function updateBed(s){
  const mode=s[109]||s[117]||s[122]||s[4]||s[12]||s[64]||s[20]||s[35]>=0?'':
    keys==='pitch'||keys==='beat'?keys:!s[3]&&!s[51]?'letters':''
  const change=mode!==keyMode||lastRegister!==register||lastEngine!==s[27]
  keyMode=mode;lastRegister=register;lastEngine=s[27]
  touches.forEach((el,i)=>{
    const step=white.indexOf(i),n=i-12+register
    if(change||!el.textContent){
      // Sample keys are transpositions; synth registers depend on the patch.
      const legend=s[27]<3?signed(n):pitchNames[(n+24)%12]
      const label=mode==='letters'?(i===26?'SP':letters[i]):mode==='beat'?(step<0?'·':step+1):legend
      el.textContent=label
      if(mode==='pitch'&&i>=8&&i<=16){const cap=document.createElement('span');cap.textContent=keyNames[i-8];el.append(cap)}
      el.disabled=!mode||(mode==='beat'&&step<0)||(mode==='pitch'&&Math.abs(n)>24)
      el.setAttribute('aria-label',mode==='letters'?(i===26?'Space':'Type '+label):mode==='beat'?'Step '+label:legend+' · '+signed(n)+' semitones')
    }
    const on=mode==='beat'?step>=0&&s[47]&(1<<step):mode==='pitch'&&(s[n<0?60:61]&(1<<(n<0?n+24:n)))
    pressed(el,on);el.classList.toggle('stepNow',mode==='beat'&&step>=0&&step===s[79])
    el.classList.toggle('playing',mode==='pitch'&&[...notes.values()].includes(n))
  })
}
for(let i=0;i<16;i++)$('#clockStrip').append(document.createElement('i'))
for(const [heading,names] of [['Encoders',['MASTER','SELECT','PRESETS','ALGO','K1','K2','K3','K4']],['Panel',panelNames.slice(0,10)],['Performance',[...panelNames.slice(10),'KEYS','PANIC']]]){
  const group=document.createElement('div');group.innerHTML=`<h3>${heading}</h3><dl></dl>`
  $('#mapRows').append(group)
  for(const name of names){
    const row=document.createElement('div');row.innerHTML=`<dt>${name}</dt><dd><span></span><kbd></kbd></dd>`
    group.lastChild.append(row);keyRows[name]=row
  }
}
function mapping(name,label,shortcut=''){
  const row=keyRows[name];row.hidden=!label
  if(!label)return
  const cap=row.querySelector('kbd');cap.hidden=!shortcut
  if(cap.textContent!==shortcut)cap.textContent=shortcut
  const value=row.querySelector('span');if(value.textContent!==label)value.textContent=label
}
// Letters on VOICE belong to the draft, even before the first TEXT frame.
// The native TYPE command enters the editor and inserts the first letter.
function canWrite(s){
  return s[127]&&!s[6]&&!s[20]&&s[35]<0&&!s[128]
}
function updatePanel(s){
  if(!s.length)return
  const name=panelMode(s),track=s[3],text=s[1]&&!track,grid=s[5],part=track>=2,bus=s[12],bank=s[14],song=s[4],page=s[51],morph=s[64]
  const project=s[122],source=s[117],confirm=s[20]||s[35]>=0,record=s[6],pitch=keys==='pitch',running=s[0],scope=s[109]
  const write=(id,t)=>{const el=$(id);if(el.textContent!==t)el.textContent=t}
  write('#modeName',name);write('#partName',`${tracks[track]}  /  ${name==='Voice'||name==='Text'||grid?voice[s[23]]:name===tracks[track]?$('#selection').textContent:name}`)
  const live=running||s[126]||s[7]||s[119]
  write('#transportState',record?'Recording':running?'Playing':live?'Preview':'Stopped')
  $('#transportState').className=record?'recording':live?'live':''
  Array.from($('#clockStrip').children).forEach((el,i)=>el.classList.toggle('lit',i===s[32]))
  updateBed(s)
  const playTip=s[132]?'Type on your PC keyboard and press Enter to hear the line. Or press SEL for an example.':text?grid?'Turn K1 and K2 to choose a character. SEL inserts it. LFO returns to words.':'Enter speaks. Tab accepts a word. REC prints the whole line. SEQ loops it with the beat.':
    s[127]?running?'Type over the beat. REC prints the whole line from the start.':'Type or paste a line. SEL speaks it. ENV opens a new line. PLAY starts the song.':$('#hint').textContent
  write('#playTip',playTip)
  const select=scope?'':project?'Operation':source?'Sound':morph?'Destination':page?$('#browse .line').hidden?'':$('#selection').textContent:bus===1?'Channel':bus?'Effect':song?'Song row':grid?'Character':text?'Suggestion':s[11]?'Pitch':part?'Engine':track?'Drum lane':'Phrase'
  const algo=scope||source||project||bus?'':text?'Voice':song?'Section':morph?'':page?$('#algo').hidden?'':'Scale':part?s[27]===3?'Synth voice':s[27]<3?'Slice':'':track?'':'Voice'
  const rotary={MASTER:'Output volume',SELECT:select,PRESETS:project||scope?'':text?'Cursor':source?'Source bank':'Track',ALGO:algo}
  const display={SELECT:bank||s[127]&&!text?two(s[2]):song?two(s[15]):grid?glyphName(s[21]):text?s[34]?`${s[33]+1}/${s[34]}`:'—':'',
    PRESETS:text?s[37]:tracks[track],ALGO:algo==='Voice'?voice[s[23]]:''}
  for(const [k,v] of Object.entries(rotary)){
    const el=knobsByName[k];el.title=v?`${k} · ${v} · Drag or scroll`:'Not assigned'
    if(k!=='MASTER')el.querySelector('output').textContent=v?display[k]:''
    el.setAttribute('aria-disabled',!v);el.setAttribute('aria-valuetext',el.querySelector('output').textContent||v)
    mapping(k,v,k==='SELECT'?(text&&!grid?'↑ ↓':'← →'):k==='PRESETS'&&text&&!grid?'← →':k==='MASTER'?Math.round(masterLevel*100)+'%':'')
  }
  document.querySelectorAll('#knobs .dial').forEach((el,i)=>{
    mapping('K'+(i+1),$('#knobs').hidden||el.hidden?'':el.querySelector('span').textContent,el.querySelector('output').textContent)
  })
  const trigger=(k,d=1)=>()=>command(k,d)
  const click=id=>()=>$(id).click()
  const actions={
    HOME:[$('#home').textContent,click('#home')],SAVE:['Save locally',click('#save')],PLAY:[$('#play').textContent,trigger(1)],REC:[$('#rec').textContent,click('#rec')],
    EDIT:[$('#edit').textContent,click('#edit')],GLO:['Mixer',trigger(32)],FX:[song?'Pause lane':'Effects',trigger(song?57:33)],
    SEL:[bank||song?'Edit selection':morph?(s[68]?'Disable':'Enable'):page?$('#activate').textContent:$('#sel').textContent,bank||song?trigger(2):morph||page?trigger(49):click('#sel')],
    ENV:bank||song?['Copy',trigger(38)]:part?['Envelope',trigger(46)]:null,
    ARP:part&&!song?['Arpeggiator',trigger(47)]:['Phrases',trigger(37)],
    SEQ:track===1&&running&&!song&&!bus&&!page&&!morph?['Fill',trigger(63)]:part&&!song&&!s[73]?['Steps',trigger(31)]:['Song',trigger(23)],
    LFO:song?['Loop',trigger(42)]:text?[grid?'Back to words':'Character grid',trigger(12)]:['Morph',trigger(53)],
    'OCT−':text?['Erase',trigger(7)]:pitch?['Lower range',click('#register button:first-child')]:['Previous',trigger(5,-1)],
    'OCT+':pitch?['Raise range',click('#register button:last-child')]:song||bank?['Queue',trigger(41)]:['Key map',trigger(72)]
  }
  if(s[127])actions.ENV=['New line',trigger(69)]
  if(s[129])actions.SEQ=['Chop beat',trigger(73)]
  if(s[134])actions['OCT+']=[s[134]>1?'Dry clip':'Drone',trigger(75)]
  if(s[134]>1){mapping('SELECT','Drone character','← →');write('#playTip','SELECT chooses Aura, Hollow or Static. ALGO moves to another cut. OCT+ restores the original.')}
  if(page===ORBIT)actions.SEL=['Clear step',trigger(6)]
  if(page===ARP)actions.SEL=['Clear chord',trigger(6)]
  if(s[11]&&!s[73]&&s[27]<3)actions.EDIT=['Layer new line',trigger(69)]
  if(text&&s[127]){actions.SEQ=[$('#lineBeat').textContent,trigger(70)];actions.ARP=['Add bar to song',trigger(71)]}
  if(track===1&&!running&&!song&&!bus&&!page&&!morph&&!s[73]&&!s[133])actions.SEL=null
  if(s[73]&&track===1)actions.SEL=['Back to song',trigger(2)]
  if(text&&!grid&&!s[34])actions.SEL=null
  if($('#edit').disabled)actions.EDIT=null
  if(!$('#option').hidden&&!morph&&!page)actions['OCT−']=[$('#option').textContent,click('#option')]
  if(s[127]&&!text&&!running&&s[130])actions['OCT−']=['Play beat',trigger(74)]
  if(source){actions.EDIT=[$('#favorite').textContent,click('#favorite')];actions.LFO=['Random',trigger(67)];actions['OCT−']=[$('#cueDetail').textContent,click('#cueDetail')]}
  if(project||confirm||scope||record){
    for(const k of panelNames)if(!['HOME',...(project?['SEL','OCT−','OCT+']:confirm?['SEL']:record?['REC']:['PLAY'])].includes(k))actions[k]=null
    if(confirm&&s[35]>=0){actions.REC=[$('#proceed').textContent,click('#proceed')];actions.SEL=null}
    else if(confirm)actions.SEL=[$('#proceed').textContent,click('#proceed')]
  }
  if(s[128]){
    for(const k of panelNames)actions[k]=null
    actions.HOME=actions['OCT+']=['Back',trigger(72,0)]
    actions['OCT−']=['Next page',trigger(5)]
    mapping('SELECT','Map page','');write('#playTip','Turn SELECT to browse the cards. OCT+ returns.')
  }
  for(const k of panelNames){
    const el=panelButtons[k],item=actions[k]
    panelAction[k]=item?.[1];el.disabled=!item
    el.title=item?`${k} · ${item[0]}`:`${k} · Not assigned`
    const shortcut=hotkeys[k]
    const reserved=canWrite(s)&&/^[A-Z]$/.test(shortcut)
    mapping(k,item?.[0],text&&k==='OCT−'?'Backspace':text&&k==='SEL'?'Tab':
      reserved||pitch&&keyNames.includes(shortcut)?'':shortcut)
    pressed(el,({PLAY:text?s[126]:running,REC:record,EDIT:text,GLO:bus===1,FX:bus>1,ARP:bank||page===ARP,LFO:grid||morph,SEQ:song||s[11],ENV:page===ENV})[k])
  }
  mapping('KEYS',keyMode==='letters'?'Type a line':keyMode==='beat'?'Toggle steps':pitch?'Play notes':'',pitch?'A…L':canWrite(s)?'A…Z':'')
  mapping('PANIC','Stop all sound','Shift Esc')
}
function keyboardReserved(e){
  return e.defaultPrevented||e.isComposing||e.target.isContentEditable||e.target.closest('input,select,textarea,aside,a,summary')||!$('#question').hidden
}
document.addEventListener('paste',e=>{
  if(keyboardReserved(e)||!canWrite(state))return
  const text=e.clipboardData?.getData('text/plain').replace(/[\r\n\t]+/g,' ')
  if(!text)return
  e.preventDefault()
  if(!/^[a-z0-9 .,!?':;\-]+$/i.test(text)){message('Use letters A–Z, digits and FM-1 punctuation.');return}
  if(text.length>64-state[10]){message(`Only ${64-state[10]} characters left on this line.`);return}
  if(e.target.matches('button,[role="spinbutton"]'))e.target.blur()
  for(const c of text)send(9,c.charCodeAt(0))
})
document.addEventListener('keydown',e=>{
  if(keyboardReserved(e))return
  if(e.key==='Escape'&&large.open){e.stopImmediatePropagation();return}
  if(e.shiftKey&&e.key==='Escape'){e.preventDefault();command(28);return}
  if(!hardware||!state.length||e.altKey)return
  const k=e.key.toUpperCase(),typing=state[1]&&!state[3]
  if(e.ctrlKey||e.metaKey){if(k==='S'){e.preventDefault();if(!e.repeat)panelButtons.SAVE.click()}return}
  if(canWrite(state)&&k.length===1&&glyphs.includes(k)){
    if(e.key===' '&&e.target.matches('button:focus-visible'))return
    lightKey(touches[letters.indexOf(k)]);return
  }
  if(typing||keys==='pitch'&&keyNames.includes(k))return
  const name=Object.keys(hotkeys).find(n=>hotkeys[n]===(k==='-'?'−':k))
  if(name&&!panelButtons[name].disabled){e.preventDefault();if(!e.repeat)panelButtons[name].click()}
},true)
arrangePanel()
