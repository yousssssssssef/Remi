#include "remi.h"
#include <math.h>
#include "gfx.h"

using namespace gfx;

namespace remi {

const char *const OUTFIT_NAMES[OUTFITS] = {"Just the hat", "Round glasses", "Bow tie", "Cool shades", "Star chef", "Golden crown"};

namespace {

constexpr float CX = 340.6f, CY = 276.6f, FEET = 592;  // units of the original drawing (assets/vectors/mascot.svg)
constexpr uint16_t PANEL = rgb(0xFCE070), GLASS_C = rgb(0xFFEFA0);

struct Face {
  float open = 1, happy = 0;          // eyes: how open, and how much they turn into smiling arcs
  float smile = 1, wide = 1, jaw = 0;  // mouth: curve (-1..1), width, how open
  float browY = 0, browTilt = 0, browSkew = 0;  // lift, worried(+)/focused(-) angle, one brow up
  float x = 0, y = 0;                 // where the eyes point
  float tilt = 0;                     // head tilt
};

// Hands: where they are (drawing units) and which way they point (0 = up, clockwise). The left one holds the spoon.
struct Arms { float lx = 118, ly = 395, la = -.06f, rx = 556, ry = 372, ra = .35f; };

Face face, want;
Arms arms;
Act doing = Act::None;
float knob = 0, knobTo = 0, hat = 0, hatV = 0;
float px = 64, py = 80, ps = .15f, vx = 0, vy = 0, vs = 0, tx = 64, ty = 80, ts = .15f;
float bodyA = 1, bodyT = 1, fromX = 64, fromY = 80;
float squash = 0, squashV = 0, level = 0, hopPower = 0;
Mood baseMood = Mood::Calm, nowMood = Mood::Calm;
uint32_t moodUntil = 0, lookUntil = 0, blinkAt = 2000, blinkEnd = 0, waveAt = 0, hopAt = 0, hopLen = 0, last = 0, clockMs = 0;
int wears = 0;
uint32_t seed = 2463534242u;

float rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (seed >> 8) / 16777216.f; }

Face faceFor(Mood m, uint32_t now) {
  Face f;
  switch (m) {
    case Mood::Calm: f.smile = .8f; break;
    case Mood::Happy: f.happy = 1; f.smile = 1.2f; f.browY = 5; break;
    case Mood::Excited: f.open = 1.12f; f.smile = 1.2f; f.jaw = .8f; f.browY = 9; break;
    case Mood::Listening: f.open = 1.15f; f.smile = .5f; f.wide = .6f; f.browY = 8; f.tilt = .1f; break;
    case Mood::Thinking: f.open = .9f; f.smile = .1f; f.wide = .5f; f.browSkew = 9; f.x = .9f; f.y = -.9f; f.tilt = -.07f; break;
    case Mood::Talking: f.smile = .9f; f.jaw = .12f + .9f * level; f.wide = .85f; f.browY = 3 + 4 * level; break;
    case Mood::Focused: f.open = .85f; f.smile = .5f; f.wide = .8f; f.browTilt = -4; f.browY = -3; f.y = .5f; break;
    case Mood::Sleepy: f.open = .45f; f.smile = .4f; f.wide = .6f; f.browY = -4; break;
    case Mood::Asleep: f.open = 0; f.smile = .3f; f.wide = .45f; f.browY = -5; f.jaw = .1f + .08f * sinf(now / 900.f); break;
    case Mood::Worried: f.open = 1.05f; f.smile = -.7f; f.wide = .7f; f.browTilt = 8; f.browY = 4; break;
    case Mood::Surprised: f.open = 1.25f; f.smile = .1f; f.wide = .4f; f.jaw = .75f; f.browY = 14; break;
    case Mood::Wink: f.smile = 1.2f; f.browSkew = 7; f.tilt = .08f; break;
    case Mood::Dizzy: f.smile = -.3f; f.wide = .8f; f.jaw = .25f; f.tilt = .16f * sinf(now / 130.f); break;
    case Mood::Love: f.smile = 1.3f; f.jaw = .4f; f.browY = 8; f.tilt = .06f * sinf(now / 260.f); break;
  }
  return f;
}

struct Draw {  // face coordinates: mascot units around the middle of the face
  float s, sy, co, si;
  uint8_t a;
  float X(float x, float y) const { return px + (x * s) * co - (y * sy) * si; }
  float Y(float x, float y) const { return py + (x * s) * si + (y * sy) * co; }
  void stroke(float x0, float y0, float x1, float y1, float r, uint16_t c) const {
    line(X(x0, y0), Y(x0, y0), X(x1, y1), Y(x1, y1), fmaxf(.55f, r * s), c, a);
  }
  void dot(float x, float y, float rx, float ry, uint16_t c) const { ellipse(X(x, y), Y(x, y), rx * s, ry * sy, c, a); }
  void curve(float cx, float cy, float w, float depth, float r, uint16_t c, int n = 8) const {
    for (int i = 0; i < n; ++i) {
      float p = 2.f * i / n - 1, q = 2.f * (i + 1) / n - 1;
      stroke(cx + p * w, cy + depth * (1 - p * p), cx + q * w, cy + depth * (1 - q * q), r, c);
    }
  }
};

void heart(const Draw &d, float x, float y, float r, uint16_t c) {
  d.dot(x - r * .48f, y - r * .3f, r * .56f, r * .56f, c);
  d.dot(x + r * .48f, y - r * .3f, r * .56f, r * .56f, c);
  for (int i = 0; i < 5; ++i) d.stroke(x - r * (.72f - i * .17f), y + r * i * .2f, x + r * (.72f - i * .17f), y + r * i * .2f, r * .22f, c);
}

void drawFace(const Draw &d, uint32_t now) {
  const Face &f = face;
  bool blink = now < blinkEnd && nowMood != Mood::Love && nowMood != Mood::Dizzy;
  for (int side = -1; side <= 1; side += 2) {
    float ex = side * 41.f + f.x * 7, ey = -6 + f.y * 6;
    if (nowMood == Mood::Love) { heart(d, ex, ey, 23 + 3 * sinf(now / 120.f), PINK); continue; }
    if (nowMood == Mood::Dizzy) {  // little spirals
      for (int i = 0; i < 14; ++i) {
        float t0 = i * .75f + now * .012f, t1 = t0 + .75f, r0 = 2 + i * 1.4f, r1 = r0 + 1.4f;
        d.stroke(ex + r0 * cosf(t0), ey + r0 * sinf(t0), ex + r1 * cosf(t1), ey + r1 * sinf(t1), 3, COBALT);
      }
      continue;
    }
    float open = blink ? 0 : f.open;
    if (nowMood == Mood::Wink && side > 0) { d.curve(ex, ey + 6, 18, -13, 4.5f, COBALT, 6); continue; }
    if (f.happy > .5f) { d.curve(ex, ey + 9, 20, -20 * f.happy, 5, COBALT, 6); continue; }
    if (open < .15f) { d.curve(ex, ey + 9, 19, 5, 4.2f, COBALT, 4); continue; }
    float ry = 21 * open;
    d.dot(ex, ey + 21 - ry, 18, ry, COBALT);
    d.stroke(ex - 21, ey + 19, ex + 21, ey + 18, 3.2f, COBALT);  // lower lid, as in the original drawing
    if (open > .35f) d.dot(ex - 6 + f.x * 4, ey + 21 - ry * 1.45f + f.y * 3, 6.5f, 6.5f * fminf(1, open), PANEL);
  }
  for (int side = -1; side <= 1; side += 2) {  // brows
    float bx = side * 48.f + f.x * 4, by = -46 - f.browY - (side > 0 ? f.browSkew : 0), in = f.browTilt * -side;
    if (nowMood == Mood::Dizzy) by -= 6;
    for (int i = 0; i < 4; ++i) {
      float p = i / 2.f - 1, q = (i + 1) / 2.f - 1;
      d.stroke(bx + p * 17, by - 7 * (1 - p * p) - in * p, bx + q * 17, by - 7 * (1 - q * q) - in * q, 3.8f, COBALT);
    }
  }
  float mx = 2 + f.x * 5, my = 40 + f.y * 3, w = 36 * f.wide;
  if (f.jaw > .06f) {  // open mouth: a bowl with a tongue
    float h = 30 * f.jaw, top = my + 2;
    d.dot(mx, top + h * .5f, w * .72f, h * .62f + 4, COBALT);
    if (h > 9) d.dot(mx, top + h * .82f, w * .42f, h * .26f, PINK);
    if (f.wide > .7f) d.curve(mx, my - 2, w * .9f, 7 * f.smile, 4, COBALT);
  } else {
    d.curve(mx, my, w, 17 * f.smile, 4.3f, COBALT);
    if (f.smile > .6f) d.stroke(mx - w - 4, my + 4, mx - w + 4, my - 5, 3.4f, COBALT);  // dimple
  }
  if (f.happy > .4f || nowMood == Mood::Love)
    for (int side = -1; side <= 1; side += 2) d.dot(side * 62.f, 26, 11, 7, rgb(0xF59AA8));
}

void drawOutfit(const Draw &d) {
  float gx = face.x * 7, gy = -6 + face.y * 6;
  if (wears == 1)
    for (int side = -1; side <= 1; side += 2) {
      ring(d.X(side * 41.f + gx, gy), d.Y(side * 41.f + gx, gy), 32 * d.s, fmaxf(1, 5 * d.s), PINK, d.a);
      if (side < 0) d.stroke(-9 + gx, gy - 4, 9 + gx, gy - 4, 3, PINK);
    }
  if (wears == 3) {
    d.stroke(-66 + gx, gy - 13, 66 + gx, gy - 14, 5, INK);
    for (int side = -1; side <= 1; side += 2) {
      d.dot(side * 40.f + gx, gy + 2, 30, 22, INK);
      d.stroke(side * 40.f - 12 + gx, gy - 6, side * 40.f - 2 + gx, gy + 6, 3, WHITE);
    }
  }
  if (bodyA < .5f) return;  // the rest is worn on the body
  if (wears == 2)
    for (int side = -1; side <= 1; side += 2) {
      for (int i = 0; i < 6; ++i) d.stroke(4 + side * i * 7.f, 124 - i * 3, 4 + side * i * 7.f, 124 + i * 3, 4, PINK);
      if (side > 0) d.dot(4, 124, 9, 9, PINK_TEXT);
    }
  if (wears == 4)
    for (int k = 0; k < 5; ++k) {  // a gold star on the chef's hat
      float t = k * 1.2566f - 1.5708f, x = 5, y = -165;
      d.stroke(x, y, x + 24 * cosf(t), y + 24 * sinf(t), 7, PINK);
    }
  if (wears == 5)
    for (int pass = 0; pass < 2; ++pass) {  // a crown round the chef's hat: outline, then gold
      static const float P[7][2] = {{-86, -126}, {-88, -178}, {-52, -146}, {-24, -190}, {6, -146}, {42, -178}, {38, -126}};
      float grow = pass ? 0 : 7;
      uint16_t c = pass ? LEMON : COBALT;
      for (int i = 0; i < 6; ++i) d.stroke(P[i][0], P[i][1], P[i + 1][0], P[i + 1][1], 8 + grow, c);
      for (int i = 0; i < 3; ++i) d.stroke(-82, -124 - i * 9, 34, -124 - i * 9, 7 + grow, c);
      if (pass) for (int i = 0; i < 3; ++i) d.dot(-58 + i * 34.f, -134, 7, 7, PINK);
    }
}

Arms armsFor(Mood m, uint32_t now) {
  Arms a;
  float t = now / 1000.f;
  switch (m) {
    case Mood::Happy: a = {112, 362, -.16f, 560, 306, .22f}; break;
    case Mood::Excited: a = {108, 312 + 16 * sinf(t * 13), -.3f, 566, 256 - 16 * sinf(t * 13), .18f}; break;
    case Mood::Listening: a = {126, 420, -.03f, 508, 262, -.5f}; break;          // a hand behind his ear
    case Mood::Thinking: a = {118, 402, -.06f, 414, 384, -.75f}; break;          // a hand on his chin
    case Mood::Talking: a = {116, 392 - 20 * level, -.1f, 556 + 10 * sinf(t * 4), 352 - 60 * level, .3f + .25f * sinf(t * 5)}; break;
    case Mood::Focused: a = {120, 404, -.04f, 552, 424, .8f}; break;
    case Mood::Sleepy: a = {132, 446, -.3f, 540, 470, 1.9f}; break;
    case Mood::Asleep: a = {140, 470, -.75f, 528, 492, 2.6f}; break;
    case Mood::Worried: a = {124, 420, .02f, 478, 356, -.8f}; break;             // a hand on his cheek
    case Mood::Surprised: a = {104, 340, -.34f, 566, 262, .1f}; break;
    case Mood::Wink: a = {116, 376, -.12f, 552, 312, .1f}; break;
    case Mood::Dizzy: a = {112 + 14 * sinf(t * 7), 380, -.4f, 566, 372 + 20 * cosf(t * 7), .9f}; break;
    case Mood::Love: a = {116, 366, -.12f, 428, 424, -1.f}; break;               // a hand on his heart
    default: break;
  }
  if (doing == Act::Stir) { a.lx = 62 + 26 * sinf(t * 4.2f); a.ly = 172 + 10 * cosf(t * 4.2f); a.la = -2.3f - .12f * sinf(t * 4.2f); }
  if (doing == Act::Point) { a.rx = 580; a.ry = 344 + 8 * sinf(t * 3); a.ra = 1.35f; }
  if (doing == Act::Catch) { a.lx = 116; a.ly = 246; a.la = -.3f; a.rx = 566; a.ry = 246; a.ra = .3f; }
  if (doing == Act::Show) { a.lx = 92; a.ly = 392 + 8 * sinf(t * 3); a.la = -1.35f; }
  return a;
}

struct Body {  // the original drawing, redrawn with lines that stay bold on a small screen
  Draw d;
  float ink;       // outline, pixels
  uint16_t halo;   // around his arms on dark pages, where cobalt would disappear
  bool haloOn, fine;

