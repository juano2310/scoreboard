#include "sb_saver.h"

#include "sb_draw.h"

using namespace draw;

namespace saver {

namespace {

const uint32_t STEP_MS = 40;           // everything moves in steps of this length
const int CATCH_UP = 10;               // steps at once, when the picture was covered for a while
const uint32_t PLAY_MS = 40000;        // MIX: one of the animations, then
const uint32_t FACTS_MS = 12000;       // the clock or the weather, if they are known

// ------------------------------------------------------------------ small helpers
uint32_t seed = 1;
uint32_t rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
int below(int n) { return (int)(rnd() % (uint32_t)n); }
float between(float a, float b) { return a + (b - a) * (float)(rnd() & 0xFFFF) / 65536.0f; }
float size(float v) { return v < 0 ? -v : v; }
float clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
int whole(float v) { return v < 0 ? -(int)(0.5f - v) : (int)(v + 0.5f); }

// 64 steps make a full turn
float sine(int a) {
  static const uint8_t Q[17] = {0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126, 127};
  a &= 63;
  int h = a & 31, v = Q[h <= 16 ? h : 32 - h];
  return (float)(a < 32 ? v : -v) / 127.0f;
}
float cosine(int a) { return sine(a + 16); }

void disc(int cx, int cy, int r, const uint8_t *c) {
  for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) if (x * x + y * y <= r * r + r / 2) px(cx + x, cy + y, c);
}

// ------------------------------------------------------------------ balls
const int BALLS_N = 3;
struct Ball { float x, y, vx, vy, turn; };
struct Balls { Ball b[BALLS_N]; };
struct BallKind { int r; float bounce, turn; };        // how fast it leaves the floor, and how it spins
const BallKind BALL[BALLS_N] = {{5, 1.85f, 0.9f}, {4, 2.12f, 1.2f}, {3, 2.35f, 1.6f}};   // basketball, soccer, tennis
const float GRAVITY = 0.12f;
const int FLOOR = 30;                  // the last row above the floor

void startBalls(Balls &s) {
  for (int i = 0; i < BALLS_N; i++) {
    float v = between(0.35f, 0.6f);
    s.b[i] = {12.0f + 20.0f * (float)i, between(6, 14), below(2) ? v : -v, 0, between(0, 64)};
  }
}

void stepBalls(Balls &s) {
  for (int i = 0; i < BALLS_N; i++) {
    Ball &b = s.b[i]; const BallKind &k = BALL[i]; float r = (float)k.r;
    b.vy += GRAVITY; b.x += b.vx; b.y += b.vy; b.turn += b.vx * k.turn * 2;
    if (b.x < r) { b.x = r; b.vx = size(b.vx); }
    if (b.x > SB_W - 1 - r) { b.x = SB_W - 1 - r; b.vx = -size(b.vx); }
    if (b.y < r) { b.y = r; b.vy = size(b.vy) / 2; }
    if (b.y > FLOOR - r) {
      b.y = FLOOR - r; b.vy = -k.bounce;
      float v = clamp(size(b.vx), 0.3f, 0.7f); b.vx = b.vx < 0 ? -v : v;
    }
  }
  for (int i = 0; i < BALLS_N; i++) for (int j = i + 1; j < BALLS_N; j++) {        // they bump into each other
    Ball &a = s.b[i], &b = s.b[j];
    float dx = b.x - a.x, dy = b.y - a.y, d2 = dx * dx + dy * dy, far = (float)(BALL[i].r + BALL[j].r + 1);
    float to = (a.vx - b.vx) * dx + (a.vy - b.vy) * dy;
    if (d2 >= far * far || d2 < 0.01f || to <= 0) continue;
    float p = to / d2;
    a.vx -= p * dx; a.vy -= p * dy; b.vx += p * dx; b.vy += p * dy;
  }
}

void drawBalls(const Balls &s) {
  static const uint8_t ORANGE[3] = {255, 120, 30}, SEAM[3] = {90, 34, 6}, SPOT[3] = {30, 40, 90},
                       LIME[3] = {205, 245, 50}, WOOD[3] = {120, 62, 20};
  rect(0, 31, SB_W, 1, WOOD);
  for (int i = 0; i < BALLS_N; i++) {
    const Ball &b = s.b[i];
    int r = BALL[i].r, cx = whole(b.x), cy = whole(b.y), a = (int)b.turn;
    float co = cosine(a), si = sine(a);
    for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) {
      if (x * x + y * y > r * r + r / 2) continue;
      float u = (float)x * co + (float)y * si, v = (float)y * co - (float)x * si;
      const uint8_t *c;
      if (i == 0) c = size(u) < 0.6f || size(v) < 0.6f ? SEAM : ORANGE;
      else if (i == 1) {
        c = u * u + v * v < 1.7f ? SPOT : BONE;
        for (int k = 0; k < 5; k++) {
          float du = u - 4 * cosine(k * 64 / 5), dv = v - 4 * sine(k * 64 / 5);
          if (du * du + dv * dv < 1.3f) c = SPOT;
        }
      } else {
        float du = size(u) - 4.2f, q = du * du + v * v;
        c = q > 6.2f && q < 11.5f ? BONE : LIME;
      }
      px(cx + x, cy + y, c);
    }
  }
}

