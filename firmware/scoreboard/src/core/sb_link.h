// What the app and the scoreboard say to each other about the game: the messages in words, and the
// commands. No hardware in it, so the PC tests cover it. ble.cpp carries it over Bluetooth, and the
// app's side is app/lib/services/board_ble.dart.
#pragma once
#include <stdint.h>

// The state of the game and the settings as JSON. more is put in as it is, for example "zb":{...}, or 0.
// Returns the length, 0 if it does not fit.
int sb_link_status(char *out, int cap, const char *board, const char *version, int buttons, const char *more);

// One sport as JSON, no longer than longest: its note is left out first.
int sb_link_sport(int i, char *out, int cap, int longest);

// One screen saver as JSON.
int sb_link_saver(int i, char *out, int cap);

// The network as JSON: the state (NET_ in net.h), its name, and the place the weather is for.
int sb_link_net(char *out, int cap, int state, const char *ssid, const char *place);

// Runs a command. Returns 1 if it is one of these:
//   'T' button            a short press: 0 left, 1 bar, 2 right
//   'H' button            a long press
//   'S' sport             choose a sport and start a new game
//   'G'                   new game
//   'N'                   end the period
//   'O' option choice     one of the sport's own options
//   'W'                   swap sides
//   'C' set               colours
//   'L' 0..3              brightness
//   'V' saver             choose a screen saver
//   'D' 0..3              when it starts, see sb_saver_wait
//   'F' 0..3              how time and temperature are written, see sb_units
//   'A'                   show the screen saver now
int sb_link_run(const uint8_t *command, int n, uint32_t now_ms);
