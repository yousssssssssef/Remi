#include "voice_ui.h"
#include "gfx.h"
#include <string.h>
static voice::Screen s;
static char buffer[4096];
#define EXPORT(n) extern "C" __attribute__((export_name(n)))
EXPORT("buffer") char *buf(){return buffer;}
EXPORT("text") void setText(int field){buffer[sizeof buffer-1]=0;char *out=nullptr;int n=0;
 if(field==0){out=s.status;n=sizeof s.status;}if(field==1){out=s.answer;n=sizeof s.answer;}
 if(field==2){out=s.transcript;n=sizeof s.transcript;}if(field==3){out=s.error;n=sizeof s.error;}
 if(field==4){out=s.nutritionLabel;n=sizeof s.nutritionLabel;}if(field==5){out=s.basis;n=sizeof s.basis;}
 if(out){strncpy(out,buffer,n-1);out[n-1]=0;}
}
EXPORT("meta") void meta(int view,int count,int selected,int page,int sample,int transcript){s.view=view;s.mealCount=count;s.selected=selected;s.answerPage=page;s.sample=sample;s.transcriptOn=transcript;s.connected=true;}
EXPORT("meal") void meal(int index,int minutes,int have,int required){if(index<0||index>2)return;auto &m=s.meals[index];strncpy(m.name,buffer,sizeof m.name-1);m.name[sizeof m.name-1]=0;m.minutes=minutes;m.have=have;m.required=required;}
EXPORT("nutrition") void nutrition(int i,float value,int known){if(i<0||i>3)return;s.values[i]=value;s.known[i]=known;}
EXPORT("frame") uint16_t *frame(int ms){voice::render(s,ms);return gfx::fb;}

EXPORT("display_meta") void displayMeta(int rtl,int count,int page,int pages,int reduced){s.display.reducedMotion=reduced;s.display.ready=true;s.display.rtl=rtl;s.display.count=count;s.display.page=page;s.display.pages=pages;}
EXPORT("display_text") void displayText(int field){char *dst=nullptr;int n=0;
 if(field==0){dst=s.display.header;n=sizeof s.display.header;}if(field==1){dst=s.display.context;n=sizeof s.display.context;}if(field==2){dst=s.display.footer;n=sizeof s.display.footer;}
 if(field>=3&&field<8){dst=s.display.lines[field-3];n=sizeof s.display.lines[0];}if(field>=8&&field<11){dst=s.display.meals[field-8];n=sizeof s.display.meals[0];}
 if(field==11){dst=s.display.nutritionLabel;n=sizeof s.display.nutritionLabel;}if(field>=12&&field<15){dst=s.display.macroLabels[field-12];n=sizeof s.display.macroLabels[0];}
 if(dst){strncpy(dst,buffer,n-1);dst[n-1]=0;}
}

EXPORT("caption_meta") void captionMeta(int enabled,int count,int active,int page,int pages,int serial,float level,int reduced,int live){auto &c=s.display.caption;c.enabled=enabled;c.count=count;c.active=active;c.page=page;c.pages=pages;c.serial=serial;c.level=level;c.reduced=reduced;c.live=live;}
EXPORT("caption_word") void captionWord(int i,int x,int y,int width,int size){if(i<0||i>11)return;auto &w=s.display.caption.words[i];strncpy(w.text,buffer,sizeof w.text-1);w.text[sizeof w.text-1]=0;w.x=x;w.y=y;w.w=width;w.size=size;}
