const $=id=>document.getElementById(id);
let socket,token,state={},bootstrap,pairingData=null,wasm,wanted=false,capture=null,starting=false,angle=0;
let audioContext,playbackNode,playbackReady=null,audioTurn=-1,mutedTurn=-1,receivedAudioTurn=-1;
const notice=text=>$('notice').textContent=text;
function send(message){if(socket?.readyState!==1){notice('Bridge disconnected. Reload to reconnect.');return false;}socket.send(JSON.stringify(message));return true;}
function clearAudio(){receivedAudioTurn=-1;playbackNode?.port.postMessage({type:'reset',turn:state.turn??-1});audioTurn=state.turn??-1;}
async function unlockAudio(){
 audioContext??=new AudioContext({latencyHint:'interactive'});
 if(!playbackReady)playbackReady=(async()=>{
  if(!audioContext.audioWorklet)throw Error('This browser needs AudioWorklet for speech playback. Use a current Safari or Chrome.');
  await audioContext.audioWorklet.addModule('/playback-worklet.js');
  playbackNode=new AudioWorkletNode(audioContext,'remi-playback',{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[1]});playbackNode.connect(audioContext.destination);
  playbackNode.port.onmessage=({data:m})=>{
   if(m.turn!==state.turn)return;
   if(m.type==='error'){mutedTurn=m.turn;notice('Speech exceeded the playback buffer. The full answer is available as text.');send({type:'playback',turn:m.turn,muted:true});return;}
   if(m.type==='clock')send({type:'playback',turn:m.turn,positionMs:m.positionMs,queuedMs:m.queuedMs,level:m.level,ended:m.ended});
  };
  clearAudio();
 })();
 await playbackReady;if(audioContext.state==='suspended')await audioContext.resume();$('pause-voice').textContent=state.language==='ar'?'إيقاف الصوت مؤقتاً':'Pause voice';
}
function playAudio(m){
 if(m.turn!==state.turn)return;
 if(!$('sound').checked||!playbackNode||mutedTurn===m.turn){if(mutedTurn!==m.turn){mutedTurn=m.turn;send({type:'playback',turn:m.turn,muted:true});}return;}
 if(m.rate!==24000){notice('Unsupported speech sample rate. Showing the answer.');send({type:'playback',turn:m.turn,muted:true});return;}
 if(m.turn!==audioTurn)clearAudio();
 const bytes=Uint8Array.from(atob(m.data),c=>c.charCodeAt(0));
 receivedAudioTurn=m.turn;playbackNode.port.postMessage({type:'pcm',turn:m.turn,buffer:bytes.buffer},[bytes.buffer]);
}
function ascii(s){return String(s||'').normalize('NFKD').replace(/[^\x20-\x7e\n]/g,'?');}
function wtext(field,value){const bytes=new TextEncoder().encode(ascii(value));const mem=new Uint8Array(wasm.memory.buffer,wasm.buffer(),4096);mem.fill(0);mem.set(bytes.subarray(0,4095));wasm.text(field);}
function displayText(field,value){const bytes=new TextEncoder().encode(value||'');const mem=new Uint8Array(wasm.memory.buffer,wasm.buffer(),4096);mem.fill(0);mem.set(bytes.subarray(0,4095));wasm.display_text(field);}
function updateScreen(){
 if(!wasm)return;
 wtext(0,state.status);wtext(1,state.answer);wtext(2,state.transcript);wtext(3,state.error);wtext(4,state.nutrition?.label||'Nutrition');wtext(5,state.nutrition?.basis||'');
 wasm.meta({answer:0,meals:1,nutrition:2,cooking:3}[state.view]||0,state.meals?.length||0,state.selected||0,state.answerPage||0,state.contextSource==='account'?0:1,$('live-text').checked?1:0);
 for(let i=0;i<3;i++){const m=state.meals?.[i]||{};wtext(8,m.name); // buffer written even for fields with no string target
  wasm.meal(i,m.minutes||0,m.haveCount||0,m.requiredCount||0);}
 if(state.display){const d=state.display;const c=d.caption;wasm.caption_meta(c?1:0,c?.words.length||0,c?.active??-1,c?.page||0,c?.pages||1,(state.turn||0)*1000+(c?.page||0),c?.level||0,state.reducedMotion?1:0,c?.live?1:0);if(c)for(let i=0;i<c.words.length;i++){const w=c.words[i];displayText(99,w.text);wasm.caption_word(i,w.x,w.y,w.w,w.size);}wasm.display_meta(d.rtl?1:0,d.lines.length,d.page,d.pages,state.reducedMotion?1:0);displayText(0,d.header);displayText(1,d.context);displayText(2,d.footer);for(let i=0;i<5;i++)displayText(3+i,d.lines[i]||'');for(let i=0;i<3;i++){displayText(8+i,d.meals[i]||'');displayText(12+i,d.macroLabels[i]||'');}displayText(11,d.nutritionLabel);}
 for(const [i,k]of['calories','proteinG','carbsG','fatG'].entries()){const v=state.nutrition?.[k];wasm.nutrition(i,Number(v)||0,typeof v==='number'&&Number.isFinite(v)?1:0);}
}
async function setupWasm(){
 const stub=new Proxy({}, {get:(_,name)=>{
  if(name==='proc_exit')return ()=>{throw Error('Display runtime exited');};
  if(name==='fd_write')return (fd,iov,n,written)=>{new DataView(wasm.memory.buffer).setUint32(written,0,true);return 0;};
  return ()=>0;
 }});
 const {instance}=await WebAssembly.instantiateStreaming(fetch('/voice.wasm'),{wasi_snapshot_preview1:stub});wasm=instance.exports;wasm._initialize?.();
 const ctx=$('screen').getContext('2d'),img=ctx.createImageData(128,160);
 let last=0;function render(ms){if(ms-last>=66){last=ms;const p=wasm.frame(ms),pixels=new Uint16Array(wasm.memory.buffer,p,128*160);
  for(let i=0;i<pixels.length;i++){const v=pixels[i];img.data[4*i]=(v>>11)*255/31;img.data[4*i+1]=((v>>5)&63)*255/63;img.data[4*i+2]=(v&31)*255/31;img.data[4*i+3]=255;}ctx.putImageData(img,0,0);}requestAnimationFrame(render);}requestAnimationFrame(render);updateScreen();
}
function renderState(s){
 const old=state;state=s;$('pause-voice').disabled=!s.speech?.active||receivedAudioTurn!==s.turn;$('follow-voice').checked=s.followSpeech!==false;$('calm-motion').checked=!!s.reducedMotion;const ar=s.language==='ar';$('language').value=s.language||'en';$('answer').dir=ar?'rtl':'ltr';$('transcript').dir='auto';$('meal-list').dir=ar?'rtl':'ltr';
 $('mode').value=s.mode;$('context').textContent=s.contextLabel;$('model').value=s.model;
 $('caption-preview').hidden=s.mode!=='demo';
 $('demo-note').textContent=s.source==='demo_voice'?'Recorded Mac system voice, not Gemini. Captions follow the played audio; word emphasis is approximate.':s.mode==='demo'?'Screen demo uses scripted answers and sample food. No microphone or AI service is running.':s.contextSource==='account'?'Live conversation uses your loaded household data. Refresh by restarting the bridge after inventory changes.':'Gemini Live is using a sample kitchen. Connect your account before relying on inventory answers.';
 $('connection').textContent=s.deviceConnected?'Mac bridge + ESP32 connected':'Mac bridge connected · simulator';
 $('phase').textContent=(ar?{idle:'جاهز لسؤالك',connecting:'بنوصل ريمي…',listening:'سامعك — سيب الزر لما تخلص',stopping:'بنخلص آخر كلمة…',thinking:'بجهز الرد…',answering:'ريمي بيرد',done:'رد ريمي',error:'نجرب تاني',empty:'مفيش رد'}:{idle:'Ready to ask',connecting:'Connecting Gemini…',listening:'Listening — release to answer',stopping:'Finishing your last word…',thinking:'Finding an answer…',answering:'Remi is answering',done:'Your answer',error:'Let’s try again',empty:'No answer received'})[s.status]||s.status;
 if(s.speech?.active&&s.status==='done')$('phase').textContent=s.speech.paused?(ar?'الصوت متوقف مؤقتاً':'Voice paused'):(ar?'ريمي بيتكلم':'Remi is speaking');
 $('latency').textContent=s.firstAnswerMs===null?'':`${s.mode==='demo'?'Demo: ':''}${(s.firstAnswerMs/1000).toFixed(2)}s to first text`;
 $('answer').textContent=s.answer||(ar?'اسأل عن الفطار أو اللي في مطبخك أو القيمة الغذائية.':'Ask about breakfast, what’s in the kitchen, or nutrition.');
 document.querySelector('h1').textContent=ar?'هنطبخ إيه؟':'What’s cooking?';$('question-text').placeholder=ar?'ممكن أطبخ إيه للفطار؟':'What can I cook for breakfast?';
 $('transcript').textContent=s.transcript||(ar?'كلامك هيظهر هنا في الوضع المباشر.':'Your words will appear here in Live mode.');
 $('talk').classList.toggle('recording',s.status==='listening');$('talk').innerHTML=s.status==='listening'?(ar?'سامعك…':'Listening…'):s.status==='connecting'?(ar?'لحظة…':'Connecting…'):(ar?'اضغط مطولاً<br>واتكلم':'Hold to<br>talk');
 $('meal-list').replaceChildren();
 if(s.view==='nutrition'){
  const p=document.createElement('p');const n=s.nutrition;p.textContent=n?`${n.label}: ${n.calories??'—'} kcal · ${n.proteinG??'—'}g protein. ${n.basis||''}`:'Measured nutrition is not available for this meal.';$('meal-list').append(p);
 }else if(s.view!=='cooking')for(const [i,m]of(s.meals||[]).entries()){
  const b=document.createElement('button');b.className=s.selected===i?'selected':'';b.textContent=ar?(m.nameAr||m.name):m.name;const small=document.createElement('span');small.textContent=`${m.minutes||0} min`;b.append(small);
  b.onclick=()=>{void unlockAudio();send({type:'cook',action:'open',id:m.id});};$('meal-list').append(b);
 }
 renderRecipe(s);
 if(s.error)notice(s.error);else if(old.status!==s.status)notice('');
 if(s.turn!==old.turn||s.language!==old.language||s.status==='error'||(s.status==='idle'&&old.status!=='idle')){clearAudio();audioTurn=s.turn;}
 if(['idle','error','done','thinking','answering'].includes(s.status)&&capture)void releaseCapture(false);
 if(s.status==='listening'&&wanted&&capture&&!capture.connected){capture.connected=true;capture.source.connect(capture.node);}
 if(s.status==='listening'&&!wanted)send({type:'stop'});
 updateScreen();
}
function renderRecipe(s){
 const box=$('recipe');box.replaceChildren();const c=s.cooking;box.hidden=!c||!['cooking','nutrition'].includes(s.view);if(box.hidden)return;
 const ar=s.language==='ar',r=c.recipe;box.dir=ar?'rtl':'ltr';
 const h=document.createElement('h2');h.textContent=ar?(r.nameAr||r.name):r.name;box.append(h);
 const imageUrl=r.illustration?`/food-${r.illustration}.svg`:r.imageUrl;
 if(imageUrl&&(/^(https?:\/\/)/.test(imageUrl)||/^\/food-[a-z-]+\.svg$/.test(imageUrl))){const figure=document.createElement('figure');const img=document.createElement('img');img.src=imageUrl;img.alt=h.textContent;img.loading='lazy';img.referrerPolicy='no-referrer';figure.append(img);if(r.illustration){const cap=document.createElement('figcaption');cap.textContent=ar?'رسم توضيحي للوجبة التجريبية':'Sample meal illustration';figure.append(cap);}box.append(figure);}
 const label=document.createElement('h3');label.textContent=c.step<0?(ar?'المكونات':'Ingredients'):c.step>=r.steps.length?(ar?'بالهنا والشفا!':'Ready to serve!'):(ar?`الخطوة ${c.step+1} من ${r.steps.length}`:`Step ${c.step+1} of ${r.steps.length}`);box.append(label);
 const translation=c.narration?.language===s.language&&c.narration.step===c.step?c.narration.text:'';
 if(c.step<0){if(ar&&translation&&(r.ingredients||[]).some(i=>!i.nameAr)){const p=document.createElement('p');p.textContent=translation;box.append(p);}
 const ul=document.createElement('ul');for(const i of r.ingredients||[]){const li=document.createElement('li');li.textContent=`${i.quantity??''} ${ar?(i.unitAr||i.unit||''):(i.unit||'')} ${ar?(i.nameAr||i.foodName||i.name):(i.foodName||i.name)}`;ul.append(li);}box.append(ul);}
 else {const p=document.createElement('p');const step=r.steps[c.step];p.textContent=step?(ar?(step.instructionAr||translation||step.instruction):step.instruction):(ar?'راجع التسوية قبل التقديم.':'Check doneness before serving.');box.append(p);}
 const controls=document.createElement('div');controls.className='cooking-actions';
 for(const [action,label] of [['previous',ar?'السابق':'Previous'],['repeat',ar?'كرر بالصوت':'Repeat aloud'],['next',ar?'التالي':'Next'],['ingredients',ar?'المكونات':'Ingredients'],['nutrition',ar?'التغذية':'Nutrition']]){const b=document.createElement('button');b.textContent=label;b.onclick=()=>{void unlockAudio();send({type:'cook',action});};if(action==='next'&&c.step>=r.steps.length)b.disabled=true;if(action==='previous'&&c.step<0)b.disabled=true;controls.append(b);}box.append(controls);
 const hint=document.createElement('p');hint.className='small';hint.textContent=ar?'في وضع Gemini Live، ريمي بيشرح مرحلة واحدة ويستنى منك التالي.':'In Gemini Live, Remi narrates one stage and waits for Next.';box.append(hint);
}
async function acquireCapture(){
 if(!window.isSecureContext)throw Error('Mac/phone browser microphone needs HTTPS or localhost. Use the ESP microphone from a phone on the LAN.');
 const stream=await navigator.mediaDevices.getUserMedia({audio:{channelCount:1,echoCancellation:true,noiseSuppression:true,autoGainControl:false}});
 let ctx;
 try{ctx=new AudioContext();await ctx.audioWorklet.addModule('/capture.js');await ctx.resume();
  const node=new AudioWorkletNode(ctx,'pcm16-capture');const source=ctx.createMediaStreamSource(stream);const mute=ctx.createGain();mute.gain.value=0;node.connect(mute).connect(ctx.destination);
  const c={stream,ctx,node,source,connected:false,flushed:null};node.port.onmessage=e=>{if(e.data==='flushed'){c.flushed?.();return;}if(socket?.readyState===1&&state.status==='listening')socket.send(e.data);};return c;
 }catch(e){stream.getTracks().forEach(t=>t.stop());await ctx?.close();throw e;}
}
async function startTalk(){
 if(wanted||starting)return;wanted=true;starting=true;notice('');
 try{
  if(state.mode!=='live')throw Error('Choose Gemini Live and add your API key in Setup. Demo uses the question buttons.');
  if(['connecting','thinking','answering','listening','stopping'].includes(state.status))throw Error('Finish or cancel the current question first.');
  await unlockAudio();const source=$('source').value;
  if(source==='browser')capture=await acquireCapture();
  if(!wanted){await releaseCapture(false);return;}
  if(!send({type:'start',source}))await releaseCapture(false);
 }catch(e){notice(e.message);wanted=false;await releaseCapture(false);}finally{starting=false;}
}
async function releaseCapture(sendStop=true){
 const c=capture;capture=null;
 if(c){if(c.connected){await Promise.race([new Promise(r=>{c.flushed=r;c.node.port.postMessage('flush');}),new Promise(r=>setTimeout(r,250))]);c.source.disconnect();}
  c.stream.getTracks().forEach(t=>t.stop());c.node.disconnect();await c.ctx.close();}
 if(sendStop)send({type:'stop'});
}
async function stopTalk(){wanted=false;await releaseCapture();}
const talk=$('talk');talk.onpointerdown=e=>{e.preventDefault();talk.setPointerCapture(e.pointerId);void startTalk();};talk.onpointerup=talk.onpointercancel=()=>void stopTalk();talk.oncontextmenu=e=>e.preventDefault();
talk.onkeydown=e=>{if([' ','Enter'].includes(e.key)){e.preventDefault();if(!e.repeat)void startTalk();}};talk.onkeyup=e=>{if([' ','Enter'].includes(e.key)){e.preventDefault();void stopTalk();}};
document.addEventListener('visibilitychange',()=>{if(document.hidden)void stopTalk();});
let drag=null;const knob=$('knob');function ang(e){const r=knob.getBoundingClientRect();return Math.atan2(e.clientY-r.top-r.height/2,e.clientX-r.left-r.width/2);}
knob.onpointerdown=e=>{if(e.target.closest('button'))return;knob.setPointerCapture(e.pointerId);drag={last:ang(e),acc:0};};
knob.onpointermove=e=>{if(!drag)return;let d=ang(e)-drag.last;drag.last=ang(e);if(d>Math.PI)d-=Math.PI*2;if(d<-Math.PI)d+=Math.PI*2;drag.acc+=d;
 while(Math.abs(drag.acc)>=Math.PI/10){const dir=drag.acc>0?1:-1;drag.acc-=dir*Math.PI/10;angle+=dir*18;$('tick').style.transform=`rotate(${angle}deg)`;send({type:'input',key:dir>0?'r':'l'});}};
