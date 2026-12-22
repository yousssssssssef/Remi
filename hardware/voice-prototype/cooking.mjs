export function beginCooking(recipe){
 if(!recipe||!Array.isArray(recipe.steps)||!recipe.steps.length)throw Error('This recipe has no saved cooking steps.');
 return {recipe,step:-1};
}
export function moveCooking(c,action){
 if(!c)throw Error('Select a meal first');
 const step=action==='next'?Math.min(c.recipe.steps.length,c.step+1):action==='previous'?Math.max(-1,c.step-1):action==='ingredients'?-1:action==='repeat'?c.step:null;
 if(step===null)throw Error('Unknown cooking action');return {...c,step,narration:step===c.step?c.narration:null};
}
export function cookingText(c,language='en'){
 if(!c)return '';
 const ar=language==='ar',r=c.recipe;
 if(c.step<0){const items=(r.ingredients||[]).map(i=>`${i.quantity??''} ${ar?(i.unitAr||i.unit||''):(i.unit||'')} ${ar?(i.nameAr||i.foodName||i.name):(i.foodName||i.name)}`.trim()).join(ar?'، ':', ');
  return (ar?'المكونات: ':'Ingredients: ')+(items||(ar?'قائمة المكونات مش متاحة.':'Ingredient list unavailable.'));
 }
 if(c.step>=r.steps.length)return ar?'خلصنا! الأكلة جاهزة. راجع التسوية قبل التقديم.':'Finished! Check that the food is cooked through before serving.';
 const s=r.steps[c.step];return ar?(s.instructionAr||s.instruction):s.instruction;
}
