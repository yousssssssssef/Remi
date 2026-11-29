import test from 'node:test';import assert from 'node:assert/strict';
import {PCMQueue} from '../web/pcm-queue.js';
import {captionFor} from '../captions.mjs';
test('normal ten-second PCM burst remains queued, not discarded at six seconds',()=>{
 const q=new PCMQueue({rate:24000,maxSeconds:90});for(let i=0;i<20;i++)q.push(new Int16Array(12000).fill(4096));assert.equal(q.queuedSeconds,10);assert.equal(q.playedSeconds,0);
 for(let i=0;i<375;i++)q.read(new Float32Array(128),48000);assert.equal(q.playedSeconds,1);assert.equal(q.queuedSeconds,9);
});
test('24k PCM resamples to the output clock and resets without stale speech',()=>{
 const q=new PCMQueue({rate:24000,maxSeconds:2});q.push(new Int16Array(24000).fill(16384));let sum=0;for(let i=0;i<375;i++){const out=new Float32Array(128);q.read(out,48000);sum+=out[0];}assert.equal(q.playedSeconds,1);assert.equal(q.queuedSeconds,0);assert.ok(sum>180);q.reset();assert.equal(q.playedSeconds,0);assert.throws(()=>q.push(new Int16Array(48001)),/capacity/);
});
test('caption page follows actual playhead, not text arrival, and stays inside TFT',()=>{
 const s={answer:'Try eggs on toast with yogurt and banana for breakfast.',language:'en',answerPage:0,speech:{active:true,positionMs:0,durationMs:5000,segments:[{start:0,end:5000,text:'Try eggs on toast with yogurt and banana for breakfast.'}]}};
 const a=captionFor(s);s.speech.positionMs=3500;const b=captionFor(s);assert.notEqual(a.key,b.key);assert.ok(b.active>=0);assert.ok(b.words.every(w=>w.x>=4&&w.x+w.w<=124&&w.y<=128));assert.ok(b.words.length<=12);
});
test('Arabic caption preserves joining and reads right to left',()=>{
 const c=captionFor({answer:'ممكن نعمل بيض على توست للفطار',language:'ar',answerPage:0,speech:{active:true,positionMs:400,durationMs:3000,segments:[{start:0,end:3000,text:'ممكن نعمل بيض على توست للفطار'}]}});
 assert.ok(c.words.some(w=>/[\uFE70-\uFEFF]/.test(w.text)));const first=c.words.filter(w=>w.y===c.words[0].y);if(first.length>1)assert.ok(first[0].x>first[1].x);
});
test('manual reading stops automatic follow and calm mode reaches the renderer',()=>{
 const base={answer:'Try eggs on toast with yogurt and banana for breakfast.',language:'en',followSpeech:false,answerPage:0,reducedMotion:true,speech:{active:true,positionMs:4500,durationMs:5000}};
 const c=captionFor(base);assert.equal(c.page,0);assert.equal(c.active,-1);assert.equal(c.reducedMotion,true);
});
test('newly extended transcript/audio cannot rewind a committed spoken word',()=>{
 const c=captionFor({answer:'We can make a quick breakfast with eggs on toast.',language:'en',turn:1,speech:{active:true,wordCursor:6,positionMs:1000,durationMs:12000}});assert.ok(c.words[c.active].index>=6);
});
