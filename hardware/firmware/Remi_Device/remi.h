#pragma once
// Remi himself. One character for the whole interface: he is always on screen, hops to where the action is,
// and his face is drawn live, so every feeling blends into the next. Positions are the middle of his face, in pixels.
#include <stdint.h>

namespace remi {

enum class Mood : uint8_t { Calm, Happy, Excited, Listening, Thinking, Talking, Focused, Sleepy, Asleep, Worried, Surprised, Wink, Dizzy, Love };
enum class Act : uint8_t { None, Stir, Point, Catch, Show };  // what his hands are doing, over the mood: Point right, Show left
constexpr int OUTFITS = 6;  // 0 = just the chef hat; the last is the prize for gold in Pot Lid
extern const char *const OUTFIT_NAMES[OUTFITS];

void place(float x, float y, float size, bool body);  // jump there at once
void go(float x, float y, float size, bool body);     // hop there (does nothing if that's already the target)
void base(Mood m);                                    // how he feels until told otherwise
void feel(Mood m, uint32_t ms);                       // a passing reaction on top of the base mood
void look(float x, float y, uint32_t ms = 900);       // -1..1; afterwards his eyes wander again
void act(Act a);
void turnKnob(int clicks);                            // the knob on his tummy follows yours
void wave();
void hop(float power = 1);
void mouth(float level);                              // 0..1, while he talks
void outfit(int which);
void update(uint32_t now);                            // once a frame, before draw()
void draw(uint16_t bg);                               // bg: what is behind him, for soft shadows
float x();
float y();

}  // namespace remi