  void shape(const float (*u)[2], int n, float r, uint16_t c, float w = 1) const {
    float p[8][2];
    for (int i = 0; i < n; ++i) { p[i][0] = d.X(u[i][0] - CX, u[i][1] - CY); p[i][1] = d.Y(u[i][0] - CX, u[i][1] - CY); }
    blob(p, n, r * d.s, ink * w, c, COBALT, d.a);
  }
  void disc(float x, float y, float r, uint16_t c, float w = 1) const { const float u[1][2] = {{x, y}}; shape(u, 1, r, c, w); }
  void stroke(float x0, float y0, float x1, float y1, float r, uint16_t c, float grow = 0) const {
    line(d.X(x0 - CX, y0 - CY), d.Y(x0 - CX, y0 - CY), d.X(x1 - CX, y1 - CY), d.Y(x1 - CX, y1 - CY), r * d.s + grow, c, d.a);
  }

  void trunk() const {
    static const float PLUG[4][2] = {{312, 560}, {398, 556}, {388, 580}, {306, 582}};
    static const float SIDE[7][2] = {{198, 220}, {242, 176}, {452, 176}, {476, 520}, {438, 552}, {238, 560}, {218, 542}};
    static const float FRONT[4][2] = {{260, 190}, {441, 190}, {462, 506}, {272, 512}};
    static const float GLASS[4][2] = {{264, 202}, {434, 201}, {444, 376}, {274, 379}};
    if (fine) shape(PLUG, 4, 6, WHITE);
    shape(SIDE, 7, 6, WHITE);
    shape(FRONT, 4, 24, PANEL);
    if (fine) shape(GLASS, 4, 12, GLASS_C, .75f);
    float kx = 368, ky = 455;
    disc(kx, ky, 47, PANEL);
    disc(kx, ky, 27, WHITE, .8f);
    stroke(kx + 26 * sinf(knob), ky - 26 * cosf(knob), kx + 40 * sinf(knob), ky - 40 * cosf(knob), 5, COBALT, .2f);  // turns with the real one
    if (fine) { stroke(276, 420, 292, 420, 8, COBALT); disc(440, 418, 9, PINK, .6f); }
  }
  void chefHat() const {
    float h = hat * 60;
    const float band[4][2] = {{252, 160}, {380, 160}, {374 + h, 112}, {250 + h, 112}};
    const float puff[3][3] = {{238 + h * 1.5f, 98, 44}, {306 + h * 2, 74, 56}, {374 + h * 1.5f, 92, 42}};
    shape(band, 4, 5, WHITE);
    for (auto &p : puff) disc(p[0], p[1], p[2], WHITE);
    const float fill[4][2] = {{252 + h, 100}, {306 + h * 2, 78}, {366 + h, 98}, {312 + h, 140}};
    float q[4][2];
    for (int i = 0; i < 4; ++i) { q[i][0] = d.X(fill[i][0] - CX, fill[i][1] - CY); q[i][1] = d.Y(fill[i][0] - CX, fill[i][1] - CY); }
    blob(q, 4, 8 * d.s, 0, WHITE, WHITE, d.a);
    if (fine) { stroke(276 + h, 112, 290 + h, 120, 3, COBALT, .15f); stroke(340 + h, 118, 352 + h, 110, 3, COBALT, .15f); }
  }
  void arm(float sx, float sy, float hx, float hy) const {
    float mx = (sx + hx) / 2, my = fmaxf(sy, hy) + 26;  // the elbow hangs
    for (int pass = haloOn ? 0 : 1; pass < 2; ++pass) {
      float px = sx, py = sy;
      for (int i = 1; i <= 6; ++i) {
        float t = i / 6.f, u = 1 - t, x = u * u * sx + 2 * u * t * mx + t * t * hx, y = u * u * sy + 2 * u * t * my + t * t * hy;
        stroke(px, py, x, y, 9, pass ? COBALT : halo, pass ? .5f : 1.5f);
        px = x; py = y;
      }
    }
  }
  void openHand(float x, float y, float ang, bool right) const {
    static const float FINGER[5][2] = {{-1.25f, 42}, {-.42f, 54}, {-.04f, 60}, {.33f, 56}, {.7f, 47}};  // thumb first
    float m = right ? 1 : -1;
    for (int pass = 0; pass < 2; ++pass) {
      float grow = pass ? 0 : ink;
      uint16_t c = pass ? WHITE : COBALT;
      for (auto &f : FINGER) { float t = ang + m * f[0]; stroke(x, y, x + f[1] * sinf(t), y - f[1] * cosf(t), 10, c, grow); }
      stroke(x, y, x + 6 * sinf(ang), y - 6 * cosf(ang), 25, c, grow);
    }
  }
  void spoon(float x, float y, float ang, uint32_t now, uint16_t steam) const {
    float ux = sinf(ang), uy = -cosf(ang);
    const float handle[2][2] = {{x - ux * 96, y - uy * 96}, {x + ux * 110, y + uy * 110}};
    const float bowl[2][2] = {{x + ux * 146, y + uy * 146}, {x + ux * 184, y + uy * 184}};
    const float dip[2][2] = {{x + ux * 150, y + uy * 150}, {x + ux * 182, y + uy * 182}};
    shape(handle, 2, 9, WHITE);
    shape(bowl, 2, 40, WHITE);
    if (fine) shape(dip, 2, 22, rgb(0xDCE3FA), 0);
    if (!fine || uy > -.6f) return;
    for (int k = 0; k < 2; ++k) {  // steam
      float phase = now / 700.f + k * 2.4f, bx = x + ux * 184 - 22 + k * 40, by = y + uy * 184 - 62 - k * 10, px = 0, py = 0;
      for (int i = 0; i <= 5; ++i) {
        float X = bx + 11 * sinf(phase + i * 1.15f), Y = by - i * 12;
        if (i) line(d.X(px - CX, py - CY), d.Y(px - CX, py - CY), d.X(X - CX, Y - CY), d.Y(X - CX, Y - CY), .75f, steam, uint8_t(d.a * (1 - i / 6.5f)));
        px = X; py = Y;
      }
    }
  }
  void fist(float x, float y) const { disc(x, y, 27, WHITE); if (fine) { stroke(x - 14, y - 7, x + 10, y - 9, 2, COBALT, .2f); stroke(x - 14, y + 7, x + 10, y + 6, 2, COBALT, .2f); } }
};

}  // namespace

