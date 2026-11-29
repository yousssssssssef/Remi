#include "voice_text.h"
#include "voice_font.h"
#include "gfx.h"
namespace voice {
namespace {
uint32_t next(const char *&s){
 unsigned char c=*s++;if(c<128)return c;int n=c>=240?3:c>=224?2:c>=192?1:0;uint32_t v=c&((1<<(6-n))-1);
 for(int i=0;i<n;i++){if(!*s||((unsigned char)*s&192)!=128)return '?';v=(v<<6)|((unsigned char)*s++&63);}return v;
}
const VoiceGlyph *find(uint32_t code,int size){
 const VoiceGlyph *g=size==24?VOICE_GLYPHS_24:size==12?VOICE_GLYPHS_12:VOICE_GLYPHS_16;
 const int count=size==24?sizeof VOICE_GLYPHS_24/sizeof *g:size==12?sizeof VOICE_GLYPHS_12/sizeof *g:sizeof VOICE_GLYPHS_16/sizeof *g;
 int lo=0,hi=count-1;while(lo<=hi){int m=(lo+hi)/2;if(g[m].code==code)return g+m;if(g[m].code<code)lo=m+1;else hi=m-1;}
 return code=='?'?nullptr:find('?',size);
}
}
int unicodeWidth(const char *s,int size){int w=0;while(*s){const VoiceGlyph *g=find(next(s),size);if(g)w+=g->adv;}return w;}
void unicodeText(int x,int baseline,const char *s,uint16_t color,bool rtl,int size,uint8_t alpha){
 if(rtl)x-=unicodeWidth(s,size);
 const uint8_t *bits=size==24?VOICE_BITS_24:size==12?VOICE_BITS_12:VOICE_BITS_16;
 while(*s){const VoiceGlyph *g=find(next(s),size);if(!g)continue;
  if(g->w&&g->h){Mask mask{bits+g->offset,g->w,g->h};gfx::drawMask(mask,x+g->left,baseline+g->top,color,alpha);}
  x+=g->adv;
 }
}
}
