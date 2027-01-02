// Tests of the screen savers and of the weather they show. Build and run:  firmware/test/run.sh
// With a folder as argument it writes pictures there instead: NAME-000.rgb, NAME-001.rgb and so on,
// one every 80 ms. With --app and a folder it writes the sample the tests of the app read (app/test/samples).
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>
#include "../scoreboard/src/core/sb_core.h"
#include "../scoreboard/src/core/sb_link.h"
#include "../scoreboard/src/core/sb_weather.h"

static uint32_t T = 1000;
static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define EQ(a, b) do { checks++; long _a = (long)(a), _b = (long)(b); if (_a != _b) { fails++; printf("FAIL %s:%d  %s = %ld, expected %ld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

static const uint32_t MIN = 60000;
static void run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 20) { T += 20; sb_tick(T); } }
static void rest(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 500) { T += 500; sb_tick(T); } }        // the same for long times, in larger steps
// Two quick presses of a button are something else (see doublePress). So tap waits until a point counts, and with the bar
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
static int G(int w) { return sb_get(w); }
static int find(const char *name) { for (int i = 0; i < sb_sport_count(); i++) if (!strcmp(sb_sport_name(i), name)) return i; fails++; return 0; }
static int saver(const char *name) { for (int i = 0; i < sb_saver_count(); i++) if (!strcmp(sb_saver_name(i), name)) return i; printf("no saver %s\n", name); fails++; return 0; }
static void start(const char *name) { sb_init(); T += 500000; sb_tick(T); sb_select(find(name)); run(2000); while (sb_sound()) {} }
static std::vector<uint8_t> picture() { const uint8_t *f = sb_frame(); return std::vector<uint8_t>(f, f + SB_W * SB_H * 3); }
static void cmd(std::vector<uint8_t> c) { T += 20; EQ(sb_link_run(c.data(), (int)c.size(), T), 1); sb_tick(T); }

// 31 December 2026, 14:15:28 in New York
static const uint32_t NOW = 1798675200 + 14 * 3600 + 15 * 60 + 28;
static void sky(int temp, int high, int low, int code, int day) { sb_set_online(1); sb_set_time(NOW); sb_set_weather(temp, high, low, code, day); }

