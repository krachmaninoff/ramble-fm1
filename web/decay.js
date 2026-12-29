/* Phosphor shedding along the active control edge. One small bounded
   emitter pool for pointer, keyboard, latching controls and dials. */
;(()=>{
  const media=matchMedia('(prefers-reduced-motion: reduce)')
  const reduced=()=>media.matches||document.getElementById('motion')?.checked
  const layer=document.createElement('canvas')
  layer.setAttribute('aria-hidden','true')
  layer.id='phosphor-residue'
  layer.style.cssText='position:fixed;inset:0;pointer-events:none;z-index:9;background:transparent;width:100vw;height:100vh;image-rendering:auto;display:none'
  document.body.append(layer)
  const ctx=layer.getContext('2d'),fragments=[],lastPulse=new WeakMap()
  let playing=false,seed=9317
  function rand(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296}
  function size(){layer.width=innerWidth;layer.height=innerHeight}
  function stop(){fragments.length=0;layer.style.display='none';playing=false}
  function render(t){
    if(document.hidden||reduced()||!fragments.length){stop();return}
    ctx.clearRect(0,0,layer.width,layer.height)
    for(let i=fragments.length-1;i>=0;i--){
      const p=fragments[i],age=(t-p.born)/p.life
      if(age>=1){fragments[i]=fragments[fragments.length-1];fragments.pop();continue}
      if(age<0)continue
      const u=p.inward?1-age:age,k=u*(2-u),fade=(1-u)*(1-u)
      const curl=Math.sin(u*5+p.spin)*k*6
      const x=Math.round(p.x+p.dx*k+curl),y=Math.round(p.y+p.dy*k-u*u*9)
      ctx.fillStyle=p.color;ctx.globalAlpha=.65*fade
      ctx.fillRect(x,y,p.r,p.r)
      if(p.r===2){
        ctx.globalAlpha=.16*fade;ctx.fillRect(x-2,y-2,6,6)
        ctx.globalAlpha=.44*fade;ctx.fillRect(x+Math.sign(p.dx)*3,y,1,1)
      }
    }
    ctx.globalAlpha=1;requestAnimationFrame(render)
  }
  function emit(el,kind,phase=0,delta=0){
    if(!el||reduced()||document.hidden||el.disabled)return
    const now=performance.now(),last=lastPulse.get(el)
    if(last&&now-last.t<36&&last.kind===kind)return
    lastPulse.set(el,{t:now,kind})
    const b=el.getBoundingClientRect()
    if(!b.width||!b.height)return
    const dial=kind==='dial',inward=kind==='enter',red=el.id==='rec'||el.classList.contains('confirm')
    const count=dial?4:Math.min(8,3+Math.floor(b.width/30))
    for(let j=0;j<count;j++){
      const side=rand()<.5?-1:1,energy=3+rand()*12
      let x=b.x+rand()*b.width,y=b.y+(side>0?b.height:0),dx=(rand()-.5)*16,dy=energy*side*.8
      if(dial){
        const angle=(phase*1.5-1.25)*Math.PI+(rand()-.5)*.24
        const r=b.width*.445,cs=Math.cos(angle),sn=Math.sin(angle)
        x=b.x+b.width/2+cs*r;y=b.y+b.height/2+sn*r
        dx=cs*energy*.65-sn*delta*19;dy=sn*energy*.65+cs*delta*19
      }else if(j%4===0){x=b.x+(side>0?b.width:0);y=b.y+rand()*b.height;dx=side*energy*.7;dy*=.5}
      fragments.push({x,y,dx,dy,r:rand()<.25?2:1,spin:rand()*6.28,
        color:red?'#ff866f':rand()<.2?'#eff7ff':'#52efff',inward,
        born:now+rand()*20,life:(inward?95:dial?140:165)+rand()*70})
    }
    if(fragments.length>288)fragments.splice(0,fragments.length-288)
    if(!playing){size();playing=true;layer.style.display='block';requestAnimationFrame(render)}
  }
  const target=e=>e.target.closest?.('button:enabled,input:not([type=file])')
  document.addEventListener('pointerdown',e=>emit(target(e),'enter'),true)
  document.addEventListener('click',e=>emit(target(e),'leave'),true)
  document.addEventListener('focusin',e=>{if(e.target.matches(':focus-visible'))emit(target(e),'enter')})
  document.addEventListener('focusout',e=>emit(target(e),'leave'))
  const states=new MutationObserver(records=>{
    for(const r of records){
      const el=r.target,a=r.attributeName,val=el.getAttribute(a)
      if(r.oldValue===val||r.oldValue===null)continue
      if(a==='aria-valuenow'){
        if(!el.matches('.dial.turn,.dial.grip,.dial:focus-visible'))continue
        const rotor=el.querySelector('i');if(!rotor)continue
        emit(rotor,'dial',Number(el.style.getPropertyValue('--phase')),Math.sign(val-r.oldValue))
      }else if(el.matches('button'))emit(el,val==='true'?'enter':'leave')
    }
  })
  states.observe(document.body,{subtree:true,attributes:true,attributeOldValue:true,attributeFilter:['aria-expanded','aria-pressed','aria-valuenow','aria-current']})
  window.addEventListener('resize',()=>{if(playing)size()})
  document.addEventListener('visibilitychange',()=>{if(document.hidden)stop()})
})()
