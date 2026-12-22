#pragma once
#include <stdint.h>
namespace voice { int unicodeWidth(const char *text,int size=16); void unicodeText(int x,int baseline,const char *text,uint16_t color,bool rtl=false,int size=16,uint8_t alpha=255); }
