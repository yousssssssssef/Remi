import http from 'node:http';
import {readFile,writeFile} from 'node:fs/promises';
import {randomBytes,timingSafeEqual} from 'node:crypto';
import {fileURLToPath} from 'node:url';
import path from 'node:path';
import os from 'node:os';
import {WebSocketServer,WebSocket} from 'ws';
import {sampleKitchen,newState,applyGemini,resolveTool,validateAudio,replyLanguage} from './core.mjs';
import {loadKitchen} from './context.mjs';
import {GeminiLive} from './gemini.mjs';
import {beginCooking,moveCooking,cookingText} from './cooking.mjs';
import {displayFor} from './layout.mjs';
import {captionFor} from './captions.mjs';
import {createPairing,advertiseBridge} from './pairing.mjs';

const root=path.dirname(fileURLToPath(import.meta.url));
const busy=s=>['connecting','listening','stopping','thinking','answering'].includes(s.status);
const equal=(a,b)=>typeof a==='string'&&Buffer.byteLength(a)===Buffer.byteLength(b)&&timingSafeEqual(Buffer.from(a),Buffer.from(b));
const local=req=>['127.0.0.1','::1','::ffff:127.0.0.1'].includes(req.socket.remoteAddress)&&/^(localhost|127\.0\.0\.1|\[::1\])(:\d+)?$/.test(req.headers.host||'');

