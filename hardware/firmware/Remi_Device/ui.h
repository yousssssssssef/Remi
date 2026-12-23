#pragma once
// Remi device UI: boot intro, then seven places on a ring (Home, Cook, Kitchen, Shopping, Timers, Play, More).
// Portable: renders into gfx::fb; the platform pushes the buffer to the screen.
//   turn = move   press = select   hold = talk   press and turn = volume   turn left past the first row = back

namespace ui {

// The first four values are also what the browser simulator and YSF Lab send (3 = back).
enum class Input { Left, Right, Press, Back, TalkStart, TalkEnd, VolumeUp, VolumeDown };

void begin();               // starts the boot intro
void input(Input in);       // encoder/button events
void render();              // draws the current frame into gfx::fb
bool inIntro();
void toggleColorTest();            // background swatches for picking a shade on the real panel
void notify(const char *msg);      // short message at the top of the screen (shown after the boot)
// Text typed on the phone/Mac remote: "add milk" searches the catalogue for the shopping list,
// anything else is a question for Remi.
enum class TextKind { Add, Ask };
void textInput(TextKind kind, const char *text);
void showRecipe(const char *recipeId);  // jumps to Cook and loads it
void photoArrived(int scanMode);  // a photo from the phone remote is being read: show the Scan flow
// Spoken commands, from the assistant or from the words Remi knows by himself: "next", "back", "timer 300 pasta",
// "stop", "open kitchen", "volume 7", "food milk"... The full list is in command().
bool command(const char *cmd);
bool cooking();   // on a recipe step: "next step" works without "Hey Remi"
bool unlocked(int outfit);
bool pressAtOnce();  // in a game that is about timing: a press counts when the knob goes down, and turning it held is still turning
bool lively();    // someone is using him, or something moves fast: worth a higher frame rate
bool ringing();   // a timer is going off: "stop" works without "Hey Remi"

}  // namespace ui
