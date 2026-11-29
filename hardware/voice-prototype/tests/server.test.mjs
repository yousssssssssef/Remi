import test from 'node:test';
import assert from 'node:assert/strict';
import {once} from 'node:events';
import {WebSocket,WebSocketServer} from 'ws';
import {createBridge} from '../server.mjs';
import {GeminiLive} from '../gemini.mjs';
import {loadKitchen} from '../context.mjs';
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
async function until(fn){for(let i=0;i<150;i++){if(fn())return;await sleep(10);}throw Error('Expected state not reached');}
async function fixture(t,options={}){
 const app=await createBridge({env:{},token:'test-token-123456',...options});app.server.listen(0,'127.0.0.1');await once(app.server,'listening');
 const port=app.server.address().port;
 const connect=async role=>{const ws=new WebSocket(`ws://127.0.0.1:${port}/ws?role=${role}&token=test-token-123456`,role==='device'?{origin:'file://'}:{});ws.messages=[];ws.on('message',b=>ws.messages.push(JSON.parse(b)));await once(ws,'open');return ws;};
 t.after(()=>app.close());return {...app,port,connect};
}
function message(ws,m){ws.send(JSON.stringify(m));}
test('unauthenticated socket and cross-origin setup rejected',async t=>{
 const a=await fixture(t);const r=await fetch(`http://127.0.0.1:${a.port}/api/setup`,{method:'POST',headers:{origin:'http://evil.example','x-remi-token':'test-token-123456'},body:'{}'});assert.equal(r.status,403);
 const ws=new WebSocket(`ws://127.0.0.1:${a.port}/ws?role=browser&token=wrong`);const [e]=await once(ws,'error');assert.match(e.message,/403/);
});
test('demo meal selection, nutrition and Back work over actual sockets',async t=>{
 const a=await fixture(t),c=await a.connect('browser');message(c,{type:'text',text:'Breakfast ideas'});
 await until(()=>a.snapshot().status==='done');assert.equal(a.snapshot().meals.length,3);assert.equal(a.snapshot().contextSource,'sample');
 message(c,{type:'input',key:'r'});await until(()=>a.snapshot().selected===1);message(c,{type:'input',key:'p'});await until(()=>a.snapshot().view==='cooking');assert.equal(a.snapshot().cooking.recipe.id,'banana-oats');message(c,{type:'cook',action:'nutrition'});await until(()=>a.snapshot().view==='nutrition');assert.equal(a.snapshot().nutrition.calories,290);
 message(c,{type:'input',key:'h'});await until(()=>a.snapshot().view==='cooking');
 assert.ok(!JSON.stringify(c.messages).includes('test-token-123456'));
});
test('missing Gemini key fails visibly without capturing',async t=>{
 const a=await fixture(t),c=await a.connect('browser');message(c,{type:'mode',mode:'live'});await until(()=>a.snapshot().status==='error');assert.match(a.snapshot().error,/key/);
 assert.equal(a.snapshot().source,'');
});
test('live source ownership, press/release, PCM and combined response',async t=>{
 let p;class FakeLive{constructor(c){this.c=c;p=this;this.ready=Promise.resolve();this.bytes=0;this.starts=0;}start(){this.starts++;}audio(b){this.bytes+=b.length;}stop(){this.stopped=true;}close(){}respond(r){this.responses=r;}text(){}}
 const a=await fixture(t,{env:{GEMINI_API_KEY:'secret-provider-key'},Live:FakeLive});const c=await a.connect('browser'),other=await a.connect('browser'),d=await a.connect('device');
 message(c,{type:'mode',mode:'live'});await until(()=>p);message(c,{type:'start',source:'device'});await until(()=>a.snapshot().status==='listening');
 other.send(Buffer.alloc(4096));await sleep(30);assert.equal(p.bytes,0);
 d.send(Buffer.alloc(4096));await until(()=>p.bytes===4096);
 message(other,{type:'stop'});await sleep(30);assert.equal(a.snapshot().status,'listening');
 message(c,{type:'stop'});await until(()=>a.snapshot().status==='stopping');assert.ok(!p.stopped);d.send(Buffer.alloc(512));message(d,{type:'capture_stopped'});await until(()=>p.stopped);assert.equal(p.bytes,4608);assert.equal(a.snapshot().status,'thinking');
 p.c.onMessage({toolCall:{functionCalls:[{id:'a',name:'show_meals',args:{ids:['eggs-toast']}}]}});
 p.c.onMessage({serverContent:{inputTranscription:{text:'Breakfast?'},outputTranscription:{text:'Try eggs on toast.'},turnComplete:true}});
 await until(()=>a.snapshot().status==='done');assert.equal(a.snapshot().answer,'Try eggs on toast.');assert.equal(a.snapshot().meals.length,1);assert.equal(p.responses[0].id,'a');
 assert.ok(!JSON.stringify(c.messages).includes('secret-provider-key'));
});
test('release while connecting cancels without later starting microphone',async t=>{
 let ready,p;class Slow{constructor(){p=this;this.ready=new Promise(r=>ready=r);}start(){this.started=true;}close(){}}
 const a=await fixture(t,{env:{GEMINI_API_KEY:'key'},Live:Slow});const c=await a.connect('browser');
 message(c,{type:'mode',mode:'live'});await until(()=>p);message(c,{type:'start',source:'browser'});await until(()=>a.snapshot().status==='connecting');message(c,{type:'stop'});await until(()=>a.snapshot().status==='idle');ready();await sleep(30);assert.ok(!p.started);
});
test('Gemini adapter sends actual protocol and preserves all event parts',async t=>{
 const wss=new WebSocketServer({port:0,host:'127.0.0.1'});await once(wss,'listening');let peer;const sent=[];const received=[];
 wss.on('connection',ws=>{peer=ws;ws.on('message',b=>{const m=JSON.parse(b);sent.push(m);if(m.setup)ws.send(JSON.stringify({setupComplete:{}}));});});
 const g=new GeminiLive({key:'unused',model:'test-model',kitchen:{source:'sample'},url:`ws://127.0.0.1:${wss.address().port}`,onMessage:m=>received.push(m),onError:e=>assert.fail(e)});
 t.after(()=>{g.close();peer?.terminate();wss.close();});await g.ready;g.start();g.audio(Buffer.alloc(1024));g.stop();await until(()=>sent.length===5);
 assert.match(sent[1].clientContent.turns[0].parts[0].text,/language I speak/);assert.ok(sent[2].realtimeInput.activityStart);assert.equal(sent[3].realtimeInput.audio.mimeType,'audio/pcm;rate=16000');assert.ok(sent[4].realtimeInput.activityEnd);
 peer.send(JSON.stringify({serverContent:{inputTranscription:{text:'q'},outputTranscription:{text:'a'},modelTurn:{parts:[{inlineData:{data:'AAAA'}}]},turnComplete:true}}));await until(()=>received.length);assert.equal(received[0].serverContent.outputTranscription.text,'a');
});
test('configured kitchen failure never silently becomes sample inventory',async()=>{
 await assert.rejects(()=>loadKitchen({REMI_GRAPHQL_URL:'http://localhost:1/graphql'}),/ACCESS_TOKEN/);
 const c=await loadKitchen({});assert.equal(c.source,'sample');
});
test('obsolete Live connection cannot overwrite a later Demo session',async t=>{
 let rejectReady;class Slow{constructor(){this.ready=new Promise((r,j)=>rejectReady=j);}close(){rejectReady(Error('Connection cancelled'));}}
 const a=await fixture(t,{env:{GEMINI_API_KEY:'key'},Live:Slow});const c=await a.connect('browser');message(c,{type:'mode',mode:'live'});await until(()=>rejectReady);message(c,{type:'mode',mode:'demo'});await sleep(80);assert.equal(a.snapshot().mode,'demo');assert.equal(a.snapshot().status,'idle');assert.equal(a.snapshot().error,'');
});
test('Demo keeps sample labels even with a real account context loaded',async t=>{
 const a=await fixture(t,{kitchenLoader:async()=>({source:'account',label:'Your household',recipes:[],inventory:[],nutrition:null})});
 assert.equal(a.snapshot().contextSource,'sample');assert.match(a.snapshot().contextLabel,/Sample/);
});
test('account context loads real logged macros and read-only requests',async()=>{
 const queries=[];
 const request=async(url,opts)=>{const {query}=JSON.parse(opts.body);queries.push(query);assert.equal(opts.headers.authorization,'Bearer private');assert.equal(opts.headers['x-household-id'],'home');let data;
  if(query.includes('VoiceKitchen'))data={inventory:{nodes:[{foodName:'Eggs',quantity:2,unit:'PIECE'}],hasNextPage:false,endCursor:null}};
  else if(query.includes('VoiceRecipes'))data={recipeSuggestions:{nodes:[{haveCount:1,requiredCount:1,safetyWarnings:[],missing:[],recipe:{id:'real',name:'Real meal',cookTimeMin:5,prepTimeMin:2,servings:1}}]}};
  else if(query.includes('VoiceRecipeDetails'))data={recipe:{id:'real',name:'Real meal',ingredients:[{foodName:'Eggs',quantity:2,unit:'PIECE'}],steps:[{stepNumber:1,instruction:'Cook the eggs'}]}};
  else data={dailyNutrition:[{calories:'410',proteinG:'23',carbsG:'40',fatG:'16',mealCount:1}]};
  return {ok:true,json:async()=>({data})};
 };
 const c=await loadKitchen({REMI_GRAPHQL_URL:'http://127.0.0.1/graphql',REMI_ACCESS_TOKEN:'private',REMI_HOUSEHOLD_ID:'home'},request);
 assert.equal(c.source,'account');assert.equal(c.nutrition.fatG,16);assert.equal(c.nutrition.carbsG,40);assert.equal(c.recipes[0].minutes,7);assert.ok(queries.every(q=>q.startsWith('query ')));assert.equal(c.recipes[0].nutrition,undefined);
});
test('old start rejection cannot close a new turn from the same controller',async t=>{
 const providers=[];class Slow{constructor(){providers.push(this);this.ready=new Promise((r,j)=>this.reject=j);}start(){}close(){this.closed=true;this.reject(Error('old closed'));}}
 const a=await fixture(t,{env:{GEMINI_API_KEY:'key'},Live:Slow});const c=await a.connect('browser');
 message(c,{type:'mode',mode:'live'});await until(()=>providers.length===1);message(c,{type:'start',source:'browser'});await until(()=>a.snapshot().status==='connecting');
 c._socket.cork();message(c,{type:'cancel'});message(c,{type:'start',source:'browser'});c._socket.uncork();
 await until(()=>providers.length===2);await sleep(40);assert.equal(a.snapshot().status,'connecting');assert.ok(!providers[1].closed);
});
test('Arabic selection survives turns; meal opens ingredients and Next advances exactly once',async t=>{
 const a=await fixture(t),c=await a.connect('browser');message(c,{type:'language',language:'ar'});await until(()=>a.snapshot().language==='ar');
 message(c,{type:'cook',action:'open',id:'eggs-toast'});await until(()=>a.snapshot().view==='cooking');assert.equal(a.snapshot().cooking.step,-1);assert.match(a.snapshot().answer,/المكونات/);assert.ok(a.snapshot().display.rtl);
 message(c,{type:'cook',action:'next'});await until(()=>a.snapshot().cooking.step===0);assert.match(a.snapshot().answer,/اكسر/);
 message(c,{type:'cook',action:'repeat'});await sleep(20);assert.equal(a.snapshot().cooking.step,0);
 message(c,{type:'language',language:'es'});await sleep(20);assert.equal(a.snapshot().language,'ar');assert.ok(c.messages.some(m=>m.type==='notice'));
});
test('changing language closes old provider and the next setup receives Arabic',async t=>{
 const providers=[];class Live{constructor(c){this.config=c;this.ready=Promise.resolve();providers.push(this);}close(){this.closed=true;}text(){} }
 const a=await fixture(t,{env:{GEMINI_API_KEY:'key'},Live});const c=await a.connect('browser');message(c,{type:'mode',mode:'live'});await until(()=>providers.length===1);
 message(c,{type:'language',language:'ar'});await until(()=>providers[0].closed);message(c,{type:'text',text:'الفطار'});await until(()=>providers.length===2);assert.equal(providers[1].config.language,'ar');
});
test('voice cooking tools advance once per turn, narration repeat keeps the current stage',async t=>{
 let p;class Live{constructor(c){this.c=c;p=this;this.ready=Promise.resolve();this.prompts=[];}close(){}text(q){this.prompts.push(q);}respond(r){this.responses=r;}}
 const a=await fixture(t,{env:{GEMINI_API_KEY:'key'},Live});const c=await a.connect('browser');message(c,{type:'mode',mode:'live'});await until(()=>p);
 message(c,{type:'cook',action:'open',id:'eggs-toast'});await until(()=>a.snapshot().status==='thinking');assert.equal(a.snapshot().cooking.step,-1);assert.match(p.prompts.at(-1),/ingredients/);
 p.c.onMessage({serverContent:{outputTranscription:{text:'You need two eggs and two slices of bread.'},turnComplete:true}});
 message(c,{type:'text',text:'Next'});await until(()=>a.snapshot().status==='thinking');p.c.onMessage({toolCall:{functionCalls:[{id:'1',name:'cooking_control',args:{action:'next'}},{id:'2',name:'cooking_control',args:{action:'next'}}]}});
 assert.equal(a.snapshot().cooking.step,0);assert.ok(p.responses[1].response.error);p.c.onMessage({serverContent:{outputTranscription:{text:'Crack the eggs.'},turnComplete:true}});
 message(c,{type:'cook',action:'repeat'});await until(()=>a.snapshot().status==='thinking');assert.equal(a.snapshot().cooking.step,0);assert.match(p.prompts.at(-1),/Crack the eggs/);
});
test('ordinary answers during cooking remain on the device; Arabic stage translation is retained',async t=>{
 let p;class Live{constructor(c){this.c=c;p=this;this.ready=Promise.resolve();}close(){}text(){}respond(){}}
 const recipe={id:'real',name:'Eggs',ingredients:[{foodName:'Eggs',quantity:2,unit:'PIECE'}],steps:[{instruction:'Crack the eggs into a bowl.'}]};
 const a=await fixture(t,{env:{GEMINI_API_KEY:'key'},Live,kitchenLoader:async()=>({source:'account',label:'Your kitchen',recipes:[recipe],inventory:[],nutrition:null})});const c=await a.connect('browser');
 message(c,{type:'language',language:'ar'});message(c,{type:'mode',mode:'live'});await until(()=>p);message(c,{type:'cook',action:'open',id:'real'});await until(()=>a.snapshot().status==='thinking');
 p.c.onMessage({serverContent:{outputTranscription:{text:'محتاجين بيضتين.'},turnComplete:true}});
 assert.equal(a.snapshot().cooking.narration?.text,'محتاجين بيضتين.');
 message(c,{type:'text',text:'What is in my kitchen?'});await until(()=>a.snapshot().status==='thinking');p.c.onMessage({serverContent:{outputTranscription:{text:'عندك بيض.'},turnComplete:true}});
 assert.equal(a.snapshot().view,'answer');assert.ok(a.snapshot().cooking);assert.ok(a.snapshot().display.lines.some(l=>/[\uFE70-\uFEFF]/.test(l)));
});
test('switching language during cooking repeats the same stage in the new language',async t=>{
 const providers=[];class Live{constructor(c){this.c=c;providers.push(this);this.ready=Promise.resolve();}close(){}text(q){this.prompt=q;}}
 const a=await fixture(t,{env:{GEMINI_API_KEY:'key'},Live});const c=await a.connect('browser');message(c,{type:'mode',mode:'live'});await until(()=>providers.length===1);message(c,{type:'cook',action:'open',id:'eggs-toast'});await until(()=>a.snapshot().status==='thinking');providers[0].c.onMessage({serverContent:{outputTranscription:{text:'Two eggs and two slices of bread.'},turnComplete:true}});
 message(c,{type:'language',language:'ar'});await until(()=>providers.length===2&&a.snapshot().status==='thinking');assert.equal(a.snapshot().cooking.step,-1);assert.equal(providers[1].c.language,'ar');assert.match(providers[1].prompt,/Egyptian Arabic/);
});
test('one browser plays audio; PCM clock controls captions and outlives generation',async t=>{
 let p;class Live{constructor(c){p=this;this.c=c;this.ready=Promise.resolve();}close(){}text(){}respond(){}}
 const a=await fixture(t,{env:{GEMINI_API_KEY:'key'},Live});const c=await a.connect('browser'),observer=await a.connect('browser');message(c,{type:'mode',mode:'live'});await until(()=>p);message(c,{type:'text',text:'Breakfast'});await until(()=>a.snapshot().status==='thinking');
 p.c.onMessage({toolCall:{functionCalls:[{id:'meal',name:'show_meals',args:{ids:['eggs-toast']}}]}});
 p.c.onMessage({serverContent:{modelTurn:{parts:[{inlineData:{data:Buffer.alloc(240000).toString('base64')}}]},outputTranscription:{text:'Try eggs on toast with yogurt and banana for breakfast.'},turnComplete:true}});
 await until(()=>c.messages.some(m=>m.type==='audio'));assert.equal(observer.messages.filter(m=>m.type==='audio').length,0);assert.equal(a.snapshot().status,'done');assert.equal(a.snapshot().speech.active,true);
 message(observer,{type:'playback',turn:a.snapshot().turn,positionMs:3000,queuedMs:2000,level:.3,ended:false});await sleep(20);assert.equal(a.snapshot().speech.positionMs,0);
 message(c,{type:'playback',turn:a.snapshot().turn,positionMs:3000,queuedMs:2000,level:.3,ended:false});await until(()=>a.snapshot().speech.positionMs===3000);assert.ok(a.snapshot().display.caption.active>=0);
 message(c,{type:'playback',turn:a.snapshot().turn,positionMs:5000,queuedMs:0,level:0,ended:true});await until(()=>!a.snapshot().speech.active);assert.equal(a.snapshot().view,'meals');assert.equal(a.snapshot().display.caption,null);assert.ok(a.snapshot().answerPage>0);
 message(c,{type:'playback',turn:a.snapshot().turn,muted:true});await sleep(20);message(c,{type:'playback',turn:a.snapshot().turn,positionMs:5000,queuedMs:0,level:1,ended:false});await sleep(20);assert.equal(a.snapshot().speech.active,false);
 message(c,{type:'cancel'});await until(()=>a.snapshot().status==='idle');message(c,{type:'playback',turn:a.snapshot().turn,positionMs:5000,queuedMs:0,level:1,ended:false});await sleep(20);assert.equal(a.snapshot().speech.active,false);
});
test('pairing QR endpoint needs local authenticated access and never includes provider credentials',async t=>{
 const a=await fixture(t,{env:{GEMINI_API_KEY:'never-in-a-qr'}});
 const base=`http://127.0.0.1:${a.port}/api/pairing`;
 assert.equal((await fetch(base)).status,403);
 assert.equal((await fetch(base,{headers:{origin:'http://evil.example','x-remi-token':'test-token-123456'}})).status,403);
 const r=await fetch(base,{headers:{'x-remi-token':'test-token-123456'}});const text=await r.text();
 if(r.status===409){assert.match(text,/home network/);return;}
 assert.equal(r.status,200);const p=JSON.parse(text);assert.ok(p.setupQr&&p.remoteQr);assert.ok(!text.includes('never-in-a-qr'));assert.match(p.setupUrl,/^http:\/\/192\.168\.4\.1\/#remi=/);
});
test('Arabic reply while set to English switches the display to Arabic',async t=>{
 const providers=[];class Live{constructor(c){this.config=c;this.ready=Promise.resolve();providers.push(this);}close(){this.closed=true;}text(){} }
 const a=await fixture(t,{env:{GEMINI_API_KEY:'key'},Live});const c=await a.connect('browser');message(c,{type:'mode',mode:'live'});await until(()=>providers.length===1);
 message(c,{type:'text',text:'عندي ايه في المطبخ؟'});await until(()=>a.snapshot().status==='thinking');
 providers[0].config.onMessage({serverContent:{outputTranscription:{text:'عندك بيض وتوست.'}}});
 await until(()=>a.snapshot().language==='ar');assert.equal(a.snapshot().display.rtl,true);
});
test('ESP library Origin is accepted only for the device role',async t=>{
 const a=await fixture(t);const d=await a.connect('device');assert.equal(a.snapshot().deviceConnected,true);d.close();
 const ws=new WebSocket(`ws://127.0.0.1:${a.port}/ws?role=browser&token=test-token-123456`,{origin:'file://'});const [e]=await once(ws,'error');assert.match(e.message,/403/);
});
