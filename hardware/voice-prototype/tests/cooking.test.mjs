import test from 'node:test';import assert from 'node:assert/strict';
import {buildSetup,sampleKitchen} from '../core.mjs';
import {beginCooking,moveCooking,cookingText} from '../cooking.mjs';
import {layout,visual,width} from '../layout.mjs';
test('only explicit English or Arabic output instructions, no old ASCII restriction',()=>{
 for(const lang of ['en','ar']){const s=buildSetup('test',sampleKitchen,lang);const t=s.setup.systemInstruction.parts[0].text;assert.match(t,/Never.*Spanish/);assert.match(t,/language the user speaks/);assert.match(t,lang==='ar'?/unclear, use Egyptian Arabic/:/unclear, use English/);assert.ok(!t.includes('ASCII-only'));}
 assert.throws(()=>buildSetup('test',sampleKitchen,'es'),/language/);
});
test('recipe opens ingredients then one step, never skips or invents',()=>{
 let c=beginCooking(sampleKitchen.recipes[0]);assert.equal(c.step,-1);assert.match(cookingText(c,'en'),/egg/i);
 c=moveCooking(c,'next');assert.equal(c.step,0);assert.match(cookingText(c,'en'),/crack/i);
 assert.equal(moveCooking(c,'repeat').step,0);assert.equal(moveCooking(c,'previous').step,-1);
 for(let i=0;i<30;i++)c=moveCooking(c,'next');assert.equal(c.step,c.recipe.steps.length);assert.match(cookingText(c,'ar'),/خلص/);
 assert.throws(()=>beginCooking({id:'no-steps',name:'Unknown'}),/steps/);
});
test('Arabic joins and is reordered with intact numbers, wrapping stays within TFT',()=>{
 const v=visual('بيض 12 جرام');assert.ok(/[\uFE70-\uFEFF]/.test(v));assert.ok(v.includes('12'));assert.notEqual(v,'بيض 12 جرام');
 const lines=layout('محتاجين بيضتين وشريحتين توست عشان نعمل الفطار. كرر الخطوة لو محتاج مساعدة.');assert.ok(lines.length>1);assert.ok(lines.every(l=>width(l)<=112));
});
