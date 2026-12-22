import test from 'node:test';
import assert from 'node:assert/strict';
import {buildSetup, resolveTool, sampleKitchen, validateAudio, newState, applyGemini} from '../core.mjs';
test('manual boundaries and both transcriptions enabled',()=>{
 const s=buildSetup('gemini-3.1-flash-live-preview',sampleKitchen);
 assert.equal(s.setup.realtimeInputConfig.automaticActivityDetection.disabled,true);
 assert.deepEqual(s.setup.inputAudioTranscription,{});
 assert.deepEqual(s.setup.outputAudioTranscription,{});
 assert.deepEqual(s.setup.generationConfig.responseModalities,['AUDIO']);
 assert.match(s.setup.systemInstruction.parts[0].text,/sample/i);
});
test('meal tool selects only supplied recipes',()=>{
 assert.deepEqual(resolveTool('show_meals',{ids:['eggs-toast']},sampleKitchen).meals.map(x=>x.id),['eggs-toast']);
 assert.throws(()=>resolveTool('show_meals',{ids:['invented']},sampleKitchen),/Unknown/);
 assert.throws(()=>resolveTool('show_meals',{ids:[]},sampleKitchen),/meal/i);
});
test('nutrition comes from context, not generated numbers',()=>{
 const n=resolveTool('show_nutrition',{id:'eggs-toast',calories:9999},sampleKitchen).nutrition;
 assert.equal(n.calories,320);
 assert.throws(()=>resolveTool('show_nutrition',{id:'unknown'},sampleKitchen),/Unknown/);
 const c=structuredClone(sampleKitchen);delete c.recipes[0].nutrition;
 assert.equal(resolveTool('show_nutrition',{id:'eggs-toast'},c).nutrition,null);
});
test('PCM frames are bounded and aligned',()=>{
 assert.equal(validateAudio(Buffer.alloc(1024)),true);
 for(const n of [0,3,32001]) assert.equal(validateAudio(Buffer.alloc(n)),false);
});
test('one event can have transcript, answer and completion',()=>{
 const s=newState();s.status='thinking';s.releasedAt=100;
 applyGemini(s,{serverContent:{inputTranscription:{text:'Breakfast?'},outputTranscription:{text:'Try eggs.'},turnComplete:true}},200);
 assert.equal(s.transcript,'Breakfast?');assert.equal(s.answer,'Try eggs.');assert.equal(s.status,'done');assert.equal(s.firstAnswerMs,100);
});
test('text is bounded and thought parts never displayed',()=>{
 const s=newState();applyGemini(s,{serverContent:{modelTurn:{parts:[{thought:true,text:'secret reasoning'},{text:'a'.repeat(10000)}]}}});
 assert.equal(s.answer.length,4000);assert.ok(!s.answer.includes('reasoning'));
});
