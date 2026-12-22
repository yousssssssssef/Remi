#pragma once
// Tiny procedural synth for Remi's voice and UI sounds: mono, 16-bit.
// play() may be called from the UI core while render() runs on the audio core (single-producer queue).
#include <stdint.h>
#include "app_data.h"

namespace synth {

#ifdef CONFIG_IDF_TARGET_ESP32S3
constexpr int RATE = 24000;  // Gemini speaks at 24 kHz and shares the amp
#else
constexpr int RATE = 22050;
#endif
void play(Sfx s);
void render(int16_t *out, int n);  // mixes all active sounds into out (overwrites)
void setVolume(float v);           // 0..1, default 0.6
bool busy();                       // anything playing or queued (lets the device stop I2S clocks when silent)

}  // namespace synth