// ------------------------------------------------------------------ pong. It keeps the time: a minute
// that passes is a point for the right side, an hour one for the left
const float PAD_H = 7, PAD_V = 0.9f, SERVE_V = 1.05f;
struct Pong { float x, y, vx, vy, pad[2]; float aim; int score[2], wait, misses; bool timed; };   // misses: the side that will, or -1

void clockScore(const World &w, int *out) {
  int h = (int)(w.time / 3600 % 24);
  if (!w.h24) h = (h + 11) % 12 + 1;
  out[0] = h; out[1] = (int)(w.time / 60 % 60);
}

// The ball sets off to a side: will the paddle there get it, and where does it have to be?
void aimPong(Pong &s, const World &w) {
  int side = s.vx < 0 ? 0 : 1;
  int now[2]; clockScore(w, now);
  s.misses = -1;
  if (s.timed) { if (now[side ^ 1] != s.score[side ^ 1] && (side == 1 || now[0] == s.score[0])) s.misses = side; }
  else if (below(6) == 0) s.misses = side;
  float t = ((side ? 59.0f : 3.0f) - s.x) / s.vx, y = s.y + s.vy * t;
  while (y < 0 || y > 30) y = y < 0 ? -y : 60 - y;     // off the walls
  if (s.misses == side) s.aim = y > 15 ? y - 11 : y + 5;
  else s.aim = y - 2.5f + between(-2.4f, 2.4f);
  s.aim = clamp(s.aim, 0, SB_H - PAD_H);
}

void servePong(Pong &s, const World &w, int to) {
  s.x = 31; s.y = between(8, 22); s.vx = to ? SERVE_V : -SERVE_V; s.vy = between(-0.5f, 0.5f); s.wait = 20;
  aimPong(s, w);
}

void startPong(Pong &s, const World &w) {
  s.pad[0] = s.pad[1] = 12; s.score[0] = s.score[1] = 0; s.timed = w.hasTime;
  if (s.timed) clockScore(w, s.score);
  servePong(s, w, below(2));
}

void stepPong(Pong &s, const World &w) {
  if (s.timed != w.hasTime) { startPong(s, w); return; }
  int side = s.vx < 0 ? 0 : 1;
  for (int i = 0; i < 2; i++) {
    float to = i == side ? s.aim : 12.5f, d = to - s.pad[i], v = i == side ? PAD_V : PAD_V / 3;
    s.pad[i] += clamp(d, -v, v);
  }
  if (s.wait > 0) { s.wait--; return; }
  s.x += s.vx; s.y += s.vy;
  if (s.y < 0) { s.y = -s.y; s.vy = -s.vy; }
  if (s.y > 30) { s.y = 60 - s.y; s.vy = -s.vy; }
  if (s.misses != side && (side ? s.x >= 59 : s.x <= 3)) {
    s.x = side ? 59 : 3; s.vx = -s.vx;
    s.vy = clamp((s.y + 0.5f - s.pad[side] - 3) * 0.24f + between(-0.1f, 0.1f), -0.8f, 0.8f);
    aimPong(s, w);
  }
  if (s.x < -4 || s.x > 66) {
    if (s.timed) clockScore(w, s.score);
    else if (++s.score[side ^ 1] > 11) s.score[0] = s.score[1] = 0;
    servePong(s, w, side);
  }
}

