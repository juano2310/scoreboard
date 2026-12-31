// The two signal wires of the driver board's 4-pin GPIO connector, shared by the button board and the
// Zigbee board. Pin 1 (GPIO45) is the clock and pin 2 (GPIO46) the data, the order of the headers on the
// button board, so a straight cable fits. When nobody answers, the two are swapped and tried again: a
// cable wired the other way round, or button board v2, works as well.
#pragma once
#include <Wire.h>
#include <stdint.h>

namespace wires {

constexpr int PIN_1 = 45, PIN_2 = 46;
constexpr uint8_t BUTTON_BOARD = 0x41;         // the PCA9536. The Zigbee board is ZBL_ADDR

void begin(TwoWire &bus);
bool poll(uint32_t now, bool found);           // call every 10 ms. found: one of the boards answers. True: just swapped
int dataPin();

}  // namespace wires
