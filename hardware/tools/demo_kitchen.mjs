// Makes a sample kitchen on the Remi API running on this computer, for trying the device without a real account.
// Run: node hardware/tools/demo_kitchen.mjs   then: python3 hardware/tools/setup_remi.py --demo "Wi-Fi name"
import { randomBytes, randomUUID } from 'node:crypto';
import { existsSync, readFileSync, writeFileSync } from 'node:fs';

const API = 'http://localhost:3000/graphql';  // this computer only: it must never fill a real server with samples
const FILE = new URL('demo-kitchen.json', import.meta.url);  // the made-up account; kept out of git
let token, household;

async function api(query, variables = {}) {
  const res = await fetch(API, {
    method: 'POST',
    headers: { 'content-type': 'application/json', ...(token && { authorization: `Bearer ${token}` }), ...(household && { 'x-household-id': household }) },
    body: JSON.stringify({ query, variables }),
  });
  const { data, errors } = await res.json();
  if (errors) throw new Error(`${query.slice(0, 45)}...: ${errors[0].message}`);
  return data;
}

const saved = existsSync(FILE);
const stamp = Date.now();
const account = saved ? JSON.parse(readFileSync(FILE, 'utf8'))
  : { email: `demo-${stamp}@remi.test`, password: `Demo!${randomBytes(12).toString('hex')}` };
if (!saved) {
  await api('mutation($i:RegisterInput!){register(input:$i){userId}}', { i: { ...account, username: `demo${stamp}`, name: 'Remi Sample', phoneNumber: `+2010${String(stamp).slice(-8)}`, timezone: 'Africa/Cairo' } });
  writeFileSync(FILE, JSON.stringify(account), { mode: 0o600 });
}
token = (await api('mutation($i:LoginInput!){login(input:$i){accessToken}}', { i: { identifier: account.email, password: account.password } })).login.accessToken;
household = (await api('{myHouseholds{household{id}}}')).myHouseholds[0]?.household.id
  ?? (await api('mutation($i:CreateHouseholdInput!){createHousehold(input:$i)}', { i: { name: 'Sample kitchen', timezone: 'Africa/Cairo' } })).createHousehold;

const day = (n) => new Date(Date.now() + n * 864e5);
const date = (d) => d.toLocaleDateString('en-CA', { timeZone: 'Africa/Cairo' });
async function food(name) {
  const { nodes } = (await api('query($s:String!){foods(search:$s,first:20){nodes{id name}}}', { s: name })).foods;
  return nodes.find((f) => f.name.toLowerCase() === name.toLowerCase()) ?? nodes[0];
}

const have = new Set((await api('{inventory(first:50){nodes{foodId}}}')).inventory.nodes.map((n) => n.foodId));
for (const [name, amount, unit, storageLocation, days] of [
  ['Tomato', '1000', 'GRAM', 'FRIDGE', 2], ['Spinach', '300', 'GRAM', 'FRIDGE', 1], ['Eggs', '12', 'PIECE', 'FRIDGE', 12],
  ['Whole milk', '1', 'LITER', 'FRIDGE', 4], ['Onion', '1000', 'GRAM', 'PANTRY', 20], ['Garlic', '200', 'GRAM', 'PANTRY', 25],
  ['Chicken breast', '600', 'GRAM', 'FRIDGE', 2], ['White rice', '1000', 'GRAM', 'PANTRY', 90], ['Olive oil', '500', 'MILLILITER', 'PANTRY', 120],
  ['Pasta', '500', 'GRAM', 'PANTRY', 90], ['Lemon', '4', 'PIECE', 'FRIDGE', 9],
]) {
  const f = await food(name);
  if (!f || have.has(f.id)) continue;
  await api('mutation($i:InventoryStockInput!){addStock(input:$i){__typename}}', { i: { foodId: f.id, amount, unit, storageLocation, estimatedExpiryAt: day(days).toISOString(), idempotencyKey: randomUUID() } });
  have.add(f.id);
}

const lists = (await api('{shoppingLists{id items{foodId}}}')).shoppingLists;
const list = lists[0] ?? { items: [], id: (await api('mutation($i:CreateShoppingListInputType!){createShoppingList(input:$i){id}}', { i: { name: 'Groceries', idempotencyKey: randomUUID() } })).createShoppingList.id };
for (const [name, quantity, unit] of [['Carrot', '500', 'GRAM'], ['Banana', '6', 'PIECE'], ['Yogurt', '500', 'GRAM'], ['Cucumber', '4', 'PIECE']]) {
  const f = await food(name);
  if (f && !list.items.some((x) => x.foodId === f.id)) await api('mutation($i:AddToShoppingListInputType!){addToShoppingList(input:$i){id}}', { i: { shoppingListId: list.id, foodId: f.id, quantity, unit, idempotencyKey: randomUUID() } });
}

await api('mutation($i:SetGoalInputType!){setGoal(input:$i){__typename}}', { i: { goalType: 'MAINTAIN', calorieTarget: 2000, proteinTargetG: 90 } });
const ideas = (await api('{recipeSuggestions(first:6){nodes{haveCount requiredCount recipe{id name}}}}')).recipeSuggestions.nodes;
const today = date(day(0));
const planned = (await api('query($d:String!){mealPlans(from:$d,to:$d){meals{recipeName}}}', { d: today })).mealPlans;
if (!planned.length && ideas.length) {
  const plan = (await api('mutation($i:CreateMealPlanInputType!){createMealPlan(input:$i){id}}', { i: { name: 'This week', startDate: today, endDate: date(day(6)) } })).createMealPlan.id;
  for (const [i, mealType] of ['LUNCH', 'DINNER'].entries()) if (ideas[i]) await api('mutation($i:PlanMealInputType!){planMeal(input:$i){__typename}}', { i: { mealPlanId: plan, mealDate: today, mealType, recipeId: ideas[i].recipe.id, servings: '2' } });
}
const toBuy = (await api('{shoppingLists{items{id}}}')).shoppingLists[0].items.length;
console.log(`Sample kitchen ready: ${have.size} foods, ${toBuy} things to buy, ${ideas.length} recipe ideas (${ideas.map((n) => `${n.recipe.name} ${n.haveCount}/${n.requiredCount}`).join('; ')}).`);
