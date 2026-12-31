// Reads what the weather service (Open-Meteo) answers. No hardware in it, so the PC tests cover it.
// net.cpp asks for it.
#pragma once
#include <stdint.h>

struct SbWeather {
  int temp, high, low;       // tenths of a degree Celsius
  int code, day;             // the WMO's number for the weather; 1 in daylight
  int32_t offset;            // local time less UTC, in seconds
};

// The answer to a question with current=temperature_2m,weather_code,is_day and
// daily=temperature_2m_max,temperature_2m_min. False if something is missing.
bool sb_weather_read(const char *json, SbWeather &w);

// "Thu, 31 Dec 2026 19:15:28 GMT", as every web server sends it, in seconds since 1970. 0 if it is no date.
uint32_t sb_http_date(const char *s);
