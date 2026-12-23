// How the wired camera talks to Remi. Remi_Device and Remi_Cam_Wired each hold this file: keep both the same (a test checks).
// Remi sends 2 bytes at 115200 baud: a letter and a request number. The camera answers over SPI with 4096-byte packets.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

constexpr int CAM_SPI_HZ = 10000000;  // lower it to 5 MHz if the log shows lost packets
constexpr char CAM_HELLO = 'H', CAM_PREVIEW = 'P', CAM_PHOTO = 'J', CAM_AGAIN = 'A';  // A: send the last picture again

struct CamPacket {
  uint16_t magic;
  uint8_t id, ok;    // the request number; ok = 0 when the camera couldn't take the picture
  uint32_t total;    // bytes in the whole picture
  uint16_t seq, size;
  uint32_t crc;      // of everything before it, and the data
  uint8_t data[4080];
};
static_assert(sizeof(CamPacket) == 4096, "packets are 4096 bytes");
constexpr uint16_t CAM_MAGIC = 0x5243;

inline uint32_t camCrc(const uint8_t *p, size_t n, uint32_t crc = 0) {
  static const uint32_t T[16] = {0, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
                                 0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c};
  crc = ~crc;
  while (n--) { crc ^= *p++; crc = crc >> 4 ^ T[crc & 15]; crc = crc >> 4 ^ T[crc & 15]; }
  return ~crc;
}
inline uint32_t camPacketCrc(const CamPacket &p) { return camCrc(p.data, p.size, camCrc((const uint8_t *)&p, offsetof(CamPacket, crc))); }

inline uint16_t camPacketCount(size_t total) { return total ? uint16_t((total + sizeof(CamPacket::data) - 1) / sizeof(CamPacket::data)) : 1; }
inline void camFill(CamPacket &p, uint8_t id, bool ok, const uint8_t *picture, size_t total, uint16_t seq) {
  size_t at = size_t(seq) * sizeof p.data, left = total - at;
  p.magic = CAM_MAGIC; p.id = id; p.ok = ok; p.total = uint32_t(total); p.seq = seq;
  p.size = uint16_t(left < sizeof p.data ? left : sizeof p.data);
  if (p.size) memcpy(p.data, picture + at, p.size);
  p.crc = camPacketCrc(p);
}

enum class CamGot { Skip, More, Done, Broken, Refused };  // Skip: noise or an older answer. Broken: ask again
// Checks one packet before the caller copies its data. `next` starts at 0. The caller makes room for `total` bytes when next is 0.
inline CamGot camCheck(const CamPacket &p, uint8_t id, uint16_t next, size_t expectedTotal) {
  if (p.magic != CAM_MAGIC || p.size > sizeof p.data || p.crc != camPacketCrc(p)) return CamGot::Broken;
  if (p.id != id) return CamGot::Skip;
  if (!p.ok) return CamGot::Refused;
  if (next && p.total != expectedTotal) return CamGot::Broken;  // first packet fixed the buffer size
  if (p.seq != next || p.seq >= camPacketCount(p.total)) return CamGot::Broken;
  size_t at = size_t(p.seq) * sizeof p.data;
  bool last = p.seq + 1 == camPacketCount(p.total);
  if (p.size != (last ? p.total - at : sizeof p.data)) return CamGot::Broken;
  return last ? CamGot::Done : CamGot::More;
}