// It starts when nobody plays, and only then.
static void starts() {
  start("Table tennis");
  std::vector<uint8_t> game = picture();
  rest(4 * MIN + 50000); EQ(sb_saver_on(), 0); run(15000); EQ(sb_saver_on(), 1); CHECK(picture() != game);

  // a press ends it and does nothing else, whichever button it is and however long
  // (0 and 1 are the buttons on the board, the rest the app and a wireless one: press, double, hold, long)
  for (int which : {saver("Mix"), saver("Screen off")}) for (int id = 0; id < 3; id++) for (int way = 0; way < 6; way++) {
    sb_set_saver(which); sb_show_saver(); run(1000); EQ(sb_saver_on(), 1); CHECK(picture() != game);
    if (way == 0) tap(id); else if (way == 1) hold(id); else if (way == 2) sb_tap(id, T); else if (way == 3) sb_presses(id, 2, T); else if (way == 4) sb_hold(id, T); else sb_long_press(id, T);
    run(20);
    EQ(sb_saver_on(), 0); EQ(G(SB_G_PTS_L) + G(SB_G_PTS_R), 0); EQ(G(SB_G_MENU), 0); CHECK(picture() == game);
    run(600);                                          // from then on the buttons play again
  }
  tap(SB_LEFT); EQ(G(SB_G_PTS_L), 1); sb_set_saver(saver("Mix"));

  // a score stays for an hour, and it is still there afterwards
  rest(59 * MIN); EQ(sb_saver_on(), 0); rest(2 * MIN); EQ(sb_saver_on(), 1);
  CHECK(!strcmp(sb_button_label(SB_LEFT), "Wake up"));
  tap(SB_LEFT); EQ(G(SB_G_PTS_L), 1); run(600); tap(SB_LEFT); EQ(G(SB_G_PTS_L), 2);

  // never while a clock runs, with or without a score; and the time it ran does not count as waiting
  start("Soccer"); tap(SB_BAR); rest(40 * MIN); EQ(sb_saver_on(), 0);
  start("Countdown"); sb_set_opt(0, 0); int minutes = G(SB_G_CLOCK_S) / 60;
  tap(SB_BAR); rest((uint32_t)minutes * MIN + 1000); EQ(G(SB_G_RUNNING), 0); EQ(sb_saver_on(), 0);
  rest(4 * MIN); EQ(sb_saver_on(), 0); rest(MIN); EQ(sb_saver_on(), 1);

  // after a game that is over it does not wait an hour; an open menu closes
  start("Table tennis"); for (int set = 0; set < 3; set++) { for (int i = 0; i < 11; i++) tap(SB_LEFT); run(5200); }
  EQ(G(SB_G_OVER), 1); rest(4 * MIN); EQ(sb_saver_on(), 0); rest(MIN); EQ(sb_saver_on(), 1); tap(SB_BAR); EQ(G(SB_G_OVER), 1); EQ(G(SB_G_SETS_L), 3);
  start("Table tennis"); hold(SB_BAR); EQ(G(SB_G_MENU), 1); rest(5 * MIN + 1000); EQ(sb_saver_on(), 1); tap(SB_BAR); EQ(G(SB_G_MENU), 0);

  // what happens in the game ends it, the brightness does not
  start("Table tennis"); sb_show_saver(); run(100); cmd({'L', 0}); EQ(sb_saver_on(), 1); cmd({'G'}); EQ(sb_saver_on(), 0);
  start("Countdown"); tap(SB_BAR); sb_show_saver(); run(100); EQ(sb_saver_on(), 1); rest((uint32_t)G(SB_G_CLOCK_S) * 1000 + 500); EQ(sb_saver_on(), 0);

  // a note covers it, and nobody is away while one is up
  start("Table tennis"); sb_note(SB_NOTE_CODE, 123456); rest(10 * MIN); EQ(sb_saver_on(), 0); sb_note(SB_NOTE_NONE, 0); rest(MIN); EQ(sb_saver_on(), 0);
}