knob.onpointerup=knob.onpointercancel=()=>drag=null;
document.querySelectorAll('[data-k]').forEach(b=>b.onclick=()=>{void unlockAudio().catch(e=>notice(e.message));send({type:'input',key:b.dataset.k});});
addEventListener('keydown',e=>{if(['INPUT','SELECT','BUTTON'].includes(e.target.tagName))return;
 if(e.key===' '){e.preventDefault();if(!e.repeat)void startTalk();return;}const k={ArrowLeft:'l',ArrowRight:'r',Enter:'p',Escape:'h'}[e.key];if(k){e.preventDefault();send({type:'input',key:k});}});
addEventListener('keyup',e=>{if(e.key===' '&&wanted){e.preventDefault();void stopTalk();}});
async function ask(q){if(['connecting','thinking','answering','listening','stopping'].includes(state.status)){notice('Finish or cancel the current question first.');return false;}try{await unlockAudio();return send({type:'text',text:q});}catch(e){notice(e.message);return false;}}
$('caption-preview').onclick=async()=>{try{await unlockAudio();send({type:'preview'});}catch(e){notice(e.message);}};
$('question').onsubmit=async e=>{e.preventDefault();const i=$('question-text');if(i.value.trim()&&await ask(i.value.trim()))i.value='';};
document.querySelectorAll('[data-q]').forEach(b=>b.onclick=()=>void ask(b.dataset.q));
$('cancel').onclick=()=>{wanted=false;void releaseCapture(false);clearAudio();send({type:'cancel'});};
$('language').onchange=()=>{wanted=false;void releaseCapture(false);clearAudio();send({type:'language',language:$('language').value});};
$('mode').onchange=()=>{wanted=false;void releaseCapture(false);clearAudio();send({type:'mode',mode:$('mode').value});};
$('sound').onchange=()=>{if(!$('sound').checked){mutedTurn=state.turn;clearAudio();send({type:'playback',turn:state.turn,muted:true});}else void unlockAudio().catch(e=>notice(e.message));};
$('pause-voice').onclick=async()=>{try{if(!audioContext){await unlockAudio();return;}if(audioContext.state==='running'){await audioContext.suspend();send({type:'pause_playback',turn:state.turn,paused:true});$('pause-voice').textContent=state.language==='ar'?'كمل الصوت':'Resume voice';}else {await unlockAudio();send({type:'pause_playback',turn:state.turn,paused:false});}}catch(e){notice(e.message);}};
$('follow-voice').onchange=()=>send({type:'follow',enabled:$('follow-voice').checked});
$('calm-motion').onchange=()=>send({type:'display',transcript:$('live-text').checked,reducedMotion:$('calm-motion').checked});
$('live-text').onchange=()=>{updateScreen();send({type:'display',transcript:$('live-text').checked});};
$('setup-toggle').onclick=()=>$('setup').hidden=!$('setup').hidden;
$('setup-form').onsubmit=async e=>{e.preventDefault();const body={model:$('model').value.trim()};if($('api-key').value.trim())body.key=$('api-key').value.trim();
 try{const r=await fetch('/api/setup',{method:'POST',headers:{'content-type':'application/json','x-remi-token':token},body:JSON.stringify(body)});const result=await r.json();$('setup-result').textContent=r.ok?'Saved in Mac memory. Select Gemini Live to connect.':result.error;$('api-key').value='';}catch{$('setup-result').textContent='Setup failed. Open localhost on the Mac.';}};
