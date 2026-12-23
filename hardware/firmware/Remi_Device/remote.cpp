// The phone/Mac remote and setup pages, served from the device on port 80.
#include "remote.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <Update.h>
#include <atomic>
#include <WebServer.h>
#include <WiFi.h>
#include "app_data.h"
#include "backend.h"
#include "camera.h"
#include "config.h"

namespace {

WebServer server(80);
QueueHandle_t events;

// One self-contained page: a draggable knob (20 clicks per turn, tap = press, hold = talk), keyboard
// shortcuts for the Mac, and two text boxes. Events are sent in order, one request at a time.
const char REMOTE_HTML[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>Remi remote</title><style>
:root{--bg:#F2C230;--ink:#0E1440;--cobalt:#1734BE;--pink:#C2146C;--card:#fff}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;min-height:100vh;background:var(--bg);color:var(--ink);font:16px/1.4 -apple-system,system-ui,sans-serif;
display:flex;flex-direction:column;align-items:center;padding:20px 16px 32px;gap:18px;user-select:none}
h1{margin:4px 0 0;font-size:22px;font-weight:800}p{margin:0}.hint{font-size:13px;opacity:.7;text-align:center}
#knob{width:min(72vw,300px);aspect-ratio:1;border-radius:50%;background:radial-gradient(circle at 50% 40%,#3b55d0,var(--cobalt));
box-shadow:0 10px 30px rgba(14,20,64,.35),inset 0 -6px 0 rgba(0,0,0,.18);position:relative;touch-action:none;cursor:grab}
#knob::after{content:"";position:absolute;inset:22%;border-radius:50%;background:var(--bg);box-shadow:inset 0 3px 8px rgba(0,0,0,.2)}
#dot{position:absolute;left:50%;top:6%;width:14px;height:14px;margin-left:-7px;border-radius:50%;background:#fff;z-index:1}
#knob.down{transform:scale(.97)}
.row{display:flex;gap:10px;width:min(100%,420px)}
button{flex:1;font:600 15px system-ui;border:0;border-radius:999px;min-height:48px;background:var(--cobalt);color:#fff}
button.alt{background:#fff;color:var(--ink)}button:active{transform:scale(.97)}
form{display:flex;gap:8px;width:min(100%,420px)}input{flex:1;min-width:0;font:16px system-ui;border:0;border-radius:14px;padding:12px 14px}
form button{flex:0 0 auto;padding:0 18px}#status{font-size:13px;min-height:18px}
a{color:var(--cobalt);font-weight:600}
#snap{width:min(100%,420px);display:flex;flex-direction:column;gap:8px}#snap .row{width:100%}#snap button{font-size:14px;padding:0 6px}
</style></head><body>
<h1>Remi remote</h1><p class="hint">Turn the knob, tap it to press, hold it to talk to Remi.<br>On a Mac: arrow keys, Space, Esc.</p>
<div id="knob" aria-label="Remi knob" role="slider"><div id="dot"></div></div>
<div class="row"><button data-k="l">Left</button><button data-k="p">Press</button><button data-k="r">Right</button><button class="alt" data-k="h">Back</button></div>
<div class="row"><button class="alt" data-k="d">Quieter</button><button class="alt" id="talk">Hold to talk</button><button class="alt" data-k="u">Louder</button></div>
<form id="add"><input name="q" placeholder="Add to shopping list, e.g. milk" autocomplete="off"><button>Add</button></form>
<form id="ask"><input name="q" placeholder="Ask Remi, e.g. what can I cook?" autocomplete="off"><button>Ask</button></form>
<section id="snap"><p><b>Scan with your phone</b></p>
<div class="row"><button class="alt" data-m="0">Barcode</button><button class="alt" data-m="1">Label</button><button class="alt" data-m="2">List</button><button class="alt" data-m="3">Receipt</button></div>
<input id="cam" type="file" accept="image/*" capture="environment" hidden></section>
<p id="status"></p><p class="hint"><a href="/setup">Wi-Fi and account setup</a></p>
<script>
fetch('/time?now='+Math.floor(Date.now()/1000),{method:'POST'}).catch(()=>{});
const st=document.getElementById('status');let chain=Promise.resolve();
function send(path){chain=chain.then(()=>fetch(path,{method:'POST'})).then(r=>{st.textContent=r.ok?'':'Remi didn\'t answer'}).catch(()=>{st.textContent='Can\'t reach Remi'})}
function key(k){if(navigator.vibrate)navigator.vibrate(k=='t'?30:8);send('/input?k='+k)}
const knob=document.getElementById('knob');let drag=null,angle=0;
function ang(e){const r=knob.getBoundingClientRect();return Math.atan2(e.clientY-r.top-r.height/2,e.clientX-r.left-r.width/2)}
knob.onpointerdown=e=>{knob.setPointerCapture(e.pointerId);knob.classList.add('down');drag={last:ang(e),acc:0,moved:0,held:false};
drag.timer=setTimeout(()=>{if(drag&&drag.moved<.25){drag.held=true;key('t')}},400)};
knob.onpointermove=e=>{if(!drag)return;const a=ang(e);let d=a-drag.last;if(d>Math.PI)d-=2*Math.PI;if(d<-Math.PI)d+=2*Math.PI;
drag.last=a;drag.acc+=d;drag.moved+=Math.abs(d);const step=Math.PI/10;
while(drag.acc>step){drag.acc-=step;angle+=18;key('r')}while(drag.acc<-step){drag.acc+=step;angle-=18;key('l')}
knob.style.rotate=angle+'deg'};
knob.onpointerup=knob.onpointercancel=()=>{if(!drag)return;clearTimeout(drag.timer);knob.classList.remove('down');
if(drag.held)key('e');else if(drag.moved<.25)key('p');drag=null};
const talk=document.getElementById('talk');talk.onpointerdown=e=>{talk.setPointerCapture(e.pointerId);key('t')};talk.onpointerup=talk.onpointercancel=()=>key('e');
document.querySelectorAll('[data-k]').forEach(b=>b.onclick=()=>key(b.dataset.k));
addEventListener('keydown',e=>{if(e.target.tagName=='INPUT')return;const k={ArrowLeft:'l',ArrowRight:'r',' ':'p',Enter:'p',Escape:'h',Backspace:'h'}[e.key];
if(k){e.preventDefault();if(k=='l')angle-=18;if(k=='r')angle+=18;knob.style.rotate=angle+'deg';key(k)}});
for(const id of['add','ask'])document.getElementById(id).onsubmit=e=>{e.preventDefault();const i=e.target.q;if(!i.value.trim())return;
send('/text?kind='+(id=='add'?'a':'q')+'&q='+encodeURIComponent(i.value.trim()));i.value='';i.blur()};
// Phone camera: shrink to 1024 px JPEG on the phone so the upload stays small, then Remi reads it.
let mode=0;const cam=document.getElementById('cam');
document.querySelectorAll('[data-m]').forEach(b=>b.onclick=()=>{mode=b.dataset.m;cam.click()});
cam.onchange=async()=>{const f=cam.files[0];cam.value='';if(!f)return;st.textContent='Sending to Remi...';
try{const img=await createImageBitmap(f);const s=Math.min(1,1024/Math.max(img.width,img.height));
const c=document.createElement('canvas');c.width=Math.round(img.width*s);c.height=Math.round(img.height*s);
c.getContext('2d').drawImage(img,0,0,c.width,c.height);const blob=await new Promise(r=>c.toBlob(r,'image/jpeg',.82));
const fd=new FormData();fd.append('photo',blob,'photo.jpg');
const r=await fetch('/photo?mode='+mode,{method:'POST',body:fd});st.textContent=r.ok?'Remi is reading it':'Remi couldn\'t take the photo'}
catch(e){st.textContent='Can\'t reach Remi'}};
</script></body></html>)HTML";

String esc(const String &s) {
  String o;
  for (char c : s) {
    if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else if (c == '&') o += "&amp;";
    else o += c;
  }
  return o;
}

// One photo from the phone waits here until the backend task takes it for reading.
SemaphoreHandle_t photoLock;
Photo pending{nullptr, 0, false};
uint8_t *upload = nullptr;
size_t uploadLen = 0, uploadCap = 0;
bool uploadPng = false;

void handlePhotoChunk() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    free(upload);
    uploadCap = psramFound() ? 3 * 1024 * 1024 : 200 * 1024;  // shortcut: no PSRAM caps photos at 200 KB; the page sends ~150 KB
    upload = (uint8_t *)(psramFound() ? ps_malloc(uploadCap) : malloc(uploadCap));
    uploadLen = 0;
    uploadPng = u.type == "image/png";
  } else if (u.status == UPLOAD_FILE_WRITE && upload) {
    if (uploadLen + u.currentSize > uploadCap) { free(upload); upload = nullptr; return; }  // too big: drop it
    memcpy(upload + uploadLen, u.buf, u.currentSize);
    uploadLen += u.currentSize;
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    free(upload); upload = nullptr;
  }
}

