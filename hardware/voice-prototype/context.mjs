import {sampleKitchen} from './core.mjs';
export async function loadKitchen(env=process.env,request=fetch){
 if(!env.REMI_GRAPHQL_URL)return structuredClone(sampleKitchen);
 const url=new URL(env.REMI_GRAPHQL_URL);
 if(!['http:','https:'].includes(url.protocol)||url.username||url.password)throw Error('Invalid GraphQL URL');
 if(!env.REMI_ACCESS_TOKEN||!env.REMI_HOUSEHOLD_ID)throw Error('Set REMI_ACCESS_TOKEN and REMI_HOUSEHOLD_ID');
 async function gql(query,variables={}){
  const r=await request(url,{method:'POST',headers:{'content-type':'application/json',authorization:`Bearer ${env.REMI_ACCESS_TOKEN}`,'x-household-id':env.REMI_HOUSEHOLD_ID},body:JSON.stringify({query,variables}),signal:AbortSignal.timeout(8000)});
  if(!r.ok)throw Error(`Kitchen API returned ${r.status}`);
  const j=await r.json();if(j.errors?.length||!j.data)throw Error('Kitchen query failed; verify account and schema');return j.data;
 }
 const inventory=[];let after=null,more=true;
 for(let page=0;page<10&&more;page++){
  const d=await gql('query VoiceKitchen($after:String){inventory(first:50,after:$after){nodes{foodId foodName quantity unit estimatedExpiryAt} hasNextPage endCursor}}',{after});
  inventory.push(...d.inventory.nodes);more=d.inventory.hasNextPage;after=d.inventory.endCursor;
 }
 if(more)throw Error('Kitchen exceeds prototype inventory limit (500 items)');
 const d=await gql('query VoiceRecipes{recipeSuggestions(first:6){nodes{haveCount requiredCount safetyWarnings missing{foodName requiredAmount unit} recipe{id name description cookTimeMin prepTimeMin servings}}}}');
 // Daily data is actual logged intake; no macro targets or missing fats/carbs are fabricated.
 const date=new Intl.DateTimeFormat('en-CA',{timeZone:env.REMI_TIMEZONE||'Africa/Cairo',year:'numeric',month:'2-digit',day:'2-digit'}).format(new Date());
 const day=await gql('query VoiceNutrition($d:String!){dailyNutrition(from:$d,to:$d){calories proteinG carbsG fatG mealCount}}',{d:date});
 const n=day.dailyNutrition?.[0];
 const recipes=await Promise.all(d.recipeSuggestions.nodes.map(async x=>{
  const detail=await gql('query VoiceRecipeDetails($id:ID!){recipe(id:$id){id name description servings ingredients{foodId foodName quantity unit optional} steps{stepNumber instruction durationMin}}}',{id:x.recipe.id});
  if(!detail.recipe)throw Error('Recipe detail unavailable');
  return {...x.recipe,...detail.recipe,steps:[...(detail.recipe.steps||[])].sort((a,b)=>a.stepNumber-b.stepNumber),minutes:(x.recipe.cookTimeMin||0)+(x.recipe.prepTimeMin||0),haveCount:x.haveCount,requiredCount:x.requiredCount,missing:x.missing,safetyWarnings:x.safetyWarnings};
 }));
 return {source:'account',label:'Your Remi household',updatedAt:new Date().toISOString(),inventory,
  recipes,
  nutrition:n?{label:'Today',basis:`Logged intake ${date}`,calories:Number(n.calories),proteinG:Number(n.proteinG),carbsG:Number(n.carbsG),fatG:Number(n.fatG)}:null};
}
