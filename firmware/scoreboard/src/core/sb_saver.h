// The screen savers: what the display shows while nobody plays. They only draw. When one starts and
// ends, and which one was chosen, is decided in sb_core.cpp.
//
// A picture may have 16 colours at most, black included, or the app cannot show it (see sb_pack).
#pragma once
#include <stdint.h>

namespace saver {

// The number is saved, so new ones go at the end. MIX is what a scoreboard starts with, NONE leaves the
// game on the display, and DARK leaves every lamp off.
enum { MIX, NONE, DARK, BALLS, PONG, FIREWORKS, FISH, LIFE, STARS, CLOCK, WEATHER, COUNT };
const char *name(int i);

// What the savers show of the world outside. All of it is unknown until the board has been online.
struct World {
  const uint8_t *left, *right;       // the team colours, as the display has them
  bool online;                       // a network was set up
  bool hasTime, h24;
  uint32_t time;                     // local time, in seconds since 1970
  bool hasSky, celsius, night;
  int temp, high, low;               // tenths of a degree Celsius
  int code;                          // the weather in the numbers of the WMO, as Open-Meteo gives it
};

void start(int which, uint32_t now, const World &w);
void show(uint32_t now, const World &w);     // draws into draw::fb, which is black

}  // namespace saver