export async function createBridge({env=process.env,token,Live=GeminiLive,kitchenLoader=loadKitchen}={}){
 token??=randomBytes(24).toString('hex');
 let key=env.GEMINI_API_KEY||env.GOOGLE_API_KEY||'';
 let model=env.GEMINI_LIVE_MODEL||'gemini-3.1-flash-live-preview';
 let language=env.REMI_LANGUAGE==='ar'?'ar':'en';
 let kitchen=structuredClone(sampleKitchen),contextError='';
 try{kitchen=await kitchenLoader(env);}catch(e){contextError=e.message;kitchen={source:'unavailable',label:'Kitchen unavailable — refresh configuration',inventory:[],recipes:[],nutrition:null};}
 let state=newState(),mode='demo',provider=null,device=null,owner=null,epoch=0,turnTimer=null,answerTimer=null,broadcastTimer=null,demoTimers=[],transcriptOn=true,reducedMotion=false,speaker=null;
 const clients=new Set();
 function snapshot(){const context=mode==='demo'?sampleKitchen:kitchen;const result={...state,language,transcriptOn,reducedMotion,mode,model,apiReady:!!key,deviceConnected:device?.readyState===WebSocket.OPEN,contextLabel:context.label,contextSource:context.source,contextUpdatedAt:context.updatedAt,contextError:mode==='demo'?'':contextError};result.display=displayFor(result);return result;}
 function send(ws,m){if(ws?.readyState===WebSocket.OPEN){if(ws.bufferedAmount>512000){ws.close(1013,'Client too slow');return;}ws.send(JSON.stringify(m));}}
 function broadcast(){broadcastTimer=null;const s=snapshot();for(const c of clients)send(c,c===device?{...s,speech:{...s.speech,segments:undefined},cooking:undefined,meals:s.meals.map(({id,name,minutes,haveCount,requiredCount})=>({id,name,minutes,haveCount,requiredCount}))}:s);}
 function schedule(){if(!broadcastTimer)broadcastTimer=setTimeout(broadcast,80);}
 function clearTimers(){clearTimeout(turnTimer);clearTimeout(answerTimer);demoTimers.forEach(clearTimeout);demoTimers=[];}
 function closeProvider(){epoch++;provider?.close();provider=null;}
 function fail(message){clearTimers();state.speech.active=false;state.speech.level=0;speaker=null;send(device,{type:'capture',active:false});closeProvider();owner=null;state.status='error';state.error=message;broadcast();}
 function cancel(){clearTimers();state.speech.active=false;state.speech.level=0;speaker=null;send(device,{type:'capture',active:false});closeProvider();owner=null;state.status='idle';state.error='';broadcast();}
 function handleGemini(m){
  if(m.goAway){fail('Gemini session is expiring. Reconnect for another question.');return;}
  applyGemini(state,m);
  const spoken=replyLanguage(state.answer);if(spoken&&spoken!==language)language=spoken;
  const content=m.serverContent;
  for(const part of content?.modelTurn?.parts??[])if(part.inlineData?.data){
   const bytes=Buffer.from(part.inlineData.data,'base64').length;
   state.speech.durationMs+=Math.floor(bytes/2)/24000*1000;
   if(speaker&&!state.speech.muted)state.speech.active=true;
   send(speaker,{type:'audio',data:part.inlineData.data,rate:24000,turn:state.turn});
  }
  const words=content?.outputTranscription?.text;
  if(words){const segments=state.speech.segments,last=segments.at(-1);
   if(last&&last.end<=last.start){last.text+=words;last.end=state.speech.durationMs;}
   else segments.push({text:words,start:last?.end||0,end:state.speech.durationMs});
  }else if(state.speech.segments.length)state.speech.segments.at(-1).end=state.speech.durationMs;
  if(content?.turnComplete){state.speech.generationDone=true;send(speaker,{type:'audio_end',turn:state.turn});}

  if(m.toolCall){
   const responses=[];
   for(const fc of m.toolCall.functionCalls??[]){
    try{let result;
     if(fc.name==='start_cooking'||fc.name==='cooking_control'){
      if(state.cookingAdvanced)throw Error('Only one cooking transition per user turn');
      if(fc.name==='start_cooking'){
       const recipe=kitchen.recipes.find(r=>r.id===fc.args?.id);state.cooking=beginCooking(recipe);
      }else state.cooking=moveCooking(state.cooking,fc.args?.action);
      state.cookingAdvanced=true;state.view='cooking';state.answerPage=0;
      result={currentStep:state.cooking.step,totalSteps:state.cooking.recipe.steps.length,instruction:cookingText(state.cooking,language),rule:'Narrate only this stage; wait for user before advancing'};
     }else{result=resolveTool(fc.name,fc.args,kitchen);Object.assign(state,result,{selected:0});}
     responses.push({id:fc.id,name:fc.name,response:{result}});
    }
    catch(e){responses.push({id:fc.id,name:fc.name,response:{error:e.message}});}
   }
   try{provider?.respond(responses);}catch{fail('Could not return kitchen results to Gemini');}
  }
  if(content?.turnComplete){if(state.view==='cooking'&&state.cooking&&state.answer)state.cooking.narration={step:state.cooking.step,language,text:state.answer};clearTimers();owner=null;if(state.status==='empty'){state.status='error';state.error='No answer received. Try again.';}}
  schedule();
 }
 async function connect(){
  if(provider){await provider.ready;return;}
  if(!key)throw Error('Add a Gemini API key in Setup on this Mac first.');
  if(contextError)throw Error(contextError);
  const id=++epoch;
  const p=new Live({key,model,kitchen,language,onMessage:m=>{if(id===epoch)handleGemini(m);},onError:m=>{if(id===epoch)fail(m);}});
  provider=p;
  try{await p.ready;if(id!==epoch)throw Error('Connection cancelled');}
  catch(e){if(id===epoch){p.close();provider=null;}throw e;}
 }
 async function start(ws,source){
  if(busy(state))throw Error('Finish or cancel the current question first.');
  if(!['browser','device'].includes(source))throw Error('Choose Mac or ESP microphone');
  if(mode!=='live')throw Error('Voice needs Live mode and a Gemini key. Demo uses example questions.');
  if(source==='device'&&!device)throw Error('ESP32 is not connected. Use Mac microphone or configure the board.');
  owner=ws;speaker=ws;const turn=state.turn+1;state={...newState(),turn,status:'connecting',source,cooking:state.cooking,meals:state.meals,view:'answer'};broadcast();
  try{await connect();if(owner!==ws||state.turn!==turn)return;
   provider.start();state.status='listening';state.startedAt=Date.now();
   if(source==='device')send(device,{type:'capture',active:true});
   turnTimer=setTimeout(()=>stop(),30000);broadcast();
  }catch(e){if(owner===ws&&state.turn===turn)fail(e.message);}
 }
 function finalizeAudio(){
  if(!['listening','stopping'].includes(state.status))return;
  clearTimeout(turnTimer);
  if(state.audioBytes<3200){cancel();state.error='Recording too short. Hold Talk while speaking.';broadcast();return;}
  state.releasedAt??=Date.now();state.status='thinking';
  try{provider.stop();answerTimer=setTimeout(()=>fail('No answer within 30 seconds. Check Gemini and retry.'),30000);broadcast();}catch{fail('Gemini disconnected before your question was sent');}
 }
 function stop(){
  if(state.status==='connecting'){cancel();return;}
  if(state.status!=='listening')return;
  clearTimeout(turnTimer);state.releasedAt=Date.now();
  if(state.source==='device'){
   state.status='stopping';send(device,{type:'capture',active:false});
   turnTimer=setTimeout(()=>fail('ESP did not finish its audio stream. Reconnect and retry.'),1500);broadcast();
  }else finalizeAudio();
 }
 function audio(ws,b){
  if(!['listening','stopping'].includes(state.status))return;
  const allowed=state.source==='device'?ws===device:ws===owner;
  if(!allowed)return;
  if(!validateAudio(b)){fail('Invalid audio frame. Expected 16-bit mono PCM.');return;}
  state.audioBytes+=b.length;
  if(state.audioBytes>960000){stop();return;}
  try{provider.audio(b);}catch(e){fail(e.message);}
 }
 function navigate(key,ws){
  if(['l','r'].includes(key)&&state.speech.active&&state.view!=='meals'&&state.view!=='nutrition'){state.answerPage=snapshot().display.caption?.page||0;state.followSpeech=false;}
  if(!['l','r','p','h'].includes(key))throw Error('Unknown knob command');
  if(key==='h'){if(busy(state))cancel();state.view=state.view==='cooking'?'meals':state.cooking?'cooking':'answer';state.answerPage=0;}
  else if(state.view==='cooking'&&state.cooking){if(key==='p'){void cookingCommand(ws,'next').catch(e=>send(ws,{type:'notice',error:e.message}));return;}state.answerPage=Math.max(0,state.answerPage+(key==='r'?1:-1));}
  else if(state.view==='meals'&&state.meals.length){
   if(key==='p'){void cookingCommand(ws,'open',state.meals[state.selected].id).catch(e=>send(ws,{type:'notice',error:e.message}));return;}
   else state.selected=(state.selected+(key==='r'?1:-1)+state.meals.length)%state.meals.length;
  }else if(state.view==='nutrition'&&key==='p'&&state.meals.length)state.view='meals';
  else if(key==='p'&&state.meals.length)state.view='meals';
  else if(key!=='p')state.answerPage=Math.max(0,Math.min(19,state.answerPage+(key==='r'?1:-1)));
  broadcast();
 }
 function demo(question){
  cancel();state={...newState(),turn:state.turn+1,status:'thinking',transcript:question,releasedAt:Date.now(),source:'demo'};
  const nutrition=/nutri|protein|calori|macro|سعر|بروتين|غذا/i.test(question);
  const inventory=/what.*(kitchen|have)|inventory|مطبخ|عندي/i.test(question);
  const englishAnswer=nutrition?'In this sample serving, eggs on toast has 320 calories and 18 grams of protein. These are illustrative values.':inventory?'The sample kitchen has eggs, bread, oats, yogurt and bananas. Try the breakfast ideas to see meal choices.':'From this sample kitchen, try eggs on toast, banana oats, or a yogurt bowl. Turn the knob to choose a meal.';
  const answer=language==='ar'?(nutrition?'في الوجبة التجريبية دي، البيض على التوست فيه 320 سعر حراري و18 جرام بروتين. دي أرقام توضيحية.':inventory?'المطبخ التجريبي فيه بيض وتوست وشوفان وزبادي وموز. اختار أفكار الفطار عشان تشوف الوصفات.':'من المطبخ التجريبي نقدر نعمل بيض على توست أو شوفان بالموز أو زبادي بالموز. اختار أكلة عشان نمشي في خطواتها.'):englishAnswer;
  let i=0;const words=answer.split(' ');
  const tick=()=>{if(i<words.length){state.answer+=(i?' ':'')+words[i++];state.status='answering';state.firstAnswerMs??=Date.now()-state.releasedAt;broadcast();demoTimers.push(setTimeout(tick,40));}else{state.status='done';if(nutrition)Object.assign(state,resolveTool('show_nutrition',{id:'eggs-toast'},sampleKitchen));else if(!inventory)Object.assign(state,resolveTool('show_meals',{ids:sampleKitchen.recipes.map(r=>r.id)},sampleKitchen));broadcast();}};
  demoTimers.push(setTimeout(tick,200));broadcast();
 }
 async function preview(ws){
  if(mode!=='demo')throw Error('Switch to Screen demo to use the recorded-voice preview');
  const generation=epoch,id=state.turn+1,lang=language,bytes=await readFile(path.join(root,'web',`demo-${lang}.pcm`));
  if(generation!==epoch||mode!=='demo'||id!==state.turn+1)return;
  const answer=lang==='ar'?'ممكن نعمل فطار سريع بالبيض والتوست. ونمشي في الخطوات واحدة واحدة.':'We can make a quick breakfast with eggs and toast. Let us cook it together, one step at a time.';
  cancel();speaker=ws;const duration=bytes.length/2/24000*1000;
  state={...newState(),turn:id,source:'demo_voice',status:'done',answer};state.speech={...state.speech,active:true,durationMs:duration,segments:[{text:answer,start:0,end:duration}]};broadcast();
  for(let off=0,i=0;off<bytes.length;off+=12000,i++){
   const chunk=bytes.subarray(off,Math.min(off+12000,bytes.length)),last=off+12000>=bytes.length;
   demoTimers.push(setTimeout(()=>{if(state.turn!==id||speaker!==ws)return;send(ws,{type:'audio',data:chunk.toString('base64'),rate:24000,turn:id});if(last){state.speech.generationDone=true;send(ws,{type:'audio_end',turn:id});broadcast();}},i*15));
  }
 }
 async function text(ws,q,guided=false){
  if(typeof q!=='string'||!q.trim()||q.length>(guided?6000:500))throw Error('Question must be 1–500 characters');
  if(busy(state))throw Error('Finish or cancel the current question first.');
  if(mode==='demo'){if(guided){state={...newState(),turn:state.turn+1,source:'demo',cooking:state.cooking,meals:state.meals,view:'cooking',answer:cookingText(state.cooking,language),status:'done'};broadcast();}else demo(q);return;}
  owner=ws;speaker=ws;const turn=state.turn+1;state={...newState(),turn,status:'connecting',source:'text',transcript:guided?'':q,cooking:state.cooking,meals:state.meals,view:guided&&state.cooking?'cooking':'answer',cookingAdvanced:guided};broadcast();
  try{await connect();if(owner!==ws||state.turn!==turn)return;state.status='thinking';state.releasedAt=Date.now();provider.text(q);answerTimer=setTimeout(()=>fail('Gemini response timed out'),30000);broadcast();}catch(e){if(owner===ws&&state.turn===turn)fail(e.message);}
 }
 async function cookingCommand(ws,action,id){
  if(!['open','next','previous','repeat','ingredients','nutrition'].includes(action))throw Error('Unknown cooking action');
  if(action==='open'){
   const context=mode==='demo'?sampleKitchen:kitchen;
   const recipe=context.recipes.find(r=>r.id===id);
   const cooking=beginCooking(recipe);
   if(busy(state))cancel();state.cooking=cooking;
  }else{
   if(!state.cooking)throw Error('Select a recipe first');
   if(busy(state))cancel();
   if(action==='nutrition'){state.view='nutrition';state.nutrition=state.cooking.recipe.nutrition??null;broadcast();return;}
   state.cooking=moveCooking(state.cooking,action);
  }
  state.view='cooking';state.answerPage=0;state.error='';broadcast();
  const stage=state.cooking.step<0?'ingredients':state.cooking.step>=state.cooking.recipe.steps.length?'completion':`step ${state.cooking.step+1}`;
  await text(ws,`Cooking guide: narrate ONLY the following ${stage} for ${state.cooking.recipe.name}, in ${language==='ar'?'Egyptian Arabic':'English'}. Translate faithfully without adding ingredients, amounts, temperatures, or steps. Do NOT call cooking tools or advance the step. Wait for Next. Source: ${cookingText(state.cooking,language)}`,true);
 }
 const server=http.createServer(async(req,res)=>{
  const url=new URL(req.url,'http://localhost');
  const origin=req.headers.origin;
  if(origin&&origin!==`http://${req.headers.host}`){res.writeHead(403).end('Origin rejected');return;}
  res.setHeader('Cache-Control','no-store');res.setHeader('X-Content-Type-Options','nosniff');res.setHeader('Referrer-Policy','no-referrer');
  const json=(code,o)=>{res.writeHead(code,{'content-type':'application/json'});res.end(JSON.stringify(o));};
  try{
   if(url.pathname==='/api/bootstrap'&&req.method==='GET'){
    if(!local(req)){json(403,{error:'Open localhost on the Mac or use your pairing link'});return;}
    const ips=Object.values(os.networkInterfaces()).flat().filter(x=>x?.family==='IPv4'&&!x.internal).map(x=>x.address);
    json(200,{token,port:server.address().port,ips});return;
   }
   if(url.pathname==='/api/pairing'&&req.method==='GET'){
    if(!local(req)||!equal(req.headers['x-remi-token'],token)){json(403,{error:'Open Setup on this Mac to pair a device'});return;}
    const entries=Object.entries(os.networkInterfaces()).flatMap(([name,items])=>items.filter(x=>x?.family==='IPv4'&&!x.internal&&!x.address.startsWith('169.254.')).map(x=>({name,address:x.address})));
    const host=(entries.find(x=>x.name==='en0')||entries.find(x=>x.name.startsWith('en'))||entries[0])?.address;
    if(!host){json(409,{error:'Connect your Mac to your home network first'});return;}
    json(200,await createPairing({token,port:server.address().port,host}));return;
   }
   if(url.pathname==='/api/setup'&&req.method==='POST'){
    if(!local(req)||!equal(req.headers['x-remi-token'],token)){json(403,{error:'Setup is available only on this Mac'});return;}
    if(busy(state)){json(409,{error:'Cancel the current question before Setup'});return;}
    let body='';for await(const chunk of req){body+=chunk;if(body.length>4096){json(413,{error:'Setup too large'});return;}}
    const c=JSON.parse(body);
    if(c.key!==undefined){if(typeof c.key!=='string'||c.key.length>256)throw Error('Invalid key');key=c.key.trim();}
    if(c.model!==undefined){if(!/^[a-zA-Z0-9._-]{1,100}$/.test(c.model))throw Error('Invalid model');model=c.model;}
    closeProvider();json(200,{ok:true});broadcast();return;
   }
   if(url.pathname==='/health'){json(200,{ok:true,mode,apiReady:!!key,deviceConnected:!!device});return;}
   if(req.method!=='GET'){res.writeHead(405).end();return;}
   const files={'/':'index.html','/app.js':'app.js','/style.css':'style.css','/capture.js':'capture.js','/pcm-queue.js':'pcm-queue.js','/playback-worklet.js':'playback-worklet.js','/remi-font.ttf':'remi-font.ttf','/arabic-font.ttf':'arabic-font.ttf','/voice.wasm':'voice.wasm','/food-eggs-toast.svg':'food-eggs-toast.svg','/food-banana-oats.svg':'food-banana-oats.svg','/food-yogurt-bowl.svg':'food-yogurt-bowl.svg'};
   const name=files[url.pathname];if(!name){res.writeHead(404).end();return;}
   const bytes=await readFile(path.join(root,'web',name));
   res.setHeader('Content-Type',name.endsWith('.html')?'text/html; charset=utf-8':name.endsWith('.css')?'text/css':name.endsWith('.ttf')?'font/ttf':name.endsWith('.svg')?'image/svg+xml':name.endsWith('.wasm')?'application/wasm':'text/javascript');res.end(bytes);
  }catch{json(400,{error:'Request failed. Check local setup.'});}
 });
 const wss=new WebSocketServer({noServer:true,maxPayload:40000});
 server.on('upgrade',(req,socket,head)=>{
  const url=new URL(req.url,'http://localhost');
  // The ESP WebSockets library sends `Origin: file://`; browsers never send that (file pages send `null`).
  const deviceOrigin=url.searchParams.get('role')==='device'&&req.headers.origin==='file://';
  if(url.pathname!=='/ws'||!equal(url.searchParams.get('token'),token)||(req.headers.origin&&!deviceOrigin&&req.headers.origin!==`http://${req.headers.host}`)) {socket.write('HTTP/1.1 403 Forbidden\r\n\r\n');socket.destroy();return;}
  const role=url.searchParams.get('role');if(!['browser','device'].includes(role)){socket.destroy();return;}
  wss.handleUpgrade(req,socket,head,ws=>{
   if(role==='device'&&device){ws.close(1008,'One device at a time');return;}
   ws.isAlive=true;clients.add(ws);if(role==='device')device=ws;broadcast();
   ws.on('pong',()=>ws.isAlive=true);
   ws.on('message',(raw,binary)=>{
    if(binary){audio(ws,raw);return;}
    try{const m=JSON.parse(raw.toString());
     if(role==='device'){if(m.type==='mic_error')fail('ESP microphone failed. Check wiring and reboot.');else if(m.type==='capture_stopped'&&state.status==='stopping'&&state.source==='device')finalizeAudio();return;}
     if(m.type==='preview')void preview(ws).catch(e=>send(ws,{type:'notice',error:e.message}));
     else if(m.type==='start')void start(ws,m.source).catch(e=>send(ws,{type:'notice',error:e.message}));
     else if(m.type==='stop'){if(owner===ws)stop();}
     else if(m.type==='cancel')cancel();
     else if(m.type==='text')void text(ws,m.text).catch(e=>send(ws,{type:'notice',error:e.message}));
     else if(m.type==='input')navigate(m.key,ws);
     else if(m.type==='cook')void cookingCommand(ws,m.action,m.id).catch(e=>send(ws,{type:'notice',error:e.message}));
     else if(m.type==='language'){
      if(!['en','ar'].includes(m.language))throw Error('Choose English or Arabic');
      cancel();language=m.language;state.answer='';state.transcript='';state.answerPage=0;broadcast();
      if(state.cooking&&state.view==='cooking'&&mode==='live')void cookingCommand(ws,'repeat').catch(e=>send(ws,{type:'notice',error:e.message}));
     }
     else if(m.type==='display'){transcriptOn=m.transcript!==false;if(typeof m.reducedMotion==='boolean')reducedMotion=m.reducedMotion;broadcast();}
     else if(m.type==='follow'){state.followSpeech=m.enabled!==false;broadcast();}
     else if(m.type==='pause_playback'){if(ws===speaker&&m.turn===state.turn){state.speech.paused=!!m.paused;state.speech.level=0;schedule();}}
     else if(m.type==='playback'){
      if(ws!==speaker||m.turn!==state.turn)return;
      if(m.muted){state.speech.active=false;state.speech.muted=true;state.speech.level=0;schedule();return;}
      if(state.speech.muted)return;
      const position=Number(m.positionMs),queued=Number(m.queuedMs),level=Number(m.level);
      if(!Number.isFinite(position)||position<state.speech.positionMs||position>state.speech.durationMs+100||!Number.isFinite(queued)||queued<0||queued>90000||!Number.isFinite(level))return;
      state.speech.positionMs=Math.min(position,state.speech.durationMs);state.speech.level=state.speech.paused?0:Math.max(0,Math.min(1,level));state.speech.active=!m.ended&&state.speech.durationMs>0;state.speech.queuedMs=queued;
      const caption=captionFor({...state,language,speech:{...state.speech,active:state.speech.active||!!m.ended,wordCursor:undefined}});if(caption?.active>=0)state.speech.wordCursor=Math.max(state.speech.wordCursor||0,caption.words[caption.active].index);if(m.ended&&state.followSpeech!==false&&caption)state.answerPage=caption.page;
      schedule();
     }
     else if(m.type==='mode'){
      if(!['demo','live'].includes(m.mode))throw Error('Invalid mode');
      cancel();mode=m.mode;state={...newState(),turn:state.turn+1};broadcast();
      if(mode==='live'){
       const pending=connect(),generation=epoch;
       void pending.then(()=>{if(generation===epoch&&mode==='live')broadcast();}).catch(e=>{if(generation===epoch&&mode==='live')fail(e.message);});
      }
     }
    }catch(e){send(ws,{type:'notice',error:e.message});}
   });
   ws.on('error',()=>{});
   ws.on('close',()=>{clients.delete(ws);const wasDevice=ws===device;if(wasDevice)device=null;
    if(ws===speaker){state.speech.active=false;state.speech.level=0;speaker=null;}
    if((ws===owner&&busy(state))||(wasDevice&&state.source==='device'&&busy(state)))fail('Controller or microphone disconnected. Reconnect and retry.');else broadcast();});
  });
 });
 const heartbeat=setInterval(()=>{for(const c of clients){if(!c.isAlive){c.terminate();continue;}c.isAlive=false;c.ping();}},15000);
 return {server,snapshot,token,close:()=>{clearInterval(heartbeat);clearTimeout(broadcastTimer);clearTimers();closeProvider();for(const c of clients)c.terminate();wss.close();return new Promise(r=>server.close(r));}};
}

if(process.argv[1]&&path.resolve(process.argv[1])===fileURLToPath(import.meta.url)){
 let token=process.env.REMI_BRIDGE_TOKEN;
 if(!token){try{token=(await readFile(path.join(root,'.bridge-token'),'utf8')).trim();}catch{token=randomBytes(24).toString('hex');await writeFile(path.join(root,'.bridge-token'),token,{mode:0o600});}}
 const app=await createBridge({token});const port=Number(process.env.PORT||8787);
 let discovery;
 app.server.listen(port,process.env.HOST||'0.0.0.0',()=>{
  console.log(`Remi prototype: http://localhost:${port} — Demo mode. Add Gemini key in local Setup for live speech.`);
  if(process.env.REMI_DISABLE_DISCOVERY!=='1')try{discovery=advertiseBridge({token,port,onError:m=>console.error(m)});}catch{console.error('Local discovery unavailable. QR direct-address fallback is available.');}
 });
 app.server.on('close',()=>discovery?.stop());
 for(const sig of ['SIGINT','SIGTERM'])process.on(sig,async()=>{await app.close();process.exit(0);});
}
