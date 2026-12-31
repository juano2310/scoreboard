#include "zb_frames.h"

uint8_t zbl_crc(const uint8_t *d, int n) {
  uint8_t c = 0x5A;                   // not 0: a bus that reads all zeros must not pass
  for (int i = 0; i < n; i++) {
    c ^= d[i];
    for (int k = 0; k < 8; k++) c = (uint8_t)(c & 0x80 ? c << 1 ^ 0x07 : c << 1);
  }
  return c;
}

void zbl_command(uint8_t *o, uint8_t command, uint8_t a, uint8_t b) {
  o[0] = command; o[1] = a; o[2] = b; o[3] = zbl_crc(o, 3);
}
int zbl_command_ok(const uint8_t *in, int n) { return n == ZBL_WRITE && in[3] == zbl_crc(in, 3); }

void zbl_poll(uint8_t *o, const ZblPoll &p) {
  o[0] = 'E'; o[1] = p.seq; o[2] = (uint8_t)(p.role | p.press << 4); o[3] = p.index;
  o[4] = p.join; o[5] = p.count; o[6] = p.change; o[7] = zbl_crc(o, 7);
}
int zbl_read_poll(const uint8_t *in, ZblPoll &p) {
  if (in[0] != 'E' || in[7] != zbl_crc(in, 7)) return 0;
  p.seq = in[1]; p.role = in[2] & 15; p.press = in[2] >> 4; p.index = in[3];
  p.join = in[4]; p.count = in[5]; p.change = in[6];
  return 1;
}

void zbl_button(uint8_t *o, const ZblButton &b) {
  o[0] = 'D'; o[1] = b.index; o[2] = b.role; o[3] = b.battery;
  o[4] = (uint8_t)b.address; o[5] = (uint8_t)(b.address >> 8); o[6] = 0; o[7] = zbl_crc(o, 7);
}
int zbl_read_button(const uint8_t *in, ZblButton &b) {
  if (in[0] != 'D' || in[7] != zbl_crc(in, 7)) return 0;
  b.index = in[1]; b.role = in[2]; b.battery = in[3]; b.address = (uint16_t)(in[4] | in[5] << 8);
  return 1;
}
