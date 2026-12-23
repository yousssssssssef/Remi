// Checks for the parts of the voice firmware that can run on a computer: WebSocket framing and Arabic text.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "arabic.h"
#include "gfx.h"
#include "voice_text.h"
#include "ws_frames.h"

using Bytes = std::vector<uint8_t>;

static void frame(Bytes &out, int first, const std::string &body) {  // an unmasked server frame
  out.push_back(uint8_t(first));
  size_t n = body.size();
  if (n < 126) out.push_back(uint8_t(n));
  else if (n < 65536) { out.push_back(126); out.push_back(n >> 8); out.push_back(n & 255); }
  else { out.push_back(127); for (int s = 56; s >= 0; s -= 8) out.push_back(uint8_t(uint64_t(n) >> s)); }
  out.insert(out.end(), body.begin(), body.end());
}

static std::vector<std::string> readAll(const Bytes &in, size_t step, bool &failed, size_t cap = 200000) {
  std::vector<uint8_t> buf(cap);
  ws::Reader r(buf.data(), buf.size());
  std::vector<std::string> got;
  for (size_t at = 0; at < in.size() && !r.failed();) {
    size_t n = std::min(step, in.size() - at);
    for (size_t used = 0; used < n && !r.failed();) {
      bool ready;
      used += r.feed(in.data() + at + used, n - used, ready);
      if (ready) got.push_back(std::to_string(r.op()) + ":" + std::string((char *)r.data(), r.size()));
    }
    at += n;
  }
  failed = r.failed();
  return got;
}

static void testFrames() {
  std::string big(100000, 'x'), mid(300, 'y');
  Bytes in;
  frame(in, 0x81, "hello");
  frame(in, 0x82, big);         // larger than the Arduino library accepts
  frame(in, 0x01, "one ");      // fragmented, with a ping in the middle
  frame(in, 0x89, "p");
  frame(in, 0x80, mid);
  frame(in, 0x81, "");
  frame(in, 0x88, std::string("\x03\xE8", 2));
  std::vector<std::string> want = {"1:hello", "2:" + big, "9:p", "1:one " + mid, "1:", "8:" + std::string("\x03\xE8", 2)};
  for (size_t step : {size_t(1), size_t(7), size_t(2048), in.size()}) {
    bool failed;
    assert(readAll(in, step, failed) == want && !failed);
  }
  bool failed;
  Bytes tooBig; frame(tooBig, 0x81, big);
  assert(readAll(tooBig, 512, failed, 1000).empty() && failed);
  Bytes huge = {0x82, 127, 255, 255, 255, 255, 255, 255, 255, 255};
  assert(readAll(huge, 1, failed).empty() && failed);
  Bytes masked = {0x81, 0x81, 0, 0, 0, 0, 'a'};
  assert(readAll(masked, 1, failed).empty() && failed);
  Bytes orphan; frame(orphan, 0x80, "a");
  assert(readAll(orphan, 1, failed).empty() && failed);
  uint8_t h[14], mask[4] = {1, 2, 3, 4};
  assert(ws::header(h, ws::Text, 5, mask) == 6 && h[0] == 0x81 && h[1] == 0x85 && h[5] == 4);
  assert(ws::header(h, ws::Text, 5000, mask) == 8 && h[1] == 0xFE && h[2] == 0x13 && h[3] == 0x88);
  assert(ws::header(h, ws::Text, 70000, mask) == 14 && h[1] == 0xFF && h[7] == 1 && h[8] == 0x11 && h[9] == 0x70);
}

static std::vector<std::string> wrap(const char *s, bool &rtl, int w = 112) {
  static char lines[100][voice::LINE_BYTES];
  int n = voice::visualLines(s, w, 16, lines, 100, rtl);
  for (int i = 0; i < n; ++i) assert(voice::unicodeWidth(lines[i], 16) <= w);
  return std::vector<std::string>(lines, lines + n);
}

static void testArabic() {
  bool rtl;
  assert(wrap("hello there", rtl) == std::vector<std::string>{"hello there"} && !rtl);
  // seen-lam-alef-meem: seen initial, lam-alef final ligature, meem isolated; drawn right to left
  assert(wrap("\u0633\u0644\u0627\u0645", rtl) == std::vector<std::string>{"\uFEE1\uFEFC\uFEB3"} && rtl);
  // beh-yeh-teh: initial, medial, final
  assert(wrap("\u0628\u064A\u062A", rtl)[0] == "\uFE96\uFEF4\uFE91");
  // vowel marks are dropped, numbers and Latin words keep their own order, brackets mirror
  assert(wrap("\u0628\u064E 25 g (\u0628)", rtl, 200)[0] == "(\uFE8F) 25 g \uFE8F");
  assert(wrap("Try \u0628\u064A\u062A now", rtl, 200)[0] == "Try \uFE96\uFEF4\uFE91 now" && !rtl);
  assert(wrap("one two three four five six seven eight nine ten", rtl).size() > 2);
  assert(wrap("Supercalifragilisticexpialidocious", rtl).size() > 1);
  assert(wrap("", rtl).empty());
  assert(!wrap("bad \xFF\xE2 utf8 \xF0", rtl).empty());
}

// The screen only gets what changed, so a missed pixel would stay wrong until the next change there.
static void testChanges() {
  static uint16_t panel[gfx::W * gfx::H];
  gfx::Rect areas[24];
  auto send = [&](bool all = false) {
    int n = gfx::changes(areas, 24, all), sent = 0;
    assert(n <= 24);
    for (int i = 0; i < n; ++i) {
      const gfx::Rect &r = areas[i];
      assert(r.x >= 0 && r.y >= 0 && r.w > 0 && r.h > 0 && r.x + r.w <= gfx::W && r.y + r.h <= gfx::H);
      for (int y = r.y; y < r.y + r.h; ++y) memcpy(panel + y * gfx::W + r.x, gfx::fb + y * gfx::W + r.x, r.w * 2);
      sent += r.w * r.h;
    }
    assert(!memcmp(panel, gfx::fb, sizeof panel));
    return sent;
  };
  gfx::fill(0x1234);
  assert(send(true) == gfx::W * gfx::H);
  assert(send() == 0);
  gfx::fb[5 * gfx::W + 70] ^= 1;
  assert(send() == 16);
  srand(7);
  for (int k = 0; k < 500; ++k) {
    for (int i = rand() % 60; i >= 0; --i) gfx::fillRect(rand() % 128, rand() % 160, 1 + rand() % 30, 1 + rand() % 9, uint16_t(rand()), uint8_t(rand()));
    send();
  }
}

int main() {
  testChanges();
  testFrames();
  testArabic();
  puts("voice firmware checks passed");
}
