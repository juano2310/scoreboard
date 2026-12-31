#include "zb_buttons.h"

#include <string.h>

ZbMessage zb_decode(uint16_t cluster, const uint8_t *d, int n) {
  ZbMessage m = {ZBL_NONE, 0, -1};
  if (!d || n < 3) return m;
  uint8_t control = d[0];
  int at = control & 0x04 ? 3 : 1;                     // a maker's own message carries the maker's number first
  if (n < at + 2) return m;
  m.number = d[at];
  uint8_t command = d[at + 1];
  int type = control & 3;
  if (cluster == 0x0006 && type == 1 && !(control & 0x0C)) {          // a command from a switch, nobody's own
    if (command == 2) m.press = ZBL_SINGLE;
    else if (command == 1) m.press = ZBL_DOUBLE;
    else if (command == 0) m.press = ZBL_LONG;
  } else if (cluster == 0x0001 && type == 0 && (command == 0x0A || command == 0x01)) {
    // attributes: a report is number(2) type value..., an answer has a status before the type
    for (int i = at + 2; i + 3 < n;) {
      uint16_t attribute = (uint16_t)(d[i] | d[i + 1] << 8);
      i += 2;
      if (command == 0x01 && d[i++] != 0) continue;    // it does not have that one
      if (i + 1 >= n || d[i] != 0x20) break;           // the two batteries have are single bytes
      if (attribute == 0x0021 && d[i + 1] != 0xFF) m.battery = d[i + 1] > 200 ? 100 : d[i + 1] / 2;   // half percents
      i += 2;
    }
  }
  return m;
}

void ZbButtons::clear() {
  memset(e_, 0, sizeof e_);
  qn_ = 0; seq_ = 1; change_ = 0; about_ = join_ = forget_ = -1; dirty_ = false;
}

int ZbButtons::place(int i) const {
  if (i < 0) return -1;
  for (int k = 0; k < KEPT; k++) if (e_[k].state == PAIRED && i-- == 0) return k;
  return -1;
}
int ZbButtons::order(int k) const {
  int i = 0;
  for (int j = 0; j < k; j++) if (e_[j].state == PAIRED) i++;
  return i;
}
int ZbButtons::count() const { return order(KEPT); }

// The first button is the left one, the second the right one, the third the bar. After that, left.
int ZbButtons::freeRole() const {
  static const uint8_t want[3] = {ZBL_LEFT, ZBL_RIGHT, ZBL_BAR};
  for (int w = 0; w < 3; w++) {
    bool taken = false;
    for (int k = 0; k < KEPT; k++) taken = taken || (e_[k].state == PAIRED && e_[k].role == want[w]);
    if (!taken) return want[w];
  }
  return ZBL_LEFT;
}

int ZbButtons::joined(const uint8_t *ieee, uint16_t address, bool mayAdd) {
  int k = -1;
  for (int j = 0; j < KEPT; j++) if (e_[j].state != FREE && !memcmp(e_[j].ieee, ieee, 8)) k = j;
  if (k >= 0 && e_[k].state == PAIRED) {
    if (e_[k].address != address) { e_[k].address = address; dirty_ = true; }
    return order(k);
  }
  if (!mayAdd || count() >= ZBL_MAX) return -1;
  for (int j = 0; k < 0 && j < KEPT; j++) if (e_[j].state == FREE) k = j;
  for (int j = 0; k < 0 && j < KEPT; j++) if (e_[j].state == FORGOTTEN) k = j;
  int role = freeRole();
  Entry &e = e_[k];
  memset(&e, 0, sizeof e);
  memcpy(e.ieee, ieee, 8);
  e.address = address; e.role = (uint8_t)role; e.battery = ZBL_NO_BATTERY; e.state = PAIRED;
  touched();
  return order(k);
}

int ZbButtons::find(uint16_t address) const {
  for (int k = 0; k < KEPT; k++) if (e_[k].state == PAIRED && e_[k].address == address) return order(k);
  return -1;
}

bool ZbButtons::pressed(int i, uint8_t press, uint8_t number, uint32_t now) {
  int k = place(i);
  if (k < 0 || press == ZBL_NONE) return false;
  Entry &e = e_[k];
  if (e.heard && e.number == number && now - e.heard < 2000) return false;      // sent again by the radio
  e.number = number; e.heard = now ? now : 1;
  if (e.role == ZBL_OFF || qn_ == 8) return false;
  q_[qn_++] = {e.role, press, (uint8_t)i, now};
  return true;
}