static void settings() {
  start("Table tennis");
  EQ(sb_saver(), saver("Mix")); EQ(sb_saver_wait(), 1); EQ(sb_units(), 0); EQ(sb_saver_settings(), 0);
  const uint32_t WAIT[4] = {1, 5, 10, 30};
  for (int i = 0; i < 4; i++) {
    cmd({'D', (uint8_t)i}); EQ(sb_saver_wait(), i); tap(SB_BAR);
    rest((WAIT[i] - 1) * MIN + 50000); EQ(sb_saver_on(), 0); run(12000); EQ(sb_saver_on(), 1); tap(SB_BAR); run(600);
  }
  // every choice survives being saved, and a saved game has nothing to do with it
  for (int s = 0; s < sb_saver_count(); s++) for (int w = 0; w < 4; w++) for (int u = 0; u < 4; u++) {
    uint32_t before = sb_changes();
    cmd({'V', (uint8_t)s}); cmd({'D', (uint8_t)w}); cmd({'F', (uint8_t)u}); CHECK(sb_changes() != before);
    uint32_t v = sb_saver_settings(); uint8_t game[256]; int n = sb_save(game, sizeof game);
    sb_init(); EQ(sb_load(game, n), 1); EQ(sb_saver_settings(), 0);
    sb_load_saver_settings(v); EQ(sb_saver(), s); EQ(sb_saver_wait(), w); EQ(sb_units(), u);
  }
  sb_load_saver_settings(0xFFFFFFFF); EQ(sb_saver(), saver("Mix"));
  cmd({'V', 200}); cmd({'V'}); cmd({'D', 4}); cmd({'D'}); cmd({'F', 9}); cmd({'F'}); EQ(sb_saver(), saver("Mix"));   // no such choice

  start("Table tennis"); cmd({'V', (uint8_t)saver("None")}); rest(20 * MIN); EQ(sb_saver_on(), 0); cmd({'A'}); EQ(sb_saver_on(), 0);
  cmd({'V', (uint8_t)saver("Fish")}); cmd({'A'}); EQ(sb_saver_on(), 1);
  std::vector<uint8_t> fish = picture(); cmd({'V', (uint8_t)saver("Stars")}); EQ(sb_saver_on(), 1); CHECK(picture() != fish);   // it changes over at once
  cmd({'V', (uint8_t)saver("None")}); EQ(sb_saver_on(), 0);

  // the menu goes through all of them
  start("Table tennis"); hold(SB_BAR);
  std::set<int> seen;
  for (int item = 0; item < 12 && seen.size() < 2; item++, tap(SB_RIGHT)) {
    int was = sb_saver(), sport = sb_sport(); uint8_t game[256]; int n = sb_save(game, sizeof game);
    for (int k = 0; k < sb_saver_count() && G(SB_G_MENU) == 1; k++) { tap(SB_BAR); if (sb_saver() == was) break; seen.insert(sb_saver()); }
    if (seen.empty()) { EQ(sb_sport(), sport); sb_load(game, n); hold(SB_BAR); for (int k = 0; k < item; k++) tap(SB_RIGHT); }
  }
  EQ(seen.size(), sb_saver_count() - 1);

  // each has its own name there, clear of the arrows
  start("Table tennis"); hold(SB_BAR); for (int i = 0; i < 7; i++) tap(SB_RIGHT);
  std::set<std::vector<uint8_t>> names;
  for (int s = 0; s < sb_saver_count(); s++) {
    EQ(sb_saver(), s); std::vector<uint8_t> p = picture(); names.insert(p);
    for (int y = 8; y < SB_H; y++) for (int x : {4, 60}) for (int c = 0; c < 3; c++) EQ(p[(size_t)((y * SB_W + x) * 3 + c)], 0);
    tap(SB_BAR);
  }
  EQ(sb_saver(), 0); EQ(names.size(), sb_saver_count());
}

