import test from 'node:test';import assert from 'node:assert/strict';
import {createPairing,parseConnectionCode,bridgeId,serviceOptions} from '../pairing.mjs';
test('pairing QR carries bridge fields in fragment; no Wi-Fi password or provider key',async()=>{
 const p=await createPairing({token:'12345678901234567890123456789012',port:8787,host:'192.168.1.20'});
 const u=new URL(p.setupUrl);assert.equal(u.hostname,'192.168.4.1');assert.equal(u.search,'');assert.ok(u.hash.startsWith('#remi='));
 const c=parseConnectionCode(p.code);assert.equal(c.host,'192.168.1.20');assert.equal(c.port,8787);assert.equal(c.token,'12345678901234567890123456789012');assert.equal(c.id,bridgeId(c.token,8787));assert.match(p.setupQr,/^<svg/);assert.match(p.remoteQr,/^<svg/);assert.ok(!('password' in c));
});
test('reject malformed codes, invalid hosts, ports and tokens',()=>{
 for(const c of ['junk',Buffer.from(JSON.stringify({v:1,host:'evil/x',port:8787,token:'a'.repeat(32),id:'a'.repeat(16)})).toString('base64url')])assert.throws(()=>parseConnectionCode(c));
});
test('mDNS is instance-bound and never announces credentials',()=>{
 const a=serviceOptions({token:'private-token-value',port:8787});assert.equal(a.type,'remivoice');assert.equal(a.port,8787);assert.ok(a.txt.id);assert.ok(!JSON.stringify(a).includes('private-token-value'));assert.notEqual(bridgeId('private-token-value',8787),bridgeId('private-token-value',8788));
});
import {readFileSync} from 'node:fs';import vm from 'node:vm';
test('actual ESP setup script fills bridge fields, clears fragment, keeps password local',async()=>{
 const html=readFileSync(new URL('../../firmware/Remi_Device/voice_setup_page.h',import.meta.url),'utf8');const js=html.split('<script>')[1].split('</script>')[0];
 const p=await createPairing({token:'12345678901234567890123456789012',port:8787,host:'192.168.1.20'});
 const nodes=new Map();function node(id){if(!nodes.has(id))nodes.set(id,{value:'',hidden:false,textContent:'',required:false,options:[],append(o){this.options.push(o)},replaceChildren(){this.options=[]}});return nodes.get(id);}
 let clean=false;const s={document:{getElementById:node,createElement:()=>({value:'',textContent:''})},atob,URLSearchParams,location:{hash:new URL(p.setupUrl).hash},history:{replaceState(){clean=true}},fetch:async()=>({ok:true,json:async()=>({savedSsid:'Home Wi-Fi',scanning:false,networks:[{ssid:'Home Wi-Fi',open:false},{ssid:'<b>Neighbor</b>',open:false}]})}),setTimeout};
 vm.createContext(s);vm.runInContext(js,s);await new Promise(r=>setTimeout(r,0));
 assert.equal(node('host').value,'192.168.1.20');assert.equal(node('port').value,'8787');assert.equal(node('token').value,'12345678901234567890123456789012');assert.equal(node('bridgeid').value,bridgeId(node('token').value,8787));assert.equal(node('password').value,'');assert.equal(node('network').value,'Home Wi-Fi');assert.equal(node('saved-note').hidden,false);assert.equal(node('handoff').hidden,true);assert.equal(clean,true);assert.ok(node('network').options.some(x=>x.textContent==='<b>Neighbor</b>'));
 assert.equal(s.useCode('bad.code'),false);
});