void place(float x, float y, float size, bool body) {
  px = tx = fromX = x; py = ty = fromY = y; ps = ts = size; vx = vy = vs = 0; bodyA = bodyT = body;
}

void go(float x, float y, float size, bool body) {
  if (fabsf(tx - x) < .5f && fabsf(ty - y) < .5f && fabsf(ts - size) < .001f) { bodyT = body; return; }
  float far = fabsf(x - tx) + fabsf(y - ty);
  tx = x; ty = y; ts = size; bodyT = body;
  if (far > 14) hop(fminf(1.2f, far / 50));
}

void base(Mood m) { baseMood = m; }
void feel(Mood m, uint32_t ms) { nowMood = m; moodUntil = clockMs + ms; }
void look(float x, float y, uint32_t ms) { want.x = x; want.y = y; lookUntil = clockMs + ms; }
void wave() { waveAt = clockMs ? clockMs : 1; }
void hop(float power) { hopAt = clockMs; hopLen = 300; hopPower = power; squashV -= 2.2f * power; }  // dips before he leaves the ground
void act(Act a) { doing = a; }
void turnKnob(int clicks) { knobTo += clicks * .5236f; hatV -= clicks * 1.1f; }
void mouth(float l) { level += (l - level) * .5f; }
void outfit(int which) { wears = which; }
float x() { return px; }
float y() { return py; }

