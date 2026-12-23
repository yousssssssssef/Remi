#include "gfx.h"
#if __has_include(<sdkconfig.h>)
#include <sdkconfig.h>
#include <esp_heap_caps.h>
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace gfx {

#ifdef __XTENSA__
#pragma GCC optimize("O3")  // Arduino builds for size; these loops are most of a frame
#endif

#if defined(CONFIG_IDF_TARGET_ESP32S3)  // plain calloc would pick the PSRAM, which the speech model keeps busy
uint16_t *const fb = static_cast<uint16_t *>(heap_caps_calloc(W * H, sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
#else
uint16_t *const fb = static_cast<uint16_t *>(calloc(W * H, sizeof(uint16_t)));
#endif
static int ox = 0, oy = 0;
static int cx0 = 0, cy0 = 0, cx1 = W, cy1 = H;

void setOrigin(int x, int y) { ox = x; oy = y; }

void setClip(int x0, int y0, int x1, int y1) {
  cx0 = x0 < 0 ? 0 : x0; cy0 = y0 < 0 ? 0 : y0; cx1 = x1 > W ? W : x1; cy1 = y1 > H ? H : y1;
}

uint16_t blend(uint16_t d, uint16_t s, uint8_t a) {
  if (a == 255) return s;
  if (a == 0) return d;
  uint32_t a5 = (a + 4) >> 3;  // 0..32
  uint32_t dw = (d | (uint32_t(d) << 16)) & 0x07E0F81F, sw = (s | (uint32_t(s) << 16)) & 0x07E0F81F;
  uint32_t r = (dw + (((sw - dw) * a5) >> 5)) & 0x07E0F81F;
  return uint16_t(r | (r >> 16));
}

static inline void plot(int x, int y, uint16_t c, uint8_t a) {
  x += ox; y += oy;
  if (x < cx0 || x >= cx1 || y < cy0 || y >= cy1 || !a) return;
  uint16_t &p = fb[y * W + x];
  p = blend(p, c, a);
}

void fill(uint16_t c) {
  uint32_t two = c * 0x10001u, *p = reinterpret_cast<uint32_t *>(fb);
  for (int i = 0; i < W * H / 2; ++i) p[i] = two;
}

// Clipped, in screen coordinates.
static inline void span(int x0, int x1, int y, uint16_t c, uint8_t alpha) {
  if (x0 < cx0) x0 = cx0;
  if (x1 > cx1) x1 = cx1;
  uint16_t *p = fb + y * W + x0, *end = fb + y * W + x1;
  if (alpha == 255) while (p < end) *p++ = c;
  else for (; p < end; ++p) *p = blend(*p, c, alpha);
}

void fillRect(int x, int y, int w, int h, uint16_t c, uint8_t alpha) {
  if (!alpha) return;
  int x0 = x + ox, y0 = y + oy, y1 = y0 + h;
  if (y0 < cy0) y0 = cy0;
  if (y1 > cy1) y1 = cy1;
  for (int yy = y0; yy < y1; ++yy) span(x0, x0 + w, yy, c, alpha);
}

void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c, uint8_t alpha) {
  if (r * 2 > w) r = w / 2;
  if (r * 2 > h) r = h / 2;
  fillRect(x + r, y, w - 2 * r, h, c, alpha);
  fillRect(x, y + r, r, h - 2 * r, c, alpha);
  fillRect(x + w - r, y + r, r, h - 2 * r, c, alpha);
  float out = (r + .5f) * (r + .5f), full = (r - .5f) * (r - .5f);
  for (int cy = 0; cy < r; ++cy)
    for (int cx = 0; cx < r; ++cx) {
      // coverage of the pixel centre against the corner circle, 1px soft edge
      float dx = r - cx - 0.5f, dy = r - cy - 0.5f, d2 = dx * dx + dy * dy;
      if (d2 >= out) continue;
      uint8_t a = d2 <= full ? alpha : uint8_t((r + .5f - sqrtf(d2)) * alpha);
      plot(x + cx, y + cy, c, a);
      plot(x + w - 1 - cx, y + cy, c, a);
      plot(x + cx, y + h - 1 - cy, c, a);
      plot(x + w - 1 - cx, y + h - 1 - cy, c, a);
    }
}

// The pixels a shape can touch, already clipped, in the caller's coordinates. Square roots are slow on the ESP32, so every
// shape below compares squares and only takes a root on its soft one-pixel edge.
struct Box { int x0, y0, x1, y1; };
static Box box(float left, float top, float right, float bottom) {
  int x0 = int(floorf(left - 1)), y0 = int(floorf(top - 1)), x1 = int(ceilf(right + 1)) + 1, y1 = int(ceilf(bottom + 1)) + 1;
  if (x0 < cx0 - ox) x0 = cx0 - ox;
  if (y0 < cy0 - oy) y0 = cy0 - oy;
  if (x1 > cx1 - ox) x1 = cx1 - ox;
  if (y1 > cy1 - oy) y1 = cy1 - oy;
  return {x0, y0, x1, y1};
}
static inline void put(int x, int y, uint16_t c, uint8_t a) {  // inside a Box, so no clipping
  uint16_t &p = fb[(y + oy) * W + x + ox];
  p = blend(p, c, a);
}
static inline float sq(float v) { return v > 0 ? v * v : -1; }

static void disc(float cx, float cy, float rOuter, float rInner, uint16_t c, uint8_t alpha) {
  if (!alpha) return;
  Box b = box(cx - rOuter, cy - rOuter, cx + rOuter, cy + rOuter);
  float out = sq(rOuter + .5f), full = sq(rOuter - .5f), hole = rInner > 0 ? sq(rInner - .5f) : -1, solid = rInner > 0 ? sq(rInner + .5f) : -1;
  for (int y = b.y0; y < b.y1; ++y) {
    float dy = y + .5f - cy, dy2 = dy * dy;
    if (dy2 >= out) continue;
    for (int x = b.x0; x < b.x1; ++x) {
      float dx = x + .5f - cx, d2 = dx * dx + dy2;
      if (d2 >= out) { if (dx > 0) break; continue; }
      if (d2 <= hole) continue;
      if (d2 <= full && d2 >= solid) { put(x, y, c, alpha); continue; }
      float d = sqrtf(d2), cov = rOuter + .5f - d;
      if (rInner > 0) cov = fminf(cov, d - (rInner - .5f));
      if (cov > 0) put(x, y, c, uint8_t((cov >= 1 ? 1.f : cov) * alpha));
    }
  }
}

void fillCircle(float cx, float cy, float r, uint16_t c, uint8_t alpha) { disc(cx, cy, r, 0, c, alpha); }
void ring(float cx, float cy, float r, float width, uint16_t c, uint8_t alpha) { disc(cx, cy, r, r - width, c, alpha); }

void line(float x0, float y0, float x1, float y1, float r, uint16_t c, uint8_t alpha) {
  if (!alpha) return;
  float dx = x1 - x0, dy = y1 - y0, len = dx * dx + dy * dy, inv = len > 0 ? 1 / len : 0, out = sq(r + .5f), full = sq(r - .5f);
  Box b = box(fminf(x0, x1) - r, fminf(y0, y1) - r, fmaxf(x0, x1) + r, fmaxf(y0, y1) + r);
  for (int y = b.y0; y < b.y1; ++y) {
    bool inside = false;
    for (int x = b.x0; x < b.x1; ++x) {
      float px = x + .5f - x0, py = y + .5f - y0, t = clamp01((px * dx + py * dy) * inv);
      px -= t * dx; py -= t * dy;
      float d2 = px * px + py * py;
      if (d2 >= out) { if (inside) break; continue; }  // it's convex: once left, a row is done
      inside = true;
      put(x, y, c, d2 <= full ? alpha : uint8_t(fminf(1, r + .5f - sqrtf(d2)) * alpha));
    }
  }
}

void ellipse(float cx, float cy, float rx, float ry, uint16_t c, uint8_t alpha) {
  if (rx < .3f || ry < .3f || !alpha) return;
  float small = fminf(rx, ry), ix = 1 / rx, iy = 1 / ry, out = sq(1 + .5f / small), full = sq(1 - .5f / small);
  Box b = box(cx - rx, cy - ry, cx + rx, cy + ry);
  for (int y = b.y0; y < b.y1; ++y) {
    float dy = (y + .5f - cy) * iy, dy2 = dy * dy;
    if (dy2 >= out) continue;
    for (int x = b.x0; x < b.x1; ++x) {
      float dx = (x + .5f - cx) * ix, d2 = dx * dx + dy2;
      if (d2 >= out) { if (dx > 0) break; continue; }
      put(x, y, c, d2 <= full ? alpha : uint8_t(fminf(1, (1 - sqrtf(d2)) * small + .5f) * alpha));
    }
  }
}

static float turnOf(float x, float y) {  // atan2f(x, -y) in turns, close enough that no pixel moves
  float a = fabsf(x), b = fabsf(y), hi = fmaxf(a, b);
  if (hi <= 0) return 0;
  float z = fminf(a, b) / hi, z2 = z * z;
  float t = z * (.15915133f + z2 * (-.05293864f + z2 * (.0308034f + z2 * (-.01853087f + z2 * (.00838004f + z2 * -.00189698f)))));
  if (a > b) t = .25f - t;   // measured from straight up, clockwise
  if (y > 0) t = .5f - t;
  return x < 0 ? 1 - t : t;
}

void arc(float cx, float cy, float r, float width, float from, float turns, uint16_t c, uint8_t alpha) {
  turns = clamp01(turns);
  if (turns <= 0 || !alpha) return;
  float out = sq(r + .5f), hole = sq(r - width - .5f);
  Box b = box(cx - r, cy - r, cx + r, cy + r);
  for (int y = b.y0; y < b.y1; ++y)
    for (int x = b.x0; x < b.x1; ++x) {
      float dx = x + .5f - cx, dy = y + .5f - cy, d2 = dx * dx + dy * dy;
      if (d2 > out || d2 < hole) continue;
      float d = sqrtf(d2), cov = clamp01(fminf(r + .5f - d, d - (r - width - .5f)));
      if (turns < 1) {
        float t = turnOf(dx, dy) - from;
        t -= floorf(t);
        cov *= clamp01((turns - t) * 6.2831853f * d + .5f);
      }
      if (cov > 0) put(x, y, c, uint8_t(cov * alpha));
    }
}

void blob(const float (*p)[2], int n, float r, float ink, uint16_t fillC, uint16_t inkC, uint8_t alpha) {
  if (!alpha) return;
  float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, reach = r + ink;
  for (int i = 0; i < n; ++i) { x0 = fminf(x0, p[i][0]); x1 = fmaxf(x1, p[i][0]); y0 = fminf(y0, p[i][1]); y1 = fmaxf(y1, p[i][1]); }
  Box b = box(x0 - reach, y0 - reach, x1 + reach, y1 + reach);
  float ex[8], ey[8], inv[8], out = sq(reach + .5f), full = sq(r - .5f);
  for (int i = 0; i < n; ++i) {
    const float *q = p[(i + 1) % n];
    ex[i] = q[0] - p[i][0]; ey[i] = q[1] - p[i][1];
    float l = ex[i] * ex[i] + ey[i] * ey[i];
    inv[i] = l > 0 ? 1 / l : 0;
  }
  for (int y = b.y0; y < b.y1; ++y) {
    // Where this row crosses the outline itself: everything between is solid, and the distance only grows outside.
    float left = 1e9f, right = -1e9f, my = y + .5f;
    if (n > 2)
      for (int i = 0; i < n; ++i) {
        float a = p[i][1], e = a + ey[i];
        if ((a <= my) == (e <= my)) continue;
        float at = p[i][0] + ex[i] * (my - a) / ey[i];
        left = fminf(left, at); right = fmaxf(right, at);
      }
    int s0 = b.x1, s1 = b.x1;
    if (right > left) {
      s0 = int(ceilf(left - .5f)); s1 = int(floorf(right - .5f)) + 1;
      if (s0 < b.x0) s0 = b.x0;
      if (s1 > b.x1) s1 = b.x1;
      if (s1 > s0) {
        span(s0 + ox, s1 + ox, y + oy, fillC, alpha);
      } else s0 = s1 = b.x1;
    }
    bool inside = false;
    for (int x = b.x0; x < b.x1; ++x) {
      if (x == s0) { x = s1 - 1; inside = true; continue; }
      float best = 1e9f, px = x + .5f;
      for (int i = 0; i < n; ++i) {
        float dx = px - p[i][0], dy = my - p[i][1], t = clamp01((dx * ex[i] + dy * ey[i]) * inv[i]);
        dx -= t * ex[i]; dy -= t * ey[i];
        best = fminf(best, dx * dx + dy * dy);
      }
      if (best >= out) { if (inside) break; continue; }
      inside = true;
      if (best <= full) { put(x, y, fillC, alpha); continue; }
      float d = sqrtf(best), inner = r + .5f - d;
      if (inner < 1) put(x, y, inkC, uint8_t(clamp01(reach + .5f - d) * alpha));
      if (inner > 0) put(x, y, fillC, uint8_t(clamp01(inner) * alpha));
    }
  }
}

void drawMask(const Mask &m, int x, int y, uint16_t c, uint8_t alpha) {
  for (int j = 0; j < m.h; ++j)
    for (int i = 0; i < m.w; ++i) {
      int idx = j * m.w + i;
      uint8_t byte = m.data[idx >> 1];
      uint8_t v = (idx & 1) ? (byte & 15) : (byte >> 4);
      if (v) plot(x + i, y + j, c, uint8_t(v * 17 * alpha / 255));
    }
}

static const Glyph *find(const Font &f, char ch) {
  uint8_t code = uint8_t(ch);
  if (code >= 32 && code - 32 < f.count && f.glyphs[code - 32].code == code) return &f.glyphs[code - 32];  // ASCII fonts
  for (uint16_t i = 0; i < f.count; ++i)
    if (f.glyphs[i].code == uint8_t(ch)) return &f.glyphs[i];
  return nullptr;
}

int textN(const Font &f, int x, int y, const char *s, int len, uint16_t c, uint8_t alpha) {
  int start = x;
  for (int n = 0; n < len && s[n]; ++n) {
    const Glyph *g = find(f, s[n]);
    if (!g) g = find(f, '?');
    if (!g) continue;
    // Glyph bitmaps are positioned relative to the ascent line.
    int gx = x + g->x, gy = y - f.ascent + g->y;
    for (int j = 0; j < g->h; ++j)
      for (int i = 0; i < g->w; ++i) {
        int idx = j * g->w + i;
        uint8_t byte = f.bitmap[g->offset + (idx >> 1)];
        uint8_t v = (idx & 1) ? (byte & 15) : (byte >> 4);
        if (v) plot(gx + i, gy + j, c, uint8_t(v * 17 * alpha / 255));
      }
    x += g->adv;
  }
  return x - start;
}

int text(const Font &f, int x, int y, const char *s, uint16_t c, uint8_t alpha) {
  return textN(f, x, y, s, int(strlen(s)), c, alpha);
}

int textWidth(const Font &f, const char *s, int len) {
  if (len < 0) len = int(strlen(s));
  int w = 0;
  for (int n = 0; n < len && s[n]; ++n) {
    const Glyph *g = find(f, s[n]);
    if (!g) g = find(f, '?');
    if (g) w += g->adv;
  }
  return w;
}

int textCentered(const Font &f, int cx, int y, const char *s, uint16_t c, uint8_t alpha) {
  int w = textWidth(f, s);
  text(f, cx - w / 2, y, s, c, alpha);
  return w;
}

int textRight(const Font &f, int right, int y, const char *s, uint16_t c, uint8_t alpha) {
  int w = textWidth(f, s);
  text(f, right - w, y, s, c, alpha);
  return w;
}

void textFit(const Font &f, int x, int y, int maxW, const char *s, uint16_t c, uint8_t alpha) {
  int len = int(strlen(s));
  if (textWidth(f, s, len) <= maxW) { textN(f, x, y, s, len, c, alpha); return; }
  int dots = textWidth(f, "...");
  while (len > 0 && textWidth(f, s, len) + dots > maxW) --len;
  while (len > 0 && s[len - 1] == ' ') --len;
  int w = textN(f, x, y, s, len, c, alpha);
  text(f, x + w, y, "...", c, alpha);
}

int wrap(const Font &f, const char *s, int maxW, int *starts, int *lens, int maxLines) {
  int lines = 0, i = 0, n = int(strlen(s));
  while (i < n) {
    while (i < n && s[i] == ' ') ++i;
    if (i >= n) break;
    int lineStart = i, lastBreak = -1, j = i;
    while (j < n && s[j] != '\n') {
      if (s[j] == ' ') lastBreak = j;
      if (textWidth(f, s + lineStart, j - lineStart + 1) > maxW) break;
      ++j;
    }
    int end;
    if (j >= n || s[j] == '\n') end = j;
    else if (lastBreak > lineStart) end = lastBreak;
    else end = j > lineStart ? j : lineStart + 1;  // a single word wider than the line: hard break
    if (lines < maxLines) { starts[lines] = lineStart; lens[lines] = end - lineStart; }
    ++lines;
    i = (end < n && s[end] == '\n') ? end + 1 : end;
  }
  return lines;
}

int changes(Rect *out, int max, bool all) {
  constexpr int CELL = 16, COLS = W / CELL;
  static uint32_t seen[H][COLS];
  int n = 0;
  const uint32_t *p = reinterpret_cast<const uint32_t *>(fb);
  for (int y = 0; y < H; ++y) {
    int x0 = COLS, x1 = 0;
    for (int c = 0; c < COLS; ++c) {
      uint32_t h = 2166136261u;
      for (int i = 0; i < CELL / 2; ++i) h = (h ^ *p++) * 0x9E3779B1u, h ^= h >> 15;
      if (h != seen[y][c] || all) { seen[y][c] = h; if (c < x0) x0 = c; x1 = c + 1; }
    }
    if (!x1) continue;
    int l = x0 * CELL, r = x1 * CELL;
    if (n) {  // grow the last area when that sends few unchanged pixels
      Rect &a = out[n - 1];
      int ul = l < a.x ? l : a.x, ur = r > a.x + a.w ? r : a.x + a.w, uh = y + 1 - a.y;
      if (n == max || (ur - ul) * uh <= a.w * a.h + (r - l) + 160) { a = {ul, a.y, ur - ul, uh}; continue; }
    }
    out[n++] = {l, y, r - l, 1};
  }
  return n;
}

float clamp01(float t) { return t < 0 ? 0 : (t > 1 ? 1 : t); }
float easeOut(float t) { t = clamp01(t); float u = 1 - t; return 1 - u * u * u; }
float easeInOut(float t) {
  t = clamp01(t);
  return t < .5f ? 4 * t * t * t : 1 - powf(-2 * t + 2, 3) / 2;
}

}  // namespace gfx