$('make-pair').onclick=async()=>{try{
 $('pair-status').textContent='Preparing the QR…';
 const r=await fetch('/api/pairing',{headers:{'x-remi-token':token}}),p=await r.json();
 if(!r.ok)throw Error(p.error);pairingData=p;
 $('pairing-qr').src='data:image/svg+xml;base64,'+btoa(p.setupQr);$('remote-qr').src='data:image/svg+xml;base64,'+btoa(p.remoteQr);
 $('pairing-cards').hidden=false;$('pair-status').textContent='No IP address, port or pairing token to type.';
 }catch(e){$('pair-status').textContent=e.message;}};
$('copy-code').onclick=async()=>{if(!pairingData)return;try{await navigator.clipboard.writeText(pairingData.code);$('pair-status').textContent='Copied. Paste it on the ESP setup page.';}catch{$('pair-status').textContent='Clipboard unavailable. Use the QR code.';}};
$('copy-pair').onclick=async()=>{if(!bootstrap?.ips.length){notice('No LAN address found. Connect the Mac to Wi-Fi.');return;}const link=`http://${bootstrap.ips[0]}:${bootstrap.port}/?token=${token}`;try{await navigator.clipboard.writeText(link);notice('Phone link copied. Open it on the same Wi-Fi.');}catch{notice(link);}};
async function boot(){
 const params=new URLSearchParams(location.search);token=params.get('token')||sessionStorage.getItem('remi-token');
 if(['localhost','127.0.0.1','[::1]'].includes(location.hostname)){
  const r=await fetch('/api/bootstrap');if(r.ok){bootstrap=await r.json();token=bootstrap.token;$('bridge-url').value=`ws://${bootstrap.ips[0]||'YOUR-MAC-IP'}:${bootstrap.port}/ws`;$('bridge-token').value=token;}
 }
 if(!token)throw Error('Open this page using the phone pairing link from Setup on your Mac.');
 sessionStorage.setItem('remi-token',token);if(params.has('token'))history.replaceState(null,'',location.pathname);
 socket=new WebSocket(`${location.protocol==='https:'?'wss':'ws'}://${location.host}/ws?role=browser&token=${encodeURIComponent(token)}`);
 socket.onmessage=e=>{const m=JSON.parse(e.data);if(m.type==='state')renderState(m);else if(m.type==='notice')notice(m.error);else if(m.type==='audio')playAudio(m);else if(m.type==='audio_end'&&m.turn===state.turn)playbackNode?.port.postMessage({type:'end',turn:m.turn});};
 socket.onopen=()=>{if(matchMedia('(prefers-reduced-motion: reduce)').matches)send({type:'display',transcript:true,reducedMotion:true});};
 socket.onclose=()=>{$('connection').textContent='Bridge disconnected — reload to reconnect';wanted=false;void releaseCapture(false);clearAudio();};
 await setupWasm();
}
boot().catch(e=>notice(e.message));
