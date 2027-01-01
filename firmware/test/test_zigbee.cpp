// Tests for the Zigbee board: what the buttons send, the list of buttons, and the messages between the
// two boards, with a bus that loses and damages some. Run by firmware/test/run.sh.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include "../scoreboard/wireless.h"
#include "../scoreboard/wires.h"
#include "../zigbee/src/core/zb_buttons.h"

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define EQ(a, b) do { checks++; int _a = (int)(a), _b = (int)(b); if (_a != _b) { fails++; printf("FAIL %s:%d  %s = %d, expected %d\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

static const uint8_t A[8] = {0x2A, 0x3F, 1, 1, 1, 1, 1, 1}, B[8] = {2, 2, 2, 2, 2, 2, 2, 2}, C[8] = {3, 3, 3, 3, 3, 3, 3, 3};
static ZbMessage dec(uint16_t cluster, std::vector<uint8_t> d) { return zb_decode(cluster, d.data(), (int)d.size()); }

static void messages() {
  EQ(dec(6, {0x01, 0x21, 0x02}).press, ZBL_SINGLE); EQ(dec(6, {0x01, 0x21, 0x02}).number, 0x21);
  EQ(dec(6, {0x01, 0x22, 0x01}).press, ZBL_DOUBLE);
  EQ(dec(6, {0x11, 0x23, 0x00}).press, ZBL_LONG);         // with "no answer needed" set
  EQ(dec(6, {0x18, 0x24, 0x0A, 0, 0, 0x10, 1}).press, ZBL_NONE);      // a report, not a press
  EQ(dec(6, {0x09, 0x25, 0x02}).press, ZBL_NONE);         // from a lamp to a switch
  EQ(dec(6, {0x05, 0x86, 0x12, 0x26, 0x02}).press, ZBL_NONE);         // a maker's own command
  EQ(dec(8, {0x01, 0x27, 0x02}).press, ZBL_NONE);
  EQ(dec(6, {0x01, 0x28}).press, ZBL_NONE); EQ(dec(6, {}).press, ZBL_NONE);
  EQ(dec(1, {0x18, 1, 0x0A, 0x21, 0x00, 0x20, 0xC8}).battery, 100);
  EQ(dec(1, {0x18, 1, 0x0A, 0x20, 0x00, 0x20, 0x1E, 0x21, 0x00, 0x20, 0x90}).battery, 72);     // volts, then percent
  EQ(dec(1, {0x18, 1, 0x01, 0x20, 0x00, 0x86, 0x21, 0x00, 0x00, 0x20, 0x64}).battery, 50);     // an answer: it has no volts
  EQ(dec(1, {0x18, 1, 0x0A, 0x21, 0x00, 0x20, 0xFF}).battery, -1);
  EQ(dec(1, {0x18, 1, 0x0A, 0x21, 0x00}).battery, -1);
  srand(1);
  for (int i = 0; i < 20000; i++) {                       // noise must not read past the end
    std::vector<uint8_t> d((size_t)(rand() % 14)); for (auto &b : d) b = (uint8_t)rand();
    ZbMessage m = dec((uint16_t)(rand() % 2 ? 1 : 6), d); CHECK(m.battery <= 100 && m.press <= 3);
  }
}

static uint32_t now = 1000;
static ZblPoll poll(ZbButtons &z) { uint8_t b[ZBL_READ]; z.answer(b, 0, now); ZblPoll p = {}; CHECK(zbl_read_poll(b, p)); return p; }
static void cmd(ZbButtons &z, uint8_t c, uint8_t a, uint8_t b = 0) { uint8_t w[ZBL_WRITE]; zbl_command(w, c, a, b); z.run(w, ZBL_WRITE); }

static void list() {
  ZbButtons z; z.clear();
  EQ(z.joined(A, 0x1001, false), -1); EQ(z.count(), 0);   // nobody gets in while the door is shut
  EQ(z.joined(A, 0x1001, true), 0); EQ(z.joined(B, 0x1002, true), 1); EQ(z.joined(C, 0x1003, true), 2);
  EQ(z.find(0x1002), 1); EQ(z.find(0x9999), -1);
  uint32_t t = now;
  CHECK(z.pressed(0, ZBL_SINGLE, 5, t)); CHECK(!z.pressed(0, ZBL_SINGLE, 5, t + 90));       // heard twice
  CHECK(z.pressed(1, ZBL_LONG, 5, t)); CHECK(z.pressed(2, ZBL_DOUBLE, 5, t));
  ZblPoll p = poll(z); EQ(p.press, ZBL_SINGLE); EQ(p.role, ZBL_LEFT); EQ(p.count, 3);
  p = poll(z); EQ(p.press, ZBL_SINGLE);                   // repeated until it is confirmed
  cmd(z, 'A', (uint8_t)(p.seq + 7)); EQ(poll(z).seq, p.seq);
  cmd(z, 'A', p.seq); p = poll(z); EQ(p.press, ZBL_LONG); EQ(p.role, ZBL_RIGHT);
  cmd(z, 'A', p.seq); p = poll(z); EQ(p.press, ZBL_DOUBLE); EQ(p.role, ZBL_BAR); EQ(p.index, 2);
  cmd(z, 'A', p.seq); EQ(poll(z).press, ZBL_NONE);

  uint8_t was = poll(z).change;
  cmd(z, 'M', 0, ZBL_BAR); CHECK(poll(z).change != was); CHECK(z.dirty()); CHECK(!z.dirty());
  now = t + 5000; z.pressed(0, ZBL_SINGLE, 9, now); p = poll(z); EQ(p.role, ZBL_BAR); cmd(z, 'A', p.seq);
  cmd(z, 'M', 0, ZBL_OFF); CHECK(!z.pressed(0, ZBL_SINGLE, 10, t + 6000));
  cmd(z, 'M', 0, 9); cmd(z, 'M', 7, 0); cmd(z, 'M', 0, ZBL_LEFT);

  z.battery(0, 80);
  cmd(z, 'D', 0); uint8_t b[ZBL_READ]; z.answer(b, 0, now); ZblButton d = {};
  CHECK(zbl_read_button(b, d)); EQ(d.battery, 80); EQ(d.role, ZBL_LEFT); EQ(d.address, 0x3F2A);
  EQ(poll(z).count, 3);                                   // only the one answer was about the button
  cmd(z, 'D', 5); z.answer(b, 0, now); CHECK(zbl_read_button(b, d)); EQ(d.role, ZBL_OFF);

  cmd(z, 'J', 60); EQ(z.wantJoin(), 60); EQ(z.wantJoin(), -1);
  cmd(z, 'X', 1, 9); EQ(z.wantForget(), -1);              // another button is there by now
  cmd(z, 'X', 1, B[0]); EQ(z.wantForget(), 1); EQ(z.wantForget(), -1);
  CHECK(z.forget(1)); EQ(z.count(), 2); EQ(z.find(0x1002), -1); EQ(z.find(0x1003), 1);
  EQ(z.joined(B, 0x1002, false), -1);                     // a forgotten one that turns up again stays out
  uint8_t s[200]; int n = z.save(s, sizeof s); CHECK(n > 0);
  ZbButtons y; CHECK(y.load(s, n)); EQ(y.count(), 2); EQ(y.find(0x1003), 1); EQ(y.joined(B, 0x1002, false), -1);
  EQ(y.joined(B, 0x2002, true), 1); EQ(y.count(), 3);     // until it is let in again
  EQ(y.joined(A, 0x4444, false), 0); EQ(y.find(0x4444), 0);           // a known one with a new address
  s[0] = 9; CHECK(!y.load(s, n)); EQ(y.count(), 0); CHECK(!y.load(s, 3));

  z.pressed(0, ZBL_SINGLE, 11, now); z.pretend(ZBL_BAR, ZBL_LONG, now + 2500);
  now += 3100; p = poll(z); EQ(p.press, ZBL_LONG); EQ(p.role, ZBL_BAR);      // the first one is too old to be meant
  now += 3000; EQ(poll(z).press, ZBL_NONE);
  CHECK(z.forgotten(B)); CHECK(!z.forgotten(A));

  ZbButtons f; f.clear();
  for (int i = 0; i < 40; i++) { uint8_t id[8] = {(uint8_t)i, 7}; int at = f.joined(id, (uint16_t)i, true); if (i % 5 == 4) f.forget(0); CHECK(at < ZBL_MAX); CHECK(f.count() <= ZBL_MAX); }
}

// A bus that damages one message in ten and drops one in ten: every press must arrive once, in order.
static void badBus() {
  ZbButtons z; z.clear(); z.joined(A, 1, true); z.joined(B, 2, true);
  srand(7);
  int sent = 0, got = 0; uint8_t last = 0; bool have = false; std::vector<int> want;
  auto spoil = [](uint8_t *d, int n) { int r = rand() % 10; if (r == 0) { d[rand() % n] ^= (uint8_t)(1 << rand() % 8); return true; } return r != 1; };
  for (uint32_t t = 1; t < 400000; t += 20) {
    if (sent < 3000 && rand() % 6 == 0) { int who = rand() % 2, how = 1 + rand() % 3; if (z.pressed(who, (uint8_t)how, (uint8_t)sent, t)) { want.push_back((who ? ZBL_RIGHT : ZBL_LEFT) * 10 + how); sent++; } }
    uint8_t b[ZBL_READ]; z.answer(b, 0, t); ZblPoll p;
    if (!spoil(b, ZBL_READ) || !zbl_read_poll(b, p) || p.press == ZBL_NONE) continue;
    if (!have || p.seq != last) { have = true; last = p.seq; CHECK(got < (int)want.size() && want[(size_t)got] == p.role * 10 + p.press); got++; }
    uint8_t w[ZBL_WRITE]; zbl_command(w, 'A', p.seq, 0); if (spoil(w, ZBL_WRITE)) z.run(w, ZBL_WRITE);
  }
  CHECK(sent > 2000); EQ(got, sent);
  uint8_t zeros[ZBL_READ] = {0}, ones[ZBL_READ]; memset(ones, 0xFF, sizeof ones); ZblPoll p;
  CHECK(!zbl_read_poll(zeros, p)); CHECK(!zbl_read_poll(ones, p)); CHECK(!zbl_command_ok(zeros, ZBL_WRITE));
}

// The scoreboard's own code at one end of the wires, the Zigbee board's at the other.
static ZbButtons board; static bool plugged; static int noise; static uint32_t clk; static uint32_t shut;
static bool spoiled(uint8_t *d, int n) { if (noise && rand() % 100 < noise) { d[rand() % n] ^= (uint8_t)(1 << rand() % 8); } return !(noise && rand() % 100 < noise); }
static void both() {
  TwoWire w;
  w.written = [](uint8_t a, uint8_t *d, int n) { if (a != ZBL_ADDR || !plugged || !spoiled(d, n)) return false; board.run(d, n); return true; };
  w.read_ = [](uint8_t a, uint8_t *d, int n) { if (a != ZBL_ADDR || !plugged || n != ZBL_READ) return 0; board.answer(d, (uint8_t)(shut > clk ? (shut - clk + 999) / 1000 : 0), clk); return spoiled(d, n) ? n : 0; };
  auto run = [&](uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 10) {
      clk += 10; wireless::poll(clk);
      int j = board.wantJoin(), x = board.wantForget();
      if (j >= 0) shut = clk + (uint32_t)j * 1000;
      if (x >= 0) board.forget(x);
    }
  };
  auto js = [] { char b[160]; int n = wireless::json(b, sizeof b); return std::string(b, (size_t)n); };
  uint8_t role, press;
  for (noise = 0; noise <= 12; noise += 6) {
    srand(3); board.clear(); board.numberFrom(200); clk = 5000; shut = 0; plugged = false;
    wireless::begin(w); run(5000);
    CHECK(!wireless::found()); CHECK(js().empty()); wireless::letIn(60); CHECK(!wireless::next(role, press));
    plugged = true; run(9000); CHECK(wireless::found()); EQ(wireless::added(clk), -1);
    wireless::letIn(60); run(600); CHECK(wireless::joinSeconds() > 50);
    board.joined(A, 1, true); run(600); EQ(wireless::added(clk), ZBL_LEFT); run(3500); EQ(wireless::added(clk), -1);
    board.joined(B, 2, true); board.joined(C, 3, true); run(800);
    wireless::letIn(0); run(600); EQ(wireless::joinSeconds(), 0);
    CHECK(js().find("[[0,-1,\"3F2A\"],[2,-1,\"0202\"],[1,-1,\"0303\"]]") != std::string::npos);
    wireless::setRole(1, ZBL_LEFT); run(900); board.battery(0, 64); run(700);
    CHECK(js().find("[[0,64,\"3F2A\"],[0,-1,\"0202\"],[1,-1,\"0303\"]]") != std::string::npos);
    int sent = 0, got = 0;
    for (int i = 0; i < 300; i++) {
      uint8_t how = (uint8_t)(1 + i % 3); if (board.pressed(i % 3, how, (uint8_t)i, clk)) sent++;
      run(300);
      while (wireless::next(role, press)) { got++; EQ(press, how); EQ(role, i % 3 == 2 ? ZBL_BAR : ZBL_LEFT); }
    }
    EQ(got, 300); EQ(sent, 300);
    wireless::forget(0); run(1500); EQ(board.count(), 2); EQ(board.find(2), 0); EQ(board.find(3), 1);     // that one and no other
    CHECK(js().find("[[0,-1,\"0202\"],[1,-1,\"0303\"]]") != std::string::npos);
    wireless::setRole(5, 0); wireless::forget(9); run(300); EQ(board.count(), 2);
    plugged = false; run(3000); CHECK(!wireless::found()); CHECK(js().empty());
    plugged = true; run(9000); CHECK(wireless::found()); EQ(wireless::added(clk), -1);     // it looks every 2 s. The old ones are not news

    // what the next one will be, chosen beforehand. This one was forgotten and gets its old place back, the first
    EQ(wireless::freeRole(), ZBL_RIGHT); EQ(wireless::joinRole(), -1);
    wireless::letIn(60, ZBL_BAR); run(900); EQ(wireless::joinRole(), ZBL_BAR); CHECK(wireless::joinSeconds() > 50);
    EQ(board.joined(A, 1, true), 0); run(1200); EQ(wireless::added(clk), ZBL_BAR); EQ(wireless::joinRole(), -1);
    CHECK(js().find("[[1,-1,\"3F2A\"],[0,-1,\"0202\"],[1,-1,\"0303\"]]") != std::string::npos);
    wireless::letIn(0); run(3500); EQ(wireless::joinSeconds(), 0); EQ(wireless::freeRole(), ZBL_RIGHT);
    // one that is known already only has to be pressed. That press does nothing else, and nobody else gets in
    while (wireless::next(role, press)) {}
    wireless::letIn(60, ZBL_RIGHT); run(900); CHECK(board.pressed(1, ZBL_SINGLE, 77, clk)); run(1500);
    CHECK(!wireless::next(role, press)); EQ(wireless::added(clk), ZBL_RIGHT); EQ(wireless::joinSeconds(), 0); EQ(wireless::joinRole(), -1);
    EQ(wireless::freeRole(), ZBL_LEFT);                   // all three are taken
    CHECK(board.pressed(1, ZBL_SINGLE, 78, clk)); run(600); CHECK(wireless::next(role, press)); EQ(role, ZBL_RIGHT); CHECK(!wireless::next(role, press));
    // nobody came, or it was stopped: the choice is over, and a press is a press
    for (int stop = 0; stop < 2; stop++) {
      wireless::letIn(stop ? 60 : 3, ZBL_LEFT); run(900); EQ(wireless::joinRole(), ZBL_LEFT);
      if (stop) wireless::letIn(0);
      run(4000); EQ(wireless::joinRole(), -1); EQ(wireless::joinSeconds(), 0);
      CHECK(board.pressed(1, ZBL_LONG, (uint8_t)(80 + stop), clk)); run(600); CHECK(wireless::next(role, press)); EQ(role, ZBL_RIGHT); EQ(press, ZBL_LONG);
    }
    // the app lets one in without a choice: the press of another one still scores
    wireless::letIn(60); run(900); CHECK(board.pressed(1, ZBL_SINGLE, 90, clk)); run(600); CHECK(wireless::next(role, press)); EQ(role, ZBL_RIGHT);
  }
  noise = 0; board.clear(); for (uint8_t i = 0; i < 6; i++) { uint8_t id[8] = {i, 255}; board.joined(id, i, true); board.battery(i, 100); }
  run(1500); CHECK(js().size() > 60 && js().size() < 160);
}

// The ESP32-C6 as it was measured: what is not read stays in its buffer and comes before the next answer, and a
// read of more than it has fails and leaves the last byte behind. Now and then it is too busy to answer at all.
static std::vector<uint8_t> kept; static int busy;
static void outOfStep() {
  TwoWire w;
  w.written = [](uint8_t a, uint8_t *d, int n) { if (a != ZBL_ADDR) return false; board.run(d, n); return true; };
  w.read_ = [](uint8_t a, uint8_t *d, int n) {
    if (a != ZBL_ADDR) return 0;
    uint8_t b[ZBL_READ]; board.answer(b, (uint8_t)(shut > clk ? (shut - clk + 999) / 1000 : 0), clk);
    for (uint8_t v : b) if (kept.size() < 32) kept.push_back(v);
    if (busy && rand() % 1000 < busy) { kept.erase(kept.begin(), kept.begin() + rand() % 9 % (int)kept.size()); return 0; }   // given up on halfway
    if ((int)kept.size() < n) { kept.assign(1, b[ZBL_READ - 1]); return 0; }
    for (int i = 0; i < n; i++) d[i] = kept[(size_t)i];
    kept.erase(kept.begin(), kept.begin() + n); return n; };
  auto run = [&](uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 10) { clk += 10; wireless::poll(clk); int j = board.wantJoin(); if (j >= 0) shut = clk + (uint32_t)j * 1000; }
  };
  uint8_t role, press;
  for (int stuck = 0; stuck <= 24; stuck++) for (busy = 0; busy <= 20; busy += 10) {
    srand((unsigned)stuck); board.clear(); board.numberFrom(7); clk = 5000; shut = 0; kept.assign((size_t)stuck, 0xBF);
    wireless::begin(w); run(400); CHECK(wireless::found());                        // put right at once, however much it is
    wireless::letIn(60, ZBL_RIGHT); run(1500); CHECK(wireless::joinSeconds() > 40);
    board.joined(A, 1, true); run(1500); EQ(wireless::joinRole(), -1); EQ(wireless::freeRole(), ZBL_LEFT);
    wireless::letIn(0); run(1500); EQ(wireless::joinSeconds(), 0);
    int got = 0;
    for (int i = 0; i < 100; i++) { CHECK(board.pressed(0, ZBL_SINGLE, (uint8_t)i, clk)); run(700); while (wireless::next(role, press)) { got++; EQ(role, ZBL_RIGHT); } }
    EQ(got, 100);
  }
  busy = 0; kept.clear();
}

// Clock and data: whichever way the cable is wired, and whichever board is on it, it is found.
static int dataAt; static bool pca, c6; static bool liar;
static void order() {
  TwoWire w;
  auto right = [](const TwoWire &t) { return t.on && t.sda == dataAt && t.scl == (dataAt == 45 ? 46 : 45); };
  static TwoWire *at; at = &w; static bool (*ok)(const TwoWire &); ok = right;
  w.written = [](uint8_t a, uint8_t *d, int n) {
    if (!ok(*at)) return liar;                                   // a line held low can look like an answer
    if (a == 0x41) return pca;
    if (a != ZBL_ADDR || !c6) return false;
    if (n) board.run(d, n);
    return true; };
  w.read_ = [](uint8_t a, uint8_t *d, int n) { if (!ok(*at) || a != ZBL_ADDR || !c6) return 0; board.answer(d, 0, clk); return n; };
  bool seen = false; uint32_t foundAt = 0;
  auto run = [&](uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 10) {
      clk += 10; seen = ok(w) && pca;                            // as pollButtons: every 10 ms
      wireless::poll(clk);
      bool f = seen || wireless::found(); if (f && !foundAt) foundAt = clk;
      if (wires::poll(clk, f)) wireless::begin(w);
    }
  };
  for (dataAt = 45; dataAt <= 46; dataAt++) for (int who = 1; who <= 3; who++) for (int lie = 0; lie < 2; lie++) for (int late = 0; late < 2; late++) {
    liar = lie; board.clear(); clk = 0; foundAt = 0; w.end(); w.begins = 0; pca = c6 = false;
    wires::begin(w); wireless::begin(w);
    if (late) { run(60000); CHECK(!foundAt); CHECK(w.begins < 40); foundAt = 0; }     // no board: it slows down
    uint32_t from = clk; pca = who & 1; c6 = who & 2;
    run(30000);
    CHECK(foundAt > 0); CHECK(foundAt - from <= (late ? 16000u : lie ? 5000u : 1100u)); EQ(wires::dataPin(), dataAt);
    if (c6) CHECK(wireless::found());
    int b = w.begins; run(20000); EQ(w.begins, b);                                    // and it stays there
    bool p = pca, c = c6; pca = c6 = false; run(400); pca = p; c6 = c; run(3000);     // a short dropout does not swap
    EQ(w.begins, b); EQ(wires::dataPin(), dataAt);
  }
  liar = false;
}

int main() {
  messages(); list(); badBus(); both(); outOfStep(); order();
  printf("zigbee: %d checks, %d failed\n", checks, fails);
  return fails ? 1 : 0;
}
