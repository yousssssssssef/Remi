// The camera's packets: a picture must arrive whole, and any damage must be noticed.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <vector>
#include "cam_link.h"

static CamGot receive(const std::vector<uint8_t> &sent, std::vector<uint8_t> &got, int lose, int harm) {
  static CamPacket p;
  uint16_t next = 0;
  got.assign(sent.size(), 0);
  for (uint16_t seq = 0; seq < camPacketCount(sent.size()); ++seq) {
    camFill(p, 7, true, sent.data(), sent.size(), seq);
    if (seq == lose) continue;
    if (seq == harm) p.data[p.size / 2] ^= 4;
    CamGot r = camCheck(p, 7, next, got.size());
    if (r != CamGot::More && r != CamGot::Done) return r;
    memcpy(got.data() + size_t(next++) * sizeof p.data, p.data, p.size);
    if (r == CamGot::Done) return r;
  }
  return CamGot::More;  // still waiting: the caller times out
}

int main() {
  assert(camCrc((const uint8_t *)"123456789", 9) == 0xCBF43926);  // the standard CRC-32
  std::vector<uint8_t> got;
  for (size_t n : {size_t(1), size_t(4079), size_t(4080), size_t(4081), size_t(38400), size_t(300001)}) {
    std::vector<uint8_t> photo(n);
    for (size_t i = 0; i < n; ++i) photo[i] = uint8_t(i * 31 + (i >> 8));
    assert(receive(photo, got, -1, -1) == CamGot::Done && got == photo);
    int last = camPacketCount(n) - 1;
    for (int bad : {0, last / 2, last}) {
      assert(receive(photo, got, bad, -1) != CamGot::Done);
      assert(receive(photo, got, -1, bad) == CamGot::Broken);
    }
  }
  static CamPacket p;
  camFill(p, 7, true, nullptr, 0, 0); assert(camCheck(p, 7, 0, 0) == CamGot::Done);     // hello
  assert(camCheck(p, 8, 0, 0) == CamGot::Skip);                                           // an older answer
  camFill(p, 7, false, nullptr, 0, 0); assert(camCheck(p, 7, 0, 0) == CamGot::Refused);  // no picture
  std::vector<uint8_t> frame(8192);
  camFill(p, 7, true, frame.data(), frame.size(), 1);
  assert(camCheck(p, 7, 1, 4081) == CamGot::Broken);  // valid CRC, larger than allocated
  assert(camCheck(p, 7, 1, 9000) == CamGot::Broken);  // shrinking mid-frame
  memset(&p, 0xFF, sizeof p); assert(camCheck(p, 7, 0, 0) == CamGot::Broken);
  puts("camera link checks passed");
}
