// Scoreboard core: every rule, the menu and the 64 x 32 picture, with no hardware in it.
// The same file runs on the ESP32, in the tests on a PC, and in the website (as WebAssembly).
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SB_W 64
#define SB_H 32

enum { SB_LEFT = 0, SB_BAR = 1, SB_RIGHT = 2 };
enum { SB_SND_NONE = 0, SB_SND_POINT, SB_SND_UNDO, SB_SND_SET, SB_SND_WIN, SB_SND_HORN, SB_SND_TICK };

// values for sb_get()
enum {
  SB_G_PTS_L = 0, SB_G_PTS_R, SB_G_SETS_L, SB_G_SETS_R, SB_G_GAMES_L, SB_G_GAMES_R,
  SB_G_SERVER, SB_G_SERVER_NUM, SB_G_OVER, SB_G_WINNER, SB_G_PERIOD, SB_G_RUNNING,
  SB_G_CLOCK_S, SB_G_INNING, SB_G_HALF, SB_G_OUTS, SB_G_TIEBREAK, SB_G_TURN,
  SB_G_CHESS_L_S, SB_G_CHESS_R_S, SB_G_SET_BREAK, SB_G_SWAP, SB_G_MENU
};

void sb_init(void);
void sb_button(int id, int down, uint32_t now_ms);   // call on every press and release
void sb_tick(uint32_t now_ms);                        // call 30 times a second or more; redraws
const uint8_t *sb_frame(void);                        // SB_W * SB_H * 3 bytes, R G B, row by row
int sb_sound(void);                                   // next waiting SB_SND_*, or 0

int sb_sport_count(void);
const char *sb_sport_name(int i);
const char *sb_sport_group(int i);
const char *sb_sport_note(int i);
int sb_sport(void);
void sb_select(int i);                                // choose a sport and start a new game
void sb_new_game(void);

int sb_brightness(void);                              // 0 to 3
uint32_t sb_changes(void);                            // goes up whenever something worth saving changed
int sb_save(uint8_t *buf, int cap);                   // bytes written, 0 if cap is too small
int sb_load(const uint8_t *buf, int len);             // 1 if the saved game was taken
int sb_get(int what);

#ifdef __cplusplus
}
#endif