// Two quick presses of the bar start it, and the game is as if the bar had never been pressed.
static std::vector<uint8_t> saved() { std::vector<uint8_t> b(256); b.resize((size_t)sb_save(b.data(), 256)); return b; }
static void quiet() { while (sb_sound()) {} }
static void twice() { run(500); press(SB_BAR); run(200); press(SB_BAR); }
static void back() { run(1000); EQ(sb_saver_on(), 1); tap(SB_LEFT); EQ(sb_saver_on(), 0); run(600); }
static void doublePress() {
  // in every sport: before the first point, with a score, and when it is over
  for (int i = 0; i < sb_sport_count(); i++) for (int way = 0; way < 4; way++) {
    start(sb_sport_name(i)); if (way) { tap(SB_LEFT); run(1700); tap(SB_RIGHT); run(1700); }
    if (G(SB_G_RUNNING)) { tap(SB_BAR); run(600); }                    // the chess clock runs from the first move on
    std::vector<uint8_t> game = saved();
    if (way == 2) sb_presses(SB_BAR, 2, T);            // a double press of a wireless button
    else if (way == 3) { cmd({'T', 1}); run(300); cmd({'T', 1}); }          // the bar in the app
    else twice();
    EQ(sb_saver_on(), 1); CHECK(saved() == game); back(); CHECK(saved() == game);
    hold(SB_LEFT); if (way == 0) CHECK(saved() == game);               // and there is nothing to take back
  }
  // half a second apart they are two presses, and so are the presses of two buttons
  start("Baseball"); tap(SB_BAR); run(600); tap(SB_BAR); EQ(G(SB_G_OUTS), 2); EQ(sb_saver_on(), 0);
  start("Baseball"); press(SB_BAR); press(SB_LEFT); press(SB_BAR); EQ(G(SB_G_OUTS), 2); EQ(G(SB_G_PTS_L), 1); EQ(sb_saver_on(), 0);
  start("Table tennis"); press(SB_LEFT); press(SB_LEFT); press(SB_RIGHT); press(SB_RIGHT); EQ(sb_saver_on(), 0);

  // outs come back as they were, and so does the list of things to undo, even when it is full
  start("Baseball"); tap(SB_LEFT); tap(SB_BAR); run(600); tap(SB_BAR); run(600); EQ(G(SB_G_OUTS), 2);
  twice(); back(); EQ(G(SB_G_OUTS), 2); EQ(G(SB_G_HALF), 0); hold(SB_LEFT); EQ(G(SB_G_OUTS), 1); hold(SB_LEFT); EQ(G(SB_G_OUTS), 0); EQ(G(SB_G_PTS_L), 1); hold(SB_LEFT); EQ(G(SB_G_PTS_L), 0);
  start("Baseball"); for (int i = 0; i < 20; i++) tap(SB_LEFT);
  twice(); back(); EQ(G(SB_G_PTS_L), 20); EQ(G(SB_G_OUTS), 0); hold(SB_LEFT); EQ(G(SB_G_PTS_L), 19); EQ(G(SB_G_OUTS), 0);

  // a clock that ran goes on and loses nothing, one that stood stays where it was
  for (const char *name : {"Soccer", "Basketball", "Chess clock", "Countdown"}) for (int runs = 0; runs < 2; runs++) {
    std::vector<uint8_t> end[2];
    for (int way = 0; way < 2; way++) {
      start(name); T = (T / 60000 + 1) * 60000; sb_tick(T);
      tap(strcmp(name, "Chess clock") ? SB_BAR : SB_LEFT); run(3000); if (!runs) { tap(SB_BAR); run(600); }
      EQ(G(SB_G_RUNNING), runs);
      run(500); if (way) { press(SB_BAR); run(200); press(SB_BAR); } else { T += 60; sb_tick(T); run(200); T += 60; sb_tick(T); }
      EQ(sb_saver_on(), way); EQ(G(SB_G_RUNNING), runs); run(5000); end[way] = saved();
    }
    CHECK(end[0] == end[1]);
  }
  // the time runs out between the two presses
  start("Countdown"); tap(SB_BAR); while (G(SB_G_CLOCK_S) > 1) rest(500); while (G(SB_G_RUNNING) && G(SB_G_CLOCK_S)) run(20);
  EQ(G(SB_G_CLOCK_S), 0); run(600); twice(); EQ(sb_saver_on(), 1); EQ(G(SB_G_CLOCK_S), 0); back(); EQ(G(SB_G_CLOCK_S), 0);

  // a score that is still being chosen counts, whether its time comes before or after the second press
  for (int wait = 0; wait <= 1600; wait += 40) {
    start("Basketball"); tap(SB_LEFT); run((uint32_t)wait); press(SB_BAR); run(200); press(SB_BAR); EQ(sb_saver_on(), 1); int points = G(SB_G_PTS_L); CHECK(points > 0);
    run(3000); back(); EQ(G(SB_G_PTS_L), points); hold(SB_LEFT); EQ(G(SB_G_PTS_L), 0);
  }
  // between two sets it does not end when the next set begins
  for (int wait = 0; wait < 5200; wait += 400) {
    start("Table tennis"); for (int i = 0; i < 11; i++) tap(SB_LEFT);
    EQ(G(SB_G_SET_BREAK), 1); run((uint32_t)wait); press(SB_BAR); run(200); press(SB_BAR); EQ(sb_saver_on(), 1); run(6000); back(); EQ(G(SB_G_SETS_L), 1); EQ(G(SB_G_PTS_L), 0); EQ(G(SB_G_SET_BREAK), 0);
  }
  start("Table tennis"); for (int i = 0; i < 11; i++) tap(SB_LEFT);
  cmd({'A'}); run(6000); EQ(sb_saver_on(), 1);                         // nor when the app started it
  // a game that is over stays: the first press began a new one
  start("Table tennis"); for (int set = 0; set < 3; set++) { for (int i = 0; i < 11; i++) tap(SB_LEFT); run(5200); }
  EQ(G(SB_G_OVER), 1); twice(); back(); EQ(G(SB_G_OVER), 1); EQ(G(SB_G_SETS_L), 3); tap(SB_BAR); run(600); EQ(G(SB_G_OVER), 0); EQ(sb_saver_on(), 0);
  // a point that still waits counts first
  start("Table tennis"); press(SB_LEFT); cmd({'A'}); EQ(sb_saver_on(), 1); run(2000); back(); EQ(G(SB_G_PTS_L), 1);
  start("Table tennis"); press(SB_LEFT); press(SB_BAR); run(100); press(SB_BAR); EQ(sb_saver_on(), 1); run(2000); back(); EQ(G(SB_G_PTS_L), 1);
  // over the name of the sport and over the coin
  start("Tennis"); sb_select(find("Tennis")); run(100); twice(); EQ(sb_saver_on(), 1);
  start("Tennis"); hold(SB_BAR); tap(SB_RIGHT); tap(SB_BAR); tap(SB_RIGHT); tap(SB_BAR); run(100); twice(); EQ(sb_saver_on(), 1);

  // the menu needs quick presses of the bar for itself, and the one that leaves it does not count
  start("Table tennis"); hold(SB_BAR); for (int i = 0; i < 5; i++) tap(SB_RIGHT);
  int colors = sb_colors(); for (int i = 0; i < 4; i++) press(SB_BAR);
  EQ(sb_saver_on(), 0); EQ(G(SB_G_MENU), 1); CHECK(sb_colors() != colors);
  start("Baseball"); hold(SB_BAR); tap(SB_LEFT); press(SB_BAR); EQ(G(SB_G_MENU), 0); press(SB_BAR); EQ(sb_saver_on(), 0); EQ(G(SB_G_OUTS), 1);
  // a press and then a hold is the menu
  start("Table tennis"); press(SB_BAR); hold(SB_BAR); EQ(sb_saver_on(), 0); EQ(G(SB_G_MENU), 1);
  // what the app does in between is not taken back
  start("Baseball"); press(SB_BAR); cmd({'C', 5}); press(SB_BAR); EQ(sb_saver_on(), 0); EQ(sb_colors(), 5); EQ(G(SB_G_OUTS), 2);
  start("Baseball"); press(SB_BAR); cmd({'S', (uint8_t)find("Soccer")}); press(SB_BAR); EQ(sb_saver_on(), 0); EQ(sb_sport(), find("Soccer"));

  // NONE leaves two presses two presses, SCREEN OFF makes it dark at once, two more end nothing but the saver
  start("Baseball"); sb_set_saver(saver("None")); twice(); EQ(sb_saver_on(), 0); EQ(G(SB_G_OUTS), 2);
  start("Soccer"); sb_set_saver(saver("Screen off")); std::vector<uint8_t> game = picture(); quiet(); twice();
  CHECK(picture() == std::vector<uint8_t>(SB_W * SB_H * 3, 0)); int ticks = 0; while (sb_sound()) ticks++; EQ(ticks, 2);   // one for each press
  press(SB_BAR); run(200); press(SB_BAR); EQ(sb_saver_on(), 0); CHECK(picture() == game); EQ(G(SB_G_RUNNING), 0);
}

