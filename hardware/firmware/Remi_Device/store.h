#pragma once
#include <stdint.h>

// What Remi remembers when the power goes off: settings (NVS) and the last kitchen, list, ideas, today and the
// recipes that were opened (LittleFS). See backend.cpp for when they're saved.
void loadSettings();              // at boot, before the sound starts
void keepSettings();              // UI loop: writes changed settings once they've settled
void storeBegin();                // network task: mounts the flash disk and fills `data` from it
void storeKitchen();              // after a good sync; skips the write when nothing changed
void storeAdjustDays();           // once the clock is known: a saved "3 days left" may be older than today
void storeRecipe();               // the loaded recipe
bool storeLoadRecipe();           // data.recipeId from flash; false if it was never opened
