// Rule tests for the scoreboard core. Build and run:  firmware/test/run.sh
// With a folder as argument it writes *.rgb there instead: raw pictures of typical moments. With
// --app and a folder it writes the samples the tests of the app read (app/test/samples).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../scoreboard/src/core/sb_core.h"
#include "../scoreboard/src/core/sb_link.h"

static uint32_t T = 1000;
static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define EQ(a, b) do { checks++; int _a = (a), _b = (b); if (_a != _b) { fails++; printf("FAIL %s:%d  %s = %d, expected %d\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

static void run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 20) { T += 20; sb_tick(T); } }
// Two quick presses of a button are something else (see twoPresses). So tap waits until a point counts, and with the bar
// until the next press is a new one.
static int lastId = -1; static uint32_t lastT;
static void press(int id) { sb_button(id, 1, T); T += 60; sb_tick(T); sb_button(id, 0, T); sb_tick(T); lastId = id; lastT = T; }
static bool chooses() {                                // sports where a side button does something else than score a point
  for (const char *c : {"Basketball", "3x3 basketball", "Rugby", "American football", "Chess clock", "Countdown"}) if (!strcmp(sb_sport_name(sb_sport()), c)) return true;
  return false;
}
static void tap(int id) {
  if (id == SB_BAR && lastId == id && T - lastT < 400) run(400 - (T - lastT));
  press(id);
  if (id != SB_BAR && !sb_get(SB_G_MENU) && !chooses()) run(400);
}
static void hold(int id) { sb_button(id, 1, T); run(800); sb_button(id, 0, T); sb_tick(T); }
static void taps(int id, int n) { for (int i = 0; i < n; i++) tap(id); }
static int G(int w) { return sb_get(w); }
static int find(const char *name) { for (int i = 0; i < sb_sport_count(); i++) if (!strcmp(sb_sport_name(i), name)) return i; printf("no sport %s\n", name); fails++; return 0; }
static void start(const char *name) { sb_init(); T += 5000; sb_tick(T); sb_select(find(name)); run(2000); while (sb_sound()) {} }
static void endBreak() { run(5200); }

static void tableTennis() {
  start("Table tennis");
  int want[] = {0, 0, 1, 1, 0, 0, 1, 1};
  for (int i = 0; i < 8; i++) { EQ(G(SB_G_SERVER), want[i]); tap(SB_LEFT); }
  EQ(G(SB_G_PTS_L), 8);
  taps(SB_LEFT, 2); taps(SB_RIGHT, 10);                 // 10-10
  EQ(G(SB_G_PTS_L), 10); EQ(G(SB_G_PTS_R), 10); EQ(G(SB_G_SERVER), 0);
  tap(SB_LEFT); EQ(G(SB_G_SERVER), 1); EQ(G(SB_G_SETS_L), 0);      // 11-10 is not enough
  tap(SB_RIGHT); EQ(G(SB_G_SERVER), 0);                 // 11-11
  taps(SB_LEFT, 2); EQ(G(SB_G_SETS_L), 1); EQ(G(SB_G_SET_BREAK), 1);
  tap(SB_LEFT); EQ(G(SB_G_SET_BREAK), 0); EQ(G(SB_G_PTS_L), 0);    // a press only ends the break
  EQ(G(SB_G_SERVER), 1);                                // the other player serves first in set 2
  taps(SB_LEFT, 11); endBreak(); taps(SB_LEFT, 11);
  EQ(G(SB_G_OVER), 1); EQ(G(SB_G_WINNER), 0); EQ(G(SB_G_SETS_L), 3);
  tap(SB_LEFT); EQ(G(SB_G_PTS_L), 11);                  // nothing more is counted
  hold(SB_RIGHT); EQ(G(SB_G_OVER), 0); EQ(G(SB_G_PTS_L), 10);      // undo takes the last point back
  tap(SB_LEFT); EQ(G(SB_G_OVER), 1);
  tap(SB_BAR); EQ(G(SB_G_OVER), 0); EQ(G(SB_G_SETS_L), 0);         // the bar starts a new game
}

static void undoAndSwap() {
  start("Table tennis");
  tap(SB_LEFT); tap(SB_RIGHT); tap(SB_RIGHT);
  hold(SB_LEFT); EQ(G(SB_G_PTS_R), 1); hold(SB_LEFT); EQ(G(SB_G_PTS_R), 0); EQ(G(SB_G_PTS_L), 1);
  hold(SB_LEFT); hold(SB_LEFT); EQ(G(SB_G_PTS_L), 0);
  // swap sides in the menu: the left button now scores for the team that moved to the left
  hold(SB_BAR); EQ(G(SB_G_MENU), 1); taps(SB_RIGHT, 4); tap(SB_BAR);   // game, sport, best of, points, sides
  EQ(G(SB_G_SWAP), 1);
  if (G(SB_G_MENU)) hold(SB_BAR);
  EQ(G(SB_G_MENU), 0);
  tap(SB_LEFT); EQ(G(SB_G_PTS_R), 1); EQ(G(SB_G_PTS_L), 0);
}

static void badminton() {
  start("Badminton");
  for (int i = 0; i < 29; i++) { tap(SB_LEFT); tap(SB_RIGHT); }
  EQ(G(SB_G_PTS_L), 29); EQ(G(SB_G_SETS_L), 0); EQ(G(SB_G_SERVER), 1);
  tap(SB_LEFT); EQ(G(SB_G_SETS_L), 1);                  // 30-29 wins at the cap
}

static void volleyball() {
  start("Volleyball");
  for (int set = 0; set < 4; set++) { taps(set % 2 ? SB_RIGHT : SB_LEFT, 25); endBreak(); }
  EQ(G(SB_G_SETS_L), 2); EQ(G(SB_G_SETS_R), 2);
  taps(SB_LEFT, 14); EQ(G(SB_G_OVER), 0); tap(SB_LEFT);
  EQ(G(SB_G_OVER), 1); EQ(G(SB_G_WINNER), 0);           // the fifth set ends at 15
}

static void pickleball() {
  start("Pickleball");
  EQ(G(SB_G_SERVER), 0); EQ(G(SB_G_SERVER_NUM), 2);     // 0-0-2
  tap(SB_RIGHT); EQ(G(SB_G_PTS_R), 0); EQ(G(SB_G_SERVER), 1); EQ(G(SB_G_SERVER_NUM), 1);   // side out
  tap(SB_RIGHT); EQ(G(SB_G_PTS_R), 1);
  tap(SB_LEFT); EQ(G(SB_G_SERVER), 1); EQ(G(SB_G_SERVER_NUM), 2); EQ(G(SB_G_PTS_L), 0);
  tap(SB_LEFT); EQ(G(SB_G_SERVER), 0); EQ(G(SB_G_SERVER_NUM), 1);
  taps(SB_LEFT, 11); EQ(G(SB_G_OVER), 1); EQ(G(SB_G_WINNER), 0);
}

static void tennis() {
  start("Tennis");
  taps(SB_LEFT, 4); EQ(G(SB_G_GAMES_L), 1); EQ(G(SB_G_SERVER), 1);
  taps(SB_LEFT, 3); taps(SB_RIGHT, 3);                  // deuce
  tap(SB_LEFT); EQ(G(SB_G_PTS_L), 4); tap(SB_RIGHT); EQ(G(SB_G_PTS_L), 3); EQ(G(SB_G_PTS_R), 3);
  taps(SB_RIGHT, 2); EQ(G(SB_G_GAMES_R), 1);
  for (int i = 0; i < 5; i++) { taps(SB_LEFT, 4); taps(SB_RIGHT, 4); }   // 6-6
  EQ(G(SB_G_GAMES_L), 6); EQ(G(SB_G_GAMES_R), 6); EQ(G(SB_G_TIEBREAK), 1);
  int first = G(SB_G_SERVER);
  tap(SB_LEFT); EQ(G(SB_G_SERVER), first ^ 1); tap(SB_LEFT); EQ(G(SB_G_SERVER), first ^ 1); tap(SB_LEFT); EQ(G(SB_G_SERVER), first);
  taps(SB_LEFT, 4); EQ(G(SB_G_SETS_L), 1); EQ(G(SB_G_TIEBREAK), 0); EQ(G(SB_G_GAMES_L), 0);
  for (int i = 0; i < 6; i++) taps(SB_LEFT, 4);
  EQ(G(SB_G_OVER), 1); EQ(G(SB_G_WINNER), 0);
  start("Padel");
  taps(SB_LEFT, 3); taps(SB_RIGHT, 3); tap(SB_RIGHT); EQ(G(SB_G_GAMES_R), 1);   // golden point
}

static void soccer() {
  start("Soccer");
  EQ(G(SB_G_RUNNING), 0); tap(SB_BAR); EQ(G(SB_G_RUNNING), 1);
  tap(SB_LEFT); EQ(G(SB_G_PTS_L), 1);
  run(10 * 60000); EQ(G(SB_G_CLOCK_S), 600);
  run(35 * 60000 + 90000); EQ(G(SB_G_RUNNING), 1); EQ(G(SB_G_CLOCK_S), 46 * 60 + 30);   // added time
  tap(SB_BAR); EQ(G(SB_G_RUNNING), 0);
  tap(SB_BAR); EQ(G(SB_G_PERIOD), 1); EQ(G(SB_G_CLOCK_S), 45 * 60); EQ(G(SB_G_RUNNING), 0);
  hold(SB_LEFT); EQ(G(SB_G_PERIOD), 0); EQ(G(SB_G_CLOCK_S), 46 * 60 + 30);       // undo goes back a half
  tap(SB_BAR); tap(SB_BAR); run(45 * 60000 + 1000); tap(SB_BAR); tap(SB_BAR);
  EQ(G(SB_G_OVER), 1); EQ(G(SB_G_WINNER), 0);
}

static void basketball() {
  start("Basketball");
  tap(SB_LEFT); EQ(G(SB_G_PTS_L), 0); run(1600); EQ(G(SB_G_PTS_L), 2);
  taps(SB_LEFT, 2); run(1600); EQ(G(SB_G_PTS_L), 5);
  taps(SB_RIGHT, 3); run(1600); EQ(G(SB_G_PTS_R), 1);
  taps(SB_RIGHT, 4); run(1600); EQ(G(SB_G_PTS_R), 1);  // the fourth press cancels
  hold(SB_RIGHT); EQ(G(SB_G_PTS_R), 0);
  tap(SB_BAR); run(60000); EQ(G(SB_G_CLOCK_S), 9 * 60);
  run(9 * 60000 + 500); EQ(G(SB_G_RUNNING), 0); EQ(G(SB_G_CLOCK_S), 0);
  tap(SB_BAR); EQ(G(SB_G_PERIOD), 1); EQ(G(SB_G_CLOCK_S), 600);
}

static void chess() {
  start("Chess clock");
  tap(SB_RIGHT); EQ(G(SB_G_TURN), 0); run(30000); EQ(G(SB_G_CHESS_L_S), 270); EQ(G(SB_G_CHESS_R_S), 300);
  tap(SB_RIGHT); EQ(G(SB_G_TURN), 0);                   // not your turn
  tap(SB_LEFT); EQ(G(SB_G_TURN), 1); run(10000); EQ(G(SB_G_CHESS_R_S), 290);
  tap(SB_BAR); run(60000); EQ(G(SB_G_CHESS_R_S), 290);  // paused
  tap(SB_BAR); run(291000); EQ(G(SB_G_OVER), 1); EQ(G(SB_G_WINNER), 0);
}

static void baseball() {
  start("Baseball");
  tap(SB_LEFT); taps(SB_BAR, 3); EQ(G(SB_G_HALF), 1); EQ(G(SB_G_OUTS), 0);
  taps(SB_BAR, 3); EQ(G(SB_G_INNING), 2); EQ(G(SB_G_HALF), 0);
  for (int i = 0; i < 7 * 6; i++) tap(SB_BAR);          // through the 8th
  EQ(G(SB_G_INNING), 9); taps(SB_BAR, 3); EQ(G(SB_G_HALF), 1); EQ(G(SB_G_OVER), 0);   // away leads 1-0
  tap(SB_RIGHT); EQ(G(SB_G_OVER), 0); tap(SB_RIGHT); EQ(G(SB_G_OVER), 1); EQ(G(SB_G_WINNER), 1);   // walk-off
  start("Softball");
  tap(SB_RIGHT);
  for (int i = 0; i < 6 * 6 + 3; i++) tap(SB_BAR);      // home leads after the top of the 7th
  EQ(G(SB_G_OVER), 1); EQ(G(SB_G_WINNER), 1);
}

static void menuAndSave() {
  start("Table tennis");
  taps(SB_LEFT, 3);
  hold(SB_BAR); EQ(G(SB_G_MENU), 1);
  tap(SB_RIGHT); tap(SB_BAR); EQ(G(SB_G_MENU), 2);      // GAME, then SPORT
  tap(SB_RIGHT); tap(SB_BAR); EQ(G(SB_G_MENU), 0); EQ(sb_sport(), 1); EQ(G(SB_G_PTS_L), 0);
  run(2000); taps(SB_RIGHT, 7);
  uint8_t buf[256]; int n = sb_save(buf, sizeof buf); CHECK(n > 0);
  sb_init(); EQ(sb_sport(), 0);
  EQ(sb_load(buf, n), 1); EQ(sb_sport(), 1); EQ(G(SB_G_PTS_R), 7);
  buf[0] ^= 0x55; EQ(sb_load(buf, n), 0);
}

// GAME in the menu: start new, coin toss
static void inGame(int right) {                           // take the choice that many steps to the right
  hold(SB_BAR); if (sb_can_next_period()) tap(SB_RIGHT);
  tap(SB_BAR); EQ(G(SB_G_MENU), 3); taps(SB_RIGHT, right); tap(SB_BAR);
}

static void gameChoices() {
  start("Table tennis"); taps(SB_LEFT, 3);
  hold(SB_BAR); tap(SB_BAR); EQ(G(SB_G_MENU), 3); EQ(G(SB_G_PTS_L), 3);   // one press only opens the choices
  hold(SB_BAR); EQ(G(SB_G_MENU), 0); EQ(G(SB_G_PTS_L), 3);
  inGame(0); EQ(G(SB_G_MENU), 0); EQ(G(SB_G_PTS_L), 0); hold(SB_LEFT); EQ(G(SB_G_PTS_L), 3);   // and it can be taken back

  hold(SB_BAR); tap(SB_BAR); taps(SB_RIGHT, 2); tap(SB_BAR); EQ(G(SB_G_PTS_L), 0); hold(SB_LEFT); EQ(G(SB_G_PTS_L), 3);   // two choices, round to the first
  start("Soccer"); tap(SB_LEFT); inGame(0); EQ(G(SB_G_PTS_L), 0);         // also behind "next half" in a timed sport
}

static void coinToss() {
  int left = 0, same = 0, last = -1;
  const int N = 400;
  for (int i = 0; i < N; i++) {
    start("Table tennis"); run(20 * (i * 7 % 50)); inGame(1);
    CHECK(!strcmp(sb_button_label(SB_BAR), "Go on"));
    int w = G(SB_G_SERVER); left += w == 0; same += w == last; last = w;
    if (i > 3) { tap(SB_LEFT); continue; }                // a press ends the show and is not a point
    run(9000); EQ(G(SB_G_PTS_L) + G(SB_G_PTS_R), 0); CHECK(strcmp(sb_button_label(SB_BAR), "Go on"));   // it ends by itself
    tap(SB_LEFT); tap(SB_LEFT); EQ(G(SB_G_SERVER), w ^ 1); hold(SB_LEFT); hold(SB_LEFT); EQ(G(SB_G_SERVER), w);   // the serve goes on from there
  }
  CHECK(left > N * 2 / 5 && left < N * 3 / 5); CHECK(same > N * 2 / 5 && same < N * 3 / 5);   // a fair coin

  // it lands on the winner's side, in the winner's colour, also when the sides are swapped
  for (int i = 0; i < 12; i++) {
    start("Tennis"); if (i & 1) sb_swap_sides();
    run(20 * (i * 11 % 37)); inGame(1); run(3000);
    int side = G(SB_G_SERVER) ^ (i & 1);
    const uint8_t *p = sb_frame() + (19 * SB_W + (side ? 50 : 13)) * 3;
    EQ((int)((uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]), (int)sb_ink(sb_color_ink(0, G(SB_G_SERVER))));
  }
  // once a game is on, the coin leaves the serve alone; a sport without a serve has none to give
  for (int i = 0; i < 12; i++) {
    start("Table tennis"); tap(SB_LEFT); run(20 * i); inGame(1); EQ(G(SB_G_SERVER), 0); EQ(G(SB_G_PTS_L), 1);
    start("Foosball"); run(20 * i); inGame(1); EQ(G(SB_G_SERVER), 0);
  }
  start("Pickleball"); inGame(1); EQ(G(SB_G_SERVER_NUM), 2);
  hold(SB_BAR); EQ(G(SB_G_MENU), 1); hold(SB_BAR); CHECK(strcmp(sb_button_label(SB_LEFT), "Go on"));
}

static void everySportDraws() {
  for (int i = 0; i < sb_sport_count(); i++) {
    sb_init(); T += 5000; sb_tick(T); sb_select(i); run(2000);
    tap(SB_LEFT); tap(SB_RIGHT); tap(SB_BAR); run(2000);
    const uint8_t *f = sb_frame(); int lit = 0;
    for (int k = 0; k < SB_W * SB_H * 3; k += 3) lit += (f[k] | f[k + 1] | f[k + 2]) != 0;
    CHECK(lit > 40);
    CHECK(strlen(sb_sport_name(i)) > 0 && strlen(sb_sport_note(i)) > 10);
  }
}

// ---------------------------------------------------------------- the menu's pictures
static std::vector<uint8_t> menuLines() {                 // the picture below the top line
  const uint8_t *f = sb_frame(); return std::vector<uint8_t>(f + SB_W * 8 * 3, f + SB_W * SB_H * 3);
}
static uint32_t lamp(int x, int y) { const uint8_t *p = sb_frame() + (y * SB_W + x) * 3; return (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]; }

static void menuPictures() {
  // the menu shows the whole name of the sport: no two sports may look the same there
  std::vector<std::vector<uint8_t>> seen;
  for (int i = 0; i < sb_sport_count(); i++) {
    bool found = false;
    for (int k = 0; k < 4 && !found; k++) {               // "sport" is the item that opens the list
      start(sb_sport_name(i)); hold(SB_BAR); taps(SB_RIGHT, k);
      std::vector<uint8_t> at = menuLines();
      tap(SB_BAR);
      if (G(SB_G_MENU) != 2) continue;
      found = true;
      for (auto &s : seen) CHECK(s != at);
      seen.push_back(at);
    }
    CHECK(found);
  }

  // on every item of every sport MENU stays in the left corner, clear of the item's own name in the right one
  std::vector<uint32_t> menuWord;
  for (int i = 0; i < sb_sport_count(); i++) {
    start(sb_sport_name(i)); hold(SB_BAR);
    std::vector<std::vector<uint32_t>> names;
    const std::vector<uint8_t> first = menuLines();
    do {
      std::vector<uint32_t> word, name; bool edge = false, clear = true;
      for (int y = 0; y < 8; y++) for (int x = 0; x < SB_W; x++) {
        if (x < 21) word.push_back(lamp(x, y)); else name.push_back(lamp(x, y));
        if (x == 62 && lamp(x, y)) edge = true;
        if (((x > 20 && x < 24) || x == 63) && lamp(x, y)) clear = false;
      }
      if (menuWord.empty()) menuWord = word;
      // the choices stay clear of the arrows
      for (int y = 8; y < SB_H; y++) if (lamp(4, y) || lamp(60, y)) clear = false;
      CHECK(word == menuWord); CHECK(edge); CHECK(clear);
      for (auto &o : names) CHECK(o != name);
      names.push_back(name);
      tap(SB_RIGHT);
    } while (menuLines() != first && names.size() < 20);
    CHECK((int)names.size() == 6 + sb_opt_count() + sb_can_next_period() + (strcmp(sb_sport_name(i), "Countdown") != 0));
  }

  // every choice of every option looks different, and pressing the bar goes through all of them
  for (int i = 0; i < sb_sport_count(); i++) {
    start(sb_sport_name(i));
    for (int k = 0; k < sb_opt_count(); k++) {
      hold(SB_BAR); taps(SB_RIGHT, 2 + k + sb_can_next_period());
      std::vector<std::vector<uint8_t>> looks;
      for (int c = 0; c < sb_opt_choices(k); c++) {
        EQ(sb_opt(k), c); for (auto &o : looks) CHECK(o != menuLines());
        looks.push_back(menuLines()); tap(SB_BAR);
      }
      EQ(sb_opt(k), 0); CHECK(looks[0] == menuLines()); hold(SB_BAR);
    }
  }

  // the item's name is not white, and not in the colour of MENU either
  start("Table tennis"); hold(SB_BAR);
  CHECK(lamp(62, 0) != 0); CHECK(lamp(62, 0) != 0xF2F1EC); CHECK(lamp(62, 0) != lamp(1, 0));

  // the N of MENU has its diagonal and both its legs, corner to corner
  start("Table tennis"); hold(SB_BAR);
  for (int y = 0; y < 6; y++) { CHECK(lamp(11, y) != 0); CHECK(lamp(14, y) != 0); }

  // every colour set is reached with the bar, comes back round, and is saved; an unknown one is not used
  EQ(sb_color_sets(), 12);
  start("Table tennis");
  for (int s = 0; s < sb_color_sets(); s++) {
    sb_set_colors(s); T += 20; sb_tick(T);
    uint8_t buf[256]; int n = sb_save(buf, sizeof buf); sb_set_colors(0); EQ(sb_load(buf, n), 1); EQ(sb_colors(), s);
    sb_tick(T); CHECK(sb_ink(sb_color_ink(s, 0)) != 0 && sb_ink(sb_color_ink(s, 1)) != 0);
    for (int o = 0; o < s; o++) CHECK(sb_color_ink(o, 0) != sb_color_ink(s, 0) || sb_color_ink(o, 1) != sb_color_ink(s, 1));
  }
  uint8_t buf[256]; int n = sb_save(buf, sizeof buf); buf[5] = 200; EQ(sb_load(buf, n), 1); EQ(sb_colors(), 0);
  start("Table tennis"); hold(SB_BAR); taps(SB_RIGHT, 5);   // game, sport, best of, points, sides, colours
  for (int s = 1; s <= sb_color_sets(); s++) {
    tap(SB_BAR); EQ(sb_colors(), s % sb_color_sets());
    EQ((int)lamp(12, 14), (int)sb_ink(sb_color_ink(sb_colors(), 0))); EQ((int)lamp(50, 14), (int)sb_ink(sb_color_ink(sb_colors(), 1)));
  }
}

// ---------------------------------------------------------------- the app's side
static std::vector<uint8_t> pack() { std::vector<uint8_t> b(SB_PACK_MAX); b.resize((size_t)sb_pack(b.data(), (int)b.size())); return b; }

// what the app does with a packed picture
static bool samePicture(const std::vector<uint8_t> &b) {
  if (b.empty()) return false;
  std::vector<uint8_t> px; size_t at = 1 + b[0] * 3u;
  while (at < b.size()) {
    int c = b[at] >> 4, n = (b[at] & 15) + 1; at++;
    if (n == 16) { if (at >= b.size()) return false; n += b[at++]; }
    if (c >= b[0]) return false;
    while (n--) for (int j = 0; j < 3; j++) px.push_back(b[1 + (size_t)c * 3 + (size_t)j]);
  }
  return px.size() == SB_W * SB_H * 3 && !memcmp(px.data(), sb_frame(), px.size());
}
static void cmd(std::vector<uint8_t> c) { T += 20; EQ(sb_link_run(c.data(), (int)c.size(), T), 1); sb_tick(T); }
// as long as it gets: six wireless buttons, each with its battery
static const char *ZB = "\"zb\":{\"j\":180,\"n\":255,\"w\":5,\"b\":[[2,100,\"3F2A\"],[2,100,\"3F2A\"],[1,100,\"3F2A\"],[0,-1,\"3F2A\"],[3,100,\"3F2A\"],[2,100,\"3F2A\"]]}";
static std::string status() { char b[512]; int n = sb_link_status(b, sizeof b, "64x32", "1.2.3", 1, ZB); return std::string(b, (size_t)n); }
static bool has(const std::string &s, const char *t) { return s.find(t) != std::string::npos; }

static void packing() {
  size_t most = 0, words = 0;
  for (int i = 0; i < sb_sport_count(); i++) {
    start(sb_sport_name(i));
    for (int k = 0; k < 60; k++) {                       // play a little, look into the menu, look at every picture
      if (k == 40) hold(SB_BAR);
      tap(k % 7 == 3 ? SB_BAR : k % 3 ? SB_LEFT : SB_RIGHT); run(k % 5 * 300);
      std::vector<uint8_t> p = pack();
      CHECK(samePicture(p));
      if (p.size() > most) most = p.size();
      std::string s = status();
      CHECK(!s.empty());
      if (s.size() > words) words = s.size();
    }
    char b[256];
    CHECK(sb_link_sport(i, b, sizeof b, 253) > 0 && has(b, "\"d\":"));   // the usual connection takes the note too
    CHECK(sb_link_sport(i, b, sizeof b, 100) > 0 && strlen(b) <= 100);      // a poor one still gets the name
  }
  CHECK(words < 512);                                    // one Bluetooth value holds 512
  uint8_t small[20];
  EQ(sb_pack(small, sizeof small), 0);
  printf("packed picture up to %zu bytes, status up to %zu\n", most, words);
}

static void remote() {
  start("Table tennis");
  EQ(sb_in_play(), 0);
  cmd({'T', 0}); run(400); EQ(sb_in_play(), 1); cmd({'T', 0}); cmd({'T', 2}); run(400); EQ(G(SB_G_PTS_L), 2); EQ(G(SB_G_PTS_R), 1);
  cmd({'H', 2}); EQ(G(SB_G_PTS_R), 0); EQ(G(SB_G_PTS_L), 2);        // a hold takes the last one back
  cmd({'O', 1, 1}); CHECK(has(status(), "{\"n\":\"POINTS\",\"i\":1,\"on\":0,\"v\":[11,21]}"));
  EQ(G(SB_G_PTS_L), 2);                                   // an option does not end the game
  cmd({'O', 1, 9}); cmd({'O', 7, 0}); EQ(sb_opt(1), 1);   // there is no such choice
  cmd({'W'}); EQ(G(SB_G_SWAP), 1); cmd({'T', 0}); run(400); EQ(G(SB_G_PTS_R), 1);
  cmd({'C', 2}); EQ(sb_colors(), 2); cmd({'C', 11}); EQ(sb_colors(), 11); cmd({'C', 12}); EQ(sb_colors(), 11);
  cmd({'L', 0}); EQ(sb_brightness(), 0); cmd({'L', 200}); EQ(sb_brightness(), 0);
  cmd({'G'}); EQ(G(SB_G_PTS_L), 0);
  cmd({'S', (uint8_t)find("Basketball")}); EQ(sb_sport(), find("Basketball")); cmd({'S', 250}); EQ(sb_sport(), find("Basketball"));
  cmd({'T'}); cmd({'T', 9}); cmd({'H', 9}); cmd({'S'}); cmd({'O'}); cmd({'O', 0}); cmd({'C'}); cmd({'L'});      // cut short: nothing happens
  EQ(sb_sport(), find("Basketball")); EQ(G(SB_G_PTS_L), 0);
  EQ(sb_link_run((const uint8_t *)"Z", 1, T), 0); EQ(sb_link_run((const uint8_t *)"", 0, T), 0);

  // the buttons are named after what they do
  run(2000);
  CHECK(!strcmp(sb_button_label(SB_BAR), "Start")); cmd({'T', 1}); CHECK(!strcmp(sb_button_label(SB_BAR), "Stop"));
  run(10 * 60000 + 100); CHECK(!strcmp(sb_button_label(SB_BAR), "Next quarter")); cmd({'T', 1}); EQ(G(SB_G_PERIOD), 1);
  EQ(sb_can_next_period(), 1); cmd({'N'}); cmd({'N'}); EQ(G(SB_G_PERIOD), 3); cmd({'N'}); EQ(G(SB_G_OVER), 1);
  EQ(sb_can_next_period(), 0); CHECK(!strcmp(sb_button_label(SB_BAR), "New game")); CHECK(!strcmp(sb_button_label(SB_LEFT), ""));
  cmd({'T', 1}); EQ(G(SB_G_OVER), 0); cmd({'H', 1}); EQ(G(SB_G_MENU), 1); CHECK(!strcmp(sb_button_label(SB_BAR), "Choose"));

  // "add button" is in the menu only with a Zigbee board
  for (int on = 0; on < 2; on++) {
    start("Table tennis"); sb_set_wireless(on); hold(SB_BAR);
    for (int i = 0; i < 8; i++) tap(SB_RIGHT);             // game, sport, best of, points, sides, colours, bright, saver, then this
    tap(SB_BAR); EQ(G(SB_G_MENU), on ? 4 : 0); EQ(sb_wants_button(), 0);
  }
  // it asks which of the three the new one will be, and offers the one that is free
  static const int THREE[3] = {SB_LEFT, SB_BAR, SB_RIGHT};
  for (int offer : THREE) for (int steps = -3; steps <= 3; steps++) {
    start("Table tennis"); sb_set_wireless(1 + offer); hold(SB_BAR); taps(SB_RIGHT, 8); tap(SB_BAR);
    CHECK(!strcmp(sb_button_label(SB_BAR), "Choose"));
    taps(steps < 0 ? SB_LEFT : SB_RIGHT, steps < 0 ? -steps : steps); EQ(sb_wants_button(), 0);
    tap(SB_BAR); EQ(G(SB_G_MENU), 0); EQ(sb_wants_button(), 1 + (offer + steps + 3) % 3); EQ(sb_wants_button(), 0);
    EQ(G(SB_G_PTS_L), 0); EQ(G(SB_G_PTS_R), 0);
  }
  hold(SB_BAR); taps(SB_RIGHT, 8); tap(SB_BAR); EQ(G(SB_G_MENU), 4); hold(SB_BAR); EQ(G(SB_G_MENU), 0); EQ(sb_wants_button(), 0);   // changed their mind
  sb_set_wireless(0);

  // the bar stops the countdown, however it is pressed and whoever started it, and does nothing else
  for (int how = 0; how < 6; how++) {
    start("Basketball"); tap(SB_LEFT); run(3000); int points = G(SB_G_PTS_L);
    sb_note(SB_NOTE_JOIN, 30 | (how & 1 ? (SB_LEFT + 1) << 8 : 0)); run(100); CHECK(!strcmp(sb_button_label(SB_BAR), "Cancel")); EQ(sb_wants_button(), 0);
    if (how == 0) press(SB_BAR); else if (how == 1) hold(SB_BAR); else if (how == 2) sb_tap(SB_BAR, T); else if (how == 3) sb_hold(SB_BAR, T); else if (how == 4) sb_long_press(SB_BAR, T); else { press(SB_BAR); run(60); press(SB_BAR); }
    EQ(sb_wants_button(), -1); EQ(sb_wants_button(), 0); sb_note(SB_NOTE_NONE, 0); run(2000);
    EQ(G(SB_G_MENU), 0); EQ(G(SB_G_RUNNING), 0); EQ(sb_saver_on(), 0); EQ(G(SB_G_PTS_L), points); EQ(sb_wants_button(), 0);
    tap(SB_BAR); EQ(G(SB_G_RUNNING), 1);                   // and then it is the bar again
  }
  // the press that starts the countdown does not stop it, even when it is a slow one
  start("Table tennis"); sb_set_wireless(1); hold(SB_BAR); taps(SB_RIGHT, 8); tap(SB_BAR);
  sb_button(SB_BAR, 1, T); run(500); sb_button(SB_BAR, 0, T); EQ(sb_wants_button(), 1); sb_note(SB_NOTE_JOIN, 60 | 1 << 8); run(1000); EQ(sb_wants_button(), 0);
  press(SB_BAR); EQ(sb_wants_button(), -1); sb_note(SB_NOTE_NONE, 0); sb_set_wireless(0); run(1000);

  // the things that cover the game
  start("Tennis"); tap(SB_LEFT); std::vector<uint8_t> game = pack();
  sb_note(SB_NOTE_CODE, 42); sb_tick(T); std::vector<uint8_t> code = pack(); CHECK(samePicture(code)); CHECK(code != game);
  sb_note(SB_NOTE_UPDATE, 250); sb_tick(T); CHECK(samePicture(pack()));
  sb_note(SB_NOTE_JOIN, 9); sb_tick(T); CHECK(samePicture(pack())); std::vector<uint8_t> any = pack();
  for (int id : THREE) { sb_note(SB_NOTE_JOIN, 9 | (id + 1) << 8); sb_tick(T); CHECK(samePicture(pack())); CHECK(pack() != any); }
  sb_note(SB_NOTE_ADDED, 2); sb_tick(T); CHECK(samePicture(pack()));
  sb_note(SB_NOTE_NONE, 0); sb_tick(T); CHECK(pack() == game);
}

static void settle() { T = (T / 800 + 1) * 800 + 400; sb_tick(T); }   // a moment when blinking things are lit

// Two quick presses of a side button take a point off that side. What two presses of the bar do is in test_saver.cpp.
static std::vector<uint8_t> saved() { std::vector<uint8_t> b(256); b.resize((size_t)sb_save(b.data(), 256)); return b; }
static void twice(int id) { run(500); press(id); run(200); press(id); run(500); }
static void twoPresses() {
  start("Table tennis"); taps(SB_LEFT, 3); tap(SB_RIGHT);
  twice(SB_RIGHT); EQ(G(SB_G_PTS_R), 0); EQ(G(SB_G_PTS_L), 3); EQ(G(SB_G_SERVER), 1);
  twice(SB_LEFT); EQ(G(SB_G_PTS_L), 2); twice(SB_LEFT); EQ(G(SB_G_PTS_L), 1); EQ(G(SB_G_SERVER), 0); twice(SB_LEFT); twice(SB_LEFT); EQ(G(SB_G_PTS_L), 0); EQ(G(SB_G_PTS_R), 0);
  // the score goes straight down, never up first: whatever the two presses are like, and also when it was the point that won
  for (int points : {5, 11}) for (int gap = 20; gap <= 340; gap += 40) for (int length : {40, 120, 400}) {
    start("Table tennis"); taps(SB_LEFT, points); int most = 0;
    auto watch = [&](int ms) { for (int i = 0; i < ms; i += 20) { run(20); if (G(SB_G_PTS_L) > most) most = G(SB_G_PTS_L); } };
    sb_button(SB_LEFT, 1, T); watch(100); sb_button(SB_LEFT, 0, T); watch(gap); sb_button(SB_LEFT, 1, T); watch(length); sb_button(SB_LEFT, 0, T); watch(600);
    EQ(G(SB_G_PTS_L), points - 1); CHECK(most <= points);
  }
  // one press: the score is darker at once, and a third of a second later there is the point
  for (const char *name : {"Table tennis", "Tennis", "Soccer", "Baseball"}) {
    start(name); tap(SB_LEFT); auto light = [](int from) { long n = 0; const uint8_t *f = sb_frame(); for (int y = 8; y < SB_H; y++) for (int x = from; x < from + 24; x++) for (int c = 0; c < 3; c++) n += f[(y * SB_W + x) * 3 + c]; return n; };
    settle(); long l = light(0), r = light(40); press(SB_LEFT); CHECK(light(0) < l / 2); EQ(light(40), r); int before = G(SB_G_PTS_L);
    run(340); EQ(G(SB_G_PTS_L), before); run(40); EQ(G(SB_G_PTS_L), before + 1); CHECK(light(0) > l / 2);
  }
  // what comes next does not lose the point that still waits, or give it to the wrong team
  start("Table tennis"); press(SB_LEFT); hold(SB_BAR); EQ(G(SB_G_MENU), 1); EQ(G(SB_G_PTS_L), 1);
  start("Table tennis"); press(SB_LEFT); hold(SB_LEFT); EQ(G(SB_G_PTS_L), 0); press(SB_LEFT); hold(SB_RIGHT); EQ(G(SB_G_PTS_L), 0);
  start("Table tennis"); press(SB_LEFT); cmd({'W'}); run(400); EQ(G(SB_G_PTS_L), 1); EQ(G(SB_G_PTS_R), 0);
  start("Table tennis"); press(SB_LEFT); cmd({'G'}); run(400); EQ(G(SB_G_PTS_L), 0); hold(SB_LEFT); EQ(G(SB_G_PTS_L), 1);
  start("Soccer"); press(SB_LEFT); cmd({'N'}); run(400); EQ(G(SB_G_PTS_L), 1); EQ(G(SB_G_PERIOD), 1);
  start("Soccer"); press(SB_LEFT); press(SB_BAR); EQ(G(SB_G_PTS_L), 1); EQ(G(SB_G_RUNNING), 1); run(400); EQ(G(SB_G_PTS_L), 1);
  start("Table tennis"); press(SB_LEFT); cmd({'S', (uint8_t)find("Soccer")}); run(400); EQ(G(SB_G_PTS_L), 0);
  start("Table tennis"); press(SB_LEFT); std::vector<uint8_t> kept = saved(); sb_load(kept.data(), (int)kept.size()); run(400); EQ(G(SB_G_PTS_L), 0);
  // the press that ends the break of the sets need not wait
  start("Table tennis"); taps(SB_LEFT, 11); press(SB_RIGHT); EQ(G(SB_G_SET_BREAK), 0); run(400); EQ(G(SB_G_PTS_R), 0); EQ(G(SB_G_PTS_L), 0);
  // a mistake seen late: the other side has scored since. The serve follows, and holding brings the point back
  start("Table tennis"); taps(SB_LEFT, 3); tap(SB_RIGHT); EQ(G(SB_G_SERVER), 0);
  twice(SB_LEFT); EQ(G(SB_G_PTS_L), 2); EQ(G(SB_G_PTS_R), 1); EQ(G(SB_G_SERVER), 1); hold(SB_LEFT); EQ(G(SB_G_PTS_L), 3); EQ(G(SB_G_PTS_R), 1); EQ(G(SB_G_SERVER), 0);
  // four quick presses are two points less, a third one is a point again
  start("Table tennis"); taps(SB_LEFT, 5); run(500); for (int i = 0; i < 4; i++) press(SB_LEFT); EQ(G(SB_G_PTS_L), 3); run(500); for (int i = 0; i < 3; i++) press(SB_LEFT); run(400); EQ(G(SB_G_PTS_L), 3);
  // half a second apart, or one on each side, they are two points
  start("Table tennis"); press(SB_LEFT); run(380); press(SB_LEFT); run(400); EQ(G(SB_G_PTS_L), 2); press(SB_RIGHT); press(SB_LEFT); press(SB_RIGHT); run(400); EQ(G(SB_G_PTS_L), 3); EQ(G(SB_G_PTS_R), 2);
  // the point that won the set, before and after the next one has begun, and the one that won the game
  for (int wait = 0; wait <= 6000; wait += 500) {
    start("Table tennis"); taps(SB_RIGHT, 4); taps(SB_LEFT, 11); EQ(G(SB_G_SETS_L), 1); run((uint32_t)wait);
    twice(SB_LEFT); EQ(G(SB_G_SETS_L), 0); EQ(G(SB_G_PTS_L), 10); EQ(G(SB_G_PTS_R), 4); EQ(G(SB_G_SET_BREAK), 0); tap(SB_LEFT); EQ(G(SB_G_SETS_L), 1);
  }
  start("Table tennis"); for (int i = 0; i < 3; i++) { taps(SB_LEFT, 11); if (i < 2) endBreak(); }
  EQ(G(SB_G_OVER), 1); twice(SB_RIGHT); EQ(G(SB_G_OVER), 1); twice(SB_LEFT); EQ(G(SB_G_OVER), 0); EQ(G(SB_G_PTS_L), 10); EQ(G(SB_G_SETS_L), 2);
  // it never brings an old game back, as holding does, and at nothing it leaves nothing
  start("Table tennis"); taps(SB_LEFT, 4); cmd({'G'}); twice(SB_LEFT); EQ(G(SB_G_PTS_L), 0); EQ(sb_in_play(), 0); hold(SB_LEFT); EQ(G(SB_G_PTS_L), 4);
  // tennis: the point, the game it won, and the serve of a tiebreak
  start("Tennis"); taps(SB_LEFT, 3); twice(SB_LEFT); EQ(G(SB_G_PTS_L), 2); taps(SB_LEFT, 2); EQ(G(SB_G_GAMES_L), 1); twice(SB_LEFT); EQ(G(SB_G_GAMES_L), 0); EQ(G(SB_G_PTS_L), 3); EQ(G(SB_G_SERVER), 0);
  start("Tennis"); for (int i = 0; i < 6; i++) { taps(SB_LEFT, 4); taps(SB_RIGHT, 4); }
  EQ(G(SB_G_TIEBREAK), 1); int first = G(SB_G_SERVER); tap(SB_LEFT); EQ(G(SB_G_SERVER), first ^ 1); taps(SB_RIGHT, 2); EQ(G(SB_G_SERVER), first);
  twice(SB_LEFT); EQ(G(SB_G_PTS_L), 0); EQ(G(SB_G_PTS_R), 2); EQ(G(SB_G_SERVER), first ^ 1);
  // side-out: a rally the receiver won moved only the serve, and that goes back
  start("Racquetball"); tap(SB_RIGHT); EQ(G(SB_G_SERVER), 1); twice(SB_RIGHT); EQ(G(SB_G_SERVER), 0); EQ(G(SB_G_PTS_R), 0);
  // the clock goes on, a goal goes, and a goal from before the break of the halves goes too
  start("Soccer"); tap(SB_BAR); run(10000); tap(SB_LEFT); int was = G(SB_G_CLOCK_S); twice(SB_LEFT);
  EQ(G(SB_G_PTS_L), 0); EQ(G(SB_G_RUNNING), 1); CHECK(G(SB_G_CLOCK_S) >= was + 1 && G(SB_G_CLOCK_S) <= was + 2);
  tap(SB_LEFT); cmd({'N'}); EQ(G(SB_G_PERIOD), 1); twice(SB_LEFT); EQ(G(SB_G_PTS_L), 0); EQ(G(SB_G_PERIOD), 1);
  // a run, but not the outs since
  start("Baseball"); taps(SB_LEFT, 2); tap(SB_BAR); twice(SB_LEFT); EQ(G(SB_G_PTS_L), 1); EQ(G(SB_G_OUTS), 1);
  // the sides are swapped: the point goes off the team the button belongs to
  start("Table tennis"); tap(SB_LEFT); tap(SB_RIGHT); sb_swap_sides(); twice(SB_LEFT); EQ(G(SB_G_PTS_R), 0); EQ(G(SB_G_PTS_L), 1);
  // where presses choose what a score is worth they still do, and so do the minutes and the chess clock
  start("Basketball"); press(SB_LEFT); press(SB_LEFT); run(1600); EQ(G(SB_G_PTS_L), 3);
  start("Countdown"); was = G(SB_G_CLOCK_S); press(SB_RIGHT); press(SB_RIGHT); EQ(G(SB_G_CLOCK_S), was + 120); press(SB_LEFT); press(SB_LEFT); EQ(G(SB_G_CLOCK_S), was);
  start("Chess clock"); press(SB_LEFT); press(SB_LEFT); EQ(G(SB_G_TURN), 1); EQ(G(SB_G_RUNNING), 1);
  // a wireless button tells one press from two by itself, so nothing waits; the one in the app is like those on the board
  start("Basketball"); sb_presses(SB_LEFT, 2, T); run(1600); EQ(G(SB_G_PTS_L), 3);
  start("Table tennis"); press(SB_LEFT); sb_presses(SB_LEFT, 1, T); EQ(G(SB_G_PTS_L), 2); hold(SB_BAR); sb_presses(SB_RIGHT, 2, T); sb_presses(SB_BAR, 1, T); EQ(G(SB_G_MENU), 1); EQ(G(SB_G_PTS_L), 2);
  start("Table tennis"); taps(SB_LEFT, 2); run(500); sb_presses(SB_LEFT, 2, T); EQ(G(SB_G_PTS_L), 1); sb_presses(SB_LEFT, 1, T); EQ(G(SB_G_PTS_L), 2); sb_presses(SB_LEFT, 1, T); EQ(G(SB_G_PTS_L), 3); sb_presses(SB_LEFT, 2, T); sb_presses(SB_LEFT, 2, T); EQ(G(SB_G_PTS_L), 1); run(500); cmd({'T', 0}); run(200); cmd({'T', 0}); EQ(G(SB_G_PTS_L), 0);
  // the menu wants quick presses for itself
  start("Table tennis"); tap(SB_LEFT); hold(SB_BAR); for (int i = 0; i < 4; i++) press(SB_RIGHT); press(SB_BAR); EQ(G(SB_G_SWAP), 1); EQ(G(SB_G_PTS_L), 1);

  // In every sport, after any game: two quick presses on the side that scored last are the same as holding.
  // On the other side they take exactly one point, if there is one, and leave the other score alone.
  uint32_t seed = 7; int same = 0, less = 0;
  for (int i = 0; i < sb_sport_count(); i++) for (int n = 1; n < 40; n += 3) {
    std::vector<uint8_t> end[3]; int l = 0, r = 0, last = 0; const uint32_t from = seed;
    sb_select(i); if (chooses()) continue;
    for (int way = 0; way < 3; way++) {
      start(sb_sport_name(i)); seed = from;
      for (int k = 0; k < n; k++) { seed = seed * 1103515245 + 12345; int side = (seed >> 16) % 5 < 3 ? SB_LEFT : SB_RIGHT; if (G(SB_G_OVER)) break; if (G(SB_G_SET_BREAK)) endBreak(); tap(side); last = side; }
      l = G(SB_G_PTS_L); r = G(SB_G_PTS_R); bool done = G(SB_G_OVER) || G(SB_G_SET_BREAK);
      run(500); if (way == 0) hold(SB_LEFT); else twice(way == 1 ? last : last == SB_LEFT ? SB_RIGHT : SB_LEFT);
      end[way] = saved();
      if (way == 2 && !done) { int &o = last == SB_LEFT ? r : l; if (o) { o--; less++; } EQ(G(SB_G_PTS_L), l); EQ(G(SB_G_PTS_R), r); }
    }
    CHECK(end[0] == end[1]); same++;
  }
  CHECK(same > 300); CHECK(less > 100);
}

// A wireless button starts a new game: any press when one is over, and a long one of a side button always.
static void wirelessNewGame() {
  auto fresh = [] { return G(SB_G_OVER) == 0 && G(SB_G_PTS_L) + G(SB_G_PTS_R) + G(SB_G_SETS_L) + G(SB_G_SETS_R) + G(SB_G_GAMES_L) + G(SB_G_GAMES_R) == 0; };
  auto win = [] { start("Table tennis"); for (int i = 0; i < 3; i++) { taps(SB_LEFT, 11); if (i < 2) endBreak(); } EQ(G(SB_G_OVER), 1); };
  for (int id : {SB_LEFT, SB_BAR, SB_RIGHT}) {
    win(); run(1000); sb_presses(id, 1, T); CHECK(fresh()); run(1000); CHECK(fresh());
    hold(SB_LEFT); EQ(G(SB_G_OVER), 1); EQ(G(SB_G_SETS_L), 3);          // holding on the board brings the old one back
    win(); run(1000); tap(id); EQ(G(SB_G_OVER), id != SB_BAR);          // on the board only the bar does it
  }
  // a press that was made before the end comes after it: the winner stays to be seen
  start("Table tennis"); for (int i = 0; i < 3; i++) { taps(SB_LEFT, i < 2 ? 11 : 10); if (i < 2) endBreak(); }
  sb_presses(SB_LEFT, 1, T); EQ(G(SB_G_OVER), 1); sb_presses(SB_RIGHT, 1, T); run(900); sb_presses(SB_LEFT, 1, T); EQ(G(SB_G_OVER), 1); EQ(G(SB_G_SETS_L), 3);
  run(200); sb_presses(SB_LEFT, 1, T); CHECK(fresh()); sb_presses(SB_LEFT, 1, T); EQ(G(SB_G_PTS_L), 1);      // and then it scores again
  start("Chess clock"); sb_presses(SB_RIGHT, 1, T); EQ(G(SB_G_TURN), 0); while (!G(SB_G_OVER)) run(100);
  EQ(G(SB_G_WINNER), 1); run(500); sb_presses(SB_LEFT, 1, T); EQ(G(SB_G_OVER), 1); run(1000); sb_presses(SB_LEFT, 1, T); CHECK(fresh()); EQ(G(SB_G_TURN), -1); CHECK(G(SB_G_CHESS_L_S) > 0);
  // two quick ones still take the winning point off. Where they never take a point off they start one game, and score nothing
  win(); run(2000); sb_presses(SB_RIGHT, 2, T); EQ(G(SB_G_OVER), 1); sb_presses(SB_LEFT, 2, T); EQ(G(SB_G_OVER), 0); EQ(G(SB_G_PTS_L), 10);
  start("Basketball"); sb_presses(SB_LEFT, 1, T); run(2000); for (int i = 0; i < 4; i++) cmd({'N'});
  EQ(G(SB_G_OVER), 1); run(1100); sb_presses(SB_LEFT, 2, T); CHECK(fresh()); run(2000); CHECK(fresh());

  // in every sport, a long press at any moment is a new game, and holding on the board brings the old one back
  for (int i = 0; i < sb_sport_count(); i++) for (int id : {SB_LEFT, SB_RIGHT}) {
    start(sb_sport_name(i)); std::vector<uint8_t> empty = saved();
    sb_presses(SB_LEFT, 1, T); run(1700); sb_presses(SB_RIGHT, 1, T); run(1700); sb_presses(SB_BAR, 1, T); run(3000);
    std::vector<uint8_t> before = saved(); CHECK(before != empty);
    sb_long_press(id, T); CHECK(saved() == empty); EQ(G(SB_G_RUNNING), 0); run(2000); CHECK(saved() == empty);
    sb_hold(SB_LEFT, T); if (saved() != before) printf("  not back as it was: %s\n", sb_sport_name(i)); CHECK(saved() == before);
  }
  start("Table tennis"); taps(SB_LEFT, 11); EQ(G(SB_G_SET_BREAK), 1); sb_long_press(SB_RIGHT, T); CHECK(fresh()); EQ(G(SB_G_SET_BREAK), 0);
  start("Basketball"); sb_presses(SB_LEFT, 1, T); sb_long_press(SB_LEFT, T); run(2000); CHECK(fresh());     // the score that was being chosen goes too
  start("Table tennis"); tap(SB_LEFT); press(SB_LEFT); sb_long_press(SB_LEFT, T); run(1000); CHECK(fresh());  // and the press that waits for a second one
  win(); sb_long_press(SB_LEFT, T); CHECK(fresh());

  // the bar opens the menu and leaves it. In the menu the side buttons only move, however long
  start("Table tennis"); taps(SB_LEFT, 2); sb_long_press(SB_BAR, T); EQ(G(SB_G_MENU), 1); sb_long_press(SB_LEFT, T); EQ(G(SB_G_MENU), 1); EQ(G(SB_G_PTS_L), 2);
  sb_long_press(SB_BAR, T); EQ(G(SB_G_MENU), 0); EQ(G(SB_G_PTS_L), 2);
  win(); run(1100); sb_long_press(SB_BAR, T); EQ(G(SB_G_MENU), 1); sb_presses(SB_RIGHT, 1, T); EQ(G(SB_G_MENU), 1); EQ(G(SB_G_OVER), 1);
  // the remote in the app is like the board
  start("Table tennis"); taps(SB_LEFT, 2); cmd({'H', 0}); EQ(G(SB_G_PTS_L), 1);
  win(); run(1100); cmd({'T', 0}); EQ(G(SB_G_OVER), 1);
  sb_long_press(-1, T); sb_long_press(3, T); sb_presses(3, 1, T); EQ(G(SB_G_OVER), 1);
}

// The networks it sees: strongest first, each name once, and no more than fit.
static void networks() {
  SbSeen l[SB_SEEN_MAX]; int n = 0; char b[128];
  auto names = [&] { std::string s; for (int i = 0; i < n; i++) { s += l[i].name; s += ' '; } return s; };
  n = sb_seen_add(l, n, "b", -60, SB_SEEN_PASSWORD); n = sb_seen_add(l, n, "c", -80, SB_SEEN_OPEN); n = sb_seen_add(l, n, "a", -40, SB_SEEN_USER);
  CHECK(names() == "a b c ");
  n = sb_seen_add(l, n, "", -30, SB_SEEN_OPEN); CHECK(names() == "a b c ");                    // it hides its name
  n = sb_seen_add(l, n, "c", -90, SB_SEEN_OPEN); EQ(n, 3); EQ(l[2].signal, -80);               // a station further away
  n = sb_seen_add(l, n, "c", -50, SB_SEEN_PASSWORD); CHECK(names() == "a c b "); EQ(l[1].signal, -50); EQ(l[1].lock, SB_SEEN_PASSWORD);
  n = sb_seen_add(l, n, std::string(33, 'x').c_str(), -10, SB_SEEN_OPEN); EQ(n, 3);              // there is no such network
  // any order in, the same list out
  for (uint32_t seed = 1; seed < 200; seed++) {
    uint32_t r = seed; n = 0; int best[40]; for (int &v : best) v = -200;
    for (int k = 0; k < 90; k++) {
      r = r * 1103515245 + 12345; int id = (r >> 16) % 40, s = -30 - (int)((r >> 8) % 65);
      n = sb_seen_add(l, n, std::to_string(id).c_str(), s, SB_SEEN_PASSWORD); if (s > best[id]) best[id] = s;
    }
    int heard = 0; for (int v : best) heard += v > -200;
    EQ(n, heard < SB_SEEN_MAX ? heard : SB_SEEN_MAX);
    for (int i = 0; i < n; i++) {
      EQ(l[i].signal, best[atoi(l[i].name)]); if (i) CHECK(l[i - 1].signal >= l[i].signal);
      for (int k = 0; k < i; k++) CHECK(strcmp(l[i].name, l[k].name));
    }
    for (int id = 0; id < 40; id++) {                  // nobody stronger was left out
      bool in = false; for (int i = 0; i < n; i++) in = in || atoi(l[i].name) == id;
      if (!in && best[id] > -200) CHECK(best[id] <= l[n - 1].signal);
    }
  }
  n = sb_seen_add(l, 0, "Corner \"Bar\"", -52, SB_SEEN_PASSWORD); CHECK(sb_link_seen(b, sizeof b, 0, l[0]) > 0);
  CHECK(!strcmp(b, "{\"t\":\"wf\",\"i\":0,\"n\":\"Corner \\\"Bar\\\"\",\"q\":-52,\"k\":1}"));
  n = sb_seen_add(l, 0, std::string(32, '"').c_str(), -127, SB_SEEN_USER); CHECK(sb_link_seen(b, sizeof b, 19, l[0]) > 0);    // as long as it gets
  CHECK(sb_link_seen_end(b, sizeof b, -1) > 0 && !strcmp(b, "{\"t\":\"wfs\",\"n\":-1}"));
  char w[192]; const std::string q(32, '"'); CHECK(sb_link_net(w, sizeof w, 6, q.c_str(), q.c_str()) > 0); CHECK(has(w, "\"l\":1"));
}

// ---------------------------------------------------------------- pictures
static void dump(const char *dir, const char *name) {
  std::string p = std::string(dir) + "/" + name + ".rgb";
  FILE *f = fopen(p.c_str(), "wb"); if (!f) { printf("cannot write %s\n", p.c_str()); return; }
  fwrite(sb_frame(), 1, SB_W * SB_H * 3, f); fclose(f);
}

static void pictures(const char *d) {
  start("Table tennis"); for (int i = 0; i < 9; i++) { tap(SB_LEFT); if (i < 7) tap(SB_RIGHT); }
  hold(SB_BAR); hold(SB_BAR);
  { // one set to the left first
    start("Table tennis"); taps(SB_LEFT, 11); endBreak(); taps(SB_RIGHT, 11); endBreak();
    taps(SB_LEFT, 9); taps(SB_RIGHT, 7); settle(); dump(d, "table-tennis");
  }
  start("Tennis"); for (int i = 0; i < 3; i++) taps(SB_LEFT, 4); for (int i = 0; i < 2; i++) taps(SB_RIGHT, 4);
  taps(SB_LEFT, 3); taps(SB_RIGHT, 4); settle(); dump(d, "tennis");
  start("Soccer"); tap(SB_BAR); taps(SB_LEFT, 2); tap(SB_RIGHT); run(27 * 60000 + 14000); settle(); dump(d, "soccer");
  start("Basketball"); tap(SB_BAR);
  for (int i = 0; i < 21; i++) { tap(SB_LEFT); run(1600); tap(SB_RIGHT); tap(SB_RIGHT); run(1600); }
  tap(SB_LEFT); tap(SB_LEFT); settle(); dump(d, "basketball");
  start("Chess clock"); tap(SB_RIGHT); run(47000); tap(SB_LEFT); run(81000); tap(SB_RIGHT); run(5000); settle(); dump(d, "chess-clock");
  start("Baseball"); taps(SB_LEFT, 3); taps(SB_RIGHT, 2); for (int i = 0; i < 4 * 6 + 3 + 2; i++) tap(SB_BAR); settle(); dump(d, "baseball");
  start("Volleyball"); taps(SB_LEFT, 25); endBreak(); for (int i = 0; i < 23; i++) { tap(SB_LEFT); tap(SB_RIGHT); } tap(SB_LEFT); settle(); dump(d, "volleyball");
  start("Pickleball"); tap(SB_RIGHT); taps(SB_RIGHT, 6); tap(SB_LEFT); tap(SB_LEFT); taps(SB_LEFT, 4); tap(SB_RIGHT); settle(); dump(d, "pickleball");
  start("Countdown"); tap(SB_BAR); run(83000); settle(); dump(d, "countdown");
  start("Table tennis"); hold(SB_BAR); tap(SB_RIGHT); tap(SB_BAR); taps(SB_RIGHT, 7); settle(); dump(d, "menu-sport");
  start("Table tennis"); hold(SB_BAR); settle(); dump(d, "menu"); tap(SB_RIGHT); settle(); dump(d, "menu-current-sport");
  static const char *const ITEM[] = {"best-of", "points", "sides", "colors", "bright", "saver", "button", "exit"};
  sb_set_wireless(1); start("Table tennis"); hold(SB_BAR); tap(SB_RIGHT);
  for (const char *i : ITEM) { tap(SB_RIGHT); settle(); dump(d, (std::string("menu-") + i).c_str()); }
  tap(SB_LEFT); tap(SB_BAR);
  for (const char *i : {"left", "bar", "right"}) { settle(); dump(d, (std::string("add-") + i).c_str()); tap(SB_RIGHT); }
  sb_set_wireless(0);
  static const char *const FULL[] = {"Badminton", "Soccer", "Basketball", "Pool", "Chess clock", "American football", "Ice hockey", "Padel"};
  for (const char *s : FULL) {                             // the last option of each, one step on
    start(s); hold(SB_BAR);
    if (sb_can_next_period()) { settle(); dump(d, (std::string("menu-next-") + s).c_str()); tap(SB_RIGHT); }
    taps(SB_RIGHT, 1 + sb_opt_count()); tap(SB_BAR); settle(); dump(d, (std::string("menu-option-") + s).c_str());
  }
  start("Table tennis"); hold(SB_BAR); tap(SB_BAR); settle(); dump(d, "game-new"); tap(SB_RIGHT); settle(); dump(d, "game-toss"); tap(SB_BAR);
  for (int i = 0; i < 6; i++) { run(140); dump(d, ("toss-" + std::to_string(i)).c_str()); }
  run(2400); dump(d, "toss-end");
  start("Table tennis"); hold(SB_BAR); taps(SB_RIGHT, 5);
  for (int s = 0; s < sb_color_sets(); s++) { sb_set_colors(s); settle(); dump(d, ("menu-colors-" + std::to_string(s + 1)).c_str()); }
  start("Badminton"); taps(SB_LEFT, 21); endBreak(); taps(SB_LEFT, 21); settle(); dump(d, "win");
  sb_note(SB_NOTE_CODE, 280417); settle(); dump(d, "pairing"); sb_note(SB_NOTE_UPDATE, 64); settle(); dump(d, "update");
  sb_note(SB_NOTE_JOIN, 47); settle(); dump(d, "join"); sb_note(SB_NOTE_JOIN, 47 | (SB_RIGHT + 1) << 8); settle(); dump(d, "join-right"); sb_note(SB_NOTE_ADDED, 0); settle(); dump(d, "added");
}

static void put(const std::string &p, const void *d, size_t n) {
  FILE *f = fopen(p.c_str(), "wb"); if (!f) { printf("cannot write %s\n", p.c_str()); return; }
  fwrite(d, 1, n, f); fclose(f);
}
static void samples(const std::string &d) {
  start("Basketball"); tap(SB_BAR);
  for (int i = 0; i < 6; i++) { tap(SB_LEFT); run(1600); tap(SB_RIGHT); tap(SB_RIGHT); run(1600); }
  settle();
  std::vector<uint8_t> p = pack();
  put(d + "/picture.packed", p.data(), p.size()); put(d + "/picture.rgb", sb_frame(), SB_W * SB_H * 3);
  std::string s = status(); put(d + "/status.json", s.data(), s.size());
  start("Padel"); ZB = ""; s = status(); put(d + "/status-padel.json", s.data(), s.size());
  std::string all; char b[256];
  for (int i = 0; i < sb_sport_count(); i++) { all.append(b, (size_t)sb_link_sport(i, b, sizeof b, 253)); all += "\n"; }
  put(d + "/sports.jsonl", all.data(), all.size());
  SbSeen l[SB_SEEN_MAX]; int n = sb_seen_add(l, 0, "Corner \"Bar\"", -48, SB_SEEN_PASSWORD);
  n = sb_seen_add(l, n, "Guests", -61, SB_SEEN_OPEN); n = sb_seen_add(l, n, "Office", -70, SB_SEEN_USER); n = sb_seen_add(l, n, "Caf\xc3\xa9", -84, SB_SEEN_PASSWORD);
  all.clear(); for (int i = 0; i < n; i++) { sb_link_seen(b, sizeof b, i, l[i]); all += b; all += "\n"; }
  sb_link_seen_end(b, sizeof b, n); all += b; all += "\n"; put(d + "/seen.jsonl", all.data(), all.size());
}

int main(int argc, char **argv) {
  if (argc > 2 && !strcmp(argv[1], "--app")) { samples(argv[2]); return 0; }
  if (argc > 1) { pictures(argv[1]); return 0; }
  tableTennis(); undoAndSwap(); badminton(); volleyball(); pickleball(); tennis(); soccer(); basketball();
  chess(); baseball(); menuAndSave(); gameChoices(); coinToss(); everySportDraws(); menuPictures(); packing(); remote(); twoPresses(); wirelessNewGame(); networks();
  printf("%d sports, %d checks, %d failed\n", sb_sport_count(), checks, fails);
  return fails ? 1 : 0;
}