void update(uint32_t now) {
  float dt = last ? fminf(.05f, (now - last) / 1000.f) : .016f;
  last = clockMs = now;
  if (moodUntil && int32_t(now - moodUntil) >= 0) moodUntil = 0;
  if (!moodUntil) nowMood = baseMood;
  if (int32_t(now - lookUntil) >= 0) {  // glance around, coming back to you often
    bool you = rnd() < .45f;
    want.x = you ? 0 : rnd() * 1.6f - .8f; want.y = you ? 0 : rnd() * .9f - .4f;
    lookUntil = now + 900 + uint32_t(rnd() * 2600);
  }
  if (now >= blinkAt) {
    blinkEnd = now + 120;
    blinkAt = rnd() < .18f ? now + 260 : now + 2200 + uint32_t(rnd() * 3200);  // now and then a double blink
  }
  Face f = faceFor(nowMood, now);
  float kf = 1 - expf(-dt / .06f), ke = 1 - expf(-dt / .035f);
  auto mix = [&](float &v, float t) { v += (t - v) * kf; };
  mix(face.open, f.open); mix(face.happy, f.happy); mix(face.smile, f.smile); mix(face.wide, f.wide);
  mix(face.browY, f.browY); mix(face.browTilt, f.browTilt); mix(face.browSkew, f.browSkew); mix(face.tilt, f.tilt);
  face.jaw += (f.jaw - face.jaw) * ke;
  face.x += ((f.x != 0 ? f.x : want.x) - face.x) * ke;
  face.y += ((f.y != 0 ? f.y : want.y) - face.y) * ke;
  // Springs: position and size overshoot a little, the body squashes when he lands. Stepped finely so slow frames stay stable.
  for (int i = 0; i < 4; ++i) {
    float h = dt / 4;
    vx += ((tx - px) * 170 - vx * 21) * h; px += vx * h;
    vy += ((ty - py) * 170 - vy * 21) * h; py += vy * h;
    vs += ((ts - ps) * 190 - vs * 20) * h; ps += vs * h;
    squashV += (-squash * 320 - squashV * 13) * h; squash += squashV * h;
    hatV += ((-vx * .0016f - hat) * 210 - hatV * 9) * h; hat = fmaxf(-.4f, fminf(.4f, hat + hatV * h));  // the hat arrives a moment later
  }
  if (hopAt && now - hopAt >= hopLen) { hopAt = 0; squashV += 3.4f * hopPower; }  // landing
  bodyA += (bodyT - bodyA) * (1 - expf(-dt / .07f));
  Arms g = armsFor(nowMood, now);
  uint32_t w = now - waveAt;
  if (waveAt && w < 1500) { g.rx = 560; g.ry = 284; g.ra = .15f + .5f * sinf(w / 1500.f * 6.2831853f * 3.5f); }
  else waveAt = 0;
  float kh = 1 - expf(-dt / .07f);
  arms.lx += (g.lx - arms.lx) * kh; arms.ly += (g.ly - arms.ly) * kh; arms.la += (g.la - arms.la) * kh;
  arms.rx += (g.rx - arms.rx) * kh; arms.ry += (g.ry - arms.ry) * kh; arms.ra += (g.ra - arms.ra) * (waveAt ? 1 - expf(-dt / .03f) : kh);
  knob += (knobTo - knob) * (1 - expf(-dt / .05f));
}

