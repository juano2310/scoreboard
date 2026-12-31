#include "wireless.h"

#include <stdio.h>
#include <string.h>

namespace wireless {

namespace {

constexpr uint32_t EVERY_MS = 20, LOOK_MS = 2000, ADDED_MS = 3000;
constexpr int GIVE_UP = 25;            // half a second without a good answer: the board is gone

TwoWire *wire = nullptr;
bool here = false;
int bad = 0;
uint32_t nextAt = 0, addedUntil = 0;

ZblPoll state = {};
bool haveSeq = false; uint8_t lastSeq = 0;
struct Press { uint8_t role, press; } presses[8];
int pressCount = 0;
uint8_t pressTotal = 0, pressWhich = 0;

ZblButton list[ZBL_MAX] = {};
int listed = 0;                        // how many of the list are read
bool reading = false; uint8_t readingChange = 0; int readingAt = 0;
bool haveList = false; int lastCount = 0;

// A command waits here until its effect is seen: a damaged one is dropped by the other side.
struct Wish { uint8_t command, a, b; int tries; } wish = {};

bool say(uint8_t command, uint8_t a, uint8_t b) {
  uint8_t d[ZBL_WRITE];
  zbl_command(d, command, a, b);
  wire->beginTransmission((uint8_t)ZBL_ADDR);
  wire->write(d, sizeof d);
  return wire->endTransmission() == 0;
}
bool ask(uint8_t *d) {
  if (wire->requestFrom((uint8_t)ZBL_ADDR, (uint8_t)ZBL_READ) != ZBL_READ) return false;
  for (int i = 0; i < ZBL_READ; i++) d[i] = (uint8_t)wire->read();
  return true;
}

void lose() {
  here = haveSeq = haveList = reading = false;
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

}  // namespace

void begin(TwoWire &bus) { wire = &bus; bad = 0; nextAt = 0; lose(); }

void poll(uint32_t now) {
  if (!wire || (int32_t)(now - nextAt) < 0) return;
  nextAt = now + (here ? EVERY_MS : LOOK_MS);

  if (reading) {                       // the list, one button at a time
    if (readingAt >= state.count || readingAt >= ZBL_MAX) {
      reading = false;
      if (haveList && readingAt > lastCount) addedUntil = now + ADDED_MS;
      listed = lastCount = readingAt; haveList = true;
    } else if (say('D', (uint8_t)readingAt, 0)) {
      uint8_t d[ZBL_READ]; ZblButton b;
      if (ask(d) && zbl_read_button(d, b) && b.index == readingAt) { list[readingAt++] = b; bad = 0; return; }
    }
  }

  uint8_t d[ZBL_READ]; ZblPoll p;
  if (!ask(d) || !zbl_read_poll(d, p)) {
    if (here && ++bad > GIVE_UP) lose();
    return;
  }
  bad = 0;
  if (!here) { here = true; nextAt = now + EVERY_MS; }
  if (p.press != ZBL_NONE) {
    if (!haveSeq || p.seq != lastSeq) {                // not the one that is only repeated
      haveSeq = true; lastSeq = p.seq;
      if (pressCount < 8) presses[pressCount++] = {p.role, p.press};
      pressTotal++; pressWhich = p.index;
    }
    say('A', p.seq, 0);
  }
  if (!haveList || p.change != readingChange) { reading = true; readingAt = 0; readingChange = p.change; }
  state = p;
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
int added(uint32_t now) { return addedUntil && (int32_t)(addedUntil - now) > 0 && listed ? list[listed - 1].role : -1; }

void letIn(int seconds) { wishFor('J', (uint8_t)(seconds < 0 ? 0 : seconds > 180 ? 180 : seconds), 0); }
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
