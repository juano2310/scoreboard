// Scoreboard core. See sb_core.h. No heap, no library calls: it builds for the ESP32, a PC and
// WebAssembly from this file, sb_draw.cpp and sb_saver.cpp.
#include "sb_core.h"
#include "sb_draw.h"
#include "sb_saver.h"
#include "sb_sports.h"

using namespace draw;

namespace {

const uint32_t DOUBLE_MS = 350;      // a second press that begins this soon after the first makes it a double, see onTap
const uint32_t HOLD_MS = 650;        // a press this long is a hold
const uint32_t LATE_MS = 1000;       // a wireless press comes late: one this soon after the end was made before it
const uint32_t CHOOSE_MS = 1500;     // the value chooser commits after this long without a press
const uint32_t SET_BREAK_MS = 5000;  // a finished set stays on screen this long
const uint32_t CARD_MS = 1500;       // the sport's name after choosing it
const int TOSS_TURNS = 14;           // half turns of the coin, each a little slower than the one before
const uint32_t TOSS_SHOW_MS = 5000;  // who won the toss
const int UNDO_N = 16;
const uint8_t SAVER_WAIT[4] = {1, 5, 10, 30};      // minutes without a press until the screen saver
const uint32_t SCORE_WAIT_MS = 60 * 60000u;        // the same in an unfinished game
const uint32_t WAKE_MS = 500;        // after the press that ended it, others do nothing for this long
const uint32_t SKY_MS = 3 * 3600000u;              // weather older than this is not shown

// Everything that makes up the game in progress. Saved as it is, so keep it plain.
struct Game {
  uint8_t ver, sport, opt[2], swap, colors, bright, pad;
  int16_t p[NP];
  int16_t pts[2];
  uint8_t sets[2], games[2];
  uint8_t hist[5][2], nhist;
  uint8_t server, first, serverNum, tiebreak, tbFirst, setBreak;
  uint8_t period, running, periodEnd, over;
  int8_t winner;                     // -1 none, 0 or 1, 2 = draw
  int8_t turn;                       // chess: whose clock runs, -1 before the first move
  uint16_t moves;
  uint8_t inning, half, outs, pad2;
  uint32_t clock;                    // ms played in this period; for the countdown, ms left
  uint32_t chess[2];                 // ms left
};
const uint8_t GAME_VER = 3;

// The team colours, and the sets of two to choose from. A saved game keeps the number of its set, so
// new ones go at the end.
enum { I_ORANGE, I_SKY, I_RED, I_GREEN, I_YELLOW, I_VIOLET, I_WHITE, I_BLUE, I_PINK, I_CYAN, INK_COUNT };
const uint8_t INK[INK_COUNT][3] = {
  {255, 106, 61}, {87, 166, 255}, {255, 60, 60}, {60, 220, 110}, {255, 205, 40},
  {190, 110, 255}, {242, 241, 236}, {50, 100, 255}, {255, 80, 180}, {40, 215, 225},
};
const uint8_t SETS[][2] = {
  {I_ORANGE, I_SKY}, {I_RED, I_GREEN}, {I_YELLOW, I_VIOLET}, {I_WHITE, I_WHITE},
  {I_RED, I_BLUE}, {I_BLUE, I_YELLOW}, {I_GREEN, I_VIOLET}, {I_PINK, I_CYAN},
  {I_ORANGE, I_GREEN}, {I_RED, I_WHITE}, {I_BLUE, I_WHITE}, {I_GREEN, I_WHITE},
};
const int SET_COUNT = (int)(sizeof(SETS) / sizeof(SETS[0]));

Game g;
Game undoBuf[UNDO_N];
int undoN;
const int NEW_GAME = -2;
int8_t undoBy[UNDO_N];               // the team that scored in each step, NEW_GAME, or -1
uint32_t pushes;                     // how many steps there have been

uint32_t nowMs, lastMs, changes;
uint32_t openAt;                     // the last tick at which the game was not over
struct Btn { uint8_t down, fired; uint32_t t0; } btn[3];
int8_t pend[2];
uint32_t pendT[2];
uint32_t breakUntil, cardUntil;
uint8_t tossing, tossTeam, tossServes; int tossTurn; uint32_t tossAt;   // the coin
uint32_t luck;                       // stirred by the moment of every press
uint8_t sndQ[8]; int sndN;
int noteKind, noteValue;                // see sb_note
uint8_t wireless; int8_t wantsButton;   // see sb_set_wireless

// The screen saver. Its settings are not part of a game, so they are saved apart from it.
struct { uint8_t which, wait, units; } saverSet;
bool saverOn;
uint32_t idleMs, hushMs;             // since the last press; left of WAKE_MS
int8_t waitId; bool waitCounts; uint32_t waitAt;       // the side button that may be pressed a second time, see onTap
struct {                             // everything as it was before the last press of the bar, see barTap
  bool once; Game game; int8_t pend[2]; uint32_t pendT[2], ticked, pushes, at, changes;
} before;
bool online, hasTime, hasSky, night;
uint32_t timeBase, timeAt, skyAt;    // the time was timeBase at timeAt
int skyTemp, skyHigh, skyLow, skyCode;

enum { M_NEXT, M_GAME, M_SPORT, M_OPT0, M_OPT1, M_SWAP, M_COLORS, M_BRIGHT, M_SAVER, M_ADD, M_EXIT };
enum { A_NEW, A_TOSS, A_COUNT };     // what GAME in the menu can do
uint8_t menu;                        // 0 game, 1 menu, 2 choosing a sport, 3 one of the A_, 4 what a new button is
uint8_t mItems[12]; int mCount, mItem, mSport, mGame, mButton;
const char *const BUTTON[3] = {"LEFT", "BAR", "RIGHT"};

// ------------------------------------------------------------------ small helpers
const Sport &sp() { return SPORTS[g.sport]; }
void snd(int s) { if (sndN < 8) sndQ[sndN++] = (uint8_t)s; }
void wake() { idleMs = 0; saverOn = false; }
void touch() { changes++; wake(); }   // something happened in the game: show it
void stir(uint32_t now) { luck = (luck ^ now) * 2654435761u; luck ^= luck >> 15; }
int nValues() { int n = 0; while (n < 4 && sp().values[n]) n++; return n; }

void copyGame(Game &d, const Game &s) {
  const uint8_t *a = (const uint8_t *)&s; uint8_t *b = (uint8_t *)&d;
  for (unsigned i = 0; i < sizeof(Game); i++) b[i] = a[i];
}

void pushUndo(int team = -1) {
  if (undoN == UNDO_N) { for (int i = 1; i < UNDO_N; i++) { copyGame(undoBuf[i - 1], undoBuf[i]); undoBy[i - 1] = undoBy[i]; } undoN--; }
  undoBy[undoN] = (int8_t)team; copyGame(undoBuf[undoN++], g); pushes++;
}

void applyOptions() {
  const Sport &S = sp();
  for (int i = 0; i < NP; i++) g.p[i] = S.p[i];
  for (int k = 0; k < 2; k++) {
    const Opt &o = S.opt[k];
    if (!o.label) continue;
    if (g.opt[k] >= o.n) g.opt[k] = 0;
    g.p[o.param] = o.v[g.opt[k]];
  }
}

void resetGame() {
  const Sport &S = sp();
  g.pts[0] = g.pts[1] = 0; g.sets[0] = g.sets[1] = 0; g.games[0] = g.games[1] = 0; g.nhist = 0;
  g.server = g.first = 0; g.serverNum = S.servers == 2 ? 2 : 1;
  g.tiebreak = g.tbFirst = g.setBreak = 0;
  g.period = 0; g.running = 0; g.periodEnd = 0; g.over = 0; g.winner = -1;
  g.turn = -1; g.moves = 0; g.inning = 1; g.half = 0; g.outs = 0;
  g.clock = S.kind == K_TIMER ? (uint32_t)g.p[P_MINUTES] * 60000u : 0;
  g.chess[0] = g.chess[1] = (uint32_t)g.p[P_MINUTES] * 60000u;
  pend[0] = pend[1] = -1; breakUntil = 0; tossing = 0;
}

void undo() {
  if (!undoN) { snd(SB_SND_TICK); return; }
  Game c; copyGame(c, g);
  copyGame(g, undoBuf[--undoN]);
  bool other = undoBy[undoN] == NEW_GAME;              // the game before this one comes back, with its clock
  // settings are not part of the game: keep them as they are now
  g.opt[0] = c.opt[0]; g.opt[1] = c.opt[1]; g.swap = c.swap; g.colors = c.colors; g.bright = c.bright;
  for (int i = 0; i < NP; i++) g.p[i] = c.p[i];
  // time does not run backwards, unless the undo crosses a period change
  if (sp().kind == K_TIMED && g.period == c.period && !c.over && !other) { g.clock = c.clock; g.running = c.running; g.periodEnd = c.periodEnd; }
  pend[0] = pend[1] = -1; breakUntil = 0;
  if (g.setBreak) breakUntil = nowMs + SET_BREAK_MS;
  snd(SB_SND_UNDO); touch();
}

// ------------------------------------------------------------------ rally sports
int setTarget() {
  int idx = g.sets[0] + g.sets[1], t = g.p[P_TARGET];
  if (g.p[P_LAST] && g.p[P_BESTOF] > 1 && idx == g.p[P_BESTOF] - 1) t = g.p[P_LAST];
  return t;
}

int rotServer() {
  int n = g.p[P_SERVEN] > 0 ? g.p[P_SERVEN] : 1;
  if (g.p[P_TARGET] >= 21 && n == 2) n = 5;            // the old 21-point table tennis game
  int T = setTarget(), total = g.pts[0] + g.pts[1];
  if (T > 0 && g.pts[0] >= T - 1 && g.pts[1] >= T - 1) {
    int base = (2 * (T - 1)) / n;
    return g.first ^ ((base + total - 2 * (T - 1)) & 1);
  }
  return g.first ^ ((total / n) & 1);
}

void nextSet() {
  const Sport &S = sp();
  g.setBreak = 0; breakUntil = 0;
  g.pts[0] = g.pts[1] = 0;
  if (S.serve == SV_ROTATE || S.serve == SV_SIDEOUT) { g.first ^= 1; g.server = g.first; }
  g.serverNum = S.servers == 2 ? 2 : 1;
  touch();
}

void rallyWon(int s) {
  const Sport &S = sp();
  if (S.serve == SV_SIDEOUT && g.server != s) {        // the server lost the rally: no point
    pushUndo(s);
    if (S.servers == 2 && g.serverNum == 1) g.serverNum = 2;
    else { g.server = (uint8_t)s; g.serverNum = 1; }
    snd(SB_SND_TICK); touch(); return;
  }
  pushUndo(s);
  if (g.pts[s] < 999) g.pts[s]++;
  if (S.serve == SV_WINNER) g.server = (uint8_t)s;
  else if (S.serve == SV_ROTATE) g.server = (uint8_t)rotServer();
  int t = setTarget(), o = s ^ 1;
  bool win = t > 0 && g.pts[s] >= t &&
             (g.pts[s] - g.pts[o] >= g.p[P_MARGIN] || (g.p[P_CAP] && g.pts[s] >= t + g.p[P_CAP]));
  touch();
  if (!win) { snd(SB_SND_POINT); return; }
  g.sets[s]++;
  if (g.nhist < 5) {
    g.hist[g.nhist][0] = (uint8_t)(g.pts[0] > 255 ? 255 : g.pts[0]);
    g.hist[g.nhist][1] = (uint8_t)(g.pts[1] > 255 ? 255 : g.pts[1]);
    g.nhist++;
  }
  if (g.sets[s] > g.p[P_BESTOF] / 2) { g.over = 1; g.winner = (int8_t)s; snd(SB_SND_WIN); }
  else { g.setBreak = 1; breakUntil = nowMs + SET_BREAK_MS; snd(SB_SND_SET); }
}

// ------------------------------------------------------------------ tennis and padel
void tennisSetWon(int s) {
  if (g.nhist < 5) { g.hist[g.nhist][0] = g.games[0]; g.hist[g.nhist][1] = g.games[1]; g.nhist++; }
  g.sets[s]++; g.games[0] = g.games[1] = 0;
  if (g.sets[s] > g.p[P_BESTOF] / 2) { g.over = 1; g.winner = (int8_t)s; snd(SB_SND_WIN); }
  else snd(SB_SND_SET);
}

int tieServer() { return g.tbFirst ^ (((g.pts[0] + g.pts[1] + 1) / 2) & 1); }

void tennisPoint(int s) {
  pushUndo(s); touch();
  int o = s ^ 1;
  g.pts[s]++;
  if (g.tiebreak) {
    if (g.pts[s] >= 7 && g.pts[s] - g.pts[o] >= 2) {
      g.games[s]++; g.pts[0] = g.pts[1] = 0; g.tiebreak = 0;
      g.server = g.tbFirst ^ 1;
      tennisSetWon(s);
    } else {
      g.server = (uint8_t)tieServer();
      snd(SB_SND_POINT);
    }
    return;
  }
  bool win = g.pts[s] >= 4 && (g.pts[s] - g.pts[o] >= 2 || g.p[P_GOLDEN]);
  if (!win) {
    if (g.pts[0] >= 4 && g.pts[0] == g.pts[1]) g.pts[0] = g.pts[1] = 3;   // back to deuce
    snd(SB_SND_POINT); return;
  }
  g.games[s]++; g.pts[0] = g.pts[1] = 0; g.server ^= 1;
  if (g.games[s] >= 6 && g.games[s] - g.games[o] >= 2) tennisSetWon(s);
  else if (g.games[0] == 6 && g.games[1] == 6) { g.tiebreak = 1; g.tbFirst = g.server; snd(SB_SND_POINT); }
  else snd(SB_SND_POINT);
}

// ------------------------------------------------------------------ sports with a clock
uint32_t periodMs() { return (uint32_t)g.p[P_MINUTES] * 60000u; }

void nextPeriod() {
  pushUndo(); touch();
  pend[0] = pend[1] = -1;
  if (g.period + 1 < g.p[P_PERIODS]) {
    g.period++; g.clock = 0; g.running = 0; g.periodEnd = 0; snd(SB_SND_TICK);
  } else {
    g.running = 0; g.over = 1;
    g.winner = g.pts[0] > g.pts[1] ? 0 : g.pts[1] > g.pts[0] ? 1 : 2;
    snd(SB_SND_WIN);
  }
}

void timedScore(int s) {
  int nv = nValues();
  if (nv <= 1) {
    pushUndo(s); g.pts[s] += sp().values[0] ? sp().values[0] : 1;
    if (g.pts[s] > 999) g.pts[s] = 999;
    snd(SB_SND_POINT); touch(); return;
  }
  pend[s] = (int8_t)(pend[s] < 0 ? 0 : (pend[s] + 1) % (nv + 1));   // the last step is "cancel"
  pendT[s] = nowMs; snd(SB_SND_TICK);
}

void commitPending(int s) {
  int nv = nValues(), i = pend[s];
  pend[s] = -1;
  if (i < 0 || i >= nv) return;
  pushUndo(s); g.pts[s] += sp().values[i];
  if (g.pts[s] > 999) g.pts[s] = 999;
  snd(SB_SND_POINT); touch();
}

void timedBar() {
  if (g.periodEnd && !g.running) { nextPeriod(); return; }
  g.running ^= 1; snd(SB_SND_TICK); touch();
}

// ------------------------------------------------------------------ chess clock
void chessPress(int s) {
  if (g.turn < 0) { g.turn = (int8_t)(s ^ 1); g.running = 1; snd(SB_SND_TICK); touch(); return; }
  if (g.turn != s || !g.running) return;
  g.chess[s] += (uint32_t)g.p[P_INC] * 1000u;
  g.turn = (int8_t)(s ^ 1); g.moves++; snd(SB_SND_TICK); touch();
}

// ------------------------------------------------------------------ baseball
void baseRun(int s) {
  pushUndo(s); touch();
  if (g.pts[s] < 999) g.pts[s]++;
  snd(SB_SND_POINT);
  if (s == 1 && g.half == 1 && g.inning >= g.p[P_PERIODS] && g.pts[1] > g.pts[0]) { g.over = 1; g.winner = 1; snd(SB_SND_WIN); }
}

void baseOut() {
  pushUndo(); touch();
  if (++g.outs < 3) { snd(SB_SND_TICK); return; }
  g.outs = 0;
  bool last = g.inning >= g.p[P_PERIODS];
  if (g.half == 0) {
    if (last && g.pts[1] > g.pts[0]) { g.over = 1; g.winner = 1; snd(SB_SND_WIN); }
    else { g.half = 1; snd(SB_SND_SET); }
  } else {
    if (last && g.pts[0] != g.pts[1]) { g.over = 1; g.winner = g.pts[0] > g.pts[1] ? 0 : 1; snd(SB_SND_WIN); }
    else { g.half = 0; g.inning++; snd(SB_SND_SET); }
  }
}

// ------------------------------------------------------------------ menu
void buildMenu() {
  const Sport &S = sp();
  mCount = 0;
  if (S.kind == K_TIMED && !g.over) mItems[mCount++] = M_NEXT;
  mItems[mCount++] = M_GAME; mItems[mCount++] = M_SPORT;
  if (S.opt[0].label) mItems[mCount++] = M_OPT0;
  if (S.opt[1].label) mItems[mCount++] = M_OPT1;
  if (S.kind != K_TIMER) mItems[mCount++] = M_SWAP;
  mItems[mCount++] = M_COLORS; mItems[mCount++] = M_BRIGHT; mItems[mCount++] = M_SAVER;
  if (wireless) mItems[mCount++] = M_ADD;
  mItems[mCount++] = M_EXIT;
}

void setOption(int k, int i) {
  const Sport &S = sp();
  const Opt &o = S.opt[k];
  if (!o.label || i < 0 || i >= o.n) return;
  g.opt[k] = (uint8_t)i;
  g.p[o.param] = o.v[i];
  // a new length only reaches a clock that has not started
  if (S.kind == K_CHESS && g.turn < 0) g.chess[0] = g.chess[1] = (uint32_t)g.p[P_MINUTES] * 60000u;
  if (S.kind == K_TIMER && !g.running) g.clock = (uint32_t)g.p[P_MINUTES] * 60000u;
  touch();
}

void newGame() { pushUndo(NEW_GAME); applyOptions(); resetGame(); snd(SB_SND_SET); touch(); }

void selectSport(int i) {
  if (i < 0 || i >= SPORT_COUNT) return;
  g.sport = (uint8_t)i; g.opt[0] = g.opt[1] = 0;
  applyOptions(); resetGame(); undoN = 0;
  cardUntil = nowMs + CARD_MS; touch();
}

// Before the first point the winner also gets the serve, in the sports that have one.
void tossCoin() {
  tossTeam = (luck >> 16) & 1;
  tossServes = sp().serve != SV_NONE && !g.over && !sb_in_play();
  if (tossServes) { pushUndo(); g.server = g.first = tossTeam; g.serverNum = sp().servers == 2 ? 2 : 1; touch(); }
  tossing = 1; tossTurn = 0; tossAt = nowMs;
}
// Where the coin is: the half turn, up to TOSS_TURNS when it has landed, and how far into it.
int tossStep(uint32_t &into, uint32_t &lasts) {
  into = nowMs - tossAt;
  for (int k = 0; k < TOSS_TURNS; k++) {
    lasts = 90 + 14 * (uint32_t)k;
    if (into < lasts) return k;
    into -= lasts;
  }
  return TOSS_TURNS;
}

void menuTap(int id) {
  if (menu == 2) {                                     // choosing a sport
    if (id == SB_LEFT) mSport = (mSport + SPORT_COUNT - 1) % SPORT_COUNT;
    else if (id == SB_RIGHT) mSport = (mSport + 1) % SPORT_COUNT;
    else { selectSport(mSport); menu = 0; snd(SB_SND_SET); return; }
    snd(SB_SND_TICK); return;
  }
  if (menu == 3) {                                     // what to do with the game
    if (id != SB_BAR) {
      mGame = (mGame + (id == SB_LEFT ? A_COUNT - 1 : 1)) % A_COUNT;
      snd(SB_SND_TICK); return;
    }
    menu = 0;
    if (mGame == A_NEW) newGame(); else tossCoin();
    return;
  }
  if (menu == 4) {                                     // which of the three a new button will be
    if (id == SB_BAR) { wantsButton = (int8_t)(1 + mButton); menu = 0; }
    else mButton = (mButton + (id == SB_LEFT ? 2 : 1)) % 3;
    snd(SB_SND_TICK); return;
  }
  if (id == SB_LEFT) { mItem = (mItem + mCount - 1) % mCount; snd(SB_SND_TICK); return; }
  if (id == SB_RIGHT) { mItem = (mItem + 1) % mCount; snd(SB_SND_TICK); return; }
  const Sport &S = sp();
  switch (mItems[mItem]) {
    case M_NEXT: nextPeriod(); menu = 0; break;
    case M_GAME: menu = 3; mGame = A_NEW; snd(SB_SND_TICK); break;
    case M_SPORT: menu = 2; mSport = g.sport; snd(SB_SND_TICK); break;
    case M_OPT0: case M_OPT1: {
      int k = mItems[mItem] == M_OPT0 ? 0 : 1;
      setOption(k, (g.opt[k] + 1) % S.opt[k].n);
      snd(SB_SND_TICK); break;
    }
    case M_SWAP: g.swap ^= 1; snd(SB_SND_TICK); touch(); break;
    case M_COLORS: g.colors = (uint8_t)((g.colors + 1) % SET_COUNT); snd(SB_SND_TICK); touch(); break;
    case M_BRIGHT: g.bright = (uint8_t)((g.bright + 1) % 4); snd(SB_SND_TICK); touch(); break;
    case M_SAVER: sb_set_saver((saverSet.which + 1) % saver::COUNT); snd(SB_SND_TICK); break;
    case M_ADD: menu = 4; mButton = wireless ? wireless - 1 : SB_LEFT; snd(SB_SND_TICK); break;
    default: menu = 0; snd(SB_SND_TICK); break;
  }
}

// ------------------------------------------------------------------ buttons
// The left button always belongs to whatever is drawn on the left.
int teamOf(int id) { int s = id == SB_LEFT ? 0 : 1; return g.swap ? s ^ 1 : s; }

void pressed(int id) {
  if (cardUntil) { cardUntil = 0; return; }
  if (tossing) { tossing = 0; return; }
  const Sport &S = sp();
  if (g.over) { if (id == SB_BAR) newGame(); return; }
  if (g.setBreak) { nextSet(); snd(SB_SND_TICK); return; }
  switch (S.kind) {
    case K_RALLY: if (id != SB_BAR) rallyWon(teamOf(id)); break;
    case K_TENNIS: if (id != SB_BAR) tennisPoint(teamOf(id)); break;
    case K_TIMED: if (id == SB_BAR) timedBar(); else timedScore(teamOf(id)); break;
    case K_CHESS:
      if (id == SB_BAR) { if (g.turn >= 0) { g.running ^= 1; snd(SB_SND_TICK); touch(); } }
      else chessPress(teamOf(id));
      break;
    case K_BASE: if (id == SB_BAR) baseOut(); else baseRun(teamOf(id)); break;
    case K_TIMER:
      if (id == SB_BAR) {
        if (g.clock == 0) g.clock = (uint32_t)g.p[P_MINUTES] * 60000u;
        else g.running ^= 1;
        snd(SB_SND_TICK); touch();
      } else if (!g.running) {
        if (id == SB_LEFT && g.clock > 60000u) g.clock -= 60000u;
        if (id == SB_RIGHT && g.clock < 99u * 60000u) g.clock += 60000u;
        snd(SB_SND_TICK); touch();
      }
      break;
  }
}

// The press that waited for a second one stays a single one.
void settle() {
  int id = waitId;
  waitId = -1;
  if (id >= 0 && waitCounts) pressed(id);
}

void onHold(int id) {
  settle();
  if (id == SB_BAR) {
    if (menu) { menu = 0; snd(SB_SND_TICK); return; }
    cardUntil = 0; tossing = 0; buildMenu(); mItem = 0; menu = 1; snd(SB_SND_TICK); return;
  }
  if (menu) return;
  tossing = 0; undo();
}

// ------------------------------------------------------------------ time
void advance(uint32_t dt) {
  const Sport &S = sp();
  for (int s = 0; s < 2; s++)
    if (pend[s] >= 0 && nowMs - pendT[s] >= CHOOSE_MS) commitPending(s);
  if (g.setBreak && nowMs >= breakUntil) nextSet();
  if (cardUntil && nowMs >= cardUntil) cardUntil = 0;
  if (tossing) {
    uint32_t into, lasts; int k = tossStep(into, lasts);
    if (k != tossTurn) { tossTurn = k; snd(k == TOSS_TURNS ? SB_SND_SET : SB_SND_TICK); }
    if (k == TOSS_TURNS && into >= TOSS_SHOW_MS) tossing = 0;
  }
  if (g.over) return;
  if (S.kind == K_TIMED && g.running) {
    uint32_t len = periodMs();
    g.clock += dt;
    if (S.down) {
      if (g.clock >= len) { g.clock = len; g.running = 0; g.periodEnd = 1; snd(SB_SND_HORN); touch(); }
    } else if (g.clock >= len && !g.periodEnd) { g.periodEnd = 1; snd(SB_SND_HORN); touch(); }
  } else if (S.kind == K_CHESS && g.running && g.turn >= 0) {
    uint32_t &t = g.chess[g.turn];
    if (t > dt) t -= dt;
    else { t = 0; g.running = 0; g.over = 1; g.winner = (int8_t)(g.turn ^ 1); snd(SB_SND_HORN); touch(); }
  } else if (S.kind == K_TIMER && g.running) {
    if (g.clock > dt) g.clock -= dt;
    else { g.clock = 0; g.running = 0; snd(SB_SND_HORN); touch(); }
  }
}

int clockSeconds() {
  const Sport &S = sp();
  if (S.kind == K_TIMER) return (int)((g.clock + 999) / 1000);
  uint32_t len = periodMs();
  if (S.down) return (int)((len - g.clock + 999) / 1000);
  return (int)(((uint32_t)g.period * len + g.clock) / 1000);
}

// ------------------------------------------------------------------ drawing
void mmss(char *out, int sec) {
  char a[8], b[8]; num(a, sec / 60, 1); num(b, sec % 60, 2);
  int i = 0; for (int k = 0; a[k]; k++) out[i++] = a[k];
  out[i++] = ':'; out[i++] = b[0]; out[i++] = b[1]; out[i] = 0;
}

const int SCORE_Y = 9;
int sideCx(int side) { return side == 0 ? 13 : 50; }

void bigPair(int side, uint8_t a, uint8_t b, const uint8_t *c) {   // a = 0 draws one glyph, centred
  int cx = sideCx(side);
  if (!a) { seg(cx - BIG_W / 2, SCORE_Y, BIG_W, BIG_H, BIG_T, b, c); return; }
  seg(cx - 12, SCORE_Y, BIG_W, BIG_H, BIG_T, a, c);
  seg(cx + 1, SCORE_Y, BIG_W, BIG_H, BIG_T, b, c);
}
void score(int side, int v, const uint8_t *c) {
  if (v == 1) seg(sideCx(side) - BIG_W / 2 - 4, SCORE_Y, BIG_W, BIG_H, BIG_T, SEG[1], c);   // a lone 1 sits in the middle
  else if (v < 10) bigPair(side, 0, SEG[v], c);
  else if (v < 100) bigPair(side, SEG[v / 10], SEG[v % 10], c);
  else {
    int x = sideCx(side) - 11;
    seg(x, SCORE_Y + 4, MED_W, MED_H, MED_T, SEG[v / 100 % 10], c);
    seg(x + 8, SCORE_Y + 4, MED_W, MED_H, MED_T, SEG[v / 10 % 10], c);
    seg(x + 16, SCORE_Y + 4, MED_W, MED_H, MED_T, SEG[v % 10], c);
  }
}
void plus(int side, int v, const uint8_t *c) {         // the value chooser: "+3", or "--" for cancel
  int cx = sideCx(side);
  if (v <= 0) { bigPair(side, SEG_DASH, SEG_DASH, c); return; }
  rect(cx - 11, SCORE_Y + 9, 9, 3, c); rect(cx - 8, SCORE_Y + 6, 3, 9, c);
  seg(cx + 1, SCORE_Y, BIG_W, BIG_H, BIG_T, SEG[v % 10], c);
}

bool blinkOn() { return (nowMs / 400) & 1; }
// what is drawn on the left (0) or right (1) belongs to this team
int teamAt(int side) { return g.swap ? side ^ 1 : side; }
const uint8_t *teamColor(int team) { return INK[SETS[g.colors][team]]; }
// Darker from a press until the score changes, so that no press looks lost.
const uint8_t *scoreColor(int team) {
  static uint8_t dark[3];
  const uint8_t *c = teamColor(team);
  if (waitId < 0 || !waitCounts || teamOf(waitId) != team) return c;
  for (int i = 0; i < 3; i++) dark[i] = (uint8_t)(c[i] * 2 / 5);
  return dark;
}

void pips(int side, int n) {
  const uint8_t *c = teamColor(teamAt(side));
  for (int i = 0; i < n && i < 4; i++) rect(side == 0 ? 1 + i * 4 : 60 - i * 4, 1, 3, 3, c);
}
void serveDot(int side) { rect(side == 0 ? 27 : 33, 18, 4, 4, teamColor(teamAt(side))); }

void drawRally() {
  const Sport &S = sp();
  for (int side = 0; side < 2; side++) {
    int t = teamAt(side);
    bool hide = (g.over && g.winner == t && !blinkOn()) ||
                (g.setBreak && g.pts[t] > g.pts[t ^ 1] && !blinkOn());
    if (!hide) score(side, g.pts[t], scoreColor(t));
    if (g.p[P_BESTOF] > 1) pips(side, g.sets[t]);
    if (S.serve != SV_NONE && !g.over && !g.setBreak && g.server == t) {
      serveDot(side);
      if (S.servers == 2) { char n[2] = {(char)('0' + g.serverNum), 0}; text(30, 10, n, DIM, true); }
    }
  }
  if (g.over) textC(32, 1, "WIN", teamColor(g.winner), false);
  else if (g.setBreak) textC(32, 1, "SET", BONE, false);
}

void drawTennis() {
  static const uint8_t PT[4][2] = {{0, 0x3F}, {0x06, 0x6D}, {0x4F, 0x3F}, {0x66, 0x3F}};   // 0 15 30 40
  for (int side = 0; side < 2; side++) {
    int t = teamAt(side), o = t ^ 1;
    const uint8_t *c = scoreColor(t);
    pips(side, g.sets[t]);
    if (g.over) { if (g.winner != t || blinkOn()) score(side, g.sets[t], c); continue; }
    if (g.tiebreak) score(side, g.pts[t], c);
    else if (g.pts[t] >= 4 && g.pts[t] > g.pts[o]) bigPair(side, SEG_A, SEG_D, c);
    else { int i = g.pts[t] > 3 ? 3 : g.pts[t]; bigPair(side, PT[i][0], PT[i][1], c); }
    if (g.server == t) serveDot(side);
  }
  if (g.over) { textC(32, 1, "WIN", teamColor(g.winner), false); return; }
  char s[6] = {(char)('0' + g.games[teamAt(0)]), '-', (char)('0' + g.games[teamAt(1)]), 0};
  textC(32, 0, s, BONE, false);
  if (g.tiebreak) text(28, 10, "TB", DIM, true);
}

void drawTimed() {
  const Sport &S = sp();
  for (int side = 0; side < 2; side++) {
    int t = teamAt(side);
    const uint8_t *c = scoreColor(t);
    if (pend[t] >= 0) { int nv = nValues(); plus(side, pend[t] < nv ? S.values[pend[t]] : 0, BONE); continue; }
    if (g.over && g.winner == t && !blinkOn()) continue;
    score(side, g.pts[t], c);
  }
  char s[8]; mmss(s, clockSeconds());
  textC(32, 0, s, g.running ? BONE : DIM, false);
  char lab[4] = {S.plabel, (char)('1' + g.period), 0, 0};
  if (g.over) { lab[0] = S.plabel == 'H' ? 'F' : 'E'; lab[1] = S.plabel == 'H' ? 'T' : 'N'; lab[2] = S.plabel == 'H' ? 0 : 'D'; }
  if (g.over || !g.periodEnd || blinkOn()) text(1, 0, lab, g.over ? BONE : DIM, false);
  if (!g.running && !g.over) { rect(58, 1, 1, 4, DIM); rect(60, 1, 1, 4, DIM); }       // pause mark
}

void drawChess() {
  for (int side = 0; side < 2; side++) {
    int t = teamAt(side), cx = side == 0 ? 16 : 48;
    bool active = g.turn == t && !g.over;
    const uint8_t *c = (active && g.running) || (g.over && g.winner == t) ? teamColor(t) : g.turn < 0 ? BONE : DIM;
    int sec = (int)((g.chess[t] + 999) / 1000);
    if (sec < 600) {                                   // M:SS in the larger digits
      int x = cx - 13;
      seg(x, 11, MED_W, MED_H, MED_T, SEG[sec / 60], c);
      rect(x + 9, 14, 2, 2, c); rect(x + 9, 19, 2, 2, c);
      seg(x + 12, 11, MED_W, MED_H, MED_T, SEG[sec % 60 / 10], c);
      seg(x + 20, 11, MED_W, MED_H, MED_T, SEG[sec % 10], c);
    } else { char s[8]; mmss(s, sec); textC(cx, 13, s, c, false); }
    if (active) rect(cx - 13, 26, 27, 2, teamColor(t));
    if (g.over && g.winner == t && blinkOn()) textC(cx, 26, "WIN", teamColor(t), false);
  }
  if (g.turn < 0) textC(32, 1, "PRESS TO START", DIM, true);
  else if (g.over) textC(32, 1, "TIME", BONE, false);
  else if (!g.running) textC(32, 1, "PAUSED", DIM, false);
  else { char s[12] = "MOVE "; num(s + 5, g.moves / 2 + 1, 1); textC(32, 1, s, DIM, false); }
}

void drawBase() {
  for (int side = 0; side < 2; side++) {
    int t = teamAt(side);
    if (g.over && g.winner == t && !blinkOn()) continue;
    score(side, g.pts[t], scoreColor(t));
  }
  if (g.over) { textC(32, 1, "FINAL", BONE, false); return; }
  char s[4]; num(s, g.inning, 1);
  int w = 7 + len(s) * 5, x = 32 - w / 2;
  for (int i = 0; i < 3; i++) rect(x + (g.half ? i : 2 - i), 1 + i, 5 - 2 * (g.half ? i : 2 - i), 1, BONE);   // up = top
  text(x + 7, 0, s, BONE, false);
  for (int i = 0; i < 3; i++) rect(30, 11 + i * 6, 4, 4, i < g.outs ? BONE : FAINT);
}

void drawTimer() {
  int sec = clockSeconds();
  const uint8_t *c = g.running ? BONE : (g.clock == 0 && blinkOn()) ? ACCENT : DIM;
  int m = sec / 60, s = sec % 60, x = 5, y = 6;
  seg(x, y, BIG_W, BIG_H, BIG_T, SEG[m / 10 % 10], c);
  seg(x + 12, y, BIG_W, BIG_H, BIG_T, SEG[m % 10], c);
  rect(x + 25, y + 5, 3, 3, c); rect(x + 25, y + 13, 3, 3, c);
  seg(x + 30, y, BIG_W, BIG_H, BIG_T, SEG[s / 10], c);
  seg(x + 42, y, BIG_W, BIG_H, BIG_T, SEG[s % 10], c);
}

// up to two lines in the middle of the picture, dy lower
void lines(const char *l1, const char *l2, const uint8_t *c, int dy) {
  if (l2 && l2[0]) { textC(32, 10 + dy, l1, c, false); textC(32, 20 + dy, l2, c, false); }
  else textC(32, 14 + dy + (dy ? 1 : 0), l1, c, false);
}

// ---- the menu: MENU and the name of the item in the top corners, all the rest is for its choices
const uint8_t GOLD[3] = {255, 205, 40};      // the name of the item
void head(const char *left, const char *right) {       // the right one has room for 8 letters beside MENU
  text(1, 0, left, SKY, false);
  text(64 - len(right) * 5, 0, right, GOLD, false);
}

// A number in the digits of the chess clock, with a narrow 1. Returns its width; without a colour it only measures.
int digits(int x, int y, const char *s, const uint8_t *c) {
  int w = 0;
  for (int i = 0; s[i]; i++) {
    bool one = s[i] == '1';
    if (i) w += one || s[i - 1] == '1' ? 2 : 1;
    if (c) seg(x + w - (one ? MED_W - MED_T : 0), y, MED_W, MED_H, MED_T, SEG[s[i] - '0'], c);
    w += one ? MED_T : MED_W;
  }
  return w;
}

// All the choices of an option, the set one bright and underlined: in large digits if they fit, else in
// one or two rows of the large font.
void drawChoices(const Opt &o, int on) {
  const int ROOM = 55, APART = 4;                      // between the arrows, and between two choices
  char s[6][4]; int n = o.n, large = (n - 1) * APART, plain = large;
  bool words = o.param == P_GOLDEN;
  for (int i = 0; i < n; i++) {
    if (words) { const char *t = o.v[i] ? "ON" : "OFF"; int k = 0; while (t[k]) { s[i][k] = t[k]; k++; } s[i][k] = 0; }
    else { num(s[i], o.v[i], 1); large += digits(0, 0, s[i], 0); }
    plain += len(s[i]) * 5 - 1;
  }
  bool big = !words && large <= ROOM;
  int rows = big || plain <= ROOM ? 1 : 2, per = (n + rows - 1) / rows, h = big ? MED_H : 6;
  for (int r = 0; r < rows; r++) {
    int first = r * per, last = first + per < n ? first + per : n, gaps = last - first - 1, w = 0;
    for (int i = first; i < last; i++) w += big ? digits(0, 0, s[i], 0) : len(s[i]) * 5 - 1;
    int gap = (ROOM - w) / (gaps + 1);
    if (gap < APART) gap = APART;
    if (gap > 9) gap = 9;
    int x = 32 - (w + gap * gaps) / 2, y = rows == 2 ? 10 + r * 11 : big ? 13 : 16;
    for (int i = first; i < last; i++) {
      const uint8_t *c = i == on ? ACCENT : DIM;
      int wide = len(s[i]) * 5 - 1;
      if (big) wide = digits(x, y, s[i], c); else text(x, y, s[i], c, false);
      if (i == on) rect(x, y + h + (rows == 2 ? 1 : 2), wide, rows == 2 ? 1 : 2, ACCENT);
      x += wide + gap;
    }
  }
}

void gameChoice(int x, int y, const char *s, int which) {
  bool on = menu == 3 && mGame == which;
  text(x, y, s, on ? ACCENT : menu == 3 ? DIM : BONE, false);
  if (on) for (int i = 0; i < 3; i++) rect(x - 5 + i, y + i, 1, 5 - 2 * i, ACCENT);   // a pointer
}

const uint8_t *buttonInk(int id) { return id == SB_BAR ? BONE : teamColor(teamAt(id == SB_LEFT ? 0 : 1)); }

void drawMenu() {
  text(0, 17, "<", DIM, false); text(60, 17, ">", DIM, false);
  if (menu == 2) {
    char n[8]; num(n, mSport + 1, 2); n[2] = '/'; num(n + 3, SPORT_COUNT, 2);
    head("SPORT", n); lines(SPORTS[mSport].l1, SPORTS[mSport].l2, BONE, 2);
    return;
  }
  if (menu == 4) { head("ADD", "BUTTON"); lines(BUTTON[mButton], 0, buttonInk(mButton), 2); return; }
  const Sport &S = sp();
  switch (mItems[mItem]) {
    case M_NEXT:
      head("MENU", S.plabel == 'H' ? "HALF" : S.plabel == 'Q' ? "QUARTER" : "PERIOD");
      lines(g.period + 1 < g.p[P_PERIODS] ? "NEXT" : "END GAME", 0, ACCENT, 2); break;
    case M_GAME:                                       // the choices light up once the bar opens them
      head("MENU", "GAME");
      gameChoice(10, 12, "START NEW", A_NEW); gameChoice(10, 22, "COIN TOSS", A_TOSS); break;
    case M_SPORT: head("MENU", "SPORT"); lines(S.l1, S.l2, ACCENT, 2); break;
    case M_OPT0: case M_OPT1: {
      int k = mItems[mItem] == M_OPT0 ? 0 : 1;
      head("MENU", S.opt[k].label); drawChoices(S.opt[k], g.opt[k]); break;
    }
    case M_SWAP:
      head("MENU", "SIDES"); lines("SWAP", 0, BONE, 2);
      rect(7, 13, 12, 14, teamColor(teamAt(0))); rect(45, 13, 12, 14, teamColor(teamAt(1))); break;
    case M_COLORS: {
      char n[8]; num(n, g.colors + 1, 1); int i = len(n); n[i] = '/'; num(n + i + 1, SET_COUNT, 1);
      head("MENU", "COLORS"); textC(32, 25, n, BONE, false);
      rect(8, 10, 22, 12, teamColor(0)); rect(34, 10, 22, 12, teamColor(1)); break;
    }
    case M_BRIGHT:
      head("MENU", "BRIGHT");
      for (int i = 0; i < 4; i++) {
        int h = i <= g.bright ? 5 * (i + 1) : 1;
        rect(13 + i * 10, 30 - h, 8, h, i <= g.bright ? ACCENT : DIM);
      }
      break;
    case M_SAVER: head("MENU", "SAVER"); lines(saver::name(saverSet.which), 0, ACCENT, 2); break;
    case M_ADD: head("MENU", "BUTTON"); lines("ADD", 0, ACCENT, 2); break;
    default: head("MENU", "EXIT"); lines("BACK TO", "THE GAME", ACCENT, 2); break;
  }
}

// The coin has a face for each team. It lands on the winner's, on the winner's side of the picture.
void drawToss() {
  static const uint8_t EDGE[11] = {10, 10, 10, 10, 9, 9, 8, 7, 6, 5, 3}, RIM[9] = {8, 8, 7, 7, 7, 6, 5, 4, 2};   // half the width, by row
  static const uint8_t BLACK[3] = {0, 0, 0};
  uint32_t into, lasts = 1;
  int k = tossStep(into, lasts), team = tossTeam, wide = 10, cx = 32, side = teamAt(0) == tossTeam ? 0 : 1;
  if (k < TOSS_TURNS) {
    bool past = 2 * into > lasts;                      // edge on in the middle of the half turn
    wide = (int)((past ? 2 * into - lasts : lasts - 2 * into) * 10 / lasts);
    if ((TOSS_TURNS - k - (past ? 1 : 0)) & 1) team ^= 1;
  } else {
    int tx = side ? 19 : 44; cx = sideCx(side);
    textC(tx, 13, side ? "RIGHT" : "LEFT", teamColor(tossTeam), false);
    textC(tx, 22, tossServes ? "SERVES" : "WINS", BONE, false);
  }
  textC(32, 0, "COIN TOSS", SKY, false);
  for (int y = -10; y <= 10; y++) {
    int row = y < 0 ? -y : y, w = EDGE[row] * wide / 10;
    rect(cx - w, 19 + y, 2 * w + 1, 1, teamColor(team));
    if (row > 8 || wide < 5) continue;                 // too narrow to see the rim
    int out = RIM[row] * wide / 10, in = row == 8 ? 0 : RIM[row + 1] * wide / 10 + 1;
    if (in > out) in = out;
    rect(cx - out, 19 + y, out - in + 1, 1, BLACK); rect(cx + in, 19 + y, out - in + 1, 1, BLACK);
  }
}

// Both cover the whole picture, so they read well from across a room.
void drawNote() {
  if (noteKind == SB_NOTE_CODE) {
    textC(32, 3, "PAIRING CODE", SKY, false);
    int v = noteValue, div = 100000;
    for (int i = 0; i < 6; i++, div /= 10) seg(6 + i * 8 + (i > 2 ? 4 : 0), 13, MED_W, MED_H, MED_T, SEG[v / div % 10], BONE);
    return;
  }
  if (noteKind == SB_NOTE_JOIN) {
    int id = (noteValue >> 8) - 1, v = noteValue & 255;
    if (v > 99) v = 99;
    textC(32, 3, id == SB_LEFT ? "ADD LEFT" : id == SB_BAR ? "ADD BAR" : id == SB_RIGHT ? "ADD RIGHT" : "ADD A BUTTON", SKY, false);
    if (v > 9) seg(24, 14, MED_W, MED_H, MED_T, SEG[v / 10], BONE);
    seg(v > 9 ? 33 : 29, 14, MED_W, MED_H, MED_T, SEG[v % 10], BONE);
    return;
  }
  if (noteKind == SB_NOTE_ADDED) {
    int id = noteValue > SB_RIGHT ? SB_BAR : noteValue;
    textC(32, 3, "BUTTON ADDED", SKY, false);
    textC(32, 15, BUTTON[id], buttonInk(id), false);
    return;
  }
  textC(32, 3, "UPDATING", SKY, false);
  char s[8]; num(s, noteValue, 1);
  int n = len(s); s[n] = '%'; s[n + 1] = 0;
  textC(32, 11, s, BONE, false);
  rect(6, 22, 52, 5, FAINT);
  rect(6, 22, 52 * noteValue / 100, 5, BONE);
}

// ------------------------------------------------------------------ screen saver
saver::World world() {
  saver::World w;
  w.left = teamColor(teamAt(0)); w.right = teamColor(teamAt(1));
  w.online = online; w.hasTime = hasTime; w.time = timeBase + (nowMs - timeAt) / 1000;
  w.h24 = saverSet.units & 1; w.celsius = saverSet.units & 2;
  w.hasSky = hasSky; w.night = night; w.temp = skyTemp; w.high = skyHigh; w.low = skyLow; w.code = skyCode;
  return w;
}

void showSaver() {
  if (saverSet.which == saver::NONE) return;
  settle();
  for (int s = 0; s < 2; s++) if (pend[s] >= 0) commitPending(s);     // or these two would end it in a moment
  if (g.setBreak) nextSet();
  menu = 0; cardUntil = 0; tossing = 0; saverOn = true;
  saver::start(saverSet.which, nowMs, world());
}

// Where two quick presses of a side button take a point off. Not where they choose what a score is worth
// or set the minutes, and not on the chess clock.
bool takesPoints() {
  int k = sp().kind;
  return k == K_RALLY || k == K_TENNIS || k == K_BASE || (k == K_TIMED && nValues() <= 1);
}

// One point less for this team: its last score, if that was the last thing to happen. Otherwise just the
// point, and the serve follows.
void takePoint(int s) {
  if (undoN && undoBy[undoN - 1] == s) { undo(); return; }
  if (g.over || g.setBreak || g.pts[s] <= 0) { snd(SB_SND_TICK); return; }
  pushUndo();
  int one = sp().kind == K_TIMED && sp().values[0] ? sp().values[0] : 1;
  g.pts[s] = (int16_t)(g.pts[s] > one ? g.pts[s] - one : 0);
  if (sp().kind == K_RALLY && sp().serve == SV_ROTATE) g.server = (uint8_t)rotServer();
  if (g.tiebreak) g.server = (uint8_t)tieServer();
  snd(SB_SND_UNDO); touch();
}

// Two quick presses of the bar start the screen saver. A clock has to stop at the first one, not after
// waiting for a second. So the bar works at once, and here that is taken back: a clock that ran goes on and
// has lost no time.
void barTwice() {
  int undone = undoN - (int)(pushes - before.pushes);
  undoN = undone > 0 ? undone : 0;
  copyGame(g, before.game);
  for (int s = 0; s < 2; s++) { pend[s] = before.pend[s]; pendT[s] = before.pendT[s]; }
  advance(lastMs - before.ticked);
  snd(SB_SND_TICK); touch(); showSaver();
}

bool doubles(int id) { return id == SB_BAR ? saverSet.which != saver::NONE : takesPoints(); }

void barTap(uint32_t since) {
  bool twice = before.once && since - before.at <= DOUBLE_MS && changes == before.changes;
  before.once = false;
  if (!doubles(SB_BAR)) { pressed(SB_BAR); return; }
  if (twice) { barTwice(); return; }
  copyGame(before.game, g);
  for (int s = 0; s < 2; s++) { before.pend[s] = pend[s]; before.pendT[s] = pendT[s]; }
  before.ticked = lastMs; before.pushes = pushes; before.at = nowMs;
  pressed(SB_BAR);
  before.once = true; before.changes = changes;
}

// A press that began at since. Two quick ones of a side button take a point off, so the first one waits:
// a score that went up and then down by two would look like a mistake.
void onTap(int id, uint32_t since) {
  if (menu) { before.once = false; menuTap(id); return; }
  if (id == SB_BAR) { settle(); barTap(since); return; }
  before.once = false;
  if (!doubles(id) || cardUntil || tossing) { pressed(id); return; }
  if (waitId == id && since - waitAt <= DOUBLE_MS) { waitId = -1; takePoint(teamOf(id)); return; }
  settle();
  waitCounts = !g.over && !g.setBreak;                 // otherwise it is no score, and need not wait
  if (!waitCounts) pressed(id);
  waitId = (int8_t)id; waitAt = nowMs;
}

void idle(uint32_t dt) {
  hushMs = hushMs > dt ? hushMs - dt : 0;
  if (hasTime) while (nowMs - timeAt >= 60000) { timeAt += 60000; timeBase += 60; }
  if (hasSky && nowMs - skyAt > SKY_MS) hasSky = false;
  if (saverOn) return;
  if (g.running || noteKind) { idleMs = 0; return; }   // a clock that runs is a game, press or no press
  idleMs += dt;
  uint32_t wait = SAVER_WAIT[saverSet.wait] * 60000u;
  if (sb_in_play() && wait < SCORE_WAIT_MS) wait = SCORE_WAIT_MS;
  if (idleMs >= wait) { idleMs = 0; showSaver(); }
}

// Every press comes by here first: 1 if it only ends the screen saver, or the wait for a wireless button.
int ends(int id) {
  idleMs = 0;
  if (noteKind == SB_NOTE_JOIN && id == SB_BAR && !hushMs) { wantsButton = -1; hushMs = WAKE_MS; snd(SB_SND_TICK); return 1; }
  if (!saverOn) return hushMs > 0;
  saverOn = false; hushMs = WAKE_MS; snd(SB_SND_TICK);
  return 1;
}

void render() {
  for (unsigned i = 0; i < sizeof(fb); i++) fb[i] = 0;
  if (noteKind) { drawNote(); return; }
  if (saverOn) { saver::show(nowMs, world()); return; }
  if (menu) { drawMenu(); return; }
  if (cardUntil) { lines(sp().l1, sp().l2, BONE, 0); return; }
  if (tossing) { drawToss(); return; }
  switch (sp().kind) {
    case K_RALLY: drawRally(); break;
    case K_TENNIS: drawTennis(); break;
    case K_TIMED: drawTimed(); break;
    case K_CHESS: drawChess(); break;
    case K_BASE: drawBase(); break;
    default: drawTimer(); break;
  }
}

}  // namespace

