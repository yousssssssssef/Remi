#pragma once
#include <stdint.h>

// Words Remi understands by himself, with no internet (ESP32-S3 only): "Hey Remi", "next step" while cooking,
// "stop" while a timer rings, and a small set of commands after he's been woken. Speech never leaves the device here.
bool wakeBegin();                            // false when the speech model isn't in flash
void wakeFeed(const int16_t *pcm, int n, bool loud);  // microphone task: 16 kHz mono, all the time; loud = more than the room's own noise
unsigned wakeLoad();  // how busy the speech model kept its core since the last call, percent
