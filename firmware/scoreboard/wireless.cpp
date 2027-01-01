#include "wireless.h"

#include <stdio.h>
#include <string.h>

namespace wireless {

namespace {

constexpr uint32_t EVERY_MS = 20, LOOK_MS = 2000, ADDED_MS = 3000;
constexpr int GIVE_UP = 25;            // half a second without a good answer: the board is gone
constexpr int LOOKS = 12;              // tries in a row while it is not found yet, see ask
constexpr int LENGTHS[5] = {ZBL_READ, ZBL_READ, ZBL_READ + 1, 40, ZBL_READ + 1};       // of a read, after 0, 1, 2 ... bad answers

TwoWire *wire = nullptr;
bool here = false;
int bad = 0, looks = 0, length = 0;
uint32_t nextAt = 0, lastPoll = 0, addedUntil = 0;
int addedRole = -1;
int wanted = -1;                       // the role for the next button, see letIn
bool opened = false, shut = false;     // the door was seen open for it; close it after the wish that runs

ZblPoll state = {};
bool haveSeq = false; uint8_t lastSeq = 0;
struct Press { uint8_t role, press; } presses[8];
int pressCount = 0;
uint8_t pressTotal = 0, pressWhich = 0;

ZblButton list[ZBL_MAX] = {};
int listed = 0;                        // how many of the list are read
bool reading = false; uint8_t readingChange = 0; int readingAt = 0;
bool haveList = false; int lastCount = 0;
uint16_t known[ZBL_MAX] = {};          // who was in the list the last time it was read

// A command waits here until its effect is seen: a damaged one is dropped by the other side.
struct Wish { uint8_t command, a, b; int tries; } wish = {};

bool say(uint8_t command, uint8_t a, uint8_t b) {
  uint8_t d[ZBL_WRITE];
  zbl_command(d, command, a, b);
  wire->beginTransmission((uint8_t)ZBL_ADDR);
  wire->write(d, sizeof d);
  return wire->endTransmission() == 0;
}
// When a read goes wrong, bytes can stay behind in the ESP32-C6. They then come before the next answer, whose end
// stays behind, and so on for ever. Reading one byte more puts that right if it is one byte. If it is more, a read
// of more than there can be fails and leaves just one. So after two bad answers the reads have other lengths.
bool ask(uint8_t *d) {
  int n = LENGTHS[length];
  if (wire->requestFrom((uint8_t)ZBL_ADDR, (uint8_t)n) != n) return false;
  for (int i = ZBL_READ; i < n; i++) wire->read();     // what stayed behind comes first
  for (int i = 0; i < ZBL_READ; i++) d[i] = (uint8_t)wire->read();
  return true;
}
bool heard(bool good) { length = good ? 0 : (length + 1) % 5; return good; }

void lose() {
  here = haveSeq = haveList = reading = opened = shut = false;
  wanted = -1;
  listed = pressCount = lastCount = 0; state = {}; wish = {}; addedUntil = 0;
}

bool came_true() {
  switch (wish.command) {
    case 'J': return (state.join > 0) == (wish.a > 0);
    case 'M': return !reading && wish.a < listed && list[wish.a].role == wish.b;
    case 'X': return !reading && !(wish.a < listed && (uint8_t)list[wish.a].address == wish.b);
  }
  return true;
}

void wishFor(uint8_t command, uint8_t a, uint8_t b) { if (here) wish = {command, a, b, 8}; }

// Button i is the one that was waited for.
void welcome(int i) {
  addedRole = list[i].role; addedUntil = lastPoll + ADDED_MS;
  if (wanted < 0) return;
  addedRole = wanted; wanted = -1;
  wishFor('M', (uint8_t)i, (uint8_t)addedRole);
}

// The list is read. A new button is not always the last one: a forgotten one gets its old place back.
void listRead() {
  int fresh = -1;
  for (int i = 0; i < readingAt && haveList && readingAt > lastCount; i++) {
    bool old = false;
    for (int k = 0; k < lastCount; k++) old = old || known[k] == list[i].address;
    if (!old) fresh = i;
  }
  reading = false; haveList = true;
  listed = lastCount = readingAt;
  for (int i = 0; i < listed; i++) known[i] = list[i].address;
  if (fresh >= 0) welcome(fresh);
}

}  // namespace

void begin(TwoWire &bus) { wire = &bus; bad = looks = length = 0; nextAt = 0; lose(); }

void poll(uint32_t now) {
  if (!wire || (int32_t)(now - nextAt) < 0) return;
  if (here || ++looks >= LOOKS) looks = 0;
  nextAt = now + (here || looks ? EVERY_MS : LOOK_MS); lastPoll = now;

  if (reading) {                       // the list, one button at a time
    if (readingAt >= state.count || readingAt >= ZBL_MAX) {
      listRead();
    } else if (say('D', (uint8_t)readingAt, 0)) {
      uint8_t d[ZBL_READ]; ZblButton b;
      if (heard(ask(d) && zbl_read_button(d, b) && b.index == readingAt)) { list[readingAt++] = b; bad = 0; return; }
    }
  }

  uint8_t d[ZBL_READ]; ZblPoll p;
  if (!heard(ask(d) && zbl_read_poll(d, p))) {
    if (here && ++bad > GIVE_UP) lose();
    return;
  }
  bad = 0;
  if (!here) { here = true; nextAt = now + EVERY_MS; }
  if (p.press != ZBL_NONE) {
    if (!haveSeq || p.seq != lastSeq) {                // not the one that is only repeated
      haveSeq = true; lastSeq = p.seq;
      pressTotal++; pressWhich = p.index;
      bool sure = haveList && !reading && p.change == readingChange && p.index < listed;
      if (wanted >= 0 && p.join && sure) { welcome(p.index); shut = true; }
      else if (pressCount < 8) presses[pressCount++] = {p.role, p.press};
    }
    say('A', p.seq, 0);
  }
  if (!haveList || p.change != readingChange) { reading = true; readingAt = 0; readingChange = p.change; }
  state = p;
  if (wanted >= 0) {                                   // nobody came: the choice ends with the countdown
    if (p.join) opened = true;
    else if (opened && !reading) wanted = -1;
  }
  if (shut && !wish.tries) { shut = false; wishFor('J', 0, 0); }
  if (wish.tries > 0) {
    if (came_true() && wish.tries < 8) wish = {};      // asked at least once
    else if (!reading) { wish.tries--; say(wish.command, wish.a, wish.b); }
  }
}

bool found() { return here; }

bool next(uint8_t &role, uint8_t &press) {
  if (!pressCount) return false;
  role = presses[0].role; press = presses[0].press;
  for (int i = 1; i < pressCount; i++) presses[i - 1] = presses[i];
  pressCount--;
  return true;
}

int joinSeconds() { return state.join; }
int joinRole() { return wanted; }
int added(uint32_t now) { return addedUntil && (int32_t)(addedUntil - now) > 0 ? addedRole : -1; }
int freeRole() {
  static const int ORDER[3] = {ZBL_LEFT, ZBL_RIGHT, ZBL_BAR};
  for (int role : ORDER) {
    bool taken = false;
    for (int i = 0; i < listed; i++) taken = taken || list[i].role == role;
    if (!taken) return role;
  }
  return ZBL_LEFT;
}

void letIn(int seconds, int role) {
  if (!here) return;
  wanted = seconds > 0 && role >= ZBL_LEFT && role <= ZBL_RIGHT ? role : -1;
  opened = shut = false;
  wishFor('J', (uint8_t)(seconds < 0 ? 0 : seconds > 180 ? 180 : seconds), 0);
}
void setRole(int i, int role) { if (i >= 0 && i < listed && role >= ZBL_LEFT && role <= ZBL_OFF) wishFor('M', (uint8_t)i, (uint8_t)role); }
void forget(int i) { if (i >= 0 && i < listed) wishFor('X', (uint8_t)i, (uint8_t)list[i].address); }

int json(char *out, int cap) {
  if (cap > 0) out[0] = 0;
  if (!here) return 0;
  int n = snprintf(out, (size_t)cap, "\"zb\":{\"j\":%d,\"n\":%d,\"w\":%d,\"b\":[", state.join, pressTotal, pressWhich);
  for (int i = 0; i < listed && n < cap; i++)
    n += snprintf(out + n, (size_t)(cap - n), "%s[%d,%d,\"%04X\"]", i ? "," : "", list[i].role,
                  list[i].battery == ZBL_NO_BATTERY ? -1 : list[i].battery, list[i].address);
  if (n < cap) n += snprintf(out + n, (size_t)(cap - n), "]}");
  if (n >= cap) { out[0] = 0; return 0; }
  return n;
}

}  // namespace wireless