void drawPong(const Pong &s, const World &w) {
  static const uint8_t DIGIT[3] = {120, 119, 112}, NET[3] = {76, 76, 70};
  for (int y = 0; y < SB_H; y += 4) rect(31, y, 2, 2, NET);
  for (int i = 0; i < 2; i++) {
    int v = s.score[i], x = i ? 36 : 13;
    if (v > 9 || (s.timed && (i == 1 || w.h24))) seg(x, 3, MED_W, MED_H, MED_T, SEG[v / 10 % 10], DIGIT);
    if (v > 9 || s.timed || i == 0) seg(x + 8, 3, MED_W, MED_H, MED_T, SEG[v % 10], DIGIT);
    else seg(x, 3, MED_W, MED_H, MED_T, SEG[v % 10], DIGIT);
    rect(i ? 61 : 1, whole(s.pad[i]), 2, (int)PAD_H, i ? w.right : w.left);
  }
  if (!s.wait || (s.wait & 4)) rect(whole(s.x), whole(s.y), 2, 2, BONE);
}

// ------------------------------------------------------------------ fireworks
const int SHELLS = 4, SPARKS = 34;
struct Spark { float x, y, vx, vy; };
struct Shell { uint8_t phase, hue, twin; int t, wait, life; float x, y, vx, vy, top; Spark s[SPARKS]; };   // 0 waits, 1 rises, 2 has burst
struct Fireworks { Shell s[SHELLS]; };
const uint8_t FIRE[5][3][3] = {        // five colours, each fresh, fading and nearly gone
  {{255, 84, 70}, {190, 34, 26}, {90, 14, 12}}, {{255, 226, 120}, {215, 140, 24}, {105, 56, 8}},
  {{140, 255, 150}, {30, 180, 70}, {10, 84, 34}}, {{140, 205, 255}, {40, 110, 240}, {16, 44, 116}},
  {{255, 150, 235}, {205, 50, 175}, {92, 20, 84}},
};

void loadShell(Shell &s, int wait) {
  s.phase = 0; s.wait = wait; s.t = 0;
  s.x = between(10, 54); s.y = SB_H; s.vx = between(-0.12f, 0.12f); s.vy = -between(0.8f, 1.05f); s.top = between(7, 15);
  s.hue = (uint8_t)below(5); s.twin = (uint8_t)(below(3) ? s.hue : below(5));   // some have two colours
  s.life = 30 + below(16);
}
void startFireworks(Fireworks &f) { for (int i = 0; i < SHELLS; i++) loadShell(f.s[i], 1 + i * 16); }

void stepFireworks(Fireworks &f) {
  for (int i = 0; i < SHELLS; i++) {
    Shell &s = f.s[i];
    if (s.phase == 0) { if (--s.wait <= 0) s.phase = 1; continue; }
    if (s.phase == 1) {
      s.x += s.vx; s.y += s.vy;
      if (s.y > s.top) continue;
      s.phase = 2; s.t = 0;
      bool ring = below(3) == 0; float push = between(0.75f, 1.1f);
      for (int k = 0; k < SPARKS; k++) {
        int a = k * 64 / SPARKS + (ring ? 0 : below(4)); float v = ring ? push : push * between(0.25f, 1);
        s.s[k] = {s.x, s.y, cosine(a) * v, sine(a) * v};
      }
      continue;
    }
    if (++s.t >= s.life) { loadShell(s, 1 + below(16)); continue; }
    for (int k = 0; k < SPARKS; k++) { Spark &p = s.s[k]; p.x += p.vx; p.y += p.vy; p.vx *= 0.94f; p.vy = p.vy * 0.94f + 0.022f; }
  }
}

