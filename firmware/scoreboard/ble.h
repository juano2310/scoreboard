// Bluetooth LE link for the app: remote control, the picture on the display, and firmware updates.
// The first time, the phone or computer asks for the six digits on the display.
#pragma once
#include <stdint.h>

namespace ble {

struct Command { uint8_t bytes[4]; int n; };

void begin();
bool connected();                     // a phone or computer is linked right now
bool next(Command &c);                // the next command for the game, see sb_link_run
void setStatus(const char *json);     // called often; the app hears about it when it changed
void setPicture(const uint8_t *packed, int n);
int pairingCode();                    // 0..999999 while a new phone is pairing, otherwise -1
bool restartWanted();                 // an update is in place: save the game and restart

}  // namespace ble
