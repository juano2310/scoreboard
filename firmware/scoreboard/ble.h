// Bluetooth LE link for the app: remote control, the picture on the display, and firmware updates.
// The first time, the phone or computer asks for the six digits on the display.
#pragma once
#include <stdint.h>

namespace ble {

struct Command { uint8_t bytes[100]; int n; };   // the longest: 'Y' 'N' with a name of 32 and a password of 64

void begin();
bool connected();                     // a phone or computer is linked right now
bool next(Command &c);                // the next command for the game, see sb_link_run, runWireless and net::run
void setStatus(const char *json);     // called often; the app hears about it when it changed
void setNet(const char *json);        // the same for the network, see sb_link_net
void tell(const char *json);          // one message, as an event
void setPicture(const uint8_t *packed, int n);
int pairingCode();                    // 0..999999 while a new phone is pairing, otherwise -1
bool restartWanted();                 // an update is in place: save the game and restart

}  // namespace ble