void drawFireworks(const Fireworks &f) {
  for (int i = 0; i < SHELLS; i++) {
    const Shell &s = f.s[i];
    if (s.phase == 1) {
      int x = whole(s.x), y = whole(s.y);
      px(x, y, FIRE[1][0]); px(x, y + 1, FIRE[1][1]); px(x, y + 2, FIRE[1][2]); px(x, y + 3, FIRE[1][2]);
    }
    if (s.phase != 2) continue;
    if (s.t < 3) disc(whole(s.x), whole(s.y), 1, FIRE[s.hue][0]);
    int level = s.t * 5 < s.life * 2 ? 0 : s.t * 4 < s.life * 3 ? 1 : 2;
    for (int k = 0; k < SPARKS; k++) {
      if (level == 2 && ((s.t >> 1) + k) % 3 == 0) continue;                       // the last ones glitter
      px(whole(s.s[k].x), whole(s.s[k].y), FIRE[k & 1 ? s.twin : s.hue][level]);
    }
  }
}

// ------------------------------------------------------------------ fish
const int FISHES = 5, BUBBLES = 4, FISH_H = 7;
struct FishKind { int w; const char *row[FISH_H]; const uint8_t body[3], mark[3]; };
const FishKind FISH_KIND[3] = {        // looking right: # body, = marking, o eye
  {11, {"     ==    ", "#  ##=###  ", "## ##=##=# ", " ####=##=o#", "## ##=##=# ", "#  ##=###  ", "     ==    "}, {255, 120, 30}, {242, 241, 236}},
  {7, {"       ", "       ", "# ===  ", " ####o ", "# ###  ", "       ", "       "}, {255, 214, 40}, {60, 130, 255}},
  {9, {"    ==   ", "#  ====  ", "## ##### ", " #####o##", "## ##### ", "#  ====  ", "    ==   "}, {190, 90, 255}, {255, 90, 170}},
};
struct Fish { uint8_t kind, left; float x, y, v; int bob; };
struct Bubble { float x, y; int bob; };
struct Tank { Fish f[FISHES]; Bubble b[BUBBLES]; int t; };

void letFishIn(Fish &f, int i, bool anywhere) {
  static const uint8_t KIND[FISHES] = {0, 1, 1, 2, 1};
  f.kind = KIND[i]; f.left = (uint8_t)below(2);
  int w = FISH_KIND[f.kind].w;
  f.v = f.kind == 1 ? between(0.25f, 0.45f) : between(0.12f, 0.25f);
  f.y = between(0, 21); f.bob = below(64);
  f.x = anywhere ? between(0, (float)(SB_W - w)) : f.left ? between(66, 90) : -between(12, 36);
}
void startTank(Tank &s) {
  s.t = 0;
  for (int i = 0; i < FISHES; i++) letFishIn(s.f[i], i, true);
  for (int i = 0; i < BUBBLES; i++) s.b[i] = {between(2, 62), between(0, 30), below(64)};
}
void stepTank(Tank &s) {
  s.t++;
  for (int i = 0; i < FISHES; i++) {
    Fish &f = s.f[i]; f.x += f.left ? -f.v : f.v;
    if (f.left ? f.x < -14 : f.x > 66) letFishIn(f, i, false);
  }
  for (int i = 0; i < BUBBLES; i++) { Bubble &b = s.b[i]; b.y -= 0.28f; if (b.y < -1) b = {between(2, 62), 29, below(64)}; }
}
void drawTank(const Tank &s) {
  static const uint8_t SAND[3] = {180, 130, 60}, PEBBLE[3] = {110, 76, 34}, WEED[2][3] = {{20, 150, 70}, {60, 210, 90}},
                       AIR[3] = {120, 200, 255}, EYE[3] = {0, 0, 0};
  static const uint8_t WEEDS[5][2] = {{5, 11}, {9, 7}, {47, 8}, {51, 13}, {56, 9}};                // where, and how tall
  for (int i = 0; i < 5; i++) for (int k = 0; k < WEEDS[i][1]; k++)
    px(WEEDS[i][0] + whole(sine(s.t / 2 + k * 6 + i * 13) * (float)k * 0.14f), 29 - k, WEED[(k + i) & 1]);
  for (int x = 0; x < SB_W; x++) { px(x, 31, SAND); px(x, 30, (x * 7 + 3) % 11 < 3 ? PEBBLE : SAND); }
  for (int i = 0; i < BUBBLES; i++) px(whole(s.b[i].x + sine(s.t + s.b[i].bob)), whole(s.b[i].y), AIR);
  for (int i = 0; i < FISHES; i++) {
    const Fish &f = s.f[i]; const FishKind &k = FISH_KIND[f.kind];
    int x0 = whole(f.x), y0 = whole(f.y + sine(s.t / 3 + f.bob)); bool wag = (s.t / (f.kind == 1 ? 4 : 7) + i) & 1;
    for (int y = 0; y < FISH_H; y++) for (int x = 0; x < k.w; x++) {
      char c = k.row[y][x];
      if (c == ' ' || (x == 0 && wag)) continue;       // the tail moves
      px(x0 + (f.left ? k.w - 1 - x : x), y0 + y, c == '#' ? k.body : c == '=' ? k.mark : EYE);
    }
  }
}

