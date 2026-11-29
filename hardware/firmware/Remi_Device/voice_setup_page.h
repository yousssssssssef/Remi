#pragma once
#include <Arduino.h>
static const char VOICE_SETUP_PAGE[] PROGMEM=R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Connect Remi</title><style>
*{box-sizing:border-box}body{font:16px/1.5 system-ui;background:#f2c230;color:#0e1440;margin:0;padding:24px 18px}main{max-width:440px;margin:auto}h1{font-size:32px;line-height:1.1;margin:8px 0 12px}p{margin:8px 0 18px}form{display:grid;gap:10px}label{font-weight:600}input,select,button{font:inherit;padding:12px;border-radius:10px;min-height:48px;border:0;width:100%}input,select{background:white;color:#0e1440}button{background:#1734be;color:white;font-weight:650;cursor:pointer}button.alt{background:transparent;color:#1734be}#handoff{background:#fffdf4;padding:18px;border-radius:12px;margin-bottom:24px}#handoff input{border:1px solid #b6b4b0}#status{color:#1734be;font-weight:600;overflow-wrap:anywhere}details{margin:14px 0;font-size:14px}details input{margin:8px 0 14px}.small{font-size:13px}[hidden]{display:none!important}:focus-visible{outline:3px solid #c2146c;outline-offset:3px}
</style></head><body><main><h1>Connect Remi</h1><p id="status" role="status">Scan the pairing QR in Remi Setup on your Mac.</p>
<section id="handoff"><p>Or copy the connection code on your Mac and paste it here.</p><label for="code">Connection code</label><input id="code" type="password" autocomplete="off" spellcheck="false"><button id="use-code" type="button">Use connection code</button></section>
<form method="post" action="/save" id="wifi-form"><label for="network">Home Wi-Fi</label><select id="network" name="ssid" required><option value="">Finding networks…</option></select><button id="rescan" class="alt" type="button">Refresh networks</button>
<input id="manual-ssid" name="manualssid" placeholder="Network name" maxlength="32" hidden>
<label for="password">Wi-Fi password</label><input id="password" name="password" type="password" autocomplete="current-password" maxlength="64" placeholder="Your home Wi-Fi password"><p id="saved-note" class="small" hidden>Saved Wi-Fi: leave the password empty to keep it.</p>
<button id="connect" type="submit">Connect Remi</button>
<details><summary>Manual Mac connection</summary><label for="host">Mac IP or hostname</label><input id="host" name="host" maxlength="120"><label for="port">Port</label><input id="port" name="port" type="number" min="1" max="65535" value="8787"><label for="token">Pairing token</label><input id="token" name="token" type="password" maxlength="96"><input id="bridgeid" name="bridgeid" type="hidden"></details>
</form><p class="small">These settings are saved on this ESP. After connecting, rejoin your home Wi-Fi and scan the phone-remote QR on the Mac.</p></main><script>
const $=id=>document.getElementById(id);let savedSsid='',networks=[],scanGeneration=0;
function useCode(raw){
 try{let code=raw.trim();if(code.includes('#remi='))code=code.split('#remi=')[1];
  if(code.length>1024||!/^[-\w]+$/.test(code))throw Error();
  const c=JSON.parse(atob(code.replace(/-/g,'+').replace(/_/g,'/')));
  if(c.v!==1||typeof c.host!=='string'||!/^[A-Za-z0-9][A-Za-z0-9.-]{0,119}$/.test(c.host)||!Number.isInteger(c.port)||c.port<1||c.port>65535||typeof c.token!=='string'||!/^[A-Za-z0-9_-]{16,96}$/.test(c.token)||!/^[a-f0-9]{16}$/.test(c.id))throw Error();
  $('host').value=c.host;$('port').value=String(c.port);$('token').value=c.token;$('bridgeid').value=c.id;$('code').value='';$('handoff').hidden=true;
  $('status').textContent='Mac details ready. Choose your home Wi-Fi below.';return true;
 }catch{$('status').textContent='That code is invalid. Scan the Mac pairing QR again or paste a new code.';return false;}
}
function networkChanged(){const selected=$('network').value,manual=selected==='__manual__';$('manual-ssid').hidden=!manual;$('manual-ssid').required=manual;
 const saved=selected===savedSsid&&!!savedSsid;$('saved-note').hidden=!saved;
 $('password').required=!saved&&!networks.find(n=>n.ssid===selected)?.open;
 $('password').placeholder=saved?'Leave empty to keep the saved password':'Your home Wi-Fi password';
}
function showNetworks(){const previous=$('network').value;const select=$('network');select.replaceChildren();
 function option(value,label){const o=document.createElement('option');o.value=value;o.textContent=label;select.append(o);}
 option('','Choose your Wi-Fi');if(savedSsid)option(savedSsid,savedSsid+' (saved)');
 for(const n of networks)if(n.ssid!==savedSsid)option(n.ssid,n.ssid+(n.open?' · open':''));
 option('__manual__','Other network…');select.value=previous&&[...select.options].some(o=>o.value===previous)?previous:savedSsid||'';networkChanged();
}
async function scan(refresh=false){const generation=++scanGeneration;
 try{for(let i=0;i<24;i++){
  const r=await fetch('/networks'+(refresh&&i===0?'?refresh=1':''),{cache:'no-store'});if(!r.ok)throw Error();const d=await r.json();if(generation!==scanGeneration)return;
  savedSsid=d.savedSsid||savedSsid;if(d.scanning){if(savedSsid&&!$('network').value)showNetworks();await new Promise(resolve=>setTimeout(resolve,500));continue;}
  networks=d.networks||[];showNetworks();return;
 }throw Error();}catch{if(generation===scanGeneration){showNetworks();$('status').textContent='Network scan unavailable. Tap Refresh networks, or choose Other network.';}}
}
$('use-code').onclick=()=>useCode($('code').value);$('rescan').onclick=()=>scan(true);$('network').onchange=networkChanged;
$('wifi-form').onsubmit=e=>{if(!$('host').value||!$('token').value){e.preventDefault();$('status').textContent='Scan the Mac pairing QR or paste its connection code first.';}};
const handoff=new URLSearchParams(location.hash.slice(1)).get('remi');if(handoff){useCode(handoff);history.replaceState(null,'','/');}scan();
</script></body></html>)HTML";
