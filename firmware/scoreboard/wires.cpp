#include "wires.h"

#include "driver/gpio.h"
#include "src/core/zb_frames.h"

namespace wires {

namespace {

constexpr uint32_t HZ = 50000;                 // slow on purpose: the bus runs on the internal pull-ups
constexpr uint32_t LOOK_MS = 500, LOST_MS = 3000, REST_MS = 5000;
constexpr int STAY = 8;                        // looks to wait for a board that answers but is not found yet
constexpr int EAGER = 20;                      // swaps before it slows down: there may be no board at all

TwoWire *wire = nullptr;
bool swapped = false;
int stayed = 0, swaps = 0;
uint32_t nextAt = 0;

void start() {
  wire->begin(swapped ? PIN_1 : PIN_2, swapped ? PIN_2 : PIN_1, HZ);        // data, clock
  gpio_pullup_en((gpio_num_t)PIN_1);
  gpio_pullup_en((gpio_num_t)PIN_2);
}

bool someone() {
  wire->beginTransmission(BUTTON_BOARD);
  if (wire->endTransmission() == 0) return true;
  wire->beginTransmission((uint8_t)ZBL_ADDR);
  return wire->endTransmission() == 0;
}

}  // namespace

void begin(TwoWire &bus) { wire = &bus; swapped = false; stayed = swaps = 0; nextAt = LOOK_MS; start(); }

bool poll(uint32_t now, bool found) {
  if (!wire) return false;
  if (found) { stayed = swaps = 0; nextAt = now + LOST_MS; return false; }  // one bad answer is no reason to swap
  if ((int32_t)(now - nextAt) < 0) return false;
  nextAt = now + LOOK_MS;
  if (someone() && ++stayed < STAY) return false;
  stayed = 0; swapped = !swapped;
  if (swaps < EAGER) swaps++; else nextAt = now + REST_MS;
  wire->end();
  start();
  return true;
}

int dataPin() { return swapped ? PIN_1 : PIN_2; }

}  // namespace wires