void draw(uint16_t bg) {
  uint32_t now = clockMs;
  float keepY = py;
  if (hopAt) py -= sinf(3.14159f * fminf(1, float(now - hopAt) / hopLen)) * 16 * hopPower;
  bool asleep = nowMood == Mood::Asleep;
  float breath = (asleep ? .022f : .010f) * sinf(now / (asleep ? 900.f : 620.f));
  float sq = fmaxf(-.2f, fminf(.2f, squash)) - breath;
  float lean = fmaxf(-.3f, fminf(.3f, vx * .0011f)) + face.tilt * (bodyA > .5f ? .55f : 1);
  float sx = ps * (1 + sq * .6f), sy = ps * (1 - sq);
  py += (FEET - CY) * ps * sq * (bodyA > .5f ? 1 : 0);  // squash towards his feet
  Body handOver{};
  bool over = false;
  if (bodyA > .03f) {
    uint8_t a = uint8_t(255 * clamp01(bodyA));
    float shadowY = ty + (FEET - CY) * ps;
    ellipse(px, shadowY, 105 * ps, 14 * ps, blend(bg, INK, 60), a);
    bool dark = bg == COBALT || bg == rgb(0x0B1030);
    bool front = arms.rx < 500;  // a hand on his face goes over the body, the rest behind it
    Body b{{sx, sy, cosf(lean), sinf(lean), a}, fmaxf(1.15f, 7.5f * ps), WHITE, dark, ps > .09f};
    if (!front) { b.arm(478, 418, arms.rx, arms.ry); b.openHand(arms.rx, arms.ry, arms.ra, true); }
    b.trunk();
    b.chefHat();
    if (front) handOver = b;
    b.arm(222, 424, arms.lx, arms.ly);
    if (doing == Act::Catch || doing == Act::Show) b.openHand(arms.lx, arms.ly, arms.la, false);
    else { b.spoon(arms.lx, arms.ly, arms.la, now, bg == PAPER || bg == WHITE ? COBALT : WHITE); b.fist(arms.lx, arms.ly); }
    over = front;
  }
  if (bodyA < .97f) ellipse(px, py - 1, 92 * ps, 86 * ps, PANEL, uint8_t(255 * (1 - clamp01(bodyA))));  // his face stays readable on any header colour
  // On the body the face is drawn a little larger than life, so feelings read from across the kitchen.
  float grow = 1 + .16f * bodyA;
  Draw d{sx * grow, sy * grow, cosf(lean), sinf(lean), 255};
  drawFace(d, now);
  drawOutfit(d);
  if (over) { handOver.arm(478, 418, arms.rx, arms.ry); handOver.openHand(arms.rx, arms.ry, arms.ra, true); }
  py = keepY;
}

}  // namespace remi
