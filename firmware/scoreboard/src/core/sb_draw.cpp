#include "sb_draw.h"
#include "sb_fonts.h"

namespace draw {

uint8_t fb[SB_W * SB_H * 3];

void px(int x, int y, const uint8_t *c) {
  if (x < 0 || y < 0 || x >= SB_W || y >= SB_H) return;
  uint8_t *p = fb + (y * SB_W + x) * 3; p[0] = c[0]; p[1] = c[1]; p[2] = c[2];
}
void rect(int x, int y, int w, int h, const uint8_t *c) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) px(x + i, y + j, c);
}
int len(const char *s) { int n = 0; while (s && s[n]) n++; return n; }

void glyph(int x, int y, char ch, const uint8_t *c, bool small) {
  if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
  if (ch < 32 || ch > 95) ch = '?';
  if (small) { const uint8_t *r = SB_FONT_4X6[ch - 32]; for (int j = 0; j < 6; j++) for (int i = 0; i < 4; i++) if (r[j] & (0x80 >> i)) px(x + i, y + j, c); }
  else { const uint8_t *r = SB_FONT_5X7[ch - 32]; for (int j = 0; j < 7; j++) for (int i = 0; i < 5; i++) if (r[j] & (0x80 >> i)) px(x + i, y + j, c); }
}
void text(int x, int y, const char *s, const uint8_t *c, bool small) {
  int adv = small ? 4 : 5;
  for (int i = 0; s && s[i]; i++) glyph(x + i * adv, y, s[i], c, small);
}
// the glyphs carry one blank column on their right
void textC(int cx, int y, const char *s, const uint8_t *c, bool small) {
  int adv = small ? 4 : 5;
  text(cx - (len(s) * adv - 1) / 2, y, s, c, small);
}
void num(char *out, int v, int minDigits) {
  char tmp[8]; int n = 0;
  if (v < 0) v = 0;
  do { tmp[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 7);
  while (n < minDigits) tmp[n++] = '0';
  for (int i = 0; i < n; i++) out[i] = tmp[n - 1 - i];
  out[n] = 0;
}

void seg(int x, int y, int w, int h, int t, uint8_t m, const uint8_t *c) {
  int mid = (h - t) / 2;
  if (m & 0x01) rect(x + 1, y, w - 2, t, c);
  if (m & 0x40) rect(x + 1, y + mid, w - 2, t, c);
  if (m & 0x08) rect(x + 1, y + h - t, w - 2, t, c);
  if (m & 0x20) rect(x, y + 1, t, mid + t - 2, c);
  if (m & 0x02) rect(x + w - t, y + 1, t, mid + t - 2, c);
  if (m & 0x10) rect(x, y + mid + 1, t, h - mid - 2, c);
  if (m & 0x04) rect(x + w - t, y + mid + 1, t, h - mid - 2, c);
}

}  // namespace draw