void push(char kind, const String &text);

void handlePhotoDone() {
  int mode = server.arg("mode").toInt();
  if (!upload || !uploadLen || mode < 0 || mode > 3) {
    free(upload); upload = nullptr;
    server.send(400, "text/plain", "Send one photo under 3 MB");
    return;
  }
  xSemaphoreTake(photoLock, portMAX_DELAY);
  free(pending.bytes);  // a newer photo replaces one that wasn't read yet
  pending = {upload, uploadLen, uploadPng};
  xSemaphoreGive(photoLock);
  upload = nullptr;
  push('s', String(mode));
  server.send(204);
}

void push(char kind, const String &text = "") {
  RemoteEvent e{kind, {}};
  snprintf(e.text, sizeof e.text, "%s", text.c_str());
  xQueueSend(events, &e, 0);
}

// ---- new software over Wi-Fi: only while the Update page is open on the device, and only with the code it shows ----
volatile uint32_t updateUntil = 0;
int updateTries = 0;
bool updateOk = false;

bool updateOpen() { return updateUntil && int32_t(updateUntil - millis()) > 0; }
void closeUpdate() {
  updateUntil = 0;
  lockData(); data.updateCode[0] = 0; data.updatePercent = -1; unlockData();
}

const char UPDATE_HTML[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Update Remi</title><style>body{font:16px/1.4 system-ui;background:#F2C230;color:#0E1440;margin:0;padding:24px 16px}form{max-width:420px;margin:auto;display:grid;gap:12px}
label{font-weight:600}input{font:16px system-ui;border:0;border-radius:12px;padding:12px;background:#fff}button{font:600 16px system-ui;border:0;border-radius:999px;padding:14px;background:#1734BE;color:#fff}</style></head><body>
<form id="f"><h2>Update Remi</h2><p>On Remi, open More, then Update. Type the code he shows and choose <b>Remi_Device.ino.bin</b>.</p>
<label for="c">Code</label><input id="c" inputmode="numeric" maxlength="6" autocomplete="off" required><label for="b">Software file</label><input id="b" type="file" accept=".bin" required>
<button>Install</button><p id="s" role="status"></p></form><script>
f.onsubmit=async e=>{e.preventDefault();s.textContent='Installing. Keep Remi plugged in.';const d=new FormData();d.append('file',b.files[0]);
try{const r=await fetch('/update?code='+encodeURIComponent(c.value),{method:'POST',body:d});s.textContent=await r.text()}catch(e){s.textContent='The connection dropped. Check the code and try again.'}}
</script></body></html>)HTML";

void handleUpdateChunk() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    updateOk = false;
    bool right = updateOpen() && data.updateCode[0] && server.arg("code") == data.updateCode;
    if (!right) {
      if (updateOpen() && ++updateTries >= 5) closeUpdate();  // no guessing
      return;
    }
    updateOk = Update.begin(UPDATE_SIZE_UNKNOWN);
    lockData(); data.updatePercent = 0; unlockData();
  } else if (u.status == UPLOAD_FILE_WRITE && updateOk) {
    updateOk = Update.write(u.buf, u.currentSize) == u.currentSize;
    int all = server.clientContentLength();
    lockData(); data.updatePercent = all > 0 ? min(100, int(uint64_t(u.totalSize) * 100 / all)) : 0; unlockData();
  } else if (u.status == UPLOAD_FILE_END && updateOk) {
    updateOk = Update.end(true);  // checks the image before it becomes the one to start
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    updateOk = false;
    lockData(); data.updatePercent = -1; unlockData();
  }
}