// ------------------------------------------------------------------ the game of life, on a display
// whose edges meet
const int LIFE_EVERY = 4, LIFE_LONGEST = 450, LIFE_BACK = 12;     // steps a generation; generations; how far back it looks for a repeat
struct Life { uint8_t age[SB_H][SB_W]; uint32_t seen[LIFE_BACK]; int wait, born, tired; };   // age 255: died just now

void startLife(Life &s) {
  for (int y = 0; y < SB_H; y++) for (int x = 0; x < SB_W; x++) s.age[y][x] = below(100) < 28 ? 1 : 0;
  for (int i = 0; i < LIFE_BACK; i++) s.seen[i] = 0;
  s.wait = LIFE_EVERY; s.born = 0; s.tired = 0;
}
void stepLife(Life &s) {
  if (--s.wait > 0) return;
  s.wait = LIFE_EVERY;
  static uint8_t next[SB_H][SB_W];
  uint32_t sum = 2166136261u;
  for (int y = 0; y < SB_H; y++) for (int x = 0; x < SB_W; x++) {
    int n = 0;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
      if (!i && !j) continue;
      uint8_t a = s.age[(y + j) & (SB_H - 1)][(x + i) & (SB_W - 1)];
      n += a && a != 255;
    }
    uint8_t a = s.age[y][x]; bool was = a && a != 255, is = n == 3 || (was && n == 2);
    next[y][x] = is ? (uint8_t)(was ? (a < 200 ? a + 1 : a) : 1) : was ? 255 : 0;
    if (is) sum = (sum ^ (uint32_t)(y * SB_W + x)) * 16777619u;
  }
  for (int y = 0; y < SB_H; y++) for (int x = 0; x < SB_W; x++) s.age[y][x] = next[y][x];
  if (s.seen[s.born % LIFE_BACK] == sum) s.tired++;                                // the same as 12 ago: only blinkers are left
  s.seen[s.born % LIFE_BACK] = sum; s.born++;
  if (s.tired > 16 || s.born > LIFE_LONGEST) startLife(s);
}
void drawLife(const Life &s) {
  static const uint8_t AGE[6][3] = {{230, 255, 255}, {70, 230, 240}, {40, 130, 255}, {130, 70, 255}, {200, 50, 190}, {24, 26, 60}};
  for (int y = 0; y < SB_H; y++) for (int x = 0; x < SB_W; x++) {
    int a = s.age[y][x];
    if (a) px(x, y, AGE[a == 255 ? 5 : a == 1 ? 0 : a < 5 ? 1 : a < 14 ? 2 : a < 40 ? 3 : 4]);
  }
}

// ------------------------------------------------------------------ stars
const int STARS_N = 60;
struct Star { float x, y, z; uint8_t tint; };
struct Stars { Star s[STARS_N]; };

