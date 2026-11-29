#if defined(REMI_VOICE_PROTOTYPE) && REMI_VOICE_PROTOTYPE
#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <ESP_I2S.h>
#include <SPI.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <atomic>
#include <math.h>
#include "voice_device.h"
#include "voice_ui.h"
#include "gfx.h"
#include "config.h"
#include "qrcode.h"
#include "voice_setup_page.h"
#if REMI_BOARD != REMI_ESP32_CAM
#error "Voice prototype uses the verified ESP32-CAM pin map. Build with REMI_BOARD=2."
#endif
namespace {
SPIClass displaySPI(HSPI);
Adafruit_ST7735 display(&displaySPI,15,2,-1);
I2SClass microphone;
WebServer setupServer(80);
WebSocketsClient bridge;
SemaphoreHandle_t screenMutex;
voice::Screen screen;
bool capturing=false,micReady=false;std::atomic<bool> bridgeConnected{false};
String ssid,wpass,host,token,bridgeId;
uint16_t port=8787;
uint32_t captureAt=0,lastRx=0;
float dc=0;
char setupPassword[17];

void error(const char *message){xSemaphoreTake(screenMutex,portMAX_DELAY);snprintf(screen.error,sizeof screen.error,"%s",message);snprintf(screen.status,sizeof screen.status,"error");xSemaphoreGive(screenMutex);}
void ascii(char *dst,size_t size,const char *src){
 size_t n=0;for(size_t i=0;src&&src[i]&&n+1<size;i++){uint8_t c=src[i];if(c>=32&&c<127)dst[n++]=c;else if(c=='\n')dst[n++]=c;else if(c>=192)dst[n++]='?';}dst[n]=0;
}
void snapshot(JsonDocument &d){
 xSemaphoreTake(screenMutex,portMAX_DELAY);
 ascii(screen.status,sizeof screen.status,d["status"]|"idle");ascii(screen.answer,sizeof screen.answer,d["answer"]|"");
 ascii(screen.transcript,sizeof screen.transcript,d["transcript"]|"");ascii(screen.error,sizeof screen.error,d["error"]|"");
 const char *view=d["view"]|"answer";screen.view=!strcmp(view,"meals")?voice::Meals:!strcmp(view,"nutrition")?voice::Nutrition:!strcmp(view,"cooking")?voice::Cooking:voice::Answer;
 screen.selected=d["selected"]|0;screen.answerPage=d["answerPage"]|0;screen.sample=strcmp(d["contextSource"]|"sample","account")!=0;screen.transcriptOn=d["transcriptOn"]|true;
 JsonArray meals=d["meals"].as<JsonArray>();screen.mealCount=min(3,int(meals.size()));
 for(int i=0;i<screen.mealCount;i++){ascii(screen.meals[i].name,sizeof screen.meals[i].name,meals[i]["name"]|"");screen.meals[i].minutes=meals[i]["minutes"]|0;screen.meals[i].have=meals[i]["haveCount"]|0;screen.meals[i].required=meals[i]["requiredCount"]|0;}
 ascii(screen.nutritionLabel,sizeof screen.nutritionLabel,d["nutrition"]["label"]|"Nutrition");
 ascii(screen.basis,sizeof screen.basis,d["nutrition"]["basis"]|"");
 const char *keys[]={"calories","proteinG","carbsG","fatG"};
 for(int i=0;i<4;i++){JsonVariant v=d["nutrition"][keys[i]];screen.known[i]=!v.isNull()&&v.is<float>();screen.values[i]=v|0.f;}
 JsonObject v=d["display"].as<JsonObject>();
 if(!v.isNull()){
  auto copy=[](char *dst,size_t n,const char *src){snprintf(dst,n,"%s",src?src:"");};
  screen.display.reducedMotion=d["reducedMotion"]|false;
  JsonObject cap=v["caption"].as<JsonObject>();auto &caption=screen.display.caption;caption.enabled=!cap.isNull();
  if(caption.enabled){caption.live=cap["live"]|false;caption.reduced=d["reducedMotion"]|false;caption.active=cap["active"]|-1;caption.page=cap["page"]|0;caption.pages=cap["pages"]|1;caption.serial=(d["turn"]|0)*1000+caption.page;caption.level=cap["level"]|0.f;
   JsonArray words=cap["words"].as<JsonArray>();caption.count=min(12,int(words.size()));
   for(int i=0;i<caption.count;i++){auto &w=caption.words[i];copy(w.text,sizeof w.text,words[i]["text"]|"");w.x=words[i]["x"]|0;w.y=words[i]["y"]|0;w.w=words[i]["w"]|0;w.size=words[i]["size"]|24;}
  }
  screen.display.ready=true;screen.display.rtl=v["rtl"]|false;screen.display.page=v["page"]|0;screen.display.pages=v["pages"]|1;
  copy(screen.display.header,sizeof screen.display.header,v["header"]|"");copy(screen.display.context,sizeof screen.display.context,v["context"]|"");copy(screen.display.footer,sizeof screen.display.footer,v["footer"]|"");
  JsonArray lines=v["lines"].as<JsonArray>();screen.display.count=min(5,int(lines.size()));
  for(int i=0;i<5;i++)copy(screen.display.lines[i],sizeof screen.display.lines[i],lines[i]|"");
  for(int i=0;i<3;i++){copy(screen.display.meals[i],sizeof screen.display.meals[i],v["meals"][i]|"");copy(screen.display.macroLabels[i],sizeof screen.display.macroLabels[i],v["macroLabels"][i]|"");}
  copy(screen.display.nutritionLabel,sizeof screen.display.nutritionLabel,v["nutritionLabel"]|"");
 }
 screen.connected=true;xSemaphoreGive(screenMutex);
}
void startCapture(){
 if(!micReady){bridge.sendTXT("{\"type\":\"mic_error\"}");error("Mic init failed. Reboot.");return;}
 // Drain old DMA data before the user starts speaking; no stale idle audio is sent.
 int32_t stale[256];size_t bytes=0;
 for(int i=0;i<12;i++)if(i2s_channel_read(microphone.rxChan(),stale,sizeof stale,&bytes,0)!=ESP_OK)break;
 capturing=true;captureAt=millis();dc=0;
}
bool sendPCM(const int32_t *in,size_t bytes){
 int16_t out[512];const int n=min(512,int(bytes/4));
 for(int i=0;i<n;i++){float value=float(in[i]>>8)/256.f;dc+=.003f*(value-dc);int v=lroundf((value-dc)*4.f);out[i]=constrain(v,-32768,32767);}
 return n==0||bridge.sendBIN((uint8_t*)out,n*2);
}
void finishCapture(){
 if(capturing&&micReady){
  int32_t tail[512];size_t bytes=0;
  for(int i=0;i<2;i++){i2s_channel_read(microphone.rxChan(),tail,sizeof tail,&bytes,0);if(!bytes)break;if(!sendPCM(tail,bytes))break;}
 }
 capturing=false;
 // This acknowledgement follows all tail PCM on this same ordered socket.
 bridge.sendTXT("{\"type\":\"capture_stopped\"}");
}
void bridgeEvent(WStype_t type,uint8_t *payload,size_t length){
 if(type==WStype_CONNECTED){bridgeConnected=true;lastRx=millis();xSemaphoreTake(screenMutex,portMAX_DELAY);screen.connected=true;screen.error[0]=0;xSemaphoreGive(screenMutex);}
 else if(type==WStype_DISCONNECTED){bridgeConnected=false;capturing=false;error("Mac disconnected. Reconnect bridge.");}
 else if(type==WStype_TEXT){
  if(length>20000){capturing=false;error("Bridge message too large");return;}
  JsonDocument d;if(deserializeJson(d,payload,length)){error("Invalid bridge message");return;}
  lastRx=millis();const char *kind=d["type"]|"";
  if(!strcmp(kind,"capture")){if(d["active"]|false)startCapture();else finishCapture();}
  else if(!strcmp(kind,"state"))snapshot(d);
 }
}
void configureBridge(){
 String route="/ws?role=device&token="+token;
 bridge.begin(host.c_str(),port,route.c_str());bridge.onEvent(bridgeEvent);bridge.setReconnectInterval(3000);bridge.enableHeartbeat(15000,3000,2);
}
bool setupClient(){return WiFi.softAPIP()==setupServer.client().localIP();}
void setupPage(){
 if(!setupClient()){setupServer.send(403,"text/plain","Join the Remi setup Wi-Fi to configure");return;}
 setupServer.sendHeader("Cache-Control","no-store");setupServer.send_P(200,"text/html",VOICE_SETUP_PAGE);
}
void networkList(){
 if(!setupClient()){setupServer.send(403);return;}
 int n=WiFi.scanComplete();
 if(setupServer.arg("refresh")=="1"&&n!=WIFI_SCAN_RUNNING){WiFi.scanDelete();n=WIFI_SCAN_FAILED;}
 if(n==WIFI_SCAN_FAILED){WiFi.scanNetworks(true);n=WIFI_SCAN_RUNNING;}
 JsonDocument d;d["savedSsid"]=ssid;d["scanning"]=n==WIFI_SCAN_RUNNING;
 JsonArray rows=d["networks"].to<JsonArray>();
 if(n>=0)for(int i=0;i<n&&rows.size()<32;i++){
  String name=WiFi.SSID(i);if(name.isEmpty())continue;bool duplicate=false;for(JsonObject row:rows)if(row["ssid"].as<String>()==name)duplicate=true;if(duplicate)continue;
  JsonObject row=rows.add<JsonObject>();row["ssid"]=name;row["open"]=WiFi.encryptionType(i)==WIFI_AUTH_OPEN;
 }
 String json;serializeJson(d,json);setupServer.sendHeader("Cache-Control","no-store");setupServer.send(200,"application/json",json);
}
void saveSetup(){
 if(!setupClient()){setupServer.send(403);return;}
 String newSsid=setupServer.arg("ssid"),newId=setupServer.arg("bridgeid"),newHost=setupServer.arg("host"),newToken=setupServer.arg("token");long newPort=setupServer.arg("port").toInt();
 if(newSsid=="__manual__")newSsid=setupServer.arg("manualssid");
 bool valid=(newId.isEmpty()||newId.length()==16)&&setupServer.arg("password").length()<=64&&newSsid.length()>0&&newSsid.length()<=32&&newHost.length()>0&&newHost.length()<=120&&newToken.length()>=16&&newToken.length()<=96&&newPort>0&&newPort<=65535;
 for(unsigned char c:newId)if(!isxdigit(c)||isupper(c))valid=false;
 for(unsigned char c:newHost)if(!isalnum(c)&&c!='.'&&c!='-')valid=false;
 for(unsigned char c:newToken)if(!isalnum(c)&&c!='-'&&c!='_')valid=false;
 if(!valid){setupServer.send(400,"text/plain","Check Wi-Fi, Mac IP, port and pairing token");return;}
 Preferences p;p.begin("remivoice",false);p.putString("ssid",newSsid);String password=setupServer.arg("password");if(password.isEmpty()&&newSsid==ssid)password=wpass;p.putString("password",password);p.putString("host",newHost);p.putString("token",newToken);p.putString("bridgeid",newId);p.putUShort("port",newPort);p.end();
 setupServer.send(200,"text/plain","Saved. Reconnect your phone to home Wi-Fi and open the Mac pairing link.");delay(300);ESP.restart();
}
bool discoverBridge(){
 if(bridgeId.isEmpty())return false;
 int n=MDNS.queryService("remivoice","tcp");
 for(int i=0;i<n;i++)if(MDNS.txt(i,"id")==bridgeId&&MDNS.address(i)!=IPAddress(0,0,0,0)){
  String address=MDNS.address(i).toString();uint16_t foundPort=MDNS.port(i);if(!foundPort)continue;
  if(address!=host||foundPort!=port){host=address;port=foundPort;Preferences p;p.begin("remivoice",false);p.putString("host",host);p.putUShort("port",port);p.end();}
  return true;
 }
 return false;
}
void networkTask(void*){
 setupServer.on("/",setupPage);setupServer.on("/networks",HTTP_GET,networkList);setupServer.on("/save",HTTP_POST,saveSetup);setupServer.begin();
 bool initialized=false,mdnsStarted=false;int failures=0;uint32_t nextDiscovery=0;
 for(;;){
  setupServer.handleClient();
  if(WiFi.status()==WL_CONNECTED){
   if(!mdnsStarted){char name[32];snprintf(name,sizeof name,"remi-voice-%04lx",(unsigned long)(ESP.getEfuseMac()&0xffff));mdnsStarted=MDNS.begin(name);}
   if(!bridgeConnected&&!capturing&&mdnsStarted&&!bridgeId.isEmpty()&&int32_t(millis()-nextDiscovery)>=0){
    nextDiscovery=millis()+15000;String previous=host;uint16_t previousPort=port;bool found=discoverBridge();
    if(found&&(!initialized||host!=previous||port!=previousPort)){if(initialized)bridge.disconnect();configureBridge();initialized=true;}
   }
   if(!initialized&&!host.isEmpty()){configureBridge();initialized=true;}
   if(initialized)bridge.loop();
  }else{
   if(initialized){bridge.disconnect();initialized=false;}bridgeConnected=false;
   if(mdnsStarted){MDNS.end();mdnsStarted=false;}nextDiscovery=0;
   if(capturing){capturing=false;error("Wi-Fi disconnected. Retry.");}
  }
  if(capturing&&bridgeConnected){
   if(millis()-captureAt>31000){capturing=false;bridge.sendTXT("{\"type\":\"mic_error\"}");continue;}
   int32_t in[512];size_t bytes=0;
   esp_err_t e=i2s_channel_read(microphone.rxChan(),in,sizeof in,&bytes,50);
   if(e!=ESP_OK||!bytes){if(++failures>=3){capturing=false;bridge.sendTXT("{\"type\":\"mic_error\"}");error("Microphone read failed");}continue;}
   failures=0;
   if(!sendPCM(in,bytes)){capturing=false;error("Audio stream interrupted");}
  }else if(micReady){int32_t discard[256];size_t bytes;i2s_channel_read(microphone.rxChan(),discard,sizeof discard,&bytes,0);}
  vTaskDelay(pdMS_TO_TICKS(2));
 }
}
void drawSetupQr(){
 static QRCode qr;static uint8_t bits[256];static bool prepared=false,ok=false;
 if(!prepared){char payload[100];snprintf(payload,sizeof payload,"WIFI:T:WPA;S:Remi-Voice-Setup;P:%s;;",setupPassword);ok=qrcode_initText(&qr,bits,4,ECC_LOW,payload)==0;prepared=true;}
 gfx::setOrigin(0,0);gfx::fill(gfx::BG);gfx::textCentered(FONT_HEAD,64,15,WiFi.status()==WL_CONNECTED?"Finding your Mac":"Scan to connect",gfx::INK);
 if(ok){const int scale=3,size=(qr.size+8)*scale,x=(128-size)/2,y=22;gfx::fillRect(x,y,size,size,gfx::WHITE);
  for(int row=0;row<qr.size;row++)for(int col=0;col<qr.size;col++)if(qrcode_getModule(&qr,col,row))gfx::fillRect(x+(col+4)*scale,y+(row+4)*scale,scale,scale,0);
  gfx::textCentered(FONT_SMALL,64,157,"Join Wi-Fi, scan Mac QR",gfx::INK);
 }else{gfx::textCentered(FONT_SMALL,64,62,"Remi-Voice-Setup",gfx::INK);gfx::textCentered(FONT_SMALL,64,82,setupPassword,gfx::INK);gfx::textCentered(FONT_SMALL,64,112,"192.168.4.1",gfx::INK);}
}

}
void voiceDeviceBegin(){
 // GPIO1/3 belong to the mic. Never start UART, speaker or camera in this build.
 screenMutex=xSemaphoreCreateMutex();
 if(!screenMutex)while(true)delay(1000);
 displaySPI.begin(14,-1,13,-1);display.initR(INITR_BLACKTAB);display.setSPISpeed(16000000);display.setRotation(0);
 microphone.setPins(12,1,-1,3);
 micReady=microphone.begin(I2S_MODE_STD,16000,I2S_DATA_BIT_WIDTH_32BIT,I2S_SLOT_MODE_MONO,I2S_STD_SLOT_LEFT);
 if(!micReady)error("Microphone init failed");
 Preferences p;p.begin("remivoice",true);ssid=p.getString("ssid","");wpass=p.getString("password","");host=p.getString("host","");token=p.getString("token","");bridgeId=p.getString("bridgeid","");port=p.getUShort("port",8787);p.end();
 WiFi.mode(WIFI_AP_STA);WiFi.setSleep(false);WiFi.setAutoReconnect(true);
 // Per-device AP password is on screen; avoid an open provisioning network.
 snprintf(setupPassword,sizeof setupPassword,"remi%08lx",(unsigned long)(ESP.getEfuseMac()&0xffffffff));
 WiFi.softAP("Remi-Voice-Setup",setupPassword);
 if(ssid.length())WiFi.begin(ssid.c_str(),wpass.c_str());
 xSemaphoreTake(screenMutex,portMAX_DELAY);snprintf(screen.answer,sizeof screen.answer,"Join Wi-Fi Remi-Voice-Setup. Password: %s. Open 192.168.4.1 to connect this device to your Mac.",setupPassword);xSemaphoreGive(screenMutex);
 if(xTaskCreatePinnedToCore(networkTask,"remi-voice",16384,nullptr,2,nullptr,0)!=pdPASS)error("Network task failed");
}
void voiceDeviceLoop(){
 static voice::Screen frame;
 xSemaphoreTake(screenMutex,portMAX_DELAY);frame=screen;xSemaphoreGive(screenMutex);
 // Setup instructions auto-page because the phone remote is not connected yet.
 if(!bridgeConnected&&frame.answer[0])frame.answerPage=(millis()/4500)%voice::pages(frame);
 if(!bridgeConnected&&micReady)drawSetupQr();else voice::render(frame,millis());
 display.startWrite();display.setAddrWindow(0,0,128,160);display.writePixels(gfx::fb,128*160);display.endWrite();delay(66);
}
#endif
