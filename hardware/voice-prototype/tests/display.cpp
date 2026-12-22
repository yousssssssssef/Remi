#include "voice_ui.h"
#include "gfx.h"
#include "voice_text.h"
#include <cassert>
#include <cstring>
#include <cstdio>
int main(){
 voice::Screen s;strcpy(s.answer,"A long answer can be paged with the knob. This is the same renderer on the ESP and on the Mac simulator. Keep turning right to continue reading.");
 assert(voice::pages(s)>1);s.answerPage=999;voice::render(s,1000);s.answerPage=0;voice::render(s,1000);
 s.view=voice::Meals;s.mealCount=3;s.selected=99;strcpy(s.meals[0].name,"Eggs on toast");voice::render(s,1000);
 s.view=voice::Nutrition;voice::render(s,1000);s.known[0]=true;s.values[0]=320;s.known[1]=true;s.values[1]=18;voice::render(s,1000);
 assert(gfx::fb);unsigned long sum=0;for(int i=0;i<128*160;i++)sum+=gfx::fb[i];assert(sum>0);
 s.display.ready=true;s.display.rtl=true;strcpy(s.display.header,"ﻲﻤﻳﺭ");strcpy(s.display.lines[0],"ﺾﻴﺑ 12");s.display.count=1;
 assert(voice::unicodeWidth(s.display.lines[0])>20);voice::render(s,1000);
 s.display.caption.enabled=true;s.display.caption.live=true;s.display.caption.count=1;s.display.caption.active=0;s.display.caption.serial=100;
 auto &cw=s.display.caption.words[0];strcpy(cw.text,"Toast");cw.x=8;cw.y=66;cw.w=voice::unicodeWidth(cw.text,24);cw.size=24;voice::render(s,1000);voice::render(s,1100);
 s.display.caption.reduced=true;s.display.reducedMotion=true;voice::render(s,1200);
 uint16_t still[128*160];memcpy(still,gfx::fb,sizeof still);voice::render(s,4500);assert(!memcmp(still,gfx::fb,sizeof still));
 puts("display bounds, paging and missing nutrition: passed");
}
