#pragma once
#include <stdint.h>

// Talking to Remi on the ESP32-S3: INMP441 microphone -> Gemini Live -> speaker, with no computer in between.
// voiceStart(), voiceFinish() and voiceCancel() (app_data.h) drive it from the UI; data.voice* carries its state back.
void voiceBegin(uint32_t wakeAfterMs);   // starts the microphone and the voice task; "Hey Remi" joins in at that uptime (0 = now)
int voiceRead(int16_t *out, int n);      // audio task: next samples of the spoken reply at 24 kHz (0 = silent)
bool voiceListeningLocally();            // no key or no Wi-Fi: wake.cpp is matching his own small set of commands
void voiceLocalDone();                   // wake.cpp: that was a command, stop listening
void voiceHearing(int &peak, int &room);  // loudest sound since the last call, and the room's own noise
void voiceStillHere();  // his name again while he already listens: start the wait afresh
