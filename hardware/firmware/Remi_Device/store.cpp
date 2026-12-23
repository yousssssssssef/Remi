#include "store.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include "app_data.h"
#include "config.h"
#include "synth.h"
#include "ui.h"

namespace {

constexpr uint32_t VERSION = 0x52450001;  // change it whenever a saved struct changes shape in a way its size doesn't show
volatile uint32_t changedAt = 0;
bool disk = false;
int savedDay = 0;

struct Kitchen {
  uint32_t version, size;
  int day;  // days since 1970, local; 0 = clock unknown
  char firstName[24], listId[40];
  KitchenItem kitchen[MAX_KITCHEN];
  ShopItem shop[MAX_SHOP];
  Suggestion suggestions[MAX_SUGGESTIONS];
  int kitchenCount, shopCount, suggestionCount;
};
struct Recipe {
  uint32_t version, size;
  char name[80];
  int minutes, stepCount, ingredientCount;
  RecipeStep steps[MAX_STEPS];
  Ingredient ingredients[24];
};

void *big(size_t n) { return psramFound() ? ps_calloc(1, n) : calloc(1, n); }

int today() {
  time_t now = time(nullptr);
  if (now < 1700000000) return 0;
  struct tm t = *localtime(&now);
  t.tm_hour = 12; t.tm_min = t.tm_sec = 0;
  return int(mktime(&t) / 86400);
}

// Written beside the old file and swapped in, so pulling the plug never leaves half a file.
bool writeFile(const char *path, const void *p, size_t n) {
  File f = LittleFS.open("/new.tmp", "w");
  bool ok = f && f.write((const uint8_t *)p, n) == n;
  f.close();
  return ok && LittleFS.rename("/new.tmp", path);
}
bool readFile(const char *path, void *p, size_t n) {
  if (!LittleFS.exists(path)) return false;
  File f = LittleFS.open(path, "r");
  bool ok = f && f.size() == n && f.read((uint8_t *)p, n) == n;
  f.close();
  return ok && ((uint32_t *)p)[0] == VERSION && ((uint32_t *)p)[1] == n;
}

bool recipePath(char *out, size_t n) {
  lockData();
  snprintf(out, n, "/r-%s", data.recipeId);
  unlockData();
  for (const char *c = out + 3; *c; ++c) if (!isalnum(*c) && *c != '-') return false;
  return out[3] != 0;
}

}  // namespace

void loadSettings() {
  Preferences p;
  p.begin("remi-ui", true);
  Settings &s = data.settings;
  s.volume = min<uint8_t>(p.getUChar("volume", s.volume), 10);
  s.wake = p.getBool("wake", s.wake);
  s.outfit = p.getUChar("outfit", 0);
  s.points = p.getUShort("points", 0);
  s.best = p.getUShort("best", 0);
  s.lidBest = p.getUShort("lidBest", 0);
  s.lidMedal = min<uint8_t>(p.getUChar("lidMedal", 0), 3);
  p.end();
  if (!ui::unlocked(s.outfit)) s.outfit = 0;
  synth::setVolume(SPEAKER_VOLUME * s.volume / 6);
}

void saveSettings() {
  synth::setVolume(SPEAKER_VOLUME * data.settings.volume / 6);  // 6 is the level the speaker was tested at
  changedAt = millis() | 1;
}

void keepSettings() {  // a whole turn of the volume knob is one write
  if (!changedAt || millis() - changedAt < 2000) return;
  changedAt = 0;
  Preferences p;
  p.begin("remi-ui", false);
  const Settings &s = data.settings;  // Preferences skips values that didn't change
  p.putUChar("volume", s.volume); p.putBool("wake", s.wake); p.putUChar("outfit", s.outfit);
  p.putUShort("points", s.points); p.putUShort("best", s.best);
  p.putUShort("lidBest", s.lidBest); p.putUChar("lidMedal", s.lidMedal);
  p.end();
}

void storeBegin() {
  disk = LittleFS.begin(true, "/littlefs", 5, "spiffs");
  if (!disk) { Serial.println("WARNING: no room to remember the kitchen on this partition scheme"); return; }
  Kitchen *k = (Kitchen *)big(sizeof(Kitchen));
  if (k && readFile("/kitchen", k, sizeof *k) && k->kitchenCount <= MAX_KITCHEN && k->shopCount <= MAX_SHOP && k->suggestionCount <= MAX_SUGGESTIONS) {
    savedDay = k->day;
    lockData();
    memcpy(data.firstName, k->firstName, sizeof k->firstName);
    memcpy(data.shoppingListId, k->listId, sizeof k->listId);
    memcpy(data.kitchen, k->kitchen, sizeof k->kitchen);
    memcpy(data.shop, k->shop, sizeof k->shop);
    memcpy(data.suggestions, k->suggestions, sizeof k->suggestions);
    data.kitchenCount = data.foods = k->kitchenCount;
    data.shopCount = k->shopCount;
    data.suggestionCount = k->suggestionCount;
    data.useFirst = 0;
    for (int i = 0; i < k->kitchenCount; ++i) data.useFirst += k->kitchen[i].daysLeft <= 3;
    data.kitchenLoaded = data.shopLoaded = data.suggestionsLoaded = data.fromCache = true;
    unlockData();
  }
  free(k);
}

