#pragma once
#include <stdint.h>
namespace voice {
enum View { Answer, Meals, Nutrition, Cooking };
struct Meal { char name[64]=""; int minutes=0, have=0, required=0; };
struct CaptionWord { char text[160]=""; int x=0,y=0,w=0,size=24; };
struct Caption { bool enabled=false,live=false,reduced=false; int count=0,active=-1,page=0,pages=1; uint32_t serial=0; float level=0; CaptionWord words[12]; };
struct Display {
 Caption caption;bool reducedMotion=false;
 char header[256]="",context[256]="",footer[256]="",lines[5][384]={},meals[3][256]={},nutritionLabel[256]="",macroLabels[3][128]={};
 int count=0,page=0,pages=1;bool ready=false,rtl=false;
};
struct Screen {
 Display display;
 char status[20]="idle",answer[1600]="",transcript[180]="",error[128]="";
 char nutritionLabel[64]="Nutrition",basis[96]="";
 Meal meals[3];
 int view=Answer,mealCount=0,selected=0,answerPage=0;
 float values[4]={0,0,0,0};bool known[4]={false,false,false,false};
 bool sample=true,transcriptOn=true,connected=false;
};
int pages(const Screen &s);
void render(const Screen &s,uint32_t ms);
}