// ==================================================================== public
extern "C" {

void sb_init(void) {
  uint8_t *b = (uint8_t *)&g;
  for (unsigned i = 0; i < sizeof(Game); i++) b[i] = 0;
  g.ver = GAME_VER; g.bright = 2;
  undoN = 0; sndN = 0; menu = 0; noteKind = 0; wantsButton = 0; nowMs = lastMs = openAt = 0; changes = 0; cardUntil = 0;
  saverSet = {saver::MIX, 1, 0}; saverOn = false; idleMs = hushMs = 0; waitId = -1; before.once = false; online = hasTime = hasSky = false;
  for (int i = 0; i < 3; i++) { btn[i].down = 0; btn[i].fired = 0; btn[i].t0 = 0; }
  applyOptions(); resetGame(); render();
}

void sb_button(int id, int down, uint32_t now) {
  if (id < 0 || id > 2) return;
  nowMs = now; stir(now);
  Btn &b = btn[id];
  if (down && !b.down) { b.down = 1; b.t0 = now; b.fired = (uint8_t)ends(id); }
  else if (!down && b.down) { b.down = 0; if (!b.fired) onTap(id, b.t0); }
}

void sb_tick(uint32_t now) {
  uint32_t dt = now - lastMs;
  if (lastMs == 0 || dt > 2000) dt = 0;                // first call, or the clock jumped
  lastMs = now; nowMs = now;
  for (int i = 0; i < 3; i++)
    if (btn[i].down && !btn[i].fired && now - btn[i].t0 >= HOLD_MS) { btn[i].fired = 1; onHold(i); }
  if (waitId >= 0 && !btn[waitId].down && now - waitAt > DOUBLE_MS) settle();
  uint32_t was = changes;
  advance(dt);
  if (before.changes == was) before.changes = changes;       // what time does is no reason to forget the first press
  if (!g.over) openAt = now;
  idle(dt);
  render();
}

const uint8_t *sb_frame(void) { return fb; }
int sb_sound(void) {
  if (!sndN) return 0;
  int s = sndQ[0];
  for (int i = 1; i < sndN; i++) sndQ[i - 1] = sndQ[i];
  sndN--; return s;
}

int sb_sport_count(void) { return SPORT_COUNT; }
const char *sb_sport_name(int i) { return i >= 0 && i < SPORT_COUNT ? SPORTS[i].name : ""; }
const char *sb_sport_group(int i) { return i >= 0 && i < SPORT_COUNT ? SPORTS[i].group : ""; }
const char *sb_sport_note(int i) { return i >= 0 && i < SPORT_COUNT ? SPORTS[i].note : ""; }
int sb_sport(void) { return g.sport; }
void sb_select(int i) { settle(); selectSport(i); menu = 0; }
void sb_new_game(void) { settle(); newGame(); }
int sb_brightness(void) { return g.bright; }
uint32_t sb_changes(void) { return changes; }

int sb_save(uint8_t *buf, int cap) {
  if (cap < (int)sizeof(Game)) return 0;
  const uint8_t *a = (const uint8_t *)&g;
  for (unsigned i = 0; i < sizeof(Game); i++) buf[i] = a[i];
  return (int)sizeof(Game);
}

int sb_load(const uint8_t *buf, int n) {
  if (n != (int)sizeof(Game) || buf[0] != GAME_VER || buf[1] >= SPORT_COUNT) return 0;
  uint8_t *a = (uint8_t *)&g;
  for (unsigned i = 0; i < sizeof(Game); i++) a[i] = buf[i];
  g.running = 0;                                       // a clock never restarts on its own
  if (g.colors >= SET_COUNT) g.colors = 0;             // saved by a firmware that had more
  g.bright &= 3;
  undoN = 0; pend[0] = pend[1] = -1; menu = 0; cardUntil = 0; tossing = 0; waitId = -1; before.once = false;
  breakUntil = 0;                                      // a set break ends at the next tick
  return 1;
}

int sb_get(int what) {
  switch (what) {
    case SB_G_PTS_L: return g.pts[0];
    case SB_G_PTS_R: return g.pts[1];
    case SB_G_SETS_L: return g.sets[0];
    case SB_G_SETS_R: return g.sets[1];
    case SB_G_GAMES_L: return g.games[0];
    case SB_G_GAMES_R: return g.games[1];
    case SB_G_SERVER: return g.server;
    case SB_G_SERVER_NUM: return g.serverNum;
    case SB_G_OVER: return g.over;
    case SB_G_WINNER: return g.winner;
    case SB_G_PERIOD: return g.period;
    case SB_G_RUNNING: return g.running;
    case SB_G_CLOCK_S: return clockSeconds();
    case SB_G_INNING: return g.inning;
    case SB_G_HALF: return g.half;
    case SB_G_OUTS: return g.outs;
    case SB_G_TIEBREAK: return g.tiebreak;
    case SB_G_TURN: return g.turn;
    case SB_G_CHESS_L_S: return (int)((g.chess[0] + 999) / 1000);
    case SB_G_CHESS_R_S: return (int)((g.chess[1] + 999) / 1000);
    case SB_G_SET_BREAK: return g.setBreak;
    case SB_G_SWAP: return g.swap;
    case SB_G_MENU: return menu;
  }
  return 0;
}

void sb_tap(int id, uint32_t now) { if (id >= 0 && id <= 2) { nowMs = now; stir(now); if (!ends(id)) onTap(id, now); } }
void sb_presses(int id, int n, uint32_t now) {
  if (id < 0 || id > 2) return;
  nowMs = now; stir(now);
  if (ends(id)) return;
  settle(); before.once = false;
  if (n > 1 && !menu && doubles(id)) { if (id == SB_BAR) showSaver(); else takePoint(teamOf(id)); return; }
  if (g.over && !menu && !cardUntil && !tossing) { if (now - openAt > LATE_MS) newGame(); return; }
  for (int i = 0; i < n; i++) if (menu) menuTap(id); else pressed(id);
}
void sb_long_press(int id, uint32_t now) {
  if (id == SB_BAR || menu) { sb_hold(id, now); return; }
  if (id < 0 || id > 2) return;
  nowMs = now; stir(now);
  if (!ends(id)) { settle(); newGame(); }
}
void sb_hold(int id, uint32_t now) { if (id >= 0 && id <= 2) { nowMs = now; stir(now); if (!ends(id)) onHold(id); } }

const char *sb_button_label(int id) {
  bool bar = id == SB_BAR;
  if (id < 0 || id > 2) return "";
  if (bar && noteKind == SB_NOTE_JOIN) return "Cancel";
  if (saverOn) return "Wake up";
  if (menu) return bar ? "Choose" : id == SB_LEFT ? "Previous" : "Next";
  if (tossing) return "Go on";
  if (g.over) return bar ? "New game" : "";
  if (g.setBreak) return "Next set";
  const Sport &S = sp();
  switch (S.kind) {
    case K_RALLY: return bar ? "" : S.serve == SV_SIDEOUT ? "Rally won" : "Point";
    case K_TENNIS: return bar ? "" : "Point";
    case K_TIMED:
      if (!bar) return "Score";
      if (g.running) return "Stop";
      if (!g.periodEnd) return "Start";
      if (g.period + 1 >= g.p[P_PERIODS]) return "End game";
      return S.plabel == 'H' ? "Next half" : S.plabel == 'Q' ? "Next quarter" : "Next period";
    case K_CHESS:
      if (bar) return g.turn < 0 ? "" : g.running ? "Pause" : "Go on";
      return g.turn < 0 || (g.running && g.turn == teamOf(id)) ? "Done" : "";
    case K_BASE: return bar ? "Out" : "Run";
    default:
      if (bar) return g.clock == 0 ? "Reset" : g.running ? "Stop" : "Start";
      return g.running ? "" : id == SB_LEFT ? "1 min less" : "1 min more";
  }
}

int sb_can_next_period(void) { return sp().kind == K_TIMED && !g.over; }
int sb_next_period(void) {
  settle();
  if (!sb_can_next_period()) return 0;
  nextPeriod(); menu = 0; return 1;
}

int sb_in_play(void) {
  if (g.over) return 0;
  if (sp().kind == K_TIMER) return g.running;
  return g.pts[0] || g.pts[1] || g.sets[0] || g.sets[1] || g.games[0] || g.games[1] || g.outs || g.half ||
         g.inning > 1 || g.period || g.turn >= 0 || (sp().kind == K_TIMED && g.clock > 0);
}

static const Opt *optAt(int k) { return k >= 0 && k < 2 && sp().opt[k].label ? &sp().opt[k] : 0; }
int sb_opt_count(void) { return (optAt(0) ? 1 : 0) + (optAt(1) ? 1 : 0); }
const char *sb_opt_label(int k) { return optAt(k) ? optAt(k)->label : ""; }
int sb_opt_choices(int k) { return optAt(k) ? optAt(k)->n : 0; }
int sb_opt_value(int k, int i) { return optAt(k) && i >= 0 && i < optAt(k)->n ? optAt(k)->v[i] : 0; }
int sb_opt_is_switch(int k) { return optAt(k) && optAt(k)->param == P_GOLDEN; }
int sb_opt(int k) { return optAt(k) ? g.opt[k] : 0; }
void sb_set_opt(int k, int i) { settle(); if (optAt(k)) setOption(k, i); }
void sb_set_brightness(int i) { if (i >= 0 && i < 4) { g.bright = (uint8_t)i; changes++; } }

int sb_saver_count(void) { return saver::COUNT; }
const char *sb_saver_name(int i) { return saver::name(i); }
int sb_saver(void) { return saverSet.which; }
void sb_set_saver(int i) {
  if (i < 0 || i >= saver::COUNT) return;
  saverSet.which = (uint8_t)i; changes++; idleMs = 0;
  if (saverOn) { saverOn = false; showSaver(); }       // it changes over at once
}
int sb_saver_wait(void) { return saverSet.wait; }
void sb_set_saver_wait(int i) { if (i >= 0 && i < 4) { saverSet.wait = (uint8_t)i; changes++; } }
int sb_units(void) { return saverSet.units; }
void sb_set_units(int u) { if (u >= 0 && u < 4) { saverSet.units = (uint8_t)u; changes++; } }
void sb_show_saver(void) { showSaver(); }
int sb_saver_on(void) { return saverOn; }

// 0 is what a new scoreboard has: the mix after 5 minutes, 12 hours and Fahrenheit
uint32_t sb_saver_settings(void) { return saverSet.which | (uint32_t)((saverSet.wait + 3) & 3) << 8 | (uint32_t)saverSet.units << 10; }
void sb_load_saver_settings(uint32_t v) {
  saverSet.which = (v & 255) < saver::COUNT ? (uint8_t)(v & 255) : (uint8_t)saver::MIX;   // saved by a firmware that had more
  saverSet.wait = (uint8_t)(((v >> 8) + 1) & 3); saverSet.units = (uint8_t)(v >> 10 & 3);
}

void sb_set_online(int on) { online = on; if (!on) hasTime = hasSky = false; }
void sb_set_time(uint32_t local_s) { hasTime = true; timeBase = local_s; timeAt = nowMs; }
void sb_set_weather(int temp, int high, int low, int code, int day) {
  hasSky = true; skyAt = nowMs; skyTemp = temp; skyHigh = high; skyLow = low; skyCode = code; night = !day;
}

int sb_colors(void) { return g.colors; }
int sb_color_sets(void) { return SET_COUNT; }
void sb_set_colors(int i) { if (i >= 0 && i < SET_COUNT) { g.colors = (uint8_t)i; touch(); } }
int sb_color_ink(int set, int team) { return set >= 0 && set < SET_COUNT ? SETS[set][team & 1] : 0; }
int sb_inks(void) { return INK_COUNT; }
uint32_t sb_ink(int i) {
  if (i < 0 || i >= INK_COUNT) return 0;
  return (uint32_t)INK[i][0] << 16 | (uint32_t)INK[i][1] << 8 | INK[i][2];
}
void sb_swap_sides(void) { settle(); if (sp().kind != K_TIMER) { g.swap ^= 1; touch(); } }

void sb_note(int what, int value) {
  noteKind = what;
  noteValue = value < 0 ? 0 : what == SB_NOTE_UPDATE && value > 100 ? 100 : value;
}

void sb_set_wireless(int offer) { wireless = offer < 0 || offer > 1 + SB_RIGHT ? 1 : (uint8_t)offer; }
int sb_wants_button(void) { int v = wantsButton; wantsButton = 0; return v; }

int sb_pack(uint8_t *out, int cap) {
  uint8_t pal[16][3]; int n = 0;
  uint8_t at[SB_W * SB_H];
  for (int i = 0; i < SB_W * SB_H; i++) {
    const uint8_t *c = fb + i * 3;
    int k = 0;
    while (k < n && (pal[k][0] != c[0] || pal[k][1] != c[1] || pal[k][2] != c[2])) k++;
    if (k == n && n < 16) { pal[n][0] = c[0]; pal[n][1] = c[1]; pal[n][2] = c[2]; n++; }
    at[i] = (uint8_t)(k < 16 ? k : 15);                // no picture has more than 16: the tests make sure
  }
  int w = 0;
  if (cap < 1 + n * 3) return 0;
  out[w++] = (uint8_t)n;
  for (int k = 0; k < n; k++) for (int j = 0; j < 3; j++) out[w++] = pal[k][j];
  for (int i = 0; i < SB_W * SB_H;) {
    int r = 1;
    while (i + r < SB_W * SB_H && r < 271 && at[i + r] == at[i]) r++;
    if (w + (r < 16 ? 1 : 2) > cap) return 0;
    out[w++] = (uint8_t)(at[i] << 4 | (r < 16 ? r - 1 : 15));
    if (r >= 16) out[w++] = (uint8_t)(r - 16);
    i += r;
  }
  return w;
}

}  // extern "C"
