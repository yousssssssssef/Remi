import {cookingText} from './cooking.mjs';
import {visual,width,layout} from './text-layout.mjs';
import {captionFor} from './captions.mjs';
export {visual,width,layout} from './text-layout.mjs';
function fit(text,max=112){let t=String(text||'');while(t&&width(visual(t))>max)t=[...t].slice(0,-1).join('');return visual(t);}
export function displayFor(s){
 const ar=s.language==='ar';const waiting=['connecting','thinking','stopping'].includes(s.status),speaking=s.status==='answering'||!!s.speech?.active,listening=s.status==='listening';
 let header=ar?'اسأل ريمي':'Ask Remi',footer=ar?'لف للقراءة - رجوع':'Turn: read / Back',text=s.answer|| (ar?'ممكن أطبخ إيه للفطار؟':'What can I cook for breakfast?');
 if(s.view==='cooking'&&s.cooking){
  const c=s.cooking,n=c.recipe.steps.length;
  header=c.step<0?(ar?'المكونات':'Ingredients'):c.step>=n?(ar?'بالهنا!':'Enjoy!'):(ar?`خطوة ${c.step+1} من ${n}`:`Step ${c.step+1}/${n}`);
  footer=ar?'اختيار: التالي - لف: قراءة':'Select: next / Turn: read';text=cookingText(c,s.language);if(c.narration?.language===s.language&&c.narration.step===c.step)text=c.narration.text;
 }
 if(s.error){header=ar?'حاول تاني':'Try again';text=s.error;}
 else if(listening){header=ar?'سامعك':'Listening';text=s.transcriptOn&&s.transcript?s.transcript:(ar?'اتكلم وسيب الزر لما تخلص.':'Speak, then release Talk.');}
 else if(waiting){header=ar?'لحظة واحدة':'One moment';text=s.transcriptOn&&s.transcript?s.transcript:(ar?'بجهز الرد.':'Getting your answer.');}
 else if(speaking){header=s.speech?.paused?(ar?'متوقف مؤقتاً':'Paused'):(ar?'ريمي بيقول':'Remi says');text=s.answer;}
 else if(s.view==='meals'){header=ar?'أفكار أكل':'Meal ideas';footer=ar?'اختيار: افتح الوصفة':'Select: open recipe';}
 else if(s.view==='nutrition'){header=ar?'القيمة الغذائية':'Nutrition';footer=ar?'رجوع للوصفة':'Back to recipe';}
 const caption=(!listening&&!waiting&&!s.error&&(!['meals','nutrition'].includes(s.view)||speaking))?captionFor({...s,answer:text}):null;
 const all=layout(text);const page=Math.max(0,Math.min(Math.floor(s.answerPage||0),Math.max(0,Math.ceil(all.length/5)-1)));
 return {caption,rtl:ar,header:fit(header,84),context:fit(caption?(s.contextSource==='account'?(ar?'مطبخك':'KITCHEN'):(ar?'تجريبي':'DEMO')):(s.contextSource==='account'?(ar?'مطبخك':'YOUR KITCHEN'):(ar?'مطبخ تجريبي':'SAMPLE KITCHEN'))),footer:fit(caption?(caption.live&&s.followSpeech!==false?(ar?'مع الصوت':'Follow voice'):(ar?'لف للقراءة':'Turn to read')):footer),lines:all.slice(page*5,page*5+5),page,pages:Math.max(1,Math.ceil(all.length/5)),meals:(s.meals||[]).slice(0,3).map(m=>fit(ar?(m.nameAr||m.name):m.name)),nutritionLabel:fit(s.nutrition?.label|| (ar?'القيمة الغذائية':'Nutrition')),macroLabels:(ar?['بروتين','كارب','دهون']:['Protein','Carbs','Fat']).map(x=>visual(x))};
}
