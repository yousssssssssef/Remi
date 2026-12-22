import reshaper from 'arabic-persian-reshaper';
import bidiFactory from 'bidi-js';
import {readFileSync} from 'node:fs';
const metrics=JSON.parse(readFileSync(new URL('./font-metrics.json',import.meta.url)));
const bidi=bidiFactory();
export function visual(text){
 const t=String(text||'').replace(/[\u2018\u2019]/g,"'").replace(/[\u201c\u201d]/g,'"').replace(/[\u2013\u2014]/g,'-').replace(/[\u0000-\u0008\u000b-\u001f\u202a-\u202e\u2066-\u2069]/g,'');
 if(!/[\u0600-\u06ff]/.test(t))return t;
 const shaped=reshaper.ArabicShaper.convertArabic(t);
 return bidi.getReorderedString(shaped,bidi.getEmbeddingLevels(shaped));
}
export function width(text){return [...text].reduce((n,c)=>n+(metrics[c.codePointAt(0)]??metrics[63]),0);}
export function layout(text,maxWidth=112){
 const result=[];let line='';
 for(const part of String(text||'').slice(0,4000).split(/(\n|\s+)/)){
  if(!part)continue;if(part==='\n'){result.push(visual(line));line='';continue;}if(/^\s+$/.test(part))continue;
  const candidate=line?line+' '+part:part;
  if(width(visual(candidate))<=maxWidth){line=candidate;continue;}
  if(line){result.push(visual(line));line='';}
  for(const c of part){if(width(visual(line+c))>maxWidth&&line){result.push(visual(line));line='';}line+=c;}
 }
 if(line)result.push(visual(line));return result;
}
