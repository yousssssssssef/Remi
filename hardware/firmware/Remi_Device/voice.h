#pragma once
#include <stdint.h>

// Talking to Remi on the ESP32-S3: INMP441 microphone -> Gemini Live -> speaker, with no computer in between.
// voiceToggle() and voiceCancel() (app_data.h) drive it from the UI; data.voice* carries its state back.
void voiceBegin();                       // starts the microphone and the voice task; needs loadConfig()
int voiceRead(int16_t *out, int n);      // audio task: next samples of the spoken reply at 24 kHz (0 = silent)
