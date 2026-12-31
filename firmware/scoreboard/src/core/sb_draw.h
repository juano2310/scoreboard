// Drawing on the 64 x 32 picture: lamps, boxes, the two fonts and the seven-segment digits. The game
// (sb_core.cpp) and the screen savers (sb_saver.cpp) draw with it.
#pragma once
#include <stdint.h>
#include "sb_core.h"

namespace draw {

extern uint8_t fb[SB_W * SB_H * 3];          // the picture, see sb_frame()

const uint8_t BONE[3] = {242, 241, 236};
const uint8_t DIM[3] = {165, 163, 154};      // the panel shows this at about a third of BONE's light
const uint8_t SKY[3] = {110, 190, 255};      // the top line of the menu and the notes
const uint8_t ACCENT[3] = {255, 106, 61};    // what is set now
const uint8_t FAINT[3] = {44, 44, 40};

void px(int x, int y, const uint8_t *c);
void rect(int x, int y, int w, int h, const uint8_t *c);
int len(const char *s);

// The small font has room for only three columns, so its N looks as if two lamps were out: use the
// large one for anything with an N in it.
void glyph(int x, int y, char ch, const uint8_t *c, bool small);
void text(int x, int y, const char *s, const uint8_t *c, bool small);
void textC(int cx, int y, const char *s, const uint8_t *c, bool small);   // centred on cx
void num(char *out, int v, int minDigits);

// seven-segment glyphs with the outer corners left off; bit 0 = top, then clockwise, bit 6 = middle
const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
const uint8_t SEG_A = 0x77, SEG_D = 0x5E, SEG_DASH = 0x40;
const int BIG_W = 11, BIG_H = 21, BIG_T = 3, MED_W = 7, MED_H = 12, MED_T = 2;
void seg(int x, int y, int w, int h, int t, uint8_t m, const uint8_t *c);

}  // namespace draw
