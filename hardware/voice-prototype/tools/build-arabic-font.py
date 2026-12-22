from pathlib import Path
import json
from PIL import Image,ImageDraw,ImageFont
root=Path(__file__).resolve().parent.parent
codes=list(range(32,127))+list(range(0x600,0x700))+list(range(0xfb50,0xfdfd))+list(range(0xfdfe,0xfe00))+list(range(0xfe70,0xff00))
headers=['#pragma once','#include <stdint.h>','struct VoiceGlyph { uint16_t code; uint32_t offset; uint8_t w,h,adv; int8_t left,top; };']
metrics={}
for size in (16,12,24):
 font=ImageFont.truetype(str(root/'tools/fonts/NotoNaskhArabic.ttf'),size,layout_engine=ImageFont.Layout.BASIC)
 if size==24:font.set_variation_by_axes([600])
 latin=ImageFont.truetype(str(root/'tools/fonts/DMSans-SemiBold.ttf'),size,layout_engine=ImageFont.Layout.BASIC)
 data=[];glyphs=[];size_metrics={}
 for code in codes:
  f=latin if code<128 else font
  ch=chr(code);box=f.getbbox(ch,anchor='ls');x0,y0,x1,y1=box;w=x1-x0;h=y1-y0
  adv=max(0,round(f.getlength(ch)))
  size_metrics[str(code)]=adv
  if size==16:metrics[str(code)]=adv
  glyphs.append((code,len(data),w,h,adv,x0,y0))
  if w*h:
   image=Image.new('L',(w,h));ImageDraw.Draw(image).text((-x0,-y0),ch,font=f,fill=255,anchor='ls')
   values=[(p+8)//17 for p in image.get_flattened_data()]
   values=[min(15,p) for p in values]
   data.extend((values[i]<<4)|(values[i+1] if i+1<len(values) else 0) for i in range(0,len(values),2))
 if size==24:(root/'font-metrics-24.json').write_text(json.dumps(size_metrics,separators=(',',':')))
 headers.append(f'static const uint8_t VOICE_BITS_{size}[]={{'+','.join(map(str,data))+'};')
 headers.append(f'static const VoiceGlyph VOICE_GLYPHS_{size}[]={{'+','.join('{'+','.join(map(str,g))+'}' for g in glyphs)+'};')
(root/'../firmware/Remi_Device/voice_font.h').write_text('\n'.join(headers)+'\n')
(root/'font-metrics.json').write_text(json.dumps(metrics,separators=(',',':')))
print('Generated joined-form glyph atlases and metrics:',len(codes),'glyphs per size')