// A coin toss from GAME in the menu is over once the screen saver starts.
static void besideGames() {
  start("Table tennis");
  hold(SB_BAR); tap(SB_BAR); tap(SB_RIGHT); tap(SB_BAR); CHECK(!strcmp(sb_button_label(SB_BAR), "Go on"));
  cmd({'A'}); EQ(sb_saver_on(), 1); tap(SB_BAR); EQ(sb_saver_on(), 0); CHECK(strcmp(sb_button_label(SB_BAR), "Go on") != 0);
}

// SCREEN OFF is every lamp off, for as long as nobody presses. A note still shows.
static void dark() {
  const std::vector<uint8_t> black(SB_W * SB_H * 3, 0);
  start("Table tennis"); std::vector<uint8_t> game = picture();
  cmd({'V', (uint8_t)saver("Screen off")}); CHECK(picture() == game);
  rest(4 * MIN + 50000); CHECK(picture() == game); run(15000); CHECK(picture() == black);
  for (int i = 0; i < 24; i++) { rest(60 * MIN); CHECK(picture() == black); }
  uint8_t b[SB_PACK_MAX]; CHECK(sb_pack(b, sizeof b) > 0);
  sb_note(SB_NOTE_CODE, 123456); run(100); CHECK(picture() != black); sb_note(SB_NOTE_NONE, 0);
  cmd({'A'}); CHECK(picture() == black); sb_tap(SB_RIGHT, T); run(20); CHECK(picture() == game); EQ(G(SB_G_PTS_R), 0);
}