void newStar(Star &s, float z) { s.x = between(-32, 32); s.y = between(-18, 18); s.z = z; s.tint = (uint8_t)(below(5) == 0 ? 1 + below(2) : 0); }
void startStars(Stars &f) { for (int i = 0; i < STARS_N; i++) newStar(f.s[i], between(0.15f, 2)); }
void stepStars(Stars &f) {
  for (int i = 0; i < STARS_N; i++) {
    Star &s = f.s[i]; s.z -= 0.022f;
    if (s.z < 0.12f || size(s.x / s.z) > 40 || size(s.y / s.z) > 24) newStar(s, 2);
  }
}
void drawStars(const Stars &f) {
  static const uint8_t TINT[3][3][3] = {               // white, blue and gold, from near to far
    {{255, 255, 255}, {180, 184, 196}, {110, 114, 126}}, {{120, 200, 255}, {70, 135, 220}, {40, 84, 150}},
    {{255, 214, 120}, {220, 160, 60}, {140, 96, 30}},
  };
  for (int i = 0; i < STARS_N; i++) {
    const Star &s = f.s[i];
    int level = s.z < 0.6f ? 0 : s.z < 1.2f ? 1 : 2, tail = s.z < 0.3f ? 3 : s.z < 0.6f ? 2 : 1;
    for (int k = 0; k < tail; k++) {                   // the near ones leave a streak
      float z = s.z + 0.026f * (float)k;
      px(whole(31.5f + s.x / z), whole(15.5f + s.y / z), TINT[s.tint][k ? 1 : level]);
    }
  }
}

// ------------------------------------------------------------------ clock
void hint(const char *what, const World &w) {          // nothing to show yet: say what is missing
  textC(32, 3, what, SKY, false);
  textC(32, 13, w.online ? "WAITING" : "SET WI-FI", BONE, false);
  textC(32, 22, w.online ? "FOR WI-FI" : "IN THE APP", BONE, false);
}

// Days since 1970 to a date.
void dateOf(int days, int &month, int &day) {
  int z = days + 719468, era = z / 146097, doe = z - era * 146097;
  int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  day = doy - (153 * mp + 2) / 5 + 1; month = mp < 10 ? mp + 2 : mp - 10;                         // month 0 is January
}

void drawClock(const World &w) {
  static const char *const DAY[7] = {"THU", "FRI", "SAT", "SUN", "MON", "TUE", "WED"};             // 1 January 1970 was a Thursday
  static const char *const MONTH[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  if (!w.hasTime) { hint("CLOCK", w); return; }
  int t[2]; clockScore(w, t);
  bool two = t[0] > 9 || w.h24;
  int x = two ? 4 : -2, y = 1;
  if (two) seg(x, y, BIG_W, BIG_H, BIG_T, SEG[t[0] / 10], BONE);
  seg(x + 13, y, BIG_W, BIG_H, BIG_T, SEG[t[0] % 10], BONE);
  if (w.time % 2 == 0) { rect(x + 27, y + 5, 3, 3, ACCENT); rect(x + 27, y + 13, 3, 3, ACCENT); }
  seg(x + 33, y, BIG_W, BIG_H, BIG_T, SEG[t[1] / 10], BONE);
  seg(x + 46, y, BIG_W, BIG_H, BIG_T, SEG[t[1] % 10], BONE);
  int days = (int)(w.time / 86400), month, day; dateOf(days, month, day);
  char s[12]; int n = 0;
  for (const char *c = DAY[days % 7]; *c; c++) s[n++] = *c;
  s[n++] = ' ';
  for (const char *c = MONTH[month]; *c; c++) s[n++] = *c;
  s[n++] = ' '; num(s + n, day, 1);
  textC(32, 25, s, SKY, false);
}

// ------------------------------------------------------------------ weather
struct Sky { int t; };
enum { CLEAR, PARTLY, CLOUDY, FOG, RAIN, SNOW, STORM };
int lookOf(int code) {
  if (code <= 1) return CLEAR;
  if (code == 2) return PARTLY;
  if (code == 45 || code == 48) return FOG;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return SNOW;
  if (code >= 95) return STORM;
  return code >= 51 ? RAIN : CLOUDY;
}

const uint8_t GOLD[3] = {255, 200, 40}, RAY[3] = {255, 140, 20}, MOON[3] = {240, 230, 180}, CLOUD[3] = {205, 212, 225},
              SHADE[3] = {96, 104, 124}, DROP[3] = {60, 140, 255}, BOLT[3] = {255, 235, 90}, MIST[3] = {130, 138, 150};

void cloud(int x, int y, const uint8_t *c) {           // 21 wide and 11 high from x, y
  disc(x + 5, y + 6, 4, c); disc(x + 11, y + 4, 4, c); disc(x + 16, y + 6, 4, c); rect(x + 5, y + 7, 12, 4, c);
}
void sun(int cx, int cy, int r, int t) {
  disc(cx, cy, r, GOLD);
  for (int i = 0; i < 8; i++) for (int k = r + 2; k <= r + 4 - (i & 1); k++)
    px(cx + whole(cosine(i * 8 + t / 5) * (float)k), cy + whole(sine(i * 8 + t / 5) * (float)k), RAY);
}
void moon(int cx, int cy, int r) {
  for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) {
    int u = x - r / 2 - 1, v = y + 1;
    if (x * x + y * y <= r * r + r / 2 && u * u + v * v > r * r) px(cx + x, cy + y, MOON);
  }
}
void twinkle(int t) {
  static const uint8_t AT[5][2] = {{3, 5}, {25, 4}, {22, 14}, {6, 24}, {26, 25}};
  for (int i = 0; i < 5; i++) if ((t / 12 + i * 3) % 7) px(AT[i][0], AT[i][1], (t / 12 + i) % 3 ? MIST : BONE);
}