void storeAdjustDays() {
  int now = today(), passed = now && savedDay ? now - savedDay : 0;
  savedDay = now;
  if (passed <= 0) return;
  lockData();
  if (data.fromCache) {
    data.useFirst = 0;
    for (int i = 0; i < data.kitchenCount; ++i) {
      if (data.kitchen[i].daysLeft != NO_EXPIRY) data.kitchen[i].daysLeft -= passed;
      data.useFirst += data.kitchen[i].daysLeft <= 3;
    }
  }
  unlockData();
}

void storeKitchen() {
  static uint32_t last = 0;
  if (!disk) return;
  Kitchen *k = (Kitchen *)big(sizeof(Kitchen));  // zeroed, so equal kitchens are equal bytes
  if (!k) return;
  k->version = VERSION; k->size = sizeof *k; k->day = today();
  lockData();
  memcpy(k->firstName, data.firstName, sizeof k->firstName);
  memcpy(k->listId, data.shoppingListId, sizeof k->listId);
  k->kitchenCount = data.kitchenCount; k->shopCount = data.shopCount; k->suggestionCount = data.suggestionCount;
  memcpy(k->kitchen, data.kitchen, sizeof(KitchenItem) * k->kitchenCount);
  memcpy(k->shop, data.shop, sizeof(ShopItem) * k->shopCount);
  memcpy(k->suggestions, data.suggestions, sizeof(Suggestion) * k->suggestionCount);
  unlockData();
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < sizeof *k; ++i) h = (h ^ ((uint8_t *)k)[i]) * 16777619u;
  if (h != last && writeFile("/kitchen", k, sizeof *k)) last = h;
  free(k);
}

void storeRecipe() {
  char path[48];
  if (!disk || !recipePath(path, sizeof path)) return;
  if (LittleFS.totalBytes() - LittleFS.usedBytes() < 64 * 1024) {  // full: forget the old recipes and start again
    for (;;) {
      File root = LittleFS.open("/"), f;
      String name;
      while (!name.length() && (f = root.openNextFile())) if (String(f.name()).startsWith("r-")) name = String("/") + f.name();
      f.close(); root.close();
      if (!name.length() || !LittleFS.remove(name)) break;
    }
  }
  Recipe *r = (Recipe *)big(sizeof(Recipe)), *old = (Recipe *)big(sizeof(Recipe));
  if (r && old) {
    r->version = VERSION; r->size = sizeof *r;
    lockData();
    strlcpy(r->name, data.recipeName, sizeof r->name);
    r->minutes = data.recipeMinutes; r->stepCount = data.stepCount; r->ingredientCount = data.ingredientCount;
    for (int i = 0; i < r->stepCount; ++i) { strlcpy(r->steps[i].text, data.steps[i].text, sizeof r->steps[i].text); r->steps[i].minutes = data.steps[i].minutes; }
    memcpy(r->ingredients, data.ingredients, sizeof(Ingredient) * r->ingredientCount);
    unlockData();
    if (!readFile(path, old, sizeof *old) || memcmp(old, r, sizeof *r)) writeFile(path, r, sizeof *r);
  }
  free(r); free(old);
}

bool storeLoadRecipe() {
  char path[48];
  if (!disk || !recipePath(path, sizeof path)) return false;
  Recipe *r = (Recipe *)big(sizeof(Recipe));
  bool ok = r && readFile(path, r, sizeof *r) && r->stepCount > 0 && r->stepCount <= MAX_STEPS && r->ingredientCount <= 24;
  if (ok) {
    lockData();
    memcpy(data.recipeName, r->name, sizeof r->name);
    memcpy(data.steps, r->steps, sizeof r->steps);
    memcpy(data.ingredients, r->ingredients, sizeof r->ingredients);
    data.recipeMinutes = r->minutes; data.stepCount = r->stepCount; data.ingredientCount = r->ingredientCount;
    data.recipe = Job::Done;
    unlockData();
  }
  free(r);
  return ok;
}