void handleUpdateDone() {
  if (updateOk) {
    server.send(200, "text/plain", "Done. Remi is restarting.");
    delay(800);
    ESP.restart();
  }
  bool began = data.updatePercent >= 0;
  if (Update.isRunning()) Update.abort();
  lockData(); data.updatePercent = -1; unlockData();
  if (began) Serial.printf("Update failed: %s\n", Update.errorString());
  server.send(began ? 500 : 403, "text/plain", began ? "That file didn't install. Remi keeps his old software." : "Wrong code, or the Update page on Remi is closed.");
}

// Lists the networks Remi can see, and turns the phone's own time zone into the rule his clock needs.
const char SETUP_JS[] PROGMEM = R"HTML(<script>
const $=i=>document.getElementById(i);
async function nets(){for(let i=0;i<15;i++){try{const l=await(await fetch('/networks')).json();if(l){$('nets').replaceChildren(...l.map(n=>new Option(n)));
$('found').textContent=l.length?'Found: '+l.join(', '):'No 2.4 GHz network found. Type the name.';return}}catch(e){}await new Promise(r=>setTimeout(r,1500))}$('found').textContent='Type the name of your 2.4 GHz network.'}
function zone(){const name=Intl.DateTimeFormat().resolvedOptions().timeZone||'';let rule;
if(name==='Africa/Cairo')rule='EET-2EEST,M4.5.5/0,M10.5.4/24';else{
const y=new Date().getFullYear(),off=t=>-new Date(t).getTimezoneOffset(),z=m=>{const a=Math.abs(m),h=Math.floor(a/60),s=a%60;return[(m<0?'-':'+')+String(h).padStart(2,'0')+(s?String(s).padStart(2,'0'):''),(m<0?'':'-')+h+(s?':'+String(s).padStart(2,'0'):'')]};
const turns=[];let t=Date.UTC(y,0,1);const end=Date.UTC(y+1,0,1);for(;t<end;t+=36e5)if(off(t)!==off(t+36e5))turns.push([t+36e5,off(t),off(t+36e5)]);
const std=turns.length===2?Math.min(turns[0][1],turns[0][2]):off(Date.now()),s=z(std);rule='<'+s[0]+'>'+s[1];
if(turns.length===2){const dst=Math.max(turns[0][1],turns[0][2]),d=z(dst),at=([u,before])=>{const w=new Date(u+before*6e4),n=w.getUTCDate(),len=new Date(Date.UTC(w.getUTCFullYear(),w.getUTCMonth()+1,0)).getUTCDate();
return'M'+(w.getUTCMonth()+1)+'.'+(n+7>len?5:Math.ceil(n/7))+'.'+w.getUTCDay()+'/'+w.getUTCHours()};
rule+='<'+d[0]+'>'+d[1]+','+at(turns.find(q=>q[2]===dst))+','+at(turns.find(q=>q[2]===std))}}
$('tz').value=rule;$('zone').textContent=name.replace(/_/g,' ')+', taken from this phone. Leave the code below as it is.'}
try{zone()}catch(e){}nets();
</script>)HTML";