// Every saver draws, moves, and stays within what the app can show.
static void draws() {
  size_t biggest = 0;
  for (int known = 0; known < 2; known++) for (int s = 0; s < sb_saver_count(); s++) {
    if (s == saver("None") || s == saver("Screen off")) continue;
    start("Table tennis"); if (known) sky(71, 72, -9, 95, 1);
    sb_set_saver(s); sb_show_saver();
    std::set<std::vector<uint8_t>> seen; int dark = 0;
    for (int k = 0; k < 1500; k++) {
      run(80);
      std::vector<uint8_t> p = picture(); std::set<uint32_t> inks; int lit = 0;
      for (size_t i = 0; i < p.size(); i += 3) { inks.insert((uint32_t)p[i] << 16 | (uint32_t)p[i + 1] << 8 | p[i + 2]); lit += (p[i] | p[i + 1] | p[i + 2]) != 0; }
      if (inks.size() > 16) { printf("%s has %zu colours\n", sb_saver_name(s), inks.size()); CHECK(inks.size() <= 16); break; }
      dark += lit < 6;
      if (k < 200) seen.insert(p);
      uint8_t b[SB_PACK_MAX]; size_t n = (size_t)sb_pack(b, sizeof b); CHECK(n > 0); if (n > biggest) biggest = n;
    }
    EQ(sb_saver_on(), 1);
    if (dark >= 60) printf("%s is dark in %d of 1500 pictures\n", sb_saver_name(s), dark);
    CHECK(dark < 60);
    bool still = !known && (s == saver("Clock") || s == saver("Weather"));       // they only say what is missing
    if (!still && s != saver("Clock") && seen.size() < 11) printf("%s made %zu different pictures\n", sb_saver_name(s), seen.size());
    CHECK(still ? seen.size() == 1 : seen.size() > (s == saver("Clock") ? 1u : 10u));
  }
  printf("a saver's picture takes up to %zu bytes\n", biggest);
}

static void facts() {
  const int clock = saver("Clock"), weather = saver("Weather");
  auto shown = [&](int which) { sb_set_saver(which); sb_show_saver(); run(20); return picture(); };
  // what is missing: a network, then the first answer
  start("Table tennis"); auto alone = shown(weather); sb_set_online(1); auto waiting = shown(weather); CHECK(alone != waiting);
  // the same day in both units, night, and 12 or 24 hours
  sky(71, 72, -9, 0, 1); auto f = shown(weather); CHECK(f != waiting); sb_set_units(2); auto c = shown(weather); CHECK(f != c);
  sky(71, 72, -9, 0, 0); CHECK(shown(weather) != c);
  sb_set_units(0); auto twelve = shown(clock); sb_set_units(1); CHECK(shown(clock) != twelve);
  // the clock goes on by itself: half a day later the hands are where they were, except for the date
  sb_set_units(0); sb_set_time(NOW); auto at = shown(clock); rest(12 * 60 * MIN); auto later = picture();
  CHECK(std::vector<uint8_t>(at.begin(), at.begin() + SB_W * 24 * 3) == std::vector<uint8_t>(later.begin(), later.begin() + SB_W * 24 * 3)); CHECK(at != later);
  // old weather goes, the time stays
  CHECK(shown(weather) == waiting); CHECK(shown(clock) != waiting);
  // cold, hot, and rounding: -0.4 is 0 and not -0
  sb_set_units(2); sky(-4, 0, 0, 3, 1); auto zero = shown(weather); sky(4, 0, 0, 3, 1); CHECK(shown(weather) == zero);
  for (int t = -600; t <= 600; t += 7) for (int u = 0; u < 4; u += 2) { sb_set_units(u); sky(t, t + 50, t - 50, t % 100 < 0 ? 0 : t % 100, t & 1); shown(weather); }
  checks++;

  // the mix shows them only when they are known, and changes by itself
  for (int known = 0; known < 2; known++) {
    start("Table tennis"); if (known) sky(200, 250, 150, 61, 1);
    sb_show_saver();
    int calm = 0;
    for (int k = 0; k < 60; k++) { run(100); auto a = picture(); run(100); calm += picture() == a; run(5000); }
    if (!known) CHECK(calm < 12); else CHECK(calm > 0);
  }
}