void drawIcon(int look, bool night, int t) {
  int drift = whole(sine(t / 6) * 1.6f);
  switch (look) {
    case CLEAR: if (night) { twinkle(t); moon(14, 15, 8); } else sun(14, 15, 6, t); return;
    case PARTLY: if (night) { twinkle(t); moon(18, 9, 6); } else sun(18, 10, 4, t); cloud(2 + drift, 15, CLOUD); return;
    case CLOUDY: cloud(7 - drift, 5, SHADE); cloud(2 + drift, 13, CLOUD); return;
    case FOG:
      cloud(4, 2, CLOUD);
      for (int i = 0; i < 4; i++) { int o = whole(sine(t / 4 + i * 21) * 2); rect(4 + o + (i & 1) * 2, 16 + i * 4, 19, 2, i & 1 ? SHADE : MIST); }
      return;
  }
  for (int i = 0; i < 14; i++) {                       // what falls: below the cloud, each at its own height
    int x = 4 + i * 3 / 2, high = i * 7 + (i & 1) * 4;
    if (look == SNOW) { int y = (t / 4 + high) % 18; px(x + whole(sine(t / 2 + i * 17)), 13 + y, BONE); }
    else { int y = (t + high) % 18; rect(x + 2 - y / 6, 13 + y, 1, look == STORM ? 3 : 2, DROP); }
  }
  cloud(3, 2, look == STORM ? SHADE : CLOUD);
  if (look == STORM && t % 60 < 8 && t % 60 != 3) {
    static const uint8_t ZIG[14] = {16, 15, 14, 13, 12, 12, 15, 14, 13, 12, 11, 10, 9, 8};
    for (int k = 0; k < 14; k++) rect(ZIG[k], 13 + k, k < 6 ? 3 : 2, 1, BOLT);
  }
}

int degrees(int tenths, bool celsius) {                // rounded, halves away from zero
  int v = celsius ? tenths : tenths * 9 / 5 + 320;
  return v < 0 ? -((5 - v) / 10) : (v + 5) / 10;
}
void signedNum(char *s, int v) { if (v < 0) { *s++ = '-'; v = -v; } num(s, v, 1); }

