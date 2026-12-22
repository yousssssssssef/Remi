import WebSocket from 'ws';
import {buildSetup} from './core.mjs';

export class GeminiLive {
 constructor({key,model,kitchen,language,onMessage,onError,url}){
  this.language=language||'en';this.onMessage=onMessage;this.onError=onError;this.closed=false;
  const endpoint=url||`wss://generativelanguage.googleapis.com/ws/google.ai.generativelanguage.v1beta.GenerativeService.BidiGenerateContent?key=${encodeURIComponent(key)}`;
  this.socket=new WebSocket(endpoint,{maxPayload:4*1024*1024,handshakeTimeout:10000});
  this.ready=new Promise((resolve,reject)=>{
   const timer=setTimeout(()=>{reject(Error('Gemini setup timed out'));this.close();},15000);
   this.socket.on('open',()=>this.socket.send(JSON.stringify(buildSetup(model,kitchen,language))));
   this.socket.on('message',raw=>{
    try{const m=JSON.parse(raw.toString());
     if(m.error){reject(Error('Gemini rejected setup/request; check model, key and quota'));onError('Gemini rejected the request. Check the model, key and free-tier quota.');this.close();return;}
     if(m.setupComplete){clearTimeout(timer);resolve();}
     else if(!this.closed)onMessage(m);
    }catch{onError('Invalid Gemini response');}
   });
   this.socket.on('error',()=>{clearTimeout(timer);reject(Error('Cannot connect to Gemini'));if(!this.closed)onError('Cannot connect to Gemini. Check Internet and key.');});
   this.socket.on('close',(code)=>{clearTimeout(timer);reject(Error(`Gemini disconnected (${code})`));if(!this.closed)onError(`Gemini disconnected (${code}). Reconnect and check quota/model access.`);});
  });
 }
 send(message){
  if(this.socket.readyState!==WebSocket.OPEN)throw Error('Gemini is disconnected');
  if(this.socket.bufferedAmount>256000)throw Error('Gemini connection cannot keep up with audio');
  this.socket.send(JSON.stringify(message));
 }
 audio(bytes){this.send({realtimeInput:{audio:{mimeType:'audio/pcm;rate=16000',data:bytes.toString('base64')}}});}
 start(){this.send({clientContent:{turns:[{role:'user',parts:[{text:'Reply in the language I speak (English or Egyptian Arabic). Wait for my spoken question.'}]}],turnComplete:false}});this.send({realtimeInput:{activityStart:{}}});}
 stop(){this.send({realtimeInput:{activityEnd:{}}});}
 text(text){const prefix='Reply in the language of this message (English or Egyptian Arabic). ';this.send({clientContent:{turns:[{role:'user',parts:[{text:prefix+text}]}],turnComplete:true}});}
 respond(functionResponses){this.send({toolResponse:{functionResponses}});}
 close(){this.closed=true;if(this.socket.readyState===WebSocket.CONNECTING)this.socket.terminate();else this.socket.close();}
}
