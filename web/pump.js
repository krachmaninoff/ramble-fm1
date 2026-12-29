// Only dequeue prepared stereo blocks on the real-time thread.
class Pump extends AudioWorkletProcessor {
  constructor(){
    super()
    this.blocks=[]
    this.offset=this.peak=this.frames=0
    this.port.onmessage=e=>{
      this.link=e.data
      this.link.onmessage=({data})=>{
        if(data!=='flush')return this.blocks.push(data)
        this.offset=this.peak=0
        while(this.blocks.length)this.recycle()
      }
      for(let j=0;j<4;j++)this.link.postMessage(new Float32Array(1024))
    }
  }
  recycle(){
    const buf=this.blocks.shift()
    this.link.postMessage(buf,[buf.buffer])
  }
  process(_,outputs){
    const [left,right]=outputs[0]
    for(let i=0;i<left.length && this.blocks.length;i++){
      const src=this.blocks[0]
      left[i]=src[this.offset]
      right[i]=src[512+this.offset++]
      this.peak=Math.max(this.peak,Math.abs(left[i]),Math.abs(right[i]))
      if(this.offset===512){this.offset=0;this.recycle()}
    }
    this.frames+=left.length
    if(this.frames>=2048){
      this.port.postMessage(this.peak)
      this.peak=this.frames=0
    }
    return true
  }
}
registerProcessor('ramble-pump',Pump)
