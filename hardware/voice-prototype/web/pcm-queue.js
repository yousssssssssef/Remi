// Shared by the render-thread player and deterministic PCM tests.
export class PCMQueue {
 constructor({rate=24000,maxSeconds=90}={}){this.rate=rate;this.data=new Int16Array(rate*maxSeconds);this.reset();}
 reset(){this.r=0;this.w=0;this.count=0;this.phase=0;this.played=0;}
 get queuedSeconds(){return this.count/this.rate;}
 get playedSeconds(){return this.played/this.rate;}
 push(samples){if(!(samples instanceof Int16Array))throw Error('Expected PCM16');if(samples.length>this.data.length-this.count)throw Error('Speech queue capacity exceeded');
  const first=Math.min(samples.length,this.data.length-this.w);this.data.set(samples.subarray(0,first),this.w);this.data.set(samples.subarray(first),0);this.w=(this.w+samples.length)%this.data.length;this.count+=samples.length;
 }
 read(out,outputRate){out.fill(0);let sum=0;
  for(let i=0;i<out.length&&this.count;i++){
   const a=this.data[this.r],b=this.count>1?this.data[(this.r+1)%this.data.length]:a;
   out[i]=(a+(b-a)*this.phase)/32768;sum+=out[i]*out[i];this.phase+=this.rate/outputRate;
   const n=Math.min(this.count,Math.floor(this.phase));this.phase-=n;this.r=(this.r+n)%this.data.length;this.count-=n;this.played+=n;
   if(!this.count)this.phase=0;
  }
  return Math.min(1,Math.sqrt(sum/out.length)*4);
 }
}
