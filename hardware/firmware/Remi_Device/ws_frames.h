#pragma once
// WebSocket framing (RFC 6455) for the Gemini connection. The Arduino WebSockets library drops messages over
// 15 KB and Gemini's audio messages can be larger, so this reads frames of any size into a caller's buffer.
// Portable: tested on the computer by test/run.sh.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace ws {

enum Op : uint8_t { Continue = 0, Text = 1, Binary = 2, Close = 8, Ping = 9, Pong = 10 };

// Client frame header (always masked). Returns its length; out needs 14 bytes.
inline size_t header(uint8_t *out, Op op, size_t len, const uint8_t mask[4]) {
  size_t n = 0;
  out[n++] = 0x80 | op;
  if (len < 126) out[n++] = 0x80 | uint8_t(len);
  else if (len < 65536) { out[n++] = 0x80 | 126; out[n++] = uint8_t(len >> 8); out[n++] = uint8_t(len); }
  else {
    out[n++] = 0x80 | 127;
    for (int s = 56; s >= 0; s -= 8) out[n++] = uint8_t(uint64_t(len) >> s);
  }
  memcpy(out + n, mask, 4);
  return n + 4;
}

class Reader {
 public:
  Reader(uint8_t *buffer, size_t capacity) : buf(buffer), cap(capacity) {}
  // Takes the next bytes from the socket and returns how many it used. When ready is true, a whole message
  // (op, data(), size()) is waiting; it stays valid until the next call. failed() means close the connection.
  size_t feed(const uint8_t *in, size_t n, bool &ready) {
    size_t used = 0;
    ready = false;
    if (done) { done = false; if (control) control = false; else len = 0; }
    while (used < n && !bad) {
      if (need) {  // header bytes
        head[have++] = in[used++];
        if (have == 2) {
          uint8_t l = head[1] & 0x7F;
          if (head[1] & 0x80 || head[0] & 0x70) { bad = true; break; }  // servers never mask; no extensions agreed
          need = 2 + (l == 126 ? 2 : l == 127 ? 8 : 0);
        }
        if (have < need) continue;
        uint8_t l = head[1] & 0x7F;
        uint64_t size = l;
        if (l >= 126) { size = 0; for (size_t i = 2; i < need; ++i) size = size << 8 | head[i]; }
        uint8_t code = head[0] & 0x0F;
        fin = head[0] & 0x80;
        control = code >= 8;
        if (control ? (size > 125 || !fin) : (size > cap - len || (code == Continue) != open)) { bad = true; break; }
        if (control) { ctrlOp = Op(code); ctrlLen = 0; }
        else { if (code != Continue) msgOp = Op(code); open = !fin; }
        left = size_t(size);
        need = 0;
      } else {
        size_t k = n - used < left ? n - used : left;
        if (control) { memcpy(ctrl + ctrlLen, in + used, k); ctrlLen += k; }
        else { memcpy(buf + len, in + used, k); len += k; }
        used += k;
        left -= k;
      }
      if (!need && !left) {  // frame complete
        need = 2; have = 0;
        if (control || fin) { done = ready = true; return used; }
      }
    }
    return used;
  }
  Op op() const { return control ? ctrlOp : msgOp; }
  uint8_t *data() { return control ? ctrl : buf; }
  size_t size() const { return control ? ctrlLen : len; }
  bool failed() const { return bad; }

 private:
  uint8_t *buf, head[10], ctrl[125];
  size_t cap, len = 0, ctrlLen = 0, left = 0, have = 0, need = 2;
  Op msgOp = Text, ctrlOp = Ping;
  bool fin = false, control = false, open = false, done = false, bad = false;
};

}  // namespace ws
