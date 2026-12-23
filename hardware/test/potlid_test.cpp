// Plays Pot Lid with made-up players, to check that it is fair, hard, and always ends.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "potlid.h"
using namespace potlid;

struct Player { float clicksPerSec, reactS, bounce; };  // bounce: how often they try a sharp press
struct Result { int score, wave; bool won; float secs; };

static Result play(Player p, uint32_t seed) {
  World g; g.start(seed);
  uint32_t r = seed * 77 + 5;
  auto rnd = [&] { r = r * 1664525u + 1013904223u; return (r >> 8) / 16777216.f; };
  float s = 0, hand = 0, seen[THINGS] = {}; bool tries[THINGS] = {}; float when[THINGS] = {};
  for (; !g.over && s < 900; s += .02f) {
    hand = fminf(1, hand + p.clicksPerSec * .02f);
    const Thing *soon = nullptr; float best = 9;
    for (int i = 0; i < THINGS; ++i) {
      const Thing &t = g.things[i];
      if (!t.on || t.back) { seen[i] = 0; continue; }
      if (!seen[i]) { tries[i] = rnd() < p.bounce; when[i] = .1f + (rnd() - .5f) * .3f; }  // up to 50 ms outside the window
      seen[i] += .02f;
      float left = (t.r - LID_R) / t.v;
      if (seen[i] < p.reactS) continue;
      if (t.kind == ROTTEN && tries[i] && left < when[i]) { tries[i] = false; g.press(); }
      if (t.on && !t.back && t.kind == ROTTEN && left < best) { best = left; soon = &t; }
    }
    int go = 0;
    if (soon) { float d = soon->a + soon->w * best - g.lidAt(); d -= roundf(d); if (fabsf(d) > .03f) go = d > 0 ? 1 : -1; }
    if (!go || best > .4f)  // out of the way of good food
      for (auto &t : g.things)
        if (t.on && !t.back && t.kind != ROTTEN && (t.r - LID_R) / t.v < .4f && (t.r - LID_R) / t.v < best) {
          float d = g.lidAt() - (t.a + t.w * (t.r - LID_R) / t.v); d -= roundf(d);
          if (fabsf(d) < g.half() + .03f) go = d >= 0 ? 1 : -1;
        }
    if (go && hand >= 1) { g.turn(go); hand = 0; }
    g.step(.02f);
    assert(g.hearts >= 0 && g.hearts <= HEARTS && g.wave <= WAVES);
  }
  return {g.score, g.wave, g.won, s};
}

int main() {
  struct { const char *name; Player p; int won = 0, silver = 0, bronze = 0; float score = 0, wave = 0, secs = 0; } who[] = {
      {"asleep", {0, 9, 0}}, {"beginner", {6, .6f, 0}}, {"decent", {10, .4f, .3f}}, {"good", {14, .25f, .7f}}, {"expert", {20, .15f, 1}}};
  constexpr int N = 400;
  for (auto &w : who) {
    for (int i = 0; i < N; ++i) {
      Result r = play(w.p, i * 7919 + 1);
      w.won += r.won; w.silver += r.score >= SILVER; w.bronze += r.score >= BRONZE; w.score += r.score; w.wave += r.wave; w.secs += r.secs;
      assert(r.secs < 900 || w.p.bounce == 0);  // it always ends for anyone who fights back
    }
    printf("%-9s bronze %3d%%  silver %3d%%  gold %3d%%  score %5.1f  wave %4.1f  %4.0f s\n", w.name, w.bronze * 100 / N, w.silver * 100 / N, w.won * 100 / N, w.score / N, w.wave / N, w.secs / N);
  }
#ifndef TUNING
  assert(who[0].bronze == 0 && who[1].won == 0);          // no free medals
  assert(who[4].won > N * 6 / 10);                        // it can be beaten
  assert(who[3].won > who[2].won && who[2].won < N / 4);  // and gold takes practice
#endif
  // A press only bounces something rotten, close, and behind the lid.
  World g; g.start(1);
  for (auto &t : g.things) t.on = false;
  g.things[0].on = true; g.things[0].kind = ROTTEN; g.things[0].v = 40; g.things[0].r = LID_R + 20;
  assert(g.press() == 0);
  g.step(.4f); g.things[0].r = LID_R + 4;
  g.turn(10); assert(g.press() == 0); g.step(.01f);
  g.turn(-10); for (int i = 0; i < 40; ++i) { g.things[0].r = LID_R + 4; g.step(.01f); }
  assert(g.press() == BOUNCED && g.score == 3 && g.things[0].back);
  puts("Pot Lid rules passed");
}
