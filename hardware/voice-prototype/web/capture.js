class PCM16Capture extends AudioWorkletProcessor {
 constructor(){super();this.samples=new Int16Array(512);this.n=0;this.phase=0;this.sum=0;this.count=0;this.active=true;
  this.port.onmessage=e=>{if(e.data==='flush'){this.active=false;if(this.n)this.port.postMessage(this.samples.slice(0,this.n).buffer);this.n=0;this.port.postMessage('flushed');}};
 }
 process(inputs){
  const input=inputs[0]?.[0];if(!input||!this.active)return true;
  for(const value of input){this.sum+=value;this.count++;this.phase+=16000/sampleRate;
   if(this.phase>=1){this.phase-=1;const v=Math.max(-1,Math.min(1,this.sum/this.count));this.sum=0;this.count=0;this.samples[this.n++]=Math.round(v*32767);
    if(this.n===512){this.port.postMessage(this.samples.buffer,[this.samples.buffer]);this.samples=new Int16Array(512);this.n=0;}}
  }return true;
 }
}
registerProcessor('pcm16-capture',PCM16Capture);
