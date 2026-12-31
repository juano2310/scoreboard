// The sports and games. Add a line here to add one: nothing else needs to change.
// The website reads this same table out of the firmware, so the two cannot disagree.
#pragma once
#include <stdint.h>

enum { K_RALLY, K_TENNIS, K_TIMED, K_CHESS, K_BASE, K_TIMER };
enum { SV_NONE, SV_ROTATE, SV_WINNER, SV_SIDEOUT };

// numbers a sport is played with; an option in the menu changes one of them
enum { P_TARGET, P_MARGIN, P_CAP, P_BESTOF, P_LAST, P_SERVEN, P_PERIODS, P_MINUTES, P_INC, P_GOLDEN, NP };

struct Opt {
  const char *label;     // shown in the menu, up to 8 capitals; 0 = no option
  int8_t param;          // which number it sets
  int8_t n;              // how many choices
  int16_t v[6];          // the choices, the usual one first
};

struct Sport {
  const char *name;      // as written on the website
  const char *l1, *l2;   // two lines of up to 12 capitals for the 64 x 32 display
  const char *group;
  const char *note;      // one or two plain sentences: how it is scored here
  uint8_t kind;          // which set of rules
  uint8_t serve;         // how the serve moves
  uint8_t servers;       // 2 = doubles side-out scoring with a first and second server
  uint8_t down;          // clock counts down
  char plabel;           // H half, Q quarter, P period
  int8_t values[4];      // what one score can be worth; more than one opens the chooser
  //            target margin cap bestOf last serveN periods minutes inc golden
  int16_t p[NP];
  Opt opt[2];
};

#define NO_OPT {0, 0, 0, {0}}

