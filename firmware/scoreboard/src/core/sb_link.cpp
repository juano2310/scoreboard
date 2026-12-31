#include "sb_link.h"

#include <stdarg.h>
#include <stdio.h>

#include "sb_core.h"

namespace {

// Adds text to a buffer and remembers when something did not fit.
struct Out {
  char *b; int cap, n; bool ok;
  void add(const char *f, ...) {
    if (!ok) return;
    va_list a; va_start(a, f);
    int w = vsnprintf(b + n, (size_t)(cap - n), f, a);
    va_end(a);
    if (w < 0 || w >= cap - n) ok = false; else n += w;
  }
  void text(const char *s) {
    add("\"");
    for (; *s; s++) {
      if (*s == '"' || *s == '\\') add("\\%c", *s);
      else if ((unsigned char)*s >= 32) add("%c", *s);
    }
    add("\"");
  }
  int done() { if (!ok) b[0] = 0; return ok ? n : 0; }
};

}  // namespace

int sb_link_status(char *out, int cap, const char *board, const char *version, int buttons, const char *more) {
  Out o = {out, cap, 0, true};
  o.add("{\"board\":"); o.text(board);
  o.add(",\"version\":"); o.text(version);
  o.add(",\"sport\":%d,\"menu\":%d,\"next\":%d,\"live\":%d,\"swap\":%d,\"colors\":%d,\"bright\":%d,\"buttons\":%d",
        sb_sport(), sb_get(SB_G_MENU) ? 1 : 0, sb_can_next_period(), sb_in_play(), sb_get(SB_G_SWAP), sb_colors(), sb_brightness(), buttons ? 1 : 0);
  o.add(",\"sv\":[%d,%d,%d,%d]", sb_saver(), sb_saver_wait(), sb_units(), sb_saver_on());
  o.add(",\"keys\":[");
  for (int i = 0; i < 3; i++) { if (i) o.add(","); o.text(sb_button_label(i)); }
  o.add("],\"opts\":[");
  for (int k = 0; k < sb_opt_count(); k++) {
    o.add(k ? ",{\"n\":" : "{\"n\":"); o.text(sb_opt_label(k));
    o.add(",\"i\":%d,\"on\":%d,\"v\":[", sb_opt(k), sb_opt_is_switch(k));
    for (int i = 0; i < sb_opt_choices(k); i++) o.add(i ? ",%d" : "%d", sb_opt_value(k, i));
    o.add("]}");
  }
  // Every colour once, six digits each, then two letters for each set: a is the first colour. Written
  // out in full, the sets would not fit in one Bluetooth value.
  o.add("],\"inks\":\"");
  for (int i = 0; i < sb_inks(); i++) o.add("%06lx", (unsigned long)sb_ink(i));
  o.add("\",\"sets\":\"");
  for (int s = 0; s < sb_color_sets(); s++) o.add("%c%c", 'a' + sb_color_ink(s, 0), 'a' + sb_color_ink(s, 1));
  o.add(more && *more ? "\",%s}" : "\"%s}", more ? more : "");
  return o.done();
}

int sb_link_sport(int i, char *out, int cap, int longest) {
  if (i < 0 || i >= sb_sport_count()) return 0;
  for (int note = 1; note >= 0; note--) {
    Out o = {out, cap < longest + 1 ? cap : longest + 1, 0, true};
    o.add("{\"t\":\"sp\",\"i\":%d,\"n\":", i); o.text(sb_sport_name(i));
    o.add(",\"g\":"); o.text(sb_sport_group(i));
    if (note) { o.add(",\"d\":"); o.text(sb_sport_note(i)); }
    o.add("}");
    if (o.done()) return o.n;
  }
  return 0;
}

int sb_link_saver(int i, char *out, int cap) {
  if (i < 0 || i >= sb_saver_count()) return 0;
  Out o = {out, cap, 0, true};
  o.add("{\"t\":\"sv\",\"i\":%d,\"n\":", i); o.text(sb_saver_name(i)); o.add("}");
  return o.done();
}

int sb_link_net(char *out, int cap, int state, const char *ssid, const char *place) {
  Out o = {out, cap, 0, true};
  o.add("{\"t\":\"net\",\"s\":%d,\"n\":", state); o.text(ssid);
  o.add(",\"p\":"); o.text(place); o.add("}");
  return o.done();
}

int sb_link_run(const uint8_t *c, int n, uint32_t now) {
  if (n < 1) return 0;
  int a = n > 1 ? c[1] : -1, b = n > 2 ? c[2] : -1;
  switch (c[0]) {
    case 'T': sb_tap(a, now); return 1;
    case 'H': sb_hold(a, now); return 1;
    case 'S': if (a >= 0) sb_select(a); return 1;
    case 'G': sb_new_game(); return 1;
    case 'N': sb_next_period(); return 1;
    case 'O': sb_set_opt(a, b); return 1;
    case 'W': sb_swap_sides(); return 1;
    case 'C': sb_set_colors(a); return 1;
    case 'L': sb_set_brightness(a); return 1;
    case 'V': sb_set_saver(a); return 1;
    case 'D': sb_set_saver_wait(a); return 1;
    case 'F': sb_set_units(a); return 1;
    case 'A': sb_show_saver(); return 1;
  }
  return 0;
}
