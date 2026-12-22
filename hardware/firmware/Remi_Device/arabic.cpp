#include "arabic.h"
#include <stdint.h>
#include "voice_text.h"

namespace voice {
namespace {

constexpr int MAX_LINE = 64;  // code points per line; 112 px never holds more

uint32_t decode(const char *&s) {
  uint8_t c = uint8_t(*s++);
  if (c < 0x80) return c;
  int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
  if (!n) return '?';
  uint32_t v = c & ((1 << (6 - n)) - 1);
  while (n--) {
    if ((uint8_t(*s) & 0xC0) != 0x80) return '?';  // also stops at the terminator
    v = (v << 6) | (uint8_t(*s++) & 0x3F);
  }
  if (v == 0x2018 || v == 0x2019) return '\'';
  if (v == 0x201C || v == 0x201D) return '"';
  if (v == 0x2013 || v == 0x2014) return '-';
  if (v == 0xA0) return ' ';
  return v;
}

int encode(uint32_t c, char *out) {
  if (c < 0x80) { out[0] = char(c); return 1; }
  if (c < 0x800) { out[0] = char(0xC0 | c >> 6); out[1] = char(0x80 | (c & 0x3F)); return 2; }
  out[0] = char(0xE0 | c >> 12); out[1] = char(0x80 | (c >> 6 & 0x3F)); out[2] = char(0x80 | (c & 0x3F));
  return 3;
}

bool isArabic(uint32_t c) { return (c >= 0x600 && c <= 0x65F) || (c >= 0x66E && c <= 0x6EF) || (c >= 0xFB50 && c <= 0xFEFC); }
bool isDigit(uint32_t c) { return (c >= '0' && c <= '9') || (c >= 0x660 && c <= 0x669); }
bool isLatin(uint32_t c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || isDigit(c); }
bool isMark(uint32_t c) { return c >= 0x64B && c <= 0x65F; }  // vowel marks: dropped, they don't fit at this size

// Presentation Forms-B follow the alphabet's order: forms per letter are 1 (hamza), 2 (joins only to the
// letter before) or 4 (joins on both sides), laid out isolated, final, initial, medial.
int forms(uint32_t c, uint32_t &isolated) {
  static const uint8_t COUNT[] = {1, 2, 2, 2, 2, 4, 2, 4, 2, 4, 4, 4, 4, 4, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 4, 4,  // 0621..063A
                                  4, 4, 4, 4, 4, 4, 4, 2, 2, 4};                                                 // 0641..064A
  int i = c >= 0x621 && c <= 0x63A ? int(c - 0x621) : c >= 0x641 && c <= 0x64A ? int(c - 0x641) + 26 : -1;
  if (i < 0) return 0;
  isolated = 0xFE80;
  for (int k = 0; k < i; ++k) isolated += COUNT[k];
  return COUNT[i];
}

bool joinsNext(uint32_t c) { uint32_t iso; return c == 0x640 || forms(c, iso) == 4; }
bool joinsPrev(uint32_t c) { uint32_t iso; return c == 0x640 || forms(c, iso) >= 2; }

int shape(const uint32_t *in, int n, uint32_t *out) {
  uint32_t clean[MAX_LINE];
  int m = 0, o = 0;
  for (int i = 0; i < n; ++i)
    if (!isMark(in[i])) clean[m++] = in[i];
  for (int i = 0; i < m; ++i) {
    uint32_t c = clean[i], iso;
    bool prev = i > 0 && joinsNext(clean[i - 1]) && joinsPrev(c);
    if (c == 0x644 && i + 1 < m) {  // lam + alef draw as one glyph
      uint32_t a = clean[i + 1], lig = a == 0x622 ? 0xFEF5 : a == 0x623 ? 0xFEF7 : a == 0x625 ? 0xFEF9 : a == 0x627 ? 0xFEFB : 0;
      if (lig) { out[o++] = lig + prev; ++i; continue; }
    }
    int k = forms(c, iso);
    if (!k) { out[o++] = c; continue; }
    bool next = k == 4 && i + 1 < m && joinsPrev(clean[i + 1]);
    out[o++] = iso + (next ? (prev ? 3 : 2) : (prev ? 1 : 0));
  }
  return o;
}

void reverse(uint32_t *a, int from, int to) {
  for (--to; from < to; ++from, --to) { uint32_t t = a[from]; a[from] = a[to]; a[to] = t; }
}

// Shapes one logical line and writes it in drawing order.
void visual(const uint32_t *in, int n, bool rtl, char *out) {
  uint32_t s[MAX_LINE];
  int m = shape(in, n, s);
  for (int i = 0; i < m;) {  // in RTL text flip Latin/number runs back; in LTR text flip the Arabic runs
    auto inRun = [&](uint32_t c) { return rtl ? isLatin(c) : isArabic(c); };
    if (!inRun(s[i])) { ++i; continue; }
    int last = i;
    for (int k = i; k < m && (rtl ? !isArabic(s[k]) : !isLatin(s[k])); ++k)
      if (inRun(s[k])) last = k;  // spaces and punctuation inside a run stay with it
    reverse(s, i, last + 1);
    i = last + 1;
  }
  if (rtl) {
    reverse(s, 0, m);
    for (int i = 0; i < m; ++i) s[i] = s[i] == '(' ? ')' : s[i] == ')' ? '(' : s[i];
  }
  int o = 0;
  for (int i = 0; i < m && o + 4 < LINE_BYTES; ++i) o += encode(s[i], out + o);
  out[o] = 0;
}

}  // namespace

int visualLines(const char *text, int maxW, int size, char (*lines)[LINE_BYTES], int maxLines, bool &rtl) {
  rtl = false;
  for (const char *p = text; *p;) {  // direction of the first letter
    uint32_t c = decode(p);
    if (isArabic(c)) { rtl = true; break; }
    if (isLatin(c) && !isDigit(c)) break;
  }
  uint32_t line[MAX_LINE], word[MAX_LINE];
  int n = 0, w = 0, count = 0;
  char probe[LINE_BYTES];
  auto flush = [&] {
    if (n && count < maxLines) visual(line, n, rtl, lines[count++]);
    n = 0;
  };
  auto fits = [&](const uint32_t *a, int len) { visual(a, len, rtl, probe); return unicodeWidth(probe, size) <= maxW; };
  auto place = [&] {  // moves the finished word onto the line, or starts a new one
    if (!w) return;
    if (n && n + 1 + w <= MAX_LINE) {
      uint32_t both[MAX_LINE];
      for (int i = 0; i < n; ++i) both[i] = line[i];
      both[n] = ' ';
      for (int i = 0; i < w; ++i) both[n + 1 + i] = word[i];
      if (fits(both, n + 1 + w)) {
        n += 1 + w;
        for (int i = 0; i < n; ++i) line[i] = both[i];
        w = 0;
        return;
      }
    }
    flush();
    for (int i = 0; i < w; ++i) {  // a word wider than the screen breaks mid-word
      line[n++] = word[i];
      if (n > 1 && !fits(line, n)) { --n; flush(); line[n++] = word[i]; }
    }
    w = 0;
  };
  for (const char *p = text; *p;) {
    uint32_t c = decode(p);
    if (c == '\n' || c == ' ' || c == '\t' || c == '\r') { place(); if (c == '\n') flush(); continue; }
    if (c < 32 || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069)) continue;
    word[w++] = c;
    if (w == MAX_LINE) place();
  }
  place();
  flush();
  return count;
}

}  // namespace voice
