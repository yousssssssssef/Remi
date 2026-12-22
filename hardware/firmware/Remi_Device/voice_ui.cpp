#include "voice_ui.h"
#include "gfx.h"
#include "voice_text.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
template<class T> static T lesser(T a,T b){return a<b?a:b;}
template<class T> static T greater(T a,T b){return a>b?a:b;}
using namespace gfx;
namespace voice {
namespace {
constexpr int LINE=15,LINES=5,MAX_LINES=320;
int lines(const char *s,int *a,int *b){return lesser(MAX_LINES,gfx::wrap(FONT_BODY,s,112,a,b,MAX_LINES));}
void wrapped(const char *s,int top,int maxLines,int page=0){
 int a[MAX_LINES],b[MAX_LINES];int n=lines(s,a,b),first=page*maxLines;
 for(int i=0;i<maxLines&&first+i<n;i++)textN(FONT_BODY,8,top+i*LINE,s+a[first+i],b[first+i],INK);
}
void wheel(int x,int y,int value,int total,uint16_t color){
 ring(x,y,12,3,PALE_LEMON);
 const float fraction=total?lesser(1.f,float(value)/total):0;
 for(int a=0;a<int(fraction*60);a++){float t=a*6*3.14159265f/180-1.5707963f;fillCircle(x+12*cosf(t),y+12*sinf(t),1.7f,color);}
}
}
int pages(const Screen &s){int a[MAX_LINES],b[MAX_LINES];int n=lines(s.answer,a,b);return greater(1,(n+LINES-1)/LINES);}
void drawCaption(const Caption &c,uint32_t ms){
 static uint32_t serial=0,wordAt=0,phraseAt=0;static int active=-99;
 if(serial!=c.serial){serial=c.serial;phraseAt=ms;active=-99;}
 if(active!=c.active){active=c.active;wordAt=ms;}
 float entered=c.reduced?1.f:easeOut(clamp01(float(ms-phraseAt)/160.f));
 float pulse=c.reduced?1.f:easeOut(clamp01(float(ms-wordAt)/140.f));
 for(int i=0;i<lesser(12,greater(0,c.count));i++){
  const auto &w=c.words[i];int size=w.size==16?16:24;
  if(i==c.active){fillRoundRect(w.x-3,w.y-24,w.w+6,31,5,COBALT,uint8_t(220+35*pulse));unicodeText(w.x,w.y,w.text,WHITE,false,size);}
  else unicodeText(w.x,w.y,w.text,INK,false,size,uint8_t(185+70*entered));
 }
}
void localized(const Screen &s,uint32_t ms){
 const auto &d=s.display;setOrigin(0,0);fill(BG);
 const float energy=d.caption.live?d.caption.level:0;
 const int bob=d.reducedMotion?0:int(energy*2);
 drawMask(!d.reducedMotion&&ms%4000<130?AVATAR_BLINK:AVATAR_OPEN,7,6-bob,COBALT);
 if(d.caption.live&&!d.reducedMotion)for(int i=0;i<3;i++){float v=clamp01(energy*(.65f+i*.15f));fillCircle(11+i*8,36,1.5f+v*1.7f,COBALT,uint8_t(100+155*v));}
 unicodeText(d.rtl?121:38,22,d.header,INK,d.rtl,12);
 unicodeText(d.rtl?120:(d.caption.enabled?38:8),d.caption.enabled?38:41,d.context,COBALT,d.rtl,12);
 const bool speaking=!strcmp(s.status,"answering")||d.caption.live,busy=!strcmp(s.status,"thinking")||!strcmp(s.status,"listening")||!strcmp(s.status,"connecting")||!strcmp(s.status,"stopping");
 if(s.view==Meals&&s.mealCount&&!speaking&&!busy&&!s.error[0]){
  int n=lesser(3,greater(0,s.mealCount));for(int i=0;i<n;i++){int y=49+i*30;bool on=i==s.selected;
   fillRoundRect(5,y,118,28,6,on?COBALT:WHITE);
   unicodeText(d.rtl?118:10,y+14,d.meals[i],on?WHITE:INK,d.rtl,12);
   char detail[32];snprintf(detail,sizeof detail,"%d min / %d of %d",s.meals[i].minutes,s.meals[i].have,s.meals[i].required);text(FONT_SMALL,10,y+25,detail,on?WHITE:COBALT);
  }
 }else if(s.view==Nutrition&&!speaking&&!busy&&!s.error[0]){
  unicodeText(d.rtl?120:8,59,d.nutritionLabel,INK,d.rtl,12);
  if(s.known[0]){char v[20];snprintf(v,sizeof v,"%.0f",s.values[0]);text(FONT_FIGURE,8,91,v,COBALT);text(FONT_SMALL,76,88,"kcal",INK);}
  else text(FONT_SMALL,8,84,"--",INK);
  int total=int(s.values[1]*4+s.values[2]*4+s.values[3]*9);bool complete=s.known[1]&&s.known[2]&&s.known[3];
  const uint16_t colors[]={COBALT,PINK_TEXT,INK};
  for(int i=0;i<3;i++){int x=23+i*41;wheel(x,112,complete?int(s.values[i+1]*(i==2?9:4)):0,complete?total:0,colors[i]);
   char v[20];if(s.known[i+1])snprintf(v,sizeof v,"%.0fg",s.values[i+1]);else snprintf(v,sizeof v,"--");textCentered(FONT_SMALL,x,115,v,INK);
   unicodeText(x-unicodeWidth(d.macroLabels[i],12)/2,137,d.macroLabels[i],INK,false,12);
  }
 }else if(d.caption.enabled){
  drawCaption(d.caption,ms);
 }else{
  for(int i=0;i<lesser(5,greater(0,d.count));i++)unicodeText(d.rtl?120:8,59+i*18,d.lines[i],INK,d.rtl);
  if(d.pages>1){char v[20];snprintf(v,sizeof v,"%d/%d",d.page+1,d.pages);textRight(FONT_SMALL,120,141,v,COBALT);}
 }
 fillRect(0,144,128,16,COBALT);unicodeText(d.rtl?123:5,155,d.footer,WHITE,d.rtl,12);
}
void render(const Screen &s,uint32_t ms){
 if(s.display.ready){localized(s,ms);return;}
 setOrigin(0,0);fill(BG);
 const bool speaking=!strcmp(s.status,"answering");
 const bool listening=!strcmp(s.status,"listening");
 const bool waiting=!strcmp(s.status,"connecting")||!strcmp(s.status,"thinking")||!strcmp(s.status,"stopping");
 const int bob=speaking?int(sinf(ms*.014f)*1.5f):0;
 drawMask(ms%4000<130?AVATAR_BLINK:AVATAR_OPEN,7,6+bob,COBALT);
 const char *title=listening?"Listening":waiting?"One moment":speaking?"Remi says":"Ask Remi";
 if(s.view==Meals&&!listening&&!waiting&&!speaking)title="Meal ideas";
 if(s.view==Nutrition&&!listening&&!waiting&&!speaking)title="Nutrition";
 textFit(FONT_HEAD,38,20,86,title,INK);
 text(FONT_SMALL,8,40,s.sample?"SAMPLE KITCHEN":"YOUR KITCHEN",COBALT);
 if(s.error[0]){
  wrapped(s.error,64,5);text(FONT_SMALL,8,150,"Retry on your phone",INK);return;
 }
 if(listening||waiting){
  for(int i=0;i<13;i++){int h=listening?4+int(14*fabsf(sinf(ms*.008f+i*.65f))):4;fillRoundRect(13+i*8,72-h/2,4,h,2,COBALT);}
  if(s.transcriptOn&&s.transcript[0])wrapped(s.transcript,104,3);
  else wrapped(listening?"Speak now. Release Talk when finished.":"Connecting speech to your kitchen.",104,3);
 }else if(s.view==Meals&&s.mealCount&&!speaking){
  const int count=lesser(3,greater(0,s.mealCount)),selected=lesser(count-1,greater(0,s.selected));
  for(int i=0;i<count;i++){
   const int y=49+i*30;bool on=i==selected;
   fillRoundRect(5,y,118,28,6,on?COBALT:WHITE);
   textFit(FONT_LABEL,10,y+12,108,s.meals[i].name,on?WHITE:INK);
   char details[48];snprintf(details,sizeof details,"%d min / %d of %d",s.meals[i].minutes,s.meals[i].have,s.meals[i].required);
   text(FONT_SMALL,10,y+24,details,on?WHITE:COBALT);
  }
 }else if(s.view==Nutrition&&!speaking){
  textFit(FONT_LABEL,8,59,112,s.nutritionLabel,INK);
  if(s.known[0]){char kcal[24];snprintf(kcal,sizeof kcal,"%.0f",s.values[0]);text(FONT_FIGURE,8,91,kcal,COBALT);text(FONT_SMALL,76,88,"kcal",INK);}
  else text(FONT_BODY,8,84,"No measured data",INK);
  const int total=int(s.values[1]*4+s.values[2]*4+s.values[3]*9);
  const char *labels[]={"Protein","Carbs","Fat"};const uint16_t colors[]={COBALT,PINK_TEXT,INK};
  for(int i=0;i<3;i++){
   int x=23+i*41;const bool complete=s.known[1]&&s.known[2]&&s.known[3];
   wheel(x,112,complete?int(s.values[i+1]*(i==2?9:4)):0,complete?total:0,colors[i]);
   char value[20];if(s.known[i+1])snprintf(value,sizeof value,"%.0fg",s.values[i+1]);else snprintf(value,sizeof value,"--");
   textCentered(FONT_SMALL,x,115,value,INK);textCentered(FONT_SMALL,x,136,labels[i],INK);
  }
 }else if(s.answer[0]){
  const int page=lesser(pages(s)-1,greater(0,s.answerPage));wrapped(s.answer,60,LINES,page);
  if(pages(s)>1){char p[30];snprintf(p,sizeof p,"Page %d / %d",page+1,pages(s));text(FONT_SMALL,8,138,p,COBALT);}
 }else{
  wrapped("What can I cook for breakfast?",64,3);
  text(FONT_SMALL,8,122,s.connected?"Hold Talk on phone":"Connect Mac bridge",INK);
 }
 const char *footer=s.view==Meals?"Turn / press for facts":s.view==Nutrition?"Press: meals / back":"Turn: read / hold: back";
 fillRect(0,144,128,16,COBALT);textFit(FONT_SMALL,5,155,118,footer,WHITE);
}
}