String networksJson(int n) {
  JsonDocument d;
  JsonArray list = d.to<JsonArray>();
  for (int i = 0; i < n && list.size() < 12; ++i) {
    bool seen = !WiFi.SSID(i).length();
    for (JsonVariant v : list) seen |= v == WiFi.SSID(i);
    if (!seen) list.add(WiFi.SSID(i));
  }
  WiFi.scanDelete();
  String json;
  serializeJson(d, json);
  return json;
}

void handleNetworks() {  // null while the search is running
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) { server.send(200, "application/json", "null"); return; }
  if (n < 0) { WiFi.scanNetworks(true); server.send(200, "application/json", "null"); return; }
  server.send(200, "application/json", networksJson(n));
}

void handleSetupPage() {
  DeviceConfig c = loadConfig();
  String html = F("<!doctype html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
                  "<title>Remi setup</title><style>body{font:16px system-ui;background:#F2C230;color:#0E1440;margin:0;padding:20px 16px}"
                  "form{max-width:420px;margin:auto;display:grid;gap:10px}label{font-weight:600;font-size:14px}"
                  "input{font:16px system-ui;border:0;border-radius:12px;padding:12px}button{font:600 16px system-ui;border:0;"
                  "border-radius:999px;padding:14px;background:#1734BE;color:#fff;margin-top:8px}p{font-size:13px;opacity:.75}"
                  "</style></head><body><form method=post action=/setup><h2>Remi setup</h2>");
  html += "<label for=ssid>Wi-Fi name</label><input id=ssid name=ssid list=nets autocomplete=off value=\"" + esc(c.ssid) + "\" required><datalist id=nets></datalist><p id=found>Looking for networks...</p>";
  html += F("<label>Wi-Fi password</label><input name=wpass type=password placeholder='unchanged if empty'>");
  html += "<label>Remi API address</label><input name=api value=\"" + esc(c.apiUrl) +
          "\" placeholder='http://192.168.1.7:3000/graphql'>";
  html += "<label>Remi account email</label><input name=email type=email value=\"" + esc(c.email) + "\">";
  html += F("<label>Remi password</label><input name=pass type=password placeholder='unchanged if empty'>");
  html += "<label for=tz>Time zone</label><p id=zone></p><input id=tz name=tz value=\"" + esc(c.tz) + "\">";
#if REMI_BOARD == REMI_ESP32_S3
  html += F("<label>Gemini API key (for talking to Remi)</label><input name=gkey type=password autocomplete=off placeholder='");
  html += c.geminiKey.length() ? F("saved; unchanged if empty'>") : F("from aistudio.google.com'>");
  html += "<label>Gemini Live model</label><input name=gmodel value=\"" + esc(c.geminiModel) + "\">";
  html += F("<label>Camera key (CAM_KEY in the ESP32-CAM's secrets.h)</label><input name=camkey type=password autocomplete=off placeholder='");
  html += c.camKey.length() ? F("saved; unchanged if empty'>") : F("only if you use the camera'>");
#endif
  html += F("<p>Remi signs in once and keeps only a refresh token; the password is deleted from the device after the "
            "first sign-in.</p><button>Save and restart</button><p><a href=/>Back to the remote</a></p></form>");
  html += FPSTR(SETUP_JS);
  html += F("</body></html>");
  server.send(200, "text/html", html);
}