static void reads() {
  // word for word what the service sent
  static const char SAMPLE[] = "{\"latitude\":40.710335,\"longitude\":-73.99308,\"generationtime_ms\":0.15723705291748047,\"utc_offset_seconds\":-18000,"
    "\"timezone\":\"America/New_York\",\"timezone_abbreviation\":\"GMT-5\",\"elevation\":27.0,\"current_units\":{\"time\":\"iso8601\",\"interval\":\"seconds\","
    "\"temperature_2m\":\"\xC2\xB0" "C\",\"weather_code\":\"wmo code\",\"is_day\":\"\"},\"current\":{\"time\":\"2026-12-31T14:15\",\"interval\":900,\"temperature_2m\":7.1,"
    "\"weather_code\":0,\"is_day\":1},\"daily_units\":{\"time\":\"iso8601\",\"temperature_2m_max\":\"\xC2\xB0" "C\",\"temperature_2m_min\":\"\xC2\xB0" "C\"},"
    "\"daily\":{\"time\":[\"2026-12-31\"],\"temperature_2m_max\":[7.2],\"temperature_2m_min\":[-0.9]}}";
  SbWeather w; CHECK(sb_weather_read(SAMPLE, w));
  EQ(w.temp, 71); EQ(w.high, 72); EQ(w.low, -9); EQ(w.code, 0); EQ(w.day, 1); EQ(w.offset, -18000);
  // cut short anywhere, or something else altogether: no weather, and no crash
  std::string all(SAMPLE);
  for (size_t n = 0; n + 8 < all.size(); n++) { std::string s = all.substr(0, n); CHECK(!sb_weather_read(s.c_str(), w)); }
  CHECK(!sb_weather_read("{\"error\":true,\"reason\":\"Latitude must be in range\"}", w)); CHECK(!sb_weather_read("<html>", w));
  std::string none = all; none.replace(none.find("7.1"), 3, "null"); CHECK(!sb_weather_read(none.c_str(), w));

  EQ(sb_http_date("Thu, 31 Dec 2026 19:15:28 GMT"), 1798744528); EQ(sb_http_date("Tue, 29 Feb 2028 00:00:00 GMT"), 1835395200);
  EQ(sb_http_date("Fri, 01 Mar 2030 23:59:59 GMT"), 1898639999);
  std::string date = "Thu, 31 Dec 2026 19:15:28 GMT";
  for (size_t n = 0; n < 25; n++) EQ(sb_http_date(date.substr(0, n).c_str()), 0);
  EQ(sb_http_date("Thu, 31 Foo 2026 19:15:28 GMT"), 0); EQ(sb_http_date("Thu, 01 Jan 1970 00:00:00 GMT"), 0);
}

