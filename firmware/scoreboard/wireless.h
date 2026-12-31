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

void letIn(int seconds);               // 0 stops
void setRole(int i, int role);
void forget(int i);

// For the app: "zb":{"j":join seconds,"n":presses so far,"w":which pressed last,"b":[[role,battery,"address"],...]}
// Empty without a Zigbee board. Battery is -1 until the button has said it.
int json(char *out, int cap);

}  // namespace wireless
