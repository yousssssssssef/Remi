#pragma once
// Pot Lid: the rules only, so test/potlid_test.cpp can play it without a screen. ui.cpp draws it.
// Food flies at Remi from all sides. One click of the knob moves his lid one click round him.
// Angles are in turns (0 = the top, clockwise), distances in pixels from the middle of his face.
#include <math.h>
#include <stdint.h>

namespace potlid {

constexpr int CLICKS = 20, THINGS = 10, WAVES = 10, BOSS_HITS = 5, HEARTS = 3;
constexpr int BRONZE = 25, SILVER = 75;            // points; gold is beating the boss
constexpr float LID_R = 32, EDGE = 84, BOSS_R = 60;  // where the lid catches, where food appears, where the boss sits
constexpr float SHARP_S = .2f;                     // a press this close to the lid bounces it back
constexpr float HAND = .5f;                        // turns per second a player must be able to manage
enum : uint16_t { ATE = 1, BLOCKED = 2, BOUNCED = 4, HURT = 8, WAVE = 16, BOSS_HIT = 32, WON = 64, LOST = 128, HEART = 256 };
enum Kind : uint8_t { ROTTEN = 4 };                // 0-3 are the good foods

struct Thing { float a = 0, r = 0, v = 0, w = 0; uint8_t kind = 0; bool on = false, back = false; };  // w: turns per second

inline float apart(float a, float b) { float d = a - b; return fabsf(d - roundf(d)); }

struct World {
  Thing things[THINGS];
  int lid = 0, wave = 0, score = 0, hearts = HEARTS, streak = 0, bossHits = 0;
  bool over = false, won = false;
  float hitA = 0, hitR = 0;  // where the last thing happened, for the sparks
  uint32_t seed = 1;

  void start(uint32_t s) { *this = World(); seed = s; nextWave(); }
  bool boss() const { return wave == WAVES; }
  float lidAt() const { return lid / float(CLICKS); }
  float half() const { return wave < 3 ? .13f : .13f - .007f * (wave - 2); }  // 94 degrees wide, down to 53
  float bossAt() const { return .11f * sinf(bossT * .9f); }
  bool resting() const { return rest > 0; }
  void turn(int clicks) { if (!over) lid += clicks; }

  // Bounces whatever rotten thing is about to land on the lid. A miss needs a moment before the next try.
  uint16_t press() {
    if (over || tired > 0) return 0;
    for (auto &t : things) {
      if (!t.on || t.back || t.kind != ROTTEN || t.r > LID_R + t.v * SHARP_S || apart(t.a, lidAt()) > half()) continue;
      t.back = true; t.v = 150; t.w = 0;
      hitA = t.a; hitR = t.r;
      score += 3; ++streak;
      return BOUNCED;
    }
    tired = .35f;
    return 0;
  }

  uint16_t step(float dt) {
    if (over) return 0;
    uint16_t what = 0;
    tired -= dt; mercy -= dt; clock += dt;
    if (boss()) bossT += dt;
    bool any = false;
    for (auto &t : things) {
      if (!t.on) continue;
      if (t.back) {
        t.r += t.v * dt;
        if (boss()) { float d = bossAt() - t.a; t.a += (d - roundf(d)) * fminf(1, dt * 9); }  // homes in on the boss
        if (boss() && t.r >= BOSS_R - 8) {
          t.on = false; hitA = bossAt(); hitR = BOSS_R;
          score += 5; what |= BOSS_HIT;
          if (++bossHits >= BOSS_HITS) { score += 10 * hearts; over = won = true; return what | WON; }
        } else if (t.r > EDGE + 16) t.on = false;
        else any = true;
        continue;
      }
      t.r -= t.v * dt; t.a += t.w * dt;
      if (t.r > LID_R) { any = true; continue; }
      t.on = false; hitA = t.a; hitR = LID_R;
      bool caught = apart(t.a, lidAt()) <= half();
      if (caught == (t.kind == ROTTEN)) { ++score; ++streak; what |= caught ? BLOCKED : ATE; }
      else {  // rotten got in, or the lid knocked good food away
        what |= HURT; streak = 0; clean = false;
        if (mercy <= 0) { mercy = .8f; if (--hearts <= 0) { over = true; return what | LOST; } }
      }
    }
    if (rest > 0) { rest -= dt; return what; }
    next -= dt;
    if (next <= 0 && left > 0) { if (spawn()) { if (!boss()) --left; next = gap(); } else next = .12f; }
    if (!left && !any) {
      if (clean && hearts < HEARTS) { ++hearts; what |= HEART; }
      nextWave();
      what |= WAVE;
    }
    return what;
  }

 private:
  float rest = 0, next = 0, tired = 0, mercy = 0, bossT = 0, clock = 0;
  int left = 0;
  bool clean = true;

  float rnd() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.f; }
  float speed() const { return boss() ? 46 + bossHits * 4 + fminf(16, bossT * .2f) : 32 + wave * 3.2f; }
  float gap() { return boss() ? 1.15f - bossHits * .07f : fmaxf(.55f, 1.4f - wave * .095f) * (.85f + .3f * rnd()); }
  void nextWave() { ++wave; left = 6 + wave; clean = true; rest = wave == 1 ? 3 : boss() ? 2.4f : 1.5f; next = 0; }

  bool spawn() {  // never asks for something a hand can't do: a new arrival must fit with those already on their way
    Thing *slot = nullptr;
    for (auto &t : things) if (!t.on) { slot = &t; break; }
    if (!slot) return true;
    for (int tries = 0; tries < 8; ++tries) {
      Thing n;
      n.on = true;
      n.kind = rnd() < (boss() ? .72f : wave == 1 ? .5f : .62f) ? uint8_t(ROTTEN) : uint8_t(rnd() * 4);
      n.v = speed() * (.92f + .16f * rnd());
      n.r = EDGE;
      n.a = rnd();
      if (boss() && n.kind == ROTTEN) { n.a = bossAt(); n.r = BOSS_R - 6; n.v *= .62f; }
      float t = (n.r - LID_R) / n.v;
      if (boss() && n.kind == ROTTEN) n.w = (rnd() * 2 - 1) * .34f / t;
      else if (wave >= 5 && rnd() < .3f) n.w = (rnd() < .5f ? -1 : 1) * .16f / t;
      if (fits(n, n.a + n.w * t, t)) { *slot = n; return true; }
    }
    return false;
  }
  bool fits(const Thing &n, float a, float t) const {
    bool bad = n.kind == ROTTEN;
    if (bad && apart(a, lidAt()) - half() * .6f > t * HAND) return false;
    for (auto &o : things) {
      if (!o.on || o.back) continue;
      float ot = (o.r - LID_R) / o.v, away = apart(a, o.a + o.w * ot), dt = fabsf(t - ot);
      bool obad = o.kind == ROTTEN;
      if (bad && obad && away - half() * 1.2f > dt * HAND) return false;
      if (bad != obad && away < half() * 1.7f + .02f && dt < .45f) return false;
    }
    return true;
  }
};

}  // namespace potlid
