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

// Runs a command. Returns 1 if it is one of these:
//   'T' button            a short press: 0 left, 1 bar, 2 right
//   'H' button            a long press
//   'S' sport             choose a sport and start a new game
//   'G'                   new game
//   'N'                   end the period
//   'O' option choice     one of the sport's own options
//   'W'                   swap sides
//   'C' 0..3              colours
//   'L' 0..3              brightness
int sb_link_run(const uint8_t *command, int n, uint32_t now_ms);