static void words() {
  char b[256];
  for (int i = 0; i < sb_saver_count(); i++) CHECK(sb_link_saver(i, b, sizeof b) > 0 && strlen(sb_saver_name(i)) <= 11);   // the menu has room for 11
  EQ(sb_link_saver(sb_saver_count(), b, sizeof b), 0); EQ(sb_link_saver(-1, b, sizeof b), 0);
  CHECK(!strcmp(sb_saver_name(0), "Mix")); sb_link_saver(0, b, sizeof b); CHECK(!strcmp(b, "{\"t\":\"sv\",\"i\":0,\"n\":\"Mix\"}"));
  CHECK(sb_link_net(b, sizeof b, 2, "My \"net\"", "Lisbon, Portugal") > 0); CHECK(!strcmp(b, "{\"t\":\"net\",\"s\":2,\"n\":\"My \\\"net\\\"\",\"p\":\"Lisbon, Portugal\",\"l\":1}"));
  CHECK(sb_link_net(b, 160, 2, "\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"", "12345678901234567890123456789012") > 0);   // the longest there can be
  start("Table tennis"); sb_show_saver(); sb_tick(T); char s[512]; sb_link_status(s, sizeof s, "64x32", "1.2.3", 1, ""); CHECK(strstr(s, "\"sv\":[0,1,0,1]"));
}

// ---------------------------------------------------------------- pictures
static void film(const std::string &dir, const std::string &name, int frames) {
  for (int k = 0; k < frames; k++) {
    char n[24]; snprintf(n, sizeof n, "-%03d.rgb", k);
    FILE *f = fopen((dir + "/" + name + n).c_str(), "wb"); if (!f) { printf("cannot write to %s\n", dir.c_str()); return; }
    fwrite(sb_frame(), 1, SB_W * SB_H * 3, f); fclose(f);
    run(80);
  }
}
static void pictures(const std::string &d) {
  for (int s = 0; s < sb_saver_count(); s++) {
    if (s == saver("None") || s == saver("Screen off") || s == saver("Mix") || s == saver("Weather")) continue;
    start("Table tennis"); sky(71, 72, -9, 0, 1); sb_set_saver(s); sb_show_saver(); run(3000); film(d, sb_saver_name(s), 75);
  }
  struct { const char *name; int temp, high, low, code, day, units; } W[] = {
    {"sunny", 284, 312, 226, 0, 1, 0}, {"night", 61, 104, 22, 0, 0, 0}, {"partly", 183, 205, 121, 2, 1, 2}, {"cloudy", 127, 140, 88, 3, 1, 0},
    {"fog", 42, 77, 11, 45, 1, 0}, {"rain", 96, 118, 71, 63, 1, 0}, {"snow", -124, -61, -188, 73, 1, 2}, {"storm", 402, 418, 279, 95, 1, 0}};
  for (auto &w : W) { start("Table tennis"); sky(w.temp, w.high, w.low, w.code, w.day); sb_set_units(w.units); sb_set_saver(saver("Weather")); sb_show_saver(); run(200); film(d, std::string("weather-") + w.name, 75); }
  start("Table tennis"); sb_set_saver(saver("Weather")); sb_show_saver(); run(20); film(d, "hint", 1);
  start("Table tennis"); hold(SB_BAR); for (int i = 0; i < 7; i++) tap(SB_RIGHT); tap(SB_BAR); tap(SB_BAR); film(d, "menu-saver", 1);
}

static void samples(const std::string &d) {
  FILE *f = fopen((d + "/savers.jsonl").c_str(), "wb"); if (!f) { printf("cannot write to %s\n", d.c_str()); return; }
  char b[256];
  for (int i = 0; i < sb_saver_count(); i++) { sb_link_saver(i, b, sizeof b); fprintf(f, "%s\n", b); }
  sb_link_net(b, sizeof b, 2, "Corner \"Bar\"", "Lisbon"); fprintf(f, "%s\n", b);
  fclose(f);
}

int main(int argc, char **argv) {
  if (argc > 2 && !strcmp(argv[1], "--app")) { samples(argv[2]); return 0; }
  if (argc > 1) { pictures(argv[1]); return 0; }
  starts(); settings(); doublePress(); besideGames(); dark(); draws(); facts(); reads(); words();
  printf("savers: %d checks, %d failed\n", checks, fails);
  return fails ? 1 : 0;
}