void drawSky(const Sky &s, const World &w) {
  static const uint8_t WARM[3] = {255, 150, 60};
  if (!w.hasSky) { hint("WEATHER", w); return; }
  drawIcon(lookOf(w.code), w.night, s.t);
  int v = degrees(w.temp, w.celsius), a = v < 0 ? -v : v, digits = a > 99 ? 3 : a > 9 ? 2 : 1;
  int x = 47 - (digits * 8 + 3 + (v < 0 ? 5 : 0)) / 2;
  if (v < 0) { rect(x, 9, 4, 2, BONE); x += 5; }
  for (int k = digits == 3 ? 100 : digits == 2 ? 10 : 1; k; k /= 10, x += 8) seg(x, 4, MED_W, MED_H, MED_T, SEG[a / k % 10], BONE);
  rect(x, 4, 3, 1, BONE); rect(x, 6, 3, 1, BONE); px(x, 5, BONE); px(x + 2, 5, BONE);              // the degree sign
  char n[8];
  signedNum(n, degrees(w.high, w.celsius)); textC(39, 21, n, WARM, false);
  signedNum(n, degrees(w.low, w.celsius)); textC(55, 21, n, DROP, false);
}

// ------------------------------------------------------------------ the one that is on
union { Balls balls; Pong pong; Fireworks fire; Tank tank; Life life; Stars stars; Sky sky; } play;
int chosen = NONE, on = NONE, slot;
uint32_t stepAt, slotAt;

void begin(int which, uint32_t now, const World &w) {
  on = which; stepAt = slotAt = now;
  switch (on) {
    case BALLS: startBalls(play.balls); break;
    case PONG: startPong(play.pong, w); break;
    case FIREWORKS: startFireworks(play.fire); break;
    case FISH: startTank(play.tank); break;
    case LIFE: startLife(play.life); break;
    case STARS: startStars(play.stars); break;
    case WEATHER: play.sky.t = 0; break;
  }
}

// MIX: the animations take turns, and between two of them come the clock and the weather
void nextInMix(uint32_t now, const World &w) {
  static const uint8_t PLAY[] = {PONG, FIREWORKS, FISH, BALLS, STARS, LIFE};
  const int N = (int)sizeof PLAY;
  slot++;
  if (slot & 1) {
    int first = slot & 2 ? WEATHER : CLOCK, other = first == CLOCK ? WEATHER : CLOCK;
    bool has[2] = {first == CLOCK ? w.hasTime : w.hasSky, first == CLOCK ? w.hasSky : w.hasTime};
    if (has[0] || has[1]) { begin(has[0] ? first : other, now, w); return; }
    slot++;
  }
  begin(PLAY[slot / 2 % N], now, w);
}

}  // namespace

const char *name(int i) {
  static const char *const NAME[COUNT] = {"Mix", "None", "Screen off", "Balls", "Pong", "Fireworks", "Fish", "Life", "Stars", "Clock", "Weather"};
  return i >= 0 && i < COUNT ? NAME[i] : "";
}

void start(int which, uint32_t now, const World &w) {
  seed = (seed ^ now) * 2654435761u | 1;
  chosen = which;
  if (chosen == MIX) { slot = below(6) * 2 - 1; nextInMix(now, w); }
  else begin(chosen, now, w);
}

void show(uint32_t now, const World &w) {
  bool facts = on == CLOCK || on == WEATHER;
  if (chosen == MIX && now - slotAt >= (facts ? FACTS_MS : PLAY_MS)) nextInMix(now, w);
  uint32_t steps = (now - stepAt) / STEP_MS;
  stepAt += steps * STEP_MS;
  for (uint32_t i = 0; i < steps && i < (uint32_t)CATCH_UP; i++) {
    switch (on) {
      case BALLS: stepBalls(play.balls); break;
      case PONG: stepPong(play.pong, w); break;
      case FIREWORKS: stepFireworks(play.fire); break;
      case FISH: stepTank(play.tank); break;
      case LIFE: stepLife(play.life); break;
      case STARS: stepStars(play.stars); break;
      case WEATHER: play.sky.t++; break;
    }
  }
  switch (on) {
    case BALLS: drawBalls(play.balls); break;
    case PONG: drawPong(play.pong, w); break;
    case FIREWORKS: drawFireworks(play.fire); break;
    case FISH: drawTank(play.tank); break;
    case LIFE: drawLife(play.life); break;
    case STARS: drawStars(play.stars); break;
    case CLOCK: drawClock(w); break;
    case WEATHER: drawSky(play.sky, w); break;
  }
}

}  // namespace saver
