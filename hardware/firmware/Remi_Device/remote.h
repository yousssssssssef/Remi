#pragma once
#include <Arduino.h>
#include <stdint.h>

// Phone/Mac remote: a web page served by the device (http://<device-ip>/ or http://remi.local) with a
// touch knob that sends the same events as the rotary encoder, text boxes for "add to list" and
// "ask Remi", and a setup page for Wi-Fi and the Remi account.
struct RemoteEvent {
  char kind;       // 'l' left, 'r' right, 'p' press, 'h' back, 't'/'e' talk starts/ends, 'u'/'d' volume, 'a' add-to-list text, 'q' question text,
                   // 'o' open recipe (text = recipe id, sent by the voice assistant)
                   // 's' a phone photo arrived (text = scan mode digit; the photo waits in takePhoto())
                   // 'c' a spoken command for ui::command()
  char text[64];
};
void remoteBegin();                     // call after backendBegin(); runs its own task
void remotePush(char kind, const char *text);  // queue an event from another task
bool remoteNext(RemoteEvent &event);    // non-blocking; the UI loop drains this

// Commands with an answer, for the voice assistant: waits until the UI has tried it.
bool remoteCommand(const char *command);
void remoteCommandDone(bool worked);    // UI loop, after an 'c' event
void remoteAllowUpdate(bool allow);     // opens /update for ten minutes, guarded by data.updateCode

// Setup over the USB cable instead of the phone (tools/setup_remi.py). Whoever holds the cable can already read the flash.
void remoteSerialNetworks();                   // prints NETWORKS and a JSON list
void remoteSerialSetup(const String &json);    // ssid, wpass, gkey, email, pass; saves and restarts. Never prints them.
