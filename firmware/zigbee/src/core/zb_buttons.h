// The list of Zigbee buttons, what a radio message from one of them means, and the presses that wait
// for the scoreboard. No hardware in it, so the PC tests cover it.
#pragma once
#include <stdint.h>

#include "zb_frames.h"

// ---- what a message says. data is the ZCL frame: control, number, command, then the rest.
struct ZbMessage { uint8_t press; uint8_t number; int battery; };     // press ZBL_NONE and battery -1: neither
// Sonoff SNZB-01 and SNZB-01P: one press sends Toggle, two On, a long one Off, all to the On/Off cluster.
ZbMessage zb_decode(uint16_t cluster, const uint8_t *data, int n);

// ---- the list
class ZbButtons {
 public:
  void clear();
  void numberFrom(uint8_t n) { seq_ = n; }        // the number of the next event

  // A button came into the network, or came back. mayAdd is set while new ones are let in.
  // Returns its place in the list, or -1 if it is not in it.
  int joined(const uint8_t *ieee, uint16_t address, bool mayAdd);

  // The place of the button with this address, -1 if it is not in the list.
  int find(uint16_t address) const;

  // It pressed. The same message heard twice counts once. Returns true if an event was added.
  bool pressed(int i, uint8_t press, uint8_t number, uint32_t now);
  void battery(int i, int percent);
  void pretend(uint8_t role, uint8_t press, uint32_t now);     // a press without a button, to try the wires

  bool setRole(int i, int role);
  bool forget(int i);                 // its presses count for nothing until it joins again
  bool forgotten(const uint8_t *ieee) const;
  const uint8_t *ieee(int i) const;   // 8 bytes, 0 if there is no such button
  uint16_t address(int i) const;
  int count() const;

  // ---- for the scoreboard
  void run(const uint8_t *command, int n);        // 'A', 'M' and 'D'. 'J' and 'X' need the radio: see want...
  void answer(uint8_t *out, uint8_t joinSeconds, uint32_t now); // ZBL_READ bytes
  int wantJoin();                                 // seconds asked for, -1 for nothing new
  int wantForget();                               // which one, -1 for nothing new

  // ---- kept over a restart
  bool dirty();                       // something worth keeping changed since the last call
  int save(uint8_t *out, int cap) const;
  bool load(const uint8_t *in, int n);

 private:
  enum : uint8_t { FREE = 0, PAIRED = 1, FORGOTTEN = 2 };
  struct Entry { uint8_t ieee[8]; uint16_t address; uint8_t state, role, battery, number; uint32_t heard; };
  struct Event { uint8_t role, press, index; uint32_t at; };
  static const int KEPT = 12;         // more than ZBL_MAX: forgotten ones are remembered, to ignore them
  Entry e_[KEPT];
  Event q_[8]; int qn_;
  uint8_t seq_, change_; int about_, join_, forget_; bool dirty_;

  int place(int i) const;             // place in the list -> place in e_, -1
  int order(int k) const;             // the other way round
  int freeRole() const;
  void drop();
  void touched() { change_++; dirty_ = true; }
};
