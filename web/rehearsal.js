// Every instrument has a separate WASM memory and packet buffer.
// Only the shared AudioWorklet's demand advances the clocks during playback.
function rehearse(){
  let module,units,link,timer,frames=0,connected=true,paused=false,started=false
  let roster=false,kick=0,expires=0,bpm=0,nextBpm=0,tempoAt=0
  let revision=0
  const decoder=new TextDecoder()
  const say=hint=>postMessage({hint})
  const bytes=(c,p,n)=>new Uint8Array(c.memory.buffer,p,n)
  const packet=c=>bytes(c,c.packet(),c.status(4))
  function pendingClient(host){
    for(let i=0;i<4;i++)if(host.peer(i,1)===1)return host.peer(i,0)
    return 0
  }
  function exchange(){
    if(!connected)return
    const host=units[0].c
    for(let i=1;i<units.length;i++){
      const client=units[i].c
      if(client.status(2))continue
      client.ping();packet(host).set(packet(client))
      if(!host.recv_from(i+1))continue
      packet(client).set(packet(host))
      if(!client.recv_pulse())continue
      // Pulse v6 advertises the host clock only to players. Read the actual
      // announcement rather than advancing a second tempo clock in JS.
      const p=new DataView(host.memory.buffer,host.packet(),host.status(4))
      if(p.getUint32(0,true)===0x374d4252 && p.getUint32(28,true)){
        bpm=p.getUint32(28,true);tempoAt=p.getUint32(64,true);nextBpm=p.getUint32(68,true)
      }
    }
  }
  function pack(c){
    const n=c.pack()
    if(!n||!c.validate(n))throw Error('Project unavailable')
    return bytes(c,c.storage(),n)
  }
  function local(u){
    // RMB's fixed phrase bank follows its four-byte format tag. Read only
    // on selection/change, never in the render loop or from another unit.
    const data=pack(u.c),p=4+71*u.c.state(2)
    u.text=decoder.decode(data.subarray(p,p+u.c.state(10)))
    u.revision=++revision
  }
  function candidate(c,index){
    const p=c.suggestion(index)
    return p?decoder.decode(bytes(c,p,12)).split('\0',1)[0]:''
  }
  function predictions(u){
    const c=u.c,words=[]
    if(u.editing)for(let j=0;j<Math.min(9,c.state(34));j++){
      const word=candidate(c,j)
      if(!word)break
      words.push(word)
    }
    return {revision:u.revision,caret:c.state(37),selected:c.state(33),words}
  }
  function row(u,assign=false){
    const c=u.c
    c.action(23,1)
    c.action(5,u.target-c.state(15))
    if(assign)c.action(14,c.state(2)-c.state(40))
    u.row=c.state(40)
    c.action(23,1)
  }
  function instrument(i,data){
    const c=new WebAssembly.Instance(module).exports
    c.setup(i+1)
    if(data){
      bytes(c,c.storage(),data.length).set(data)
      if(!c.unpack(data.length))throw Error('Cannot reopen project')
    }
    // The local arrangement determines what DROP means. Mark the first row
    // on every instrument; the native scheduler, not JS, performs the jump.
    c.action(23,1)
    if(!i)bpm=c.state(42)
    if(c.state(16)!==5)c.action(4,5-c.state(16))
    c.action(23,1)
    const u={i,c,target:i?1:0,approved:false,editing:false,index:0,monitor:true}
    row(u);c.action(3,u.row-c.state(2));local(u)
    return u
  }
  function open(){
    const projects=units?.map(u=>pack(u.c).slice())||[null,null]
    units=projects.map((data,i)=>instrument(i,data))
    paused=started=roster=false;connected=true;frames=kick=tempoAt=nextBpm=0
    exchange()
    link?.postMessage('flush')
  }
  function render(buf){
    if(paused){buf?.fill(0);return}
    if(buf)buf.fill(0)
    let audible=0
    for(const u of units)if(u.monitor)audible++
    const gain=1/Math.max(1,audible)
    for(let offset=0;offset<512;offset+=256){
      for(const {c,monitor} of units){
        const left=c.render(256)
        if(!buf||!monitor)continue
        const l=new Float32Array(c.memory.buffer,left,256)
        const r=new Float32Array(c.memory.buffer,c.right_output(),256)
        for(let j=0;j<256;j++){
          const x=j+offset
          buf[x]+=l[j]*gain;buf[x+512]+=r[j]*gain
        }
      }
      frames+=256
      if(frames%2048===0)exchange()
    }
  }
  function entry(c,index){
    if(!c.status(5))return null
    const text=decoder.decode(bytes(c,c.line_text(index),65)).split('\0')[0]
    return {ref:c.message_ref(index),verb:c.verb(index),creator:c.creator(index),performer:c.performer(index),row:c.row(index),text}
  }
  function show(){
    const host=units[0].c
    const seats=Array.from({length:4},(_,i)=>({id:host.peer(i,0),status:host.peer(i,1),age:host.peer(i,2),
      rtt:host.peer(i,3),skew:host.peer(i,4),ready:!!host.peer(i,5)}))
    const pending=pendingClient(host)
    const seat=host.seat_turn(0)
    if(host.status(2))roster=false
    if(kick&&(!roster||frames>=expires||seats[seat].id!==kick)){host.remove_cancel();kick=0}
    const views=units.map(u=>{
      const {c,approved,editing,text,row,target,monitor}=u
      const frame=new Uint16Array(c.memory.buffer,c.draw(Math.round(frames*1000/44100)),57600).slice()
      // log_turn(0) clears native notices. Only query it while scrolled back.
      const count=c.status(5),index=u.index?c.scroll(0):0
      return {frame,approved,editing,text,row,target,monitor,count,index,entry:entry(c,index),me:c.status(6),
        ...predictions(u),level:paused?0:c.state(104),
        locked:!!c.status(1),lost:!!c.status(2),speaking:!!c.status(3),sharing:!!c.status(8),
        focus:c.state(2),playing:!!c.state(0),bar:c.state(38),step:c.state(32),
        synced:!!c.status(11),turn:c.status(12),live:!!c.status(13),joinAt:c.status(14),reason:c.status(15),
        ready:!!c.status(16),dropAt:c.status(18),armed:!!c.status(19),breakIn:c.break_in(),
        answer:c.status(20),answerLive:c.status(21),tone:c.status(22),shape:c.status(23),nextTurn:c.status(24),
        fillAt:c.status(25),asking:c.status(26),floor:c.status(29)}
    })
    postMessage({views,started,paused,connected,seats,pending,roster,seat,kick,bpm,nextBpm,tempoAt,
      clients:host.status(7),ready:host.status(17)},views.map(v=>v.frame.buffer))
  }
  function move(u,pos){
    if(!u.editing||!Number.isInteger(pos)||pos<0||pos>u.text.length)return
    u.c.action(8,pos-u.c.state(37));u.revision=++revision
  }
  function edit(u,{text:value,pos}){
    if(!u.editing||value.length>64||/[^A-Z0-9 .,?!'\-:;]/.test(value))return
    const c=u.c
    let prefix=0,suffix=0
    while(prefix<value.length&&u.text[prefix]===value[prefix])prefix++
    while(suffix<Math.min(value.length,u.text.length)-prefix&&u.text.at(-1-suffix)===value.at(-1-suffix))suffix++
    move(u,prefix)
    for(let j=prefix;j<u.text.length-suffix;j++)c.action(43,1)
    for(let j=prefix;j<value.length-suffix;j++)c.action(9,value.charCodeAt(j))
    local(u)
    move(u,pos)
  }
  function accept(u,{token,index,focus,caret,word}){
    const c=u.c
    if(!u.editing||token!==u.revision||focus!==c.state(2)||caret!==c.state(37)||
       !Number.isInteger(index)||index<0||index>=9||!word||word!==candidate(c,index))return
    c.action(5,index-c.state(33))
    if(c.state(33)!==index)return
    c.action(6,1);local(u)
    return {text:u.text,pos:c.state(37)}
  }
  function command({cmd,i,value}){
    const host=units[0].c,u=units[i],c=u?.c
    switch(cmd){
      case 'add':
        if(!connected||units.length>=4||!host.status(1)||units.some(v=>!v.c.status(1)&&!v.c.status(2)))return
        units.push(instrument(units.length))
        say('Confirm the new client on both screens. A larger audience resets sharing.')
        break
      case 'approve':
        if(!i&&(!value||pendingClient(host)!==value))return
        c.pair_only();u.approved=true;break
      case 'ready':if(!c.ready(value))say('The host has already called the start.');break
      case 'join':if(!c.join_live())say('Wait for a live host before joining.');break
      case 'play':
        if(started)paused=!paused
        else if(connected && host.cue())started=true
        else say('At least one confirmed client must opt in with Ready.')
        if(paused)link.postMessage('flush')
        break
      case 'background':
        if(started){paused=true;link.postMessage('flush')}
        break
      case 'break':if(!host.queue_break())say('Wait for the next available break.');break
      case 'fill':if(!connected||!c.band_fill())say('Wait for a live turn and a free fill slot.');break
      case 'tone':c.color_reply(1,0);break
      case 'shape':c.color_reply(0,1);break
      case 'answer':{
        const current=entry(c,c.scroll(0))
        if(!connected || c.status(20)!==value.queued || (!value.queued && current?.ref!==value.ref)){
          say('Selection changed. Choose the entry again.');break
        }
        if(!c.answer()){say('Choose a recently shared line from another player.');break}
        say(c.status(20)?'Answer armed for your next vocal turn. Play credit will be shared.':'Answer cancelled.');break
      }
      case 'cueDrop':if(!host.queue_drop())say('Wait for the next available drop.');break
      case 'tempo':
        if(!Number.isInteger(value)||!host.queue_tempo(value))say('Choose 50–180 BPM during playback, outside a join or pending change.')
        break
      case 'roster':
        if(!units[0].editing&&host.roster()){roster=!roster;kick=0}
        break
      case 'seat':
        if(roster&&host.peer(value,0)){host.seat_turn(value-host.seat_turn(0));kick=0}
        break
      case 'remove':
        if(roster&&host.peer(host.seat_turn(0),0)===value){kick=host.remove_prompt();expires=frames+4*44100}
        break
      case 'cancel':host.remove_cancel();kick=0;break
      case 'confirm':{
        if(!kick||value!==kick||!roster)return
        const ip=host.remove_confirm(),guest=units[ip-1]
        kick=0
        if(!guest){say('Confirmation expired. Select the client again.');break}
        packet(guest.c).set(packet(host))
        if(guest.c.recv_pulse()){
          guest.monitor=false
          say('Client removed. Local playback continues with its monitor muted.')
        }
        break
      }
      case 'monitor':u.monitor=!u.monitor;break
      case 'drop':connected=false;say('Packets stopped. Each instrument continues on its local clock.');break
      case 'leave':open();say('Session ended. Local banks kept. Confirm each client for a new session.');break
      case 'older':case 'newer':u.index=c.scroll(cmd==='older'?1:-1);break
      case 'prev':case 'next':c.action(3,cmd==='prev'?-1:1);local(u);break
      case 'edit':
        u.editing=!u.editing
        c.action(2,1);c.panel(u.editing?0:1)
        u.revision=++revision
        break
      case 'type':edit(u,value);break
      case 'move':move(u,value);break
      case 'pick':postMessage({picked:i,result:accept(u,value)});break
      case 'assign':row(u,true);say(`Phrase ${u.row+1} assigned to row ${u.target+1}.`);break
      case 'share':
        if(!connected||!c.share())say('Cannot share. Check the link and choose a phrase with words.')
        else{u.index=c.scroll(0);say(c.status(8)?'Sharing enabled for these words.':'Future plays of this phrase are private.')}
        break
      case 'copy':{
        const current=entry(c,c.scroll(0))
        if(!current||JSON.stringify(current)!==JSON.stringify(value)){say('Selection changed. Choose the entry again.');break}
        const id=c.reuse()
        if(!id){say('Choose another player’s line and make sure a bank slot is free.');break}
        local(u);say(`Copied to private phrase ${id}. Assign it to row ${u.target+1} and Share to log its plays.`)
        break
      }
    }
    exchange()
  }
  onmessage=({data:m})=>{
    if(m.bytes){
      module=new WebAssembly.Module(m.bytes);open()
      timer=setInterval(()=>render(null),12)
    }else if(m.port){
      clearInterval(timer);link=m.port
      link.onmessage=({data})=>{render(data);link.postMessage(data,[data.buffer])}
    }else if(m.cmd)command(m)
    else show()
  }
}

const $=s=>document.querySelector(s), hint=text=>$('#hint').textContent=text
const worker=new Worker(URL.createObjectURL(new Blob(['('+rehearse.toString()+')()'],{type:'text/javascript'})))
const send=(cmd,i,value)=>worker.postMessage({cmd,i,value})
const num=i=>String(i+1).padStart(2,'0'), player=i=>i?'Client '+num(i-1):'Host'
let state,context,setup,peak=0,busy=false,waiting=false,last=0,selected=0
const draw=[],applyWord=[]
const press=(el,on)=>el.setAttribute('aria-pressed',!!on)
function select(i){
  selected=i
  document.querySelectorAll('#rig section').forEach((el,j)=>el.classList.toggle('selected',j===i))
  document.querySelectorAll('#tabs button').forEach((el,j)=>press(el,j===i))
}
function rosterPanel(find){
  const labels=['Free','Pair','Sync','Locked','Joining','Live']
  const buttons=Array.from({length:4},(_,j)=>{
    const b=document.createElement('button');b.innerHTML='<span></span><small></small>'
    b.onclick=()=>send('seat',0,j);find('.peers').append(b);return b
  })
  find('.remove').onclick=()=>send('remove',0,state.seats[state.seat].id)
  find('.confirm').onclick=()=>send('confirm',0,state.kick)
  find('.cancel').onclick=()=>send('cancel',0)
  find('.back').onclick=()=>send('roster',0)
  return ()=>{
    find('.rosterPanel').hidden=!state.roster
    if(!state.roster)return
    const {seats,seat,kick}=state,s=seats[seat]
    buttons.forEach((b,j)=>{
      b.disabled=!seats[j].id||!!kick;press(b,j===seat)
      b.firstChild.textContent=seats[j].id?num(seats[j].id-1):'—'
      b.lastChild.textContent=seats[j].ready&&seats[j].status===3?'Ready':labels[seats[j].status]
    })
    find('.metrics').textContent=s.id?`Age ${s.age} ms · RTT ${s.rtt<0?'—':s.rtt+' ms'} · Skew ${s.skew} samples`:'Choose a client'
    find('.prompt').hidden=!kick
    find('.prompt span').textContent=kick?'Remove '+player(kick)+'?':''
    find('.remove').hidden=!!kick;find('.remove').disabled=!s.id
  }
}
function editor(i,find){
  const input=find('input'),words=find('.words')
  let position,version,committing=false,editing=false
  function place(pos){
    position=pos;input.setSelectionRange(pos,pos)
  }
  function atCaret(){
    return input.selectionStart===input.selectionEnd&&input.selectionStart===position
  }
  function pick(v,index){
    if(committing||!editing||version!==v.revision||!atCaret()||position!==v.caret||
       v.text!==input.value||!v.words[index])return
    committing=input.readOnly=true
    send('pick',i,{token:v.revision,focus:v.focus,caret:v.caret,index,word:v.words[index]})
  }
  applyWord[i]=result=>{
    committing=false;input.readOnly=!editing
    if(!result)return
    input.value=result.text;place(result.pos)
    version=null;words.replaceChildren()
  }
  function cursor(){
    if(input.readOnly||committing||atCaret())return
    position=input.selectionStart===input.selectionEnd?input.selectionStart:null
    words.replaceChildren();version=null
    if(position!==null)send('move',i,position)
  }
  input.onselectionchange=input.onkeyup=input.onpointerup=cursor
  input.oninput=()=>{
    const valid=s=>s.replace(/[^A-Za-z0-9 .,?!'\-:;]/g,'').toUpperCase()
    const pos=valid(input.value.slice(0,input.selectionStart)).length
    input.value=valid(input.value);place(pos)
    words.replaceChildren();version=null
    send('type',i,{text:input.value,pos})
  }
  input.onkeydown=e=>{
    if(input.readOnly||e.isComposing)return
    if(e.key==='Enter'||e.key==='Escape'){e.preventDefault();input.blur();send('edit',i)}
    if(e.altKey&&!e.ctrlKey&&!e.metaKey&&/^Digit[1-9]$/.test(e.code)){
      e.preventDefault();if(!e.repeat)pick(state.views[i],Number(e.code[5])-1)
    }
  }
  find('.edit').onclick=()=>{
    if(input.readOnly){input.readOnly=false;input.focus();place(state.views[i].caret)}
    send('edit',i)
  }
  return v=>{
    editing=v.editing
    if(!editing&&input.value!==v.text)input.value=v.text
    input.readOnly=!editing||committing
    words.hidden=!editing
    find('.edit').disabled=committing
    find('.edit').textContent=editing?'Done':'Edit'
    find('.edit').classList.toggle('active',editing)
    if(!editing){version=null;words.replaceChildren();return}
    if(version===v.revision||committing||v.text!==input.value||position!==v.caret||!atCaret())return
    version=v.revision;words.replaceChildren()
    v.words.forEach((word,index)=>{
      const b=document.createElement('button')
      b.textContent=word;b.dataset.rank=index+1
      b.setAttribute('aria-keyshortcuts','Alt+'+(index+1))
      if(v.selected===index)b.setAttribute('aria-current','true')
      b.onpointerdown=e=>e.preventDefault()
      b.onclick=()=>pick(v,index)
      words.append(b)
    })
  }
}
function unit(i){
  const box=$('#unit').content.firstElementChild.cloneNode(true),find=s=>box.querySelector(s)
  box.id=['host','client','client2','client3'][i];$('#rig').append(box)
  const tab=document.createElement('button');tab.onclick=()=>select(i);$('#tabs').append(tab)
  const seats=i?null:rosterPanel(find)
  const canvas=find('canvas'),ctx=canvas.getContext('2d',{alpha:false}),img=ctx.createImageData(240,240)
  const updateEditor=editor(i,find)
  find('.approve').onclick=()=>send('approve',i,state.pending)
  for(const name of ['tone','shape','fill'])find('.'+name).onclick=()=>send(name,i)
  find('.answer').onclick=()=>{
    const v=state.views[i];send('answer',i,{queued:v.answer,ref:v.entry?.ref})
  }
  find('.ready').onclick=()=>{
    const v=state.views[i]
    send(v.live?'join':'ready',i,v.ready?0:1)
  }
  for(const name of ['prev','next','assign','share','copy','older','newer','monitor','roster']){
    find('.'+name).onclick=()=>{
      send(name,i,name==='copy'?state.views[i].entry:undefined)
    }
  }
  return v=>{
    // A replacement in a vacated seat receives a fresh native credit label.
    const label=player(v.me||i)
    if(tab.textContent!==label){
      tab.textContent=find('h2 span').textContent=label
      canvas.setAttribute('aria-label',label+' native display')
    }
    const p=img.data
    for(let j=0;j<v.frame.length;j++){
      const x=v.frame[j];p[j*4]=(x>>11)*255/31;p[j*4+1]=((x>>5)&63)*255/63;p[j*4+2]=(x&31)*255/31;p[j*4+3]=255
    }
    ctx.putImageData(img,0,0)
    const active=v.speaking&&!state.paused
    const pending=!i&&state.pending,roster=!i&&state.roster
    const status=v.lost?(v.reason===1?'Removed · local':'Link lost · local'):!v.locked?'Pairing':
      v.synced?`Row ${num(v.bar)} · ${num(v.step)}`:v.armed?(v.joinAt?'Joining':'Count-in'):v.ready?'Ready':v.live?'Listening':'Locked'
    find('.status').textContent=status
    find('.status').classList.toggle('active',v.armed)
    box.classList.toggle('lost',v.lost)
    box.classList.toggle('speaking',active)
    tab.classList.toggle('speaking',active)
    box.style.setProperty('--level',Math.min(1,Math.sqrt(v.level/1000)))
    box.style.setProperty('--step',v.playing?v.step:-1)
    find('h2 small').textContent=active?'Speaking':v.editing?'Local edit':v.sharing?'Shared':'Private'
    find('.approve').hidden=roster||v.lost||(v.locked&&!pending)
    find('.approve').disabled=v.editing||(!i?!pending:v.approved)
    find('.approve').textContent=pending?'Confirm '+player(pending):v.approved?'Waiting for peer':'Confirm host'
    find('.history').hidden=!v.locked||roster||!!pending||v.editing
    find('.roster').hidden=!!i||!v.locked||roster||!!pending
    find('.roster').disabled=v.editing||!state.connected
    seats?.()
    find('.ready').hidden=!i||!v.locked||v.synced
    find('.ready').disabled=!state.connected||v.armed||(state.started&&!v.live)||!!state.tempoAt
    find('.ready').textContent=v.armed?'Queued':v.live?'Join live':v.ready?'Ready ✓':'Ready'
    press(find('.ready'),v.ready||v.armed)
    find('.monitor').hidden=!v.lost;press(find('.monitor'),v.monitor)
    find('.phrase').hidden=find('.actions').hidden=roster
    const e=v.entry
    find('.trade').hidden=!v.synced
    find('.answer').disabled=!state.connected||(!v.answer&&(!e||e.creator===v.me||e.ref<=v.floor))
    find('.answer').textContent=v.answer?'Cancel':'Answer'
    press(find('.answer'),!!v.answer)
    find('.tone').textContent=['Deadpan','Warm','Clear','Hush','Gravel','Glass','Pulse','Choir','Rowan','Mara','Ellis'][v.tone]
    find('.shape').textContent=['Plain','Rise','Dive','Pulse'][v.shape]
    find('.handoff').textContent=v.answer?'Answer queued':v.answerLive?'Answer live':`Your turn in ${v.nextTurn} bar${v.nextTurn===1?'':'s'}`
    find('.fill').disabled=!state.connected||!!v.asking||!!v.fillAt
    find('.fillState').textContent=v.asking?'Requesting fill':v.fillAt?`Fill · bar ${num(v.fillAt-1)}`:''
    find('.credit').textContent=!e?'Session log · empty':e.verb===1?`Created by ${player(e.creator)}`:`${player(e.performer)} played · ${player(e.creator)} created · ${num(e.row)}`
    find('.credit').title=e?.text||''
    find('.count').textContent=v.count?`${v.index+1} / ${v.count}`:''
    find('.older').disabled=!!v.answer||v.editing||v.index+1>=v.count
    find('.newer').disabled=!!v.answer||v.editing||!v.index
    find('.copy').disabled=!!v.answer||!state.connected||v.editing||!e||e.creator===v.me
    find('.prev').disabled=find('.next').disabled=v.editing
    find('.line').textContent=num(v.focus)
    updateEditor(v)
    find('.share').disabled=v.editing||!state.connected||!v.locked||!v.text||!!pending
    find('.share').textContent=v.sharing?'Unshare':'Share'
    find('.share').setAttribute('aria-pressed',v.sharing)
    find('.assign').disabled=v.editing||v.row===v.focus||!v.text
    find('.assign').textContent=v.row===v.focus?'On row '+num(v.target):'Assign row '+num(v.target)
  }
}
function refresh(m){
  const a=m.views[0],n=m.views.length,playing=a.synced&&!m.paused&&m.connected
  if(n!==draw.length){
    while(draw.length<n)draw.push(unit(draw.length))
    $('#rig').dataset.size=n;$('main').classList.toggle('multi',n>2);select(selected)
  }
  if(m.clients>state?.clients){
    hint(m.clients>1?'New listener admitted. Share again for this group. '+(m.started?'Choose Join live on the new client.':'Each client can opt in with Ready.'):
      'On the client, press Ready to opt in. Share a phrase to log it and credit its creator.')
  }
  if(m.ready>state?.ready&&!m.started)hint('Play together starts a two-second count-in for ready clients.')
  if(m.started&&!state?.started)hint('Host calls · Clients take turns answering · Break rests voices · Drop jumps to row 01.')
  if(!m.started&&state?.started)$('#bpm').value=m.bpm
  state=m
  m.views.forEach((v,i)=>draw[i](v))
  $('#network').textContent=a.lost?'Link lost · local':!m.connected?'Cutting link':m.pending?'Pair '+player(m.pending):
    `${m.clients} linked · ${m.started?m.views.slice(1).filter(v=>v.synced).length+' live':m.ready+' ready'}`
  $('#network').classList.toggle('linked',a.locked&&m.connected)
  $('#network').classList.toggle('lost',a.lost||!m.connected)
  $('#clock').textContent=(m.paused?'Paused · ':a.armed?'Count-in · ':a.synced?'Bar '+num(a.turn)+' · ':'')+(a.lost?'Local clocks':m.bpm+' BPM')
  const cues=[]
  if(a.breakIn>=0)cues.push(a.breakIn?'Break in '+a.breakIn:'Voice break')
  if(a.dropAt>a.turn)cues.push(a.dropAt===a.turn+1?'Drop':'Drop in '+(a.dropAt-a.turn-1))
  if(a.joinAt)cues.push('Join bar '+a.joinAt)
  if(m.tempoAt)cues.push(m.nextBpm+' BPM bar '+m.tempoAt)
  $('#cues').textContent=cues.join(' · ')
  $('#play').disabled=busy||(!m.started&&(!m.ready||!m.connected))
  $('#play').textContent=!m.started?'Play together':m.paused?'Resume':'Pause'
  $('#play').classList.toggle('running',m.started&&!m.paused)
  $('#break').disabled=!playing||a.breakIn>=0
  $('#cueDrop').disabled=!playing||a.dropAt>a.turn
  $('#tempo').disabled=!playing||!!a.joinAt||!!m.tempoAt
  $('#add').disabled=n>=4||!a.locked||!m.connected||m.paused||a.armed||m.roster||m.views.some(v=>!v.locked&&!v.lost||v.editing)
  $('#drop').disabled=!a.locked||!m.connected||m.paused||a.armed||m.roster
  $('#leave').disabled=busy||!m.views.some(v=>v.approved)
}
async function audio(){
  if(!context){
    context=new AudioContext({sampleRate:44100,latencyHint:'interactive'})
    setup=context.audioWorklet.addModule('data:text/javascript;charset=utf-8,'+encodeURIComponent($('#pump').textContent)).then(()=>{
      const node=new AudioWorkletNode(context,'ramble-pump',{outputChannelCount:[2]}),link=new MessageChannel()
      node.port.onmessage=e=>{peak=e.data;$('#meter').style.setProperty('--peak',Math.min(1,Math.sqrt(peak)))}
      worker.postMessage({port:link.port1},[link.port1]);node.port.postMessage(link.port2,[link.port2]);node.connect(context.destination)
    })
  }
  await Promise.all([setup,context.resume()])
}
$('#play').onclick=async()=>{
  busy=true
  try{await audio();if(!document.hidden)send('play')}
  catch{hint('Audio unavailable. Check your browser audio permissions.')}
  finally{busy=false}
}
for(const cmd of ['break','cueDrop','drop','leave','add'])$('#'+cmd).onclick=()=>send(cmd)
$('#slower').onclick=()=>$('#bpm').stepDown()
$('#faster').onclick=()=>$('#bpm').stepUp()
$('#tempo').onclick=()=>send('tempo',0,$('#bpm').valueAsNumber)
$('#bpm').onkeydown=e=>{if(e.key==='Enter')$('#tempo').click()}
document.addEventListener('visibilitychange',()=>{if(document.hidden)send('background')})
worker.onerror=()=>hint('Rehearsal unavailable. Check the linked build and reload.')
worker.onmessage=({data})=>{
  if(data.hint)hint(data.hint)
  else if(data.picked!==undefined)applyWord[data.picked](data.result)
  else{waiting=false;refresh(data)}
}
worker.postMessage({bytes:Uint8Array.from(atob(payload),x=>x.charCodeAt(0))})
function paint(t){
  if(!waiting&&t-last>28){waiting=true;last=t;worker.postMessage({tick:1})}
  requestAnimationFrame(paint)
}
requestAnimationFrame(paint)
