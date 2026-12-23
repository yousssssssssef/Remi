#include "synth.h"
#include <math.h>

namespace synth {
namespace {

enum Wave : uint8_t { SINE, TRI, SQUARE, NOISE, WOOD, GLASS, ROBOT };  // the last three are FM instruments

struct Note {
  uint16_t at, dur;          // ms after the sound starts
  float f0, f1;              // pitch glide (Hz); for NOISE: low-pass cutoff glide
  Wave wave;
  float vol;
  uint8_t attack = 4;        // ms
  float vibrato = 0;         // depth in semitones
};

struct Voice {
  bool on = false;
  uint32_t delay, len, pos, attack;
  uint32_t phase, modPhase;  // 32-bit turns
  float f, glide, vol, vib, lp, env, decay;
  Wave wave;
};

constexpr int VOICES = 64;  // the boot jingle schedules ~50 notes up front; waiting voices cost almost nothing
Voice voices[VOICES];
volatile uint8_t qHead = 0, qTail = 0;
struct Queued { Sfx s; int8_t arg; } queue[16];
float master = 0.6f;
uint32_t noiseState = 0x12345u, babbleSeed = 7;

float sineTable[1025];
inline float sine(uint32_t phase) {  // 1024 steps with interpolation: many times cheaper than sinf on the S3
  uint32_t i = phase >> 22;
  float f = (phase & 0x3FFFFF) * (1.f / 4194304.f);
  return sineTable[i] + (sineTable[i + 1] - sineTable[i]) * f;
}

// A short, quiet echo gives the dry little speaker some room around each sound.
constexpr int ECHO = RATE * 11 / 100;
int16_t echo[ECHO];
int echoAt = 0;
float echoLp = 0;

void add(const Note &n) {
  int slot = 0;
  uint32_t best = 0;
  for (int i = 0; i < VOICES; ++i) {
    if (!voices[i].on) { slot = i; break; }
    if (voices[i].pos >= best) { best = voices[i].pos; slot = i; }  // steal the oldest
  }
  Voice &v = voices[slot];
  v.on = true;
  v.delay = uint32_t(n.at) * RATE / 1000;
  v.len = uint32_t(n.dur) * RATE / 1000;
  v.pos = 0;
  v.f = n.f0;
  v.glide = n.f1 == n.f0 ? 1.f : powf(n.f1 / n.f0, 1.f / v.len);
  v.phase = v.modPhase = 0; v.vol = n.vol; v.vib = n.vibrato; v.lp = 0;
  v.env = 1;
  v.decay = expf(-5.f / v.len);
  v.attack = uint32_t(n.attack) * RATE / 1000 + 1;
  v.wave = n.wave;
}

template <int N>
void addAll(const Note (&notes)[N]) {
  for (const Note &n : notes) add(n);
}

float rnd() {  // 0..1, deterministic
  babbleSeed = babbleSeed * 1664525u + 1013904223u;
  return (babbleSeed >> 8) / 16777216.f;
}

// Remi's voice: round little robot syllables, like someone humming through a paper cup.
void babble(int syllables, float base, uint16_t start) {
  uint16_t t = start;
  for (int i = 0; i < syllables; ++i) {
    uint16_t d = uint16_t(75 + rnd() * 85);
    float p = base * (0.88f + rnd() * 0.34f);
    float q = p * (rnd() < 0.5f ? 1.22f : 0.84f);
    if (i == syllables - 1) q = p * 1.35f;  // ends on an upturn, like a friendly question
    add({t, d, p, q, ROBOT, 0.24f, 9, 0.35f});
    t += d + uint16_t(16 + rnd() * 36);
  }
}
void say(uint16_t at, uint16_t dur, float from, float to, float vol = .24f) { add({at, dur, from, to, ROBOT, vol, 10, .3f}); }

// C major pentatonic from C5: list positions and dials climb it.
float scale(int i) {
  static const float S[] = {523.25f, 587.33f, 659.25f, 783.99f, 880.f};
  i = i < 0 ? 0 : i > 14 ? 14 : i;
  return S[i % 5] * float(1 << (i / 5));
}

void pluck(uint16_t at, float f, float vol, uint16_t dur = 420) { add({at, dur, f, f, WOOD, vol * 1.5f, 1}); }
void bass(uint16_t at, float f, float vol, uint16_t dur = 600) { add({at, dur, f, f, TRI, vol, 6}); }

// Boot jingle in C major, timed to the boot animation (ms from power-on): arrival arpeggio while Remi
// flies in, a chord when he lands, a melody while he waves, IV-V-I while the logo writes itself.
void bootMusic() {
  const float C3 = 130.81f, F3 = 174.61f, G3 = 196.f, A3 = 220.f;
  const float C5 = 523.25f, E5 = 659.25f, G5 = 783.99f, A5 = 880.f, B5 = 987.77f;
  const float C6 = 1046.5f, D6 = 1174.66f, E6 = 1318.51f, F6 = 1396.91f, G6 = 1567.98f;
  const uint16_t arrive[] = {0, 190, 380, 570, 760};
  const float up[] = {C5, E5, G5, B5, D6};
  for (int i = 0; i < 5; ++i) pluck(arrive[i], up[i], 0.05f + 0.012f * i, 300);
  pluck(1050, C5, 0.09f); pluck(1050, E5, 0.08f); pluck(1050, G5, 0.08f); bass(1050, C3, 0.16f);
  pluck(1300, E6, 0.09f); pluck(1600, G6, 0.08f); bass(1650, A3, 0.13f); pluck(1900, E6, 0.09f); pluck(2200, C6, 0.09f);
  bass(2150, F3, 0.14f); pluck(2320, A5, 0.08f); pluck(2560, C6, 0.08f); pluck(2800, F6, 0.08f);
  bass(3000, G3, 0.14f); pluck(3200, B5, 0.08f); pluck(3420, D6, 0.08f);
  pluck(3650, C5, 0.08f, 900); pluck(3650, E5, 0.07f, 900); pluck(3650, G5, 0.07f, 900); pluck(3650, C6, 0.08f, 1100);
  bass(3650, C3, 0.17f, 1100);
}

void spawn(Sfx s, int arg) {
  switch (s) {
    case Sfx::Music: bootMusic(); break;
    case Sfx::FlyIn: {  // approaching from far away: rising air and a doppler-ish glide
      const Note n[] = {{0, 980, 180, 2600, NOISE, .32f, 250}, {120, 900, 260, 820, SINE, .07f, 200}};
      addAll(n);
      break;
    }
    case Sfx::Boing: {  // landing squash
      const Note n[] = {{0, 90, 95, 60, SINE, .35f, 1}, {10, 130, 230, 520, SINE, .22f, 2}, {130, 220, 520, 390, SINE, .16f, 2}};
      addAll(n);
      break;
    }
    case Sfx::Pop0: case Sfx::Pop1: case Sfx::Pop2: case Sfx::Pop3: {  // food popping out, rising C-E-G-C
      static const float base[] = {523.25f, 659.25f, 783.99f, 1046.5f};
      float f = base[int(s) - int(Sfx::Pop0)];
      const Note n[] = {{0, 75, f, f * 1.7f, SINE, .2f, 1}, {0, 25, 3000, 2000, NOISE, .08f, 1}};
      addAll(n);
      break;
    }
    case Sfx::Scribble: {  // pen on paper while the logo writes
      for (int i = 0; i < 14; ++i) {
        uint16_t at = uint16_t(i * 105 + rnd() * 30), d = uint16_t(55 + rnd() * 45);
        add({at, d, 2200 + rnd() * 1800, 1400 + rnd() * 1400, NOISE, .1f, 6});
      }
      break;
    }
    case Sfx::Chime: {  // logo done: bell with an inharmonic partial
      const Note n[] = {{0, 1100, 1567.98f, 1567.98f, SINE, .16f, 2}, {0, 700, 4327.6f, 4327.6f, SINE, .04f, 2},
                        {60, 1000, 2093.f, 2093.f, SINE, .09f, 2}};
      addAll(n);
      break;
    }
    case Sfx::Sparkle: {  // face docks: tiny shimmer
      const float f[] = {2093.f, 2637.f, 3136.f, 4186.f};
      for (int i = 0; i < 4; ++i) add({uint16_t(i * 55), 260, f[i], f[i], SINE, .07f, 1});
      break;
    }
    case Sfx::TestTone: {  // steady A4 for 10 s: keeps BCLK/LRC/DIN busy long enough to measure
      const Note n[] = {{0, 10000, 440, 440, SINE, .5f, 20}};
      addAll(n);
      break;
    }
    case Sfx::Hush:
      break;  // handled in render()
    case Sfx::Boot: {  // warm rising chime
      const Note n[] = {{0, 420, 1046.5f, 1046.5f, SINE, .22f}, {110, 420, 1318.5f, 1318.5f, SINE, .2f},
                        {220, 460, 1568, 1568, SINE, .2f}, {330, 700, 2093, 2093, SINE, .16f},
                        {0, 160, 523.25f, 523.25f, TRI, .12f}};
      addAll(n);
      break;
    }
    case Sfx::Whoosh: {
      const Note n[] = {{0, 820, 300, 5200, NOISE, .5f, 220}, {80, 700, 220, 980, SINE, .1f, 120}};
      addAll(n);
      break;
    }
    case Sfx::Land: {
      const Note n[] = {{0, 170, 820, 240, SINE, .4f, 2}, {0, 60, 2400, 1800, TRI, .08f, 1}};
      addAll(n);
      break;
    }
    case Sfx::Hello:
      babbleSeed = 42;
      babble(2, 640, 0);
      break;
    case Sfx::Voice:
      babble(9 + int(rnd() * 4), 560 + rnd() * 120, 0);
      break;
    case Sfx::Tick: pluck(0, scale(arg), .10f, 110); break;   // one detent: a list plays a little tune under your hand
    case Sfx::Dial: pluck(0, scale(arg), .09f, 70); add({0, 9, 3200, 2400, SINE, .05f, 1}); break;
    case Sfx::Page: {
      add({0, 130, 700, 2300, NOISE, .15f, 25});
      pluck(20, scale(arg) / 2, .11f, 240); pluck(75, scale(arg + 2) / 2, .11f, 320);
      break;
    }
    case Sfx::Select: pluck(0, 783.99f, .13f, 160); pluck(55, 1174.66f, .14f, 260); break;
    case Sfx::Back: pluck(0, 783.99f, .12f, 140); pluck(55, 523.25f, .12f, 240); break;
    case Sfx::Check: pluck(0, 1046.5f, .12f, 140); pluck(60, 1567.98f, .14f, 300); add({60, 260, 3135.96f, 3135.96f, GLASS, .04f, 1}); break;
    case Sfx::Uncheck: pluck(0, 880, .11f, 130); pluck(60, 659.25f, .10f, 200); break;
    case Sfx::Success: {
      const float f[] = {523.25f, 659.25f, 783.99f, 1046.5f};
      for (int i = 0; i < 4; ++i) pluck(uint16_t(i * 70), f[i], .12f, 380);
      add({280, 800, 1567.98f, 1567.98f, GLASS, .08f, 1});
      add({280, 700, 2093.f, 2093.f, GLASS, .05f, 1});
      say(330, 110, 620, 780); say(460, 190, 760, 1080);
      break;
    }
    case Sfx::Error: pluck(0, 392, .14f, 220); pluck(130, 311.13f, .14f, 320); say(150, 230, 420, 300, .18f); break;
    case Sfx::TimerStart: pluck(0, 1046.5f, .13f, 160); pluck(90, 1318.51f, .13f, 160); pluck(180, 1567.98f, .14f, 420); break;
    case Sfx::Alarm: {  // a tune, not a siren: it has to be pleasant the tenth time, and still carry over a fan
      const float f[] = {1046.5f, 1318.51f, 1567.98f, 1318.51f, 2093.f};
      const uint16_t at[] = {0, 130, 260, 390, 520};
      for (int i = 0; i < 5; ++i) { pluck(at[i], f[i], .22f, 420); add({at[i], 200, f[i] * 2, f[i] * 2, GLASS, .07f, 1}); }
      break;
    }
    case Sfx::Edge: add({0, 80, 210, 130, SINE, .28f, 1}); pluck(0, 196, .10f, 90); break;
    case Sfx::Listen: pluck(0, 659.25f, .11f, 130); pluck(70, 987.77f, .13f, 260); break;     // "go ahead"
    case Sfx::Sent: pluck(0, 987.77f, .10f, 120); pluck(60, 783.99f, .10f, 220); break;       // "got it"
    case Sfx::Hop: add({0, 95, 330 + arg * 22.f, 620 + arg * 30.f, SINE, .11f, 6}); break;
    case Sfx::Chomp: {  // combos climb the scale
      add({0, 45, 1500, 500, NOISE, .22f, 1}); add({50, 45, 1300, 400, NOISE, .16f, 1});
      pluck(10, scale(arg), .15f, 200);
      break;
    }
    case Sfx::Ouch: say(0, 90, 760, 520); say(100, 240, 500, 260); add({0, 120, 160, 70, SINE, .3f, 1}); break;
    case Sfx::GameOver: {
      const float f[] = {783.99f, 659.25f, 587.33f, 523.25f};
      for (int i = 0; i < 4; ++i) pluck(uint16_t(i * 150), f[i], .14f, 420);
      say(640, 160, 520, 640); say(820, 260, 600, 760);
      break;
    }
    case Sfx::LevelUp: {
      const float f[] = {523.25f, 783.99f, 1046.5f, 1318.51f, 1567.98f, 2093.f};
      for (int i = 0; i < 6; ++i) pluck(uint16_t(i * 85), f[i], .13f, 420);
      for (int i = 0; i < 4; ++i) add({uint16_t(560 + i * 60), 600, scale(10 + i), scale(10 + i), GLASS, .06f, 1});
      say(600, 120, 700, 900); say(730, 120, 800, 1000); say(860, 260, 900, 1320);
      break;
    }
    case Sfx::Dizzy:
      for (int i = 0; i < 5; ++i) say(uint16_t(i * 115), 120, i & 1 ? 720.f : 480.f, i & 1 ? 480.f : 720.f, .16f);
      break;
    case Sfx::Love: say(0, 170, 620, 900, .2f); say(190, 300, 880, 700, .2f); add({120, 500, 2093, 2093, GLASS, .05f, 1}); break;
    case Sfx::Yawn: say(0, 700, 520, 300, .14f); break;
  }
}

}  // namespace

void setVolume(float v) { master = v; }

bool busy() {
  if (qHead != qTail) return true;
  for (const Voice &v : voices)
    if (v.on) return true;
  return false;
}

void play(Sfx s, int arg) {
  uint8_t next = (qHead + 1) & 15;
  if (next == qTail) return;  // queue full: drop
  queue[qHead] = {s, int8_t(arg)};
  qHead = next;
}

void render(int16_t *out, int n) {
  constexpr float TURN = 4294967296.f / RATE;
  if (sineTable[256] == 0)
    for (int i = 0; i <= 1024; ++i) sineTable[i] = sinf(i * 6.2831853f / 1024);
  while (qTail != qHead) {
    Queued q = queue[qTail];
    qTail = (qTail + 1) & 15;
    if (q.s == Sfx::Hush) { for (Voice &v : voices) v.on = false; continue; }
    spawn(q.s, q.arg);
  }
  for (int at = 0; at < n;) {
    float mix[64] = {0};
    int m = n - at < 64 ? n - at : 64;
    for (Voice &v : voices) {
      if (!v.on) continue;
      if (v.delay >= uint32_t(m)) { v.delay -= m; continue; }
      int i = int(v.delay);
      v.delay = 0;
      float lpA = v.wave == NOISE ? 1 - expf(-6.2831853f * v.f / RATE) : 0;
      for (; i < m; ++i) {
        if (v.pos >= v.len) { v.on = false; break; }
        float t = float(v.pos) / v.len, tail = 1 - t;
        float env = v.pos < v.attack ? float(v.pos) / v.attack : 1.f;
        float f = v.vib > 0 ? v.f * (1 + 0.06f * v.vib * sine(v.pos * 1300000u)) : v.f;
        v.phase += uint32_t(f * TURN);
        float s;
        switch (v.wave) {
          case WOOD:   // struck wood: a quick overtone, then a round body
            v.modPhase += uint32_t(f * 3.98f * TURN);
            s = sine(v.phase + int32_t(sine(v.modPhase) * v.env * v.env * v.env * 7e8f)) * v.env;
            v.env *= v.decay; s *= fminf(1, tail * 8);
            break;
          case GLASS:
            v.modPhase += uint32_t(f * 2.76f * TURN);
            s = sine(v.phase + int32_t(sine(v.modPhase) * v.env * 6e8f)) * v.env;
            v.env *= v.decay; s *= fminf(1, tail * 8);
            break;
          case ROBOT:  // soft FM "mouth" that opens in the middle of each syllable
            v.modPhase += uint32_t(f * TURN);
            s = sine(v.phase + int32_t(sine(v.modPhase) * 4 * t * tail * 1.1e9f)) * fminf(1, tail * 5);
            break;
          case NOISE: {
            noiseState ^= noiseState << 13; noiseState ^= noiseState >> 17; noiseState ^= noiseState << 5;
            v.lp += lpA * (int32_t(noiseState) / 2147483648.f - v.lp);
            s = v.lp * 1.6f * tail * tail * (3 - 2 * tail);
            break;
          }
          default: {
            float turn = v.phase * (1 / 4294967296.f);
            s = v.wave == SINE ? sine(v.phase) : v.wave == TRI ? 4 * fabsf(turn - .5f) - 1 : turn < .5f ? .8f : -.8f;
            s *= tail * tail * (3 - 2 * tail);  // smooth release
          }
        }
        mix[i] += s * env * v.vol;
        v.f *= v.glide;
        ++v.pos;
      }
    }
    for (int i = 0; i < m; ++i) {
      float wet = echo[echoAt] / 32768.f;
      echoLp += .45f * (wet - echoLp);                      // each repeat is darker, like a real room
      float dry = mix[i] + echoLp * .22f;
      echo[echoAt] = int16_t(fmaxf(-1, fminf(1, dry)) * 32767);
      echoAt = (echoAt + 1) % ECHO;
      float x = dry * master * 1.5f;
      out[at + i] = int16_t(x / (1 + fabsf(x)) * 32000);    // soft clip, never wraps
    }
    at += m;
  }
}

}  // namespace synth