static const Sport SPORTS[] = {
  // ---- racket and net ------------------------------------------------------------------
  {"Table tennis", "TABLE", "TENNIS", "Racket and net",
   "First to 11, two clear. Serve changes every 2 points, every point from 10-10.",
   K_RALLY, SV_ROTATE, 1, 0, 0, {1}, {11, 2, 0, 5, 0, 2, 0, 0, 0, 0},
   {{"BEST OF", P_BESTOF, 4, {5, 7, 3, 1}}, {"POINTS", P_TARGET, 2, {11, 21}}}},
  {"Badminton", "BADMINTON", "", "Racket and net",
   "Rally scoring to 21, two clear, capped at 30. The rally winner serves.",
   K_RALLY, SV_WINNER, 1, 0, 0, {1}, {21, 2, 9, 3, 0, 0, 0, 0, 0, 0},
   {{"BEST OF", P_BESTOF, 2, {3, 1}}, {"POINTS", P_TARGET, 3, {21, 15, 11}}}},
  {"Pickleball", "PICKLEBALL", "", "Racket and net",
   "Side-out scoring with first and second server. Press the side that won the rally.",
   K_RALLY, SV_SIDEOUT, 2, 0, 0, {1}, {11, 2, 0, 1, 0, 0, 0, 0, 0, 0},
   {{"POINTS", P_TARGET, 3, {11, 15, 21}}, {"BEST OF", P_BESTOF, 2, {1, 3}}}},
  {"Volleyball", "VOLLEYBALL", "", "Racket and net",
   "Sets to 25, two clear. The deciding set is played to 15.",
   K_RALLY, SV_WINNER, 1, 0, 0, {1}, {25, 2, 0, 5, 15, 0, 0, 0, 0, 0},
   {{"BEST OF", P_BESTOF, 2, {5, 3}}, {"POINTS", P_TARGET, 3, {25, 21, 15}}}},
  {"Beach volleyball", "BEACH", "VOLLEYBALL", "Racket and net",
   "Sets to 21, two clear. The deciding set is played to 15.",
   K_RALLY, SV_WINNER, 1, 0, 0, {1}, {21, 2, 0, 3, 15, 0, 0, 0, 0, 0},
   {{"BEST OF", P_BESTOF, 2, {3, 1}}, NO_OPT}},
  {"Squash", "SQUASH", "", "Racket and net",
   "Point-a-rally to 11, two clear. The rally winner serves.",
   K_RALLY, SV_WINNER, 1, 0, 0, {1}, {11, 2, 0, 5, 0, 0, 0, 0, 0, 0},
   {{"BEST OF", P_BESTOF, 2, {5, 3}}, {"POINTS", P_TARGET, 2, {11, 15}}}},
  {"Racquetball", "RACQUETBALL", "", "Racket and net",
   "Only the server scores. Games to 15, the tiebreaker to 11.",
   K_RALLY, SV_SIDEOUT, 1, 0, 0, {1}, {15, 1, 0, 3, 11, 0, 0, 0, 0, 0},
   {{"BEST OF", P_BESTOF, 2, {3, 1}}, NO_OPT}},
  {"Tennis", "TENNIS", "", "Racket and net",
   "15, 30, 40, deuce and advantage. Sets to 6 with a tiebreak at 6-6.",
   K_TENNIS, SV_ROTATE, 1, 0, 0, {1}, {0, 0, 0, 3, 0, 0, 0, 0, 0, 0},
   {{"SETS", P_BESTOF, 3, {3, 5, 1}}, {"NO-AD", P_GOLDEN, 2, {0, 1}}}},
  {"Padel", "PADEL", "", "Racket and net",
   "Scored like tennis, with the golden point at deuce switched on.",
   K_TENNIS, SV_ROTATE, 1, 0, 0, {1}, {0, 0, 0, 3, 0, 0, 0, 0, 0, 1},
   {{"SETS", P_BESTOF, 2, {3, 1}}, {"GOLD PT", P_GOLDEN, 2, {1, 0}}}},

  // ---- goals and clocks ----------------------------------------------------------------
  {"Soccer", "SOCCER", "", "Goals and clocks",
   "Two halves of 45 minutes. The clock counts up and keeps running for added time.",
   K_TIMED, SV_NONE, 1, 0, 'H', {1}, {0, 0, 0, 0, 0, 0, 2, 45, 0, 0},
   {{"HALF MIN", P_MINUTES, 6, {45, 40, 35, 30, 25, 20}}, NO_OPT}},
  {"Futsal", "FUTSAL", "", "Goals and clocks",
   "Two halves of 20 minutes, counting down.",
   K_TIMED, SV_NONE, 1, 1, 'H', {1}, {0, 0, 0, 0, 0, 0, 2, 20, 0, 0},
   {{"HALF MIN", P_MINUTES, 3, {20, 15, 10}}, NO_OPT}},
  {"Basketball", "BASKETBALL", "", "Goals and clocks",
   "Four quarters, counting down. One press is 2 points, a second makes it 3, a third 1.",
   K_TIMED, SV_NONE, 1, 1, 'Q', {2, 3, 1}, {0, 0, 0, 0, 0, 0, 4, 10, 0, 0},
   {{"QTR MIN", P_MINUTES, 4, {10, 12, 8, 6}}, NO_OPT}},
  {"3x3 basketball", "3X3", "BASKETBALL", "Goals and clocks",
   "One period of 10 minutes. One press is 1 point, a second makes it 2.",
   K_TIMED, SV_NONE, 1, 1, 'P', {1, 2}, {0, 0, 0, 0, 0, 0, 1, 10, 0, 0},
   {NO_OPT, NO_OPT}},
  {"Handball", "HANDBALL", "", "Goals and clocks",
   "Two halves of 30 minutes, counting up.",
   K_TIMED, SV_NONE, 1, 0, 'H', {1}, {0, 0, 0, 0, 0, 0, 2, 30, 0, 0},
   {{"HALF MIN", P_MINUTES, 3, {30, 25, 20}}, NO_OPT}},
  {"Ice hockey", "ICE HOCKEY", "", "Goals and clocks",
   "Three periods of 20 minutes, counting down.",
   K_TIMED, SV_NONE, 1, 1, 'P', {1}, {0, 0, 0, 0, 0, 0, 3, 20, 0, 0},
   {{"MINUTES", P_MINUTES, 3, {20, 15, 12}}, NO_OPT}},
  {"Field hockey", "FIELD", "HOCKEY", "Goals and clocks",
   "Four quarters of 15 minutes, counting down.",
   K_TIMED, SV_NONE, 1, 1, 'Q', {1}, {0, 0, 0, 0, 0, 0, 4, 15, 0, 0},
   {NO_OPT, NO_OPT}},
  {"Water polo", "WATER POLO", "", "Goals and clocks",
   "Four quarters of 8 minutes, counting down.",
   K_TIMED, SV_NONE, 1, 1, 'Q', {1}, {0, 0, 0, 0, 0, 0, 4, 8, 0, 0},
   {NO_OPT, NO_OPT}},
  {"Rugby", "RUGBY", "", "Goals and clocks",
   "Two halves of 40 minutes. One press is a try (5), a second a conversion (2), a third a kick (3).",
   K_TIMED, SV_NONE, 1, 0, 'H', {5, 2, 3}, {0, 0, 0, 0, 0, 0, 2, 40, 0, 0},
   {NO_OPT, NO_OPT}},
  {"American football", "AMERICAN", "FOOTBALL", "Goals and clocks",
   "Four quarters. One press is a touchdown (6), then 1, 3 and 2.",
   K_TIMED, SV_NONE, 1, 1, 'Q', {6, 1, 3, 2}, {0, 0, 0, 0, 0, 0, 4, 15, 0, 0},
   {{"QTR MIN", P_MINUTES, 4, {15, 12, 10, 8}}, NO_OPT}},
  {"Lacrosse", "LACROSSE", "", "Goals and clocks",
   "Four quarters of 15 minutes, counting down.",
   K_TIMED, SV_NONE, 1, 1, 'Q', {1}, {0, 0, 0, 0, 0, 0, 4, 15, 0, 0},
   {{"QTR MIN", P_MINUTES, 2, {15, 12}}, NO_OPT}},
  {"Netball", "NETBALL", "", "Goals and clocks",
   "Four quarters of 15 minutes, counting down.",
   K_TIMED, SV_NONE, 1, 1, 'Q', {1}, {0, 0, 0, 0, 0, 0, 4, 15, 0, 0},
   {NO_OPT, NO_OPT}},
  {"Ultimate", "ULTIMATE", "", "Goals and clocks",
   "First to 15, two clear, capped at 17. No clock.",
   K_RALLY, SV_NONE, 1, 0, 0, {1}, {15, 2, 2, 1, 0, 0, 0, 0, 0, 0},
   {{"POINTS", P_TARGET, 3, {15, 13, 11}}, NO_OPT}},

  // ---- bat and ball --------------------------------------------------------------------
  {"Baseball", "BASEBALL", "", "Bat and ball",
   "Runs on the side buttons, an out on the bar. Three outs turn the inning over.",
   K_BASE, SV_NONE, 1, 0, 0, {1}, {0, 0, 0, 0, 0, 0, 9, 0, 0, 0},
   {{"INNINGS", P_PERIODS, 4, {9, 7, 6, 5}}, NO_OPT}},
  {"Softball", "SOFTBALL", "", "Bat and ball",
   "Seven innings. Runs on the side buttons, an out on the bar.",
   K_BASE, SV_NONE, 1, 0, 0, {1}, {0, 0, 0, 0, 0, 0, 7, 0, 0, 0},
   {{"INNINGS", P_PERIODS, 3, {7, 5, 9}}, NO_OPT}},
  {"Kickball", "KICKBALL", "", "Bat and ball",
   "Five innings. Runs on the side buttons, an out on the bar.",
   K_BASE, SV_NONE, 1, 0, 0, {1}, {0, 0, 0, 0, 0, 0, 5, 0, 0, 0},
   {{"INNINGS", P_PERIODS, 3, {5, 7, 9}}, NO_OPT}},

  // ---- bar and yard --------------------------------------------------------------------
  {"Foosball", "FOOSBALL", "", "Bar and yard",
   "First to 5 goals.",
   K_RALLY, SV_NONE, 1, 0, 0, {1}, {5, 1, 0, 1, 0, 0, 0, 0, 0, 0},
   {{"GOALS", P_TARGET, 3, {5, 7, 10}}, {"BEST OF", P_BESTOF, 3, {1, 3, 5}}}},
  {"Air hockey", "AIR HOCKEY", "", "Bar and yard",
   "First to 7 goals.",
   K_RALLY, SV_NONE, 1, 0, 0, {1}, {7, 1, 0, 1, 0, 0, 0, 0, 0, 0},
   {{"BEST OF", P_BESTOF, 4, {1, 3, 5, 7}}, NO_OPT}},
  {"Cornhole", "CORNHOLE", "", "Bar and yard",
   "First to 21. Enter each round's difference on the side that won it.",
   K_RALLY, SV_NONE, 1, 0, 0, {1}, {21, 1, 0, 1, 0, 0, 0, 0, 0, 0},
   {{"POINTS", P_TARGET, 3, {21, 15, 11}}, NO_OPT}},
  {"Bocce", "BOCCE", "", "Bar and yard",
   "First to 12.",
   K_RALLY, SV_NONE, 1, 0, 0, {1}, {12, 1, 0, 1, 0, 0, 0, 0, 0, 0},
   {{"POINTS", P_TARGET, 4, {12, 13, 16, 7}}, NO_OPT}},
  {"Pool", "POOL", "", "Bar and yard",
   "A race: the first to win 5 frames.",
   K_RALLY, SV_NONE, 1, 0, 0, {1}, {5, 1, 0, 1, 0, 0, 0, 0, 0, 0},
   {{"RACE TO", P_TARGET, 5, {5, 3, 7, 9, 11}}, NO_OPT}},
  {"Darts", "DARTS", "", "Bar and yard",
   "Counts legs won, first to 3. The throw scores stay on the dartboard.",
   K_RALLY, SV_NONE, 1, 0, 0, {1}, {3, 1, 0, 1, 0, 0, 0, 0, 0, 0},
   {{"LEGS TO", P_TARGET, 5, {3, 2, 4, 5, 6}}, NO_OPT}},

  // ---- table and clock -----------------------------------------------------------------
  {"Chess clock", "CHESS", "CLOCK", "Table and clock",
   "Two clocks. Press your side when you have moved; the bar pauses. Works for any turn game.",
   K_CHESS, SV_NONE, 1, 1, 0, {1}, {0, 0, 0, 0, 0, 0, 0, 5, 0, 0},
   {{"MINUTES", P_MINUTES, 6, {5, 3, 10, 15, 30, 1}}, {"ADD SEC", P_INC, 4, {0, 2, 5, 10}}}},
  {"First to", "FIRST TO", "", "Table and clock",
   "Rounds won, first to 3. For card games, video games, arm wrestling, anything.",
   K_RALLY, SV_NONE, 1, 0, 0, {1}, {3, 1, 0, 1, 0, 0, 0, 0, 0, 0},
   {{"FIRST TO", P_TARGET, 6, {3, 2, 4, 5, 7, 10}}, NO_OPT}},
  {"Counter", "COUNTER", "", "Table and clock",
   "Two plain counters with no end, up to 999.",
   K_RALLY, SV_NONE, 1, 0, 0, {1}, {0, 1, 0, 1, 0, 0, 0, 0, 0, 0},
   {NO_OPT, NO_OPT}},
  {"Countdown", "COUNTDOWN", "", "Table and clock",
   "One timer. The side buttons take a minute off or add one; the bar starts and stops it.",
   K_TIMER, SV_NONE, 1, 1, 0, {1}, {0, 0, 0, 0, 0, 0, 0, 5, 0, 0},
   {{"MINUTES", P_MINUTES, 6, {5, 1, 2, 3, 10, 20}}, NO_OPT}},
};

#define SPORT_COUNT ((int)(sizeof(SPORTS) / sizeof(SPORTS[0])))