void handleSetupSave() {
  DeviceConfig c = loadConfig();
  c.ssid = server.arg("ssid");
  c.wifiPass = server.arg("wpass");
  c.apiUrl = server.arg("api");
  c.email = server.arg("email");
  c.password = server.arg("pass");
  c.tz = server.arg("tz").length() ? server.arg("tz") : c.tz;
  c.geminiKey = server.arg("gkey");
  c.geminiKey.trim();
  if (server.arg("gmodel").length()) c.geminiModel = server.arg("gmodel");
  c.camKey = server.arg("camkey");
  c.camKey.trim();
  saveConfig(c);
  server.send(200, "text/html",
              F("<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'><body style='font:18px "
                "system-ui;background:#F2C230;padding:24px'>Saved. Remi is restarting and joining your Wi-Fi. Reconnect "
                "your phone to your home Wi-Fi, then scan the code on Remi's Connect page.</body>"));
  delay(800);
  ESP.restart();
}

void task(void *) {
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", REMOTE_HTML); });
  server.on("/input", HTTP_POST, [] {
    String k = server.arg("k");
    if (k.length() == 1 && strchr("lrphteud", k[0])) { push(k[0]); server.send(204); }
    else server.send(400, "text/plain", "k must be one of l r p h t e u d");
  });
  server.on("/text", HTTP_POST, [] {
    String kind = server.arg("kind"), q = server.arg("q");
    q.trim();
    if ((kind == "a" || kind == "q") && q.length() && q.length() < sizeof(RemoteEvent::text)) { push(kind[0], q); server.send(204); }
    else server.send(400, "text/plain", "kind must be a or q, and q 1-63 bytes");
  });
  server.on("/photo", HTTP_POST, handlePhotoDone, handlePhotoChunk);
  server.on("/update", HTTP_GET, [] { server.send_P(200, "text/html", UPDATE_HTML); });
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateChunk);
  server.on("/time", HTTP_POST, [] {  // the phone's clock, for when there is no internet to ask
    bool ok = clockSet() && WiFi.status() == WL_CONNECTED ? true : setClock(strtol(server.arg("now").c_str(), nullptr, 10));
    server.send(ok ? 204 : 400);
  });
  server.on("/networks", HTTP_GET, handleNetworks);
  server.on("/setup", HTTP_GET, handleSetupPage);
  server.on("/setup", HTTP_POST, handleSetupSave);
  server.onNotFound([] {  // phones probing for a captive portal land on the remote
    server.sendHeader("Location", "/");
    server.send(302);
  });
  bool started = false;
  for (;;) {
    if (!started && (WiFi.status() == WL_CONNECTED || backendInSetupMode())) { server.begin(); started = true; }
    if (started) server.handleClient();
    if (updateUntil && !updateOpen()) closeUpdate();
    vTaskDelay(pdMS_TO_TICKS(started ? 2 : 200));
  }
}

}  // namespace

