#pragma once
#include <stddef.h>
#include <stdint.h>

// Copies text from the server into a fixed buffer the screen can draw: Arabic stays, accents and curly punctuation
// become plain letters, anything else is dropped. Never cuts a letter in half.
inline void cleanText(char *dst, size_t n, const char *src) {
  static const char LATIN[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";  // U+00C0..U+00FF
  size_t o = 0;
  for (const uint8_t *s = (const uint8_t *)src; *s;) {
    char one[2] = {0, 0};
    const char *rep = one;
    int len = *s >= 0xF0 ? 4 : *s >= 0xE0 ? 3 : *s >= 0xC0 ? 2 : 1;
    for (int i = 1; i < len; ++i) if ((s[i] & 0xC0) != 0x80) { len = i; break; }  // broken text: skip what's there
    if (*s < 0x80) one[0] = char(*s == '\t' || *s == '\r' ? ' ' : *s);
    else if (len == 2 && *s >= 0xD8 && *s <= 0xDB) {  // Arabic
      if (o + 2 >= n) break;
      dst[o++] = char(s[0]); dst[o++] = char(s[1]);
    }
    else if (len == 2 && *s == 0xC3) one[0] = LATIN[s[1] - 0x80];
    else if (len == 2 && *s == 0xC2 && s[1] == 0xA0) one[0] = ' ';
    else if (len == 2 && *s == 0xC2 && s[1] == 0xB0) rep = " deg";
    else if (len == 2 && *s == 0xC2 && s[1] >= 0xBC && s[1] <= 0xBE) rep = s[1] == 0xBC ? "1/4" : s[1] == 0xBD ? "1/2" : "3/4";
    else if (len == 3 && s[0] == 0xE2 && s[1] == 0x80) {
      if (s[2] == 0x93 || s[2] == 0x94) rep = "-";
      else if (s[2] == 0x98 || s[2] == 0x99) rep = "'";
      else if (s[2] == 0x9C || s[2] == 0x9D) rep = "\"";
      else if (s[2] == 0xA6) rep = "...";
    }
    s += len;
    size_t k = 0;
    while (rep[k]) ++k;
    if (o + k >= n) break;
    for (size_t i = 0; i < k; ++i) dst[o++] = rep[i];
  }
  dst[o] = 0;
}
