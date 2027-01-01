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

// ---- for a remote control: the same actions as the buttons, with the length of the press left out
void sb_tap(int id, uint32_t now_ms);
void sb_hold(int id, uint32_t now_ms);
// From a wireless button, which tells these apart by itself: 1 press or 2 quick ones, and a long one. They do
// the same as on the board, but any press starts a new game when one is over, and a long one of a side button always does.
void sb_presses(int id, int n, uint32_t now_ms);
void sb_long_press(int id, uint32_t now_ms);
const char *sb_button_label(int id);                  // what a short press does right now, "" for nothing
int sb_next_period(void);                             // 1 if there was a period to end
int sb_can_next_period(void);
int sb_in_play(void);                                 // 1 if a new game would throw a score away

// ---- settings, the ones the menu has
int sb_opt_count(void);                               // of the sport that is played, 0 to 2
const char *sb_opt_label(int k);
int sb_opt_choices(int k);
int sb_opt_value(int k, int i);                       // the number behind choice i
int sb_opt_is_switch(int k);                          // 1: the numbers mean off and on
int sb_opt(int k);                                    // which choice is set
void sb_set_opt(int k, int i);
void sb_set_brightness(int i);
int sb_colors(void);                                  // which set of two team colours is used
int sb_color_sets(void);                              // how many sets there are
void sb_set_colors(int i);
int sb_color_ink(int set, int team);                  // the colour of a team in a set, as a number for sb_ink
int sb_inks(void);                                    // how many colours the sets are made of
uint32_t sb_ink(int i);                               // 0xRRGGBB
void sb_swap_sides(void);

// ---- screen saver: what the display shows while nobody plays. It starts by itself after a while without
// a press, never while a clock runs, and only after an hour in an unfinished game. A press ends it and does
// nothing else; the score is still there.
int sb_saver_count(void);
const char *sb_saver_name(int i);
int sb_saver(void);                                   // the chosen one
void sb_set_saver(int i);
int sb_saver_wait(void);                              // 0 to 3: 1, 5, 10 or 30 minutes
void sb_set_saver_wait(int i);
int sb_units(void);                                   // 1: 24 hours, plus 2: Celsius
void sb_set_units(int u);
void sb_show_saver(void);                             // right now
int sb_saver_on(void);
uint32_t sb_saver_settings(void);                     // the choices above as one number, to be saved
void sb_load_saver_settings(uint32_t v);

// ---- what only a network knows, for the savers that show it
void sb_set_online(int on);                           // a network was set up
void sb_set_time(uint32_t local_s);                   // local time, in seconds since 1970
void sb_set_weather(int temp, int high, int low, int code, int day);   // tenths of a degree Celsius, the WMO's code

// ---- something that covers the game for a moment
enum { SB_NOTE_NONE = 0, SB_NOTE_CODE, SB_NOTE_UPDATE, SB_NOTE_JOIN, SB_NOTE_ADDED };
// value: the six digits of a pairing code, percent done, seconds a wireless button has left to join (plus
// 256 * (1 + the button it will be), when that was chosen), or which of the three buttons the new one is
void sb_note(int what, int value);

// ---- wireless buttons, when a Zigbee board is connected: the menu then has "add button", which asks
// what the new one will be
void sb_set_wireless(int offer);                      // 0 without that board, or 1 + the button to offer first
int sb_wants_button(void);                            // once: 1 + the chosen button, or -1 when the bar stopped the countdown

// The picture made small: number of colours, their R G B, then runs of pixels row by row.
// One byte a run: high half the colour, low half the length less 1. A low half of 15 means 16 and
// more: the next byte is added to it. Returns the bytes written, 0 if cap is too small.
#define SB_PACK_MAX (1 + 16 * 3 + SB_W * SB_H)
int sb_pack(uint8_t *out, int cap);

#ifdef __cplusplus
}
#endif