void ZbButtons::pretend(uint8_t role, uint8_t press, uint32_t now) { if (qn_ < 8) q_[qn_++] = {role, press, 0, now}; }

void ZbButtons::drop() {
  for (int j = 1; j < qn_; j++) q_[j - 1] = q_[j];
  qn_--; seq_++;
}

void ZbButtons::battery(int i, int percent) {
  int k = place(i);
  if (k < 0 || percent < 0 || percent > 100 || e_[k].battery == percent) return;
  e_[k].battery = (uint8_t)percent;
  change_++;                                           // not worth a write to flash
}

bool ZbButtons::setRole(int i, int role) {
  int k = place(i);
  if (k < 0 || role < ZBL_LEFT || role > ZBL_OFF) return false;
  if (e_[k].role != role) { e_[k].role = (uint8_t)role; touched(); }
  return true;
}

bool ZbButtons::forget(int i) {
  int k = place(i);
  if (k < 0) return false;
  e_[k].state = FORGOTTEN;
  while (qn_) drop();                                  // the places in the list just moved
  touched();
  return true;
}

bool ZbButtons::forgotten(const uint8_t *ieee) const {
  for (int k = 0; k < KEPT; k++) if (e_[k].state == FORGOTTEN && !memcmp(e_[k].ieee, ieee, 8)) return true;
  return false;
}

const uint8_t *ZbButtons::ieee(int i) const { int k = place(i); return k < 0 ? nullptr : e_[k].ieee; }
uint16_t ZbButtons::address(int i) const { int k = place(i); return k < 0 ? 0xFFFF : e_[k].address; }

void ZbButtons::run(const uint8_t *c, int n) {
  if (!zbl_command_ok(c, n)) return;
  switch (c[0]) {
    case 'A':
      if (qn_ && c[1] == seq_) drop();
      break;
    case 'M': setRole(c[1], c[2]); break;
    case 'D': about_ = c[1]; break;
    case 'J': join_ = c[1]; break;
    case 'X': { int k = place(c[1]); if (k >= 0 && e_[k].ieee[0] == c[2]) forget_ = c[1]; break; }
  }
}

void ZbButtons::answer(uint8_t *out, uint8_t joinSeconds, uint32_t now) {
  while (qn_ && now - q_[0].at > ZBL_STALE_MS) drop();
  int k = place(about_);
  if (about_ >= 0) {
    ZblButton b = {(uint8_t)about_, ZBL_OFF, ZBL_NO_BATTERY, 0};
    if (k >= 0) b = {(uint8_t)about_, e_[k].role, e_[k].battery, (uint16_t)(e_[k].ieee[0] | e_[k].ieee[1] << 8)};
    about_ = -1;
    zbl_button(out, b);
    return;
  }
  ZblPoll p = {seq_, 0, ZBL_NONE, 0, joinSeconds, (uint8_t)count(), change_};
  if (qn_) { p.role = q_[0].role; p.press = q_[0].press; p.index = q_[0].index; }
  zbl_poll(out, p);
}

int ZbButtons::wantJoin() { int v = join_; join_ = -1; return v; }
int ZbButtons::wantForget() { int v = forget_; forget_ = -1; return v; }
bool ZbButtons::dirty() { bool v = dirty_; dirty_ = false; return v; }

// 1, then for each: state, role, address, ieee
int ZbButtons::save(uint8_t *o, int cap) const {
  if (cap < 1 + KEPT * 12) return 0;
  int w = 0;
  o[w++] = 1;
  for (int k = 0; k < KEPT; k++) {
    o[w++] = e_[k].state; o[w++] = e_[k].role;
    o[w++] = (uint8_t)e_[k].address; o[w++] = (uint8_t)(e_[k].address >> 8);
    memcpy(o + w, e_[k].ieee, 8); w += 8;
  }
  return w;
}
bool ZbButtons::load(const uint8_t *in, int n) {
  clear();
  if (n != 1 + KEPT * 12 || in[0] != 1) return false;
  for (int k = 0; k < KEPT; k++) {
    const uint8_t *p = in + 1 + k * 12;
    if (p[0] > FORGOTTEN || p[1] > ZBL_OFF) { clear(); return false; }
    e_[k].state = p[0]; e_[k].role = p[1]; e_[k].address = (uint16_t)(p[2] | p[3] << 8); e_[k].battery = ZBL_NO_BATTERY;
    memcpy(e_[k].ieee, p + 4, 8);
  }
  return true;
}
