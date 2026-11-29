import {PCMQueue} from './pcm-queue.js';
class RemiPlayback extends AudioWorkletProcessor {
 constructor(){super();this.queue=new PCMQueue();this.turn=-1;this.complete=false;this.hasAudio=false;this.lastClock=0;this.lastEnded=false;
  this.port.onmessage=({data:m})=>{
   if(m.type==='reset'){this.turn=m.turn;this.queue.reset();this.complete=false;this.hasAudio=false;this.lastEnded=false;return;}
   if(m.turn!==this.turn)return;
   if(m.type==='end')this.complete=true;
   if(m.type==='pcm')try{if(m.buffer.byteLength%2)throw Error('Invalid PCM16');this.queue.push(new Int16Array(m.buffer));this.hasAudio=true;}catch(e){this.queue.reset();this.hasAudio=false;this.port.postMessage({type:'error',turn:this.turn,error:e.message});}
  };
 }
 process(inputs,outputs){
  const out=outputs[0][0];const level=this.queue.read(out,sampleRate);for(let i=1;i<outputs[0].length;i++)outputs[0][i].set(out);
  const ended=this.complete&&this.queue.count===0;
  if(this.hasAudio&&(currentTime-this.lastClock>=.08||ended&&!this.lastEnded)){
   this.lastClock=currentTime;this.lastEnded=ended;this.port.postMessage({type:'clock',turn:this.turn,positionMs:this.queue.playedSeconds*1000,queuedMs:this.queue.queuedSeconds*1000,level,ended});
   if(ended)this.hasAudio=false;
  }
  return true;
 }
}
registerProcessor('remi-playback',RemiPlayback);