void remoteBegin() {
  events = xQueueCreate(16, sizeof(RemoteEvent));
  photoLock = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(task, "remi-remote", 8192, nullptr, 1, nullptr, 0);
}

void remoteSerialNetworks() {
  int n = 0;
  for (int i = 0; i < 3 && n <= 0; ++i) {
    WiFi.disconnect();  // he can't search while he is still trying to join a network
    delay(200);
    n = WiFi.scanNetworks();
  }
  Serial.println("NETWORKS " + networksJson(n));
}

void remoteSerialSetup(const String &json) {
  JsonDocument d;
  if (deserializeJson(d, json) || !d["ssid"].is<const char *>()) { Serial.println("SETUP unreadable"); return; }
  DeviceConfig c = loadConfig();
  c.ssid = d["ssid"].as<const char *>();
  c.wifiPass = d["wpass"] | "";
  c.geminiKey = d["gkey"] | "";
  c.password = d["pass"] | "";
  if (d["email"].is<const char *>()) c.email = d["email"].as<const char *>();
  saveConfig(c);
  Serial.println("SETUP saved");
  delay(300);
  ESP.restart();
}

void remotePush(char kind, const char *text) { if (events) push(kind, text); }

static std::atomic<int> commandResult{-1};
bool remoteCommand(const char *command) {
  commandResult = -1;
  remotePush('c', command);
  for (int i = 0; i < 100 && commandResult < 0; ++i) delay(10);
  return commandResult > 0;
}
void remoteCommandDone(bool worked) { commandResult = worked; }

void remoteAllowUpdate(bool allow) {
  if (data.updatePercent >= 0) return;  // already installing
  if (!allow || WiFi.status() != WL_CONNECTED) { closeUpdate(); return; }
  updateTries = 0;
  lockData();
  snprintf(data.updateCode, sizeof data.updateCode, "%06u", unsigned(esp_random() % 1000000));
  unlockData();
  updateUntil = (millis() + 600000) | 1;
}

bool remoteNext(RemoteEvent &event) { return events && xQueueReceive(events, &event, 0) == pdTRUE; }

bool takePhoto(Photo &photo) {
  if (!photoLock) return false;
  xSemaphoreTake(photoLock, portMAX_DELAY);
  photo = pending;
  pending = {nullptr, 0, false};
  xSemaphoreGive(photoLock);
  return photo.bytes != nullptr;
}
