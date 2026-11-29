import test from 'node:test';import assert from 'node:assert/strict';import {readFileSync} from 'node:fs';import vm from 'node:vm';
const source=readFileSync(new URL('../web/app.js',import.meta.url),'utf8');
const talk=source.slice(source.indexOf('async function startTalk()'),source.indexOf('async function releaseCapture('));
const ask=source.slice(source.indexOf('async function ask(q)'),source.indexOf("$('caption-preview').onclick"));
function client(){
 const s={state:{mode:'live',status:'answering'},wanted:false,starting:false,capture:null,resets:0,sent:[],notices:[]};vm.createContext(s);
 vm.runInContext("function clearAudio(){resets++} function notice(m){notices.push(m)} async function releaseCapture(){} async function unlockAudio(){} function send(m){sent.push(m);return true}"+talk+ask,s);return s;
}
test('rejected busy Talk keeps existing speech and playhead intact',async()=>{const c=client();await c.startTalk();assert.equal(c.resets,0);assert.ok(c.notices.some(x=>/Finish or cancel/.test(x)));assert.equal(c.wanted,false);});
test('rejected busy Ask keeps existing speech and does not send or clear input',async()=>{const c=client();const accepted=await c.ask('Breakfast?');assert.equal(c.resets,0);assert.equal(c.sent.length,0);assert.equal(accepted,false);});
