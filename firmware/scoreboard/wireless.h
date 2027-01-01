// Wireless buttons: talks to the Zigbee board (firmware/zigbee) on the same four wires as the button
// board. Without that board nothing here does anything.
#pragma once
#include <Wire.h>
#include <stdint.h>

#include "src/core/zb_frames.h"

namespace wireless {

void begin(TwoWire &bus);
void poll(uint32_t now);               // call every 10 ms

bool found();                          // the Zigbee board answers
bool next(uint8_t &role, uint8_t &press);      // the next press, see ZBL_ in zb_frames.h
int joinSeconds();                     // how long a new button may still join, 0 = closed
int added(uint32_t now);               // for a moment after one joined: its role. Otherwise -1

// 0 stops. The one that joins gets this role, or the first free one. With a role, a press of a button that
// is already known gives it that role instead, and nobody else is let in.
void letIn(int seconds, int role = -1);
int joinRole();                        // the role that waits for a button, or -1
int freeRole();                        // the first one no button has: left, right, bar. Then left again
void setRole(int i, int role);
void forget(int i);

// For the app: "zb":{"j":join seconds,"n":presses so far,"w":which pressed last,"b":[[role,battery,"address"],...]}
// Empty without a Zigbee board. Battery is -1 until the button has said it.
int json(char *out, int cap);

}  // namespace wireless
