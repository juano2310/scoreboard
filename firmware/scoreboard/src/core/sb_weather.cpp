#include "sb_weather.h"

#include <stdlib.h>
#include <string.h>

namespace {

// The number after "key": in the object or list that follows "part":. The units come in objects with the
// same keys, so the part matters.
bool number(const char *json, const char *part, const char *key, float &v) {
  const char *p = json;
  for (int k = part ? 0 : 1; k < 2; k++) {
    const char *name = k ? key : part;
    size_t n = strlen(name);
    for (;; p++) {
      p = strchr(p, '"');
      if (!p) return false;
      if (!strncmp(p + 1, name, n) && p[n + 1] == '"' && p[n + 2] == ':') { p += n + 3; break; }
    }
  }
  if (*p == '[') p++;                                  // a list with one day in it
  char *end;
  v = strtof(p, &end);
  return end != p && v > -1e6f && v < 1e6f;
}
int tenths(float v) { return (int)(v * 10 + (v < 0 ? -0.5f : 0.5f)); }

}  // namespace

bool sb_weather_read(const char *json, SbWeather &w) {
  float temp, high, low, code, day, offset;
  if (!number(json, "current", "temperature_2m", temp) || !number(json, "current", "weather_code", code) ||
      !number(json, "current", "is_day", day) || !number(json, "daily", "temperature_2m_max", high) ||
      !number(json, "daily", "temperature_2m_min", low) || !number(json, 0, "utc_offset_seconds", offset)) return false;
  w = {tenths(temp), tenths(high), tenths(low), (int)code, day != 0, (int32_t)offset};
  return true;
}

uint32_t sb_http_date(const char *s) {
  static const char MONTHS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char *p = strchr(s, ',');
  if (!p) return 0;
  char *e;
  long day = strtol(p + 1, &e, 10);
  if (*e != ' ' || strlen(e) < 18) return 0;           // " Dec 2026 19:15:28"
  char name[4] = {e[1], e[2], e[3], 0};
  const char *m = strstr(MONTHS, name);
  if (!m || (m - MONTHS) % 3) return 0;
  int month = (int)(m - MONTHS) / 3 + 1;
  long year = strtol(e + 4, &e, 10), h = strtol(e, &e, 10);
  if (*e != ':') return 0;
  long min = strtol(e + 1, &e, 10);
  if (*e != ':') return 0;
  long sec = strtol(e + 1, &e, 10);
  if (year < 2026 || year > 2099 || day < 1 || day > 31 || h > 23 || min > 59 || sec > 60) return 0;
  // days since 1970, with the year starting in March
  long y = year - (month <= 2), era = y / 400, yoe = y - era * 400;
  long doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (uint32_t)(era * 146097 + doe - 719468) * 86400u + (uint32_t)(h * 3600 + min * 60 + sec);
}
