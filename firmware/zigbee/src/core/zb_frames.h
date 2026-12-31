// What the scoreboard and its Zigbee board say to each other over the GPIO connector (I2C). The two
// firmwares each have a copy of this file and of zb_frames.cpp, and the PC tests check that the
// copies are the same.
//
// The scoreboard asks, the Zigbee board answers. Every message ends in a checksum, because the wires
// run beside an LED panel.
//
//   The scoreboard writes 4 bytes:  command, a, b, checksum
//     'A' seq        the event with this number was handled
//     'J' seconds    let new buttons join for this long, 0 = stop
//     'M' i role     button i plays this part from now on
//     'X' i low      forget button i, if this is the lowest byte of its address: sent twice it must not
//                    take the next one too
//     'D' i          the next read is about button i
//   and reads 8 bytes. After 'D' once:   'D', i, role, battery, address low, address high, 0, checksum
//   Otherwise:                           'E', seq, role + press * 16, i, join seconds, buttons, change, checksum
//
// The Zigbee board repeats an event until its number comes back in an 'A', so none is lost when a
// read goes wrong, for up to ZBL_STALE_MS: a press from before that is no longer meant. "change" is a counter that moves when the list of buttons does.
#ifndef ZB_FRAMES_H                   // not #pragma once: a test includes both copies
#define ZB_FRAMES_H
#include <stdint.h>

#define ZBL_ADDR 0x42                 // the button board has 0x41
#define ZBL_MAX 6                     // buttons
#define ZBL_WRITE 4
#define ZBL_READ 8
#define ZBL_NO_BATTERY 255
#define ZBL_STALE_MS 3000

enum { ZBL_LEFT = 0, ZBL_BAR = 1, ZBL_RIGHT = 2, ZBL_OFF = 3 };       // the part a button plays
enum { ZBL_NONE = 0, ZBL_SINGLE = 1, ZBL_DOUBLE = 2, ZBL_LONG = 3 };  // how it was pressed

struct ZblPoll { uint8_t seq, role, press, index, join, count, change; };   // press ZBL_NONE: no event waits
struct ZblButton { uint8_t index, role, battery; uint16_t address; };

uint8_t zbl_crc(const uint8_t *d, int n);
void zbl_command(uint8_t *out, uint8_t command, uint8_t a, uint8_t b);
int zbl_command_ok(const uint8_t *in, int n);
void zbl_poll(uint8_t *out, const ZblPoll &p);
int zbl_read_poll(const uint8_t *in, ZblPoll &p);
void zbl_button(uint8_t *out, const ZblButton &b);
int zbl_read_button(const uint8_t *in, ZblButton &b);

#endif
