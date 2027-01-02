// Wi-Fi, for the screen savers that show the time and the weather. Optional: without it everything else
// works. The app gives the network's name and password and the place the weather is for.
//
// Every half hour the board joins the network, asks Open-Meteo once, and switches Wi-Fi off again, so
// Bluetooth has the radio to itself the rest of the time. The time comes with the same answer.
#pragma once
#include <stdint.h>

// what the app is told, as "s" in sb_link_net
enum { NET_OFF = 0, NET_BUSY, NET_OK, NET_NOT_FOUND, NET_REFUSED, NET_NO_ANSWER, NET_NO_PLACE };

namespace net {

void begin();
// Call often. Hands new time and weather to the core. While hold is set it does not start to ask.
void poll(uint32_t now, bool hold);
// From the app: 'Y' 'N' length name password    join this network; length 0 forgets it
//               'Y' 'S'                         look which networks there are, see news
//               'Y' 'P' latitude(2) longitude(2) name   the place, in hundredths of a degree, low byte first
void run(const uint8_t *c, int n);
int json(char *out, int cap);          // see sb_link_net
// The next message about the networks it sees, see sb_link_seen: each one, then the end. 0 when there is none.
int news(char *out, int cap);

}  // namespace net
