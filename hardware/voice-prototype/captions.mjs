import {readFileSync} from 'node:fs';
import {visual,width as smallWidth} from './text-layout.mjs';
const metrics=JSON.parse(readFileSync(new URL('./font-metrics-24.json',import.meta.url)));
const bigWidth=s=>[...s].reduce((n,c)=>n+(metrics[c.codePointAt(0)]??metrics[63]),0);
export function captionFor(s){
 const text=String(s.answer||'').slice(0,4000),tokens=[...text.matchAll(/\S+/gu)],speech=s.speech||{},ar=s.language==='ar';
 if(!tokens.length)return null;
 const segments=speech.segments||[];let at=0;
 const spans=segments.map(x=>{const span={...x,from:at,to:at+x.text.length};at=span.to;return span;});
 function time(index){
  if(at===text.length&&spans.length){const seg=spans.find(x=>index<=x.to)||spans.at(-1);return seg.start+(seg.end-seg.start)*Math.max(0,Math.min(1,(index-seg.from)/Math.max(1,seg.to-seg.from)));}
  return index/Math.max(1,text.length)*(speech.durationMs||text.length*60);
 }
 const pages=[];let page=[],line=0,x=ar?120:8;
 for(const [index,m]of tokens.entries()){
  let t=visual(m[0]),size=24,w=bigWidth(t);
  if(w>112){size=16;w=smallWidth(t);while(w>112&&t.length>1){t=t.slice(0,-1);w=smallWidth(t);}}
  if((ar?x-w<8:x+w>120)&&page.length){line++;x=ar?120:8;}
  if(line>=3||page.length>=12){pages.push(page);page=[];line=0;x=ar?120:8;}
  const left=ar?x-w:x;page.push({index,text:t,x:left,y:66+line*29,w,size,start:time(m.index),end:time(m.index+m[0].length)});x+=ar?-(w+5):w+5;
 }
 if(page.length)pages.push(page);
 const cursor=Math.max(0,speech.positionMs||0);
 let pageIndex=Math.max(0,Math.min(pages.length-1,Math.floor(s.answerPage||0))),active=-1;
 if(speech.active&&s.followSpeech!==false){
  const word=tokens.findIndex(m=>time(m.index+m[0].length)>cursor);const estimated=word<0?tokens.length-1:word;const current=Math.min(tokens.length-1,speech.wordCursor===undefined?estimated:Math.max(0,speech.wordCursor));
  pageIndex=Math.max(0,pages.findIndex(p=>p.some(w=>w.index===current)));active=pages[pageIndex].findIndex(w=>w.index===current);
 }
 return {key:`${s.turn||0}:${pageIndex}`,words:pages[pageIndex],active,page:pageIndex,pages:pages.length,live:!!speech.active,level:speech.level||0,reducedMotion:!!s.reducedMotion};
}
