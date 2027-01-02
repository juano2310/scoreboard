#include "net.h"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>

#include <atomic>
#include <new>

#include "src/core/sb_core.h"
#include "src/core/sb_link.h"
#include "src/core/sb_weather.h"

namespace net {

namespace {

constexpr uint32_t EVERY_MS = 30 * 60000;     // Open-Meteo has new numbers every 15 minutes
constexpr uint32_t RETRY_MS = 60000;
constexpr int EAGER = 5;                      // failures in a row before it waits as long as after a success
constexpr uint32_t JOIN_MS = 20000;
constexpr size_t ANSWER_MAX = 2048;           // it is about 700 bytes
constexpr int16_t NOWHERE = 32767;

struct Settings { char ssid[33], pass[65], place[33]; int16_t lat, lon; } set = {"", "", "", NOWHERE, NOWHERE};
Preferences prefs;

int state = NET_OFF;
int failures = 0;
uint32_t nextAt = 0;

// One question. The task owns it until done is set, then the main loop does.
struct Question {
  Settings with;
  int result;
  uint32_t utc, at;                           // the time in the answer, and when it came
  SbWeather weather;
  char answer[ANSWER_MAX]; size_t n;
} *asked = nullptr;
std::atomic<bool> done{false};
bool stale = false;                           // the settings changed while it was asked

// A look around for networks. The task owns it until done is set. Never at the same time as a question.
struct Look { SbSeen list[SB_SEEN_MAX]; int n; } *look = nullptr;
bool wantLook = false, looking = false;
int told = 0;                                 // how many of them the app was told

esp_err_t onHttp(esp_http_client_event_t *e) {
  Question &q = *(Question *)e->user_data;
  if (e->event_id == HTTP_EVENT_ON_HEADER && !strcasecmp(e->header_key, "Date")) {
    q.utc = sb_http_date(e->header_value); q.at = millis();
  } else if (e->event_id == HTTP_EVENT_ON_DATA && q.n + e->data_len < ANSWER_MAX) {
    memcpy(q.answer + q.n, e->data, e->data_len);
    q.n += e->data_len; q.answer[q.n] = 0;
  }
  return ESP_OK;
}

int askWeather(Question &q) {
  char url[320];
  snprintf(url, sizeof url,
           "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code,is_day"
           "&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1",
           q.with.lat / 100.0, q.with.lon / 100.0);
  esp_http_client_config_t c = {};
  c.url = url;
  c.user_agent = "scoreboard";
  c.timeout_ms = 10000;
  c.event_handler = onHttp;
  c.user_data = &q;
  c.crt_bundle_attach = esp_crt_bundle_attach;
  esp_http_client_handle_t h = esp_http_client_init(&c);
  if (!h) return NET_NO_ANSWER;
  esp_err_t err = esp_http_client_perform(h);
  int code = esp_http_client_get_status_code(h);
  esp_http_client_cleanup(h);
  bool ok = err == ESP_OK && code == 200 && q.utc && sb_weather_read(q.answer, q.weather);
  Serial.printf("[net] weather: %s, http %d, %u bytes, %u free memory\n", esp_err_to_name(err), code, (unsigned)q.n, (unsigned)ESP.getFreeHeap());
  return ok ? NET_OK : NET_NO_ANSWER;
}

int join(const Settings &s) {
  WiFi.persistent(false);                     // the settings are kept here, not by the Wi-Fi driver
  WiFi.mode(WIFI_STA);
  WiFi.begin(s.ssid, s.pass[0] ? s.pass : nullptr);
  uint32_t since = millis();
  bool seen = true;
  while (millis() - since < JOIN_MS) {
    wl_status_t w = WiFi.status();
    if (w == WL_CONNECTED) return NET_OK;
    if (w == WL_NO_SSID_AVAIL) seen = false; else if (w != WL_IDLE_STATUS && w != WL_DISCONNECTED) seen = true;
    delay(100);
  }
  return seen ? NET_REFUSED : NET_NOT_FOUND;
}

void task(void *p) {
  Question &q = *(Question *)p;
  q.result = join(q.with);
  if (q.result == NET_OK) q.result = askWeather(q);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  done = true;
  vTaskDelete(nullptr);
}

void ask(uint32_t now) {
  asked = new (std::nothrow) Question();
  if (!asked) { nextAt = now + RETRY_MS; return; }
  asked->with = set;
  done = false; stale = false; state = NET_BUSY;
  if (xTaskCreatePinnedToCore(task, "net", 8 * 1024, asked, 1, nullptr, 0) == pdPASS) return;
  delete asked; asked = nullptr;
  state = NET_NO_ANSWER; nextAt = now + RETRY_MS;
}

void lookTask(void *p) {
  Look &l = *(Look *)p;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  int n = WiFi.scanNetworks();                // every channel for up to 0.3 s
  for (int i = 0; i < n; i++) {
    int lock = SB_SEEN_PASSWORD;
    switch (WiFi.encryptionType(i)) {
      case WIFI_AUTH_OPEN: case WIFI_AUTH_OWE: lock = SB_SEEN_OPEN; break;
      case WIFI_AUTH_ENTERPRISE: case WIFI_AUTH_WPA3_ENT_192: case WIFI_AUTH_WPA3_ENTERPRISE:
      case WIFI_AUTH_WPA2_WPA3_ENTERPRISE: case WIFI_AUTH_WPA_ENTERPRISE: lock = SB_SEEN_USER; break;
      default: break;
    }
    l.n = sb_seen_add(l.list, l.n, WiFi.SSID(i).c_str(), WiFi.RSSI(i), lock);
  }
  if (n < 0) l.n = -1;
  Serial.printf("[net] looked around: %d, %u free memory\n", n, (unsigned)ESP.getFreeHeap());
  WiFi.scanDelete();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  done = true;
  vTaskDelete(nullptr);
}

void lookAround() {
  wantLook = false; told = 0;
  delete look;
  look = new (std::nothrow) Look();
  if (!look) return;                          // the app stops waiting by itself
  done = false; looking = true;
  if (xTaskCreatePinnedToCore(lookTask, "look", 8 * 1024, look, 1, nullptr, 0) == pdPASS) return;
  looking = false; look->n = -1;
}

void take() {
  Question &q = *asked;
  uint32_t now = millis();                    // not the start of the loop: the answer may be younger
  if (!stale) {
    state = q.result;
    failures = state == NET_OK ? 0 : failures + 1;
    nextAt = now + (state == NET_OK || failures >= EAGER ? EVERY_MS : RETRY_MS);
    if (state == NET_OK) {
      const SbWeather &w = q.weather;
      sb_set_time(q.utc + (uint32_t)w.offset + (now - q.at) / 1000);
      sb_set_weather(w.temp, w.high, w.low, w.code, w.day);
    } else {
      Serial.printf("[net] no luck (%d)\n", state);
    }
  }
  delete asked; asked = nullptr;
}

void changed() {
  stale = true; failures = 0; nextAt = millis();
  state = !set.ssid[0] ? NET_OFF : set.lat == NOWHERE ? NET_NO_PLACE : NET_BUSY;
  sb_set_online(0);                           // what was known was for the old place
  sb_set_online(state != NET_OFF && state != NET_NO_PLACE);
}

void text(char *to, size_t cap, const uint8_t *from, int n) {
  size_t k = n < 0 ? 0 : min((size_t)n, cap - 1);
  memcpy(to, from, k); to[k] = 0;
}

}  // namespace

void begin() {
  prefs.begin("net", false);
  prefs.getString("ssid", set.ssid, sizeof set.ssid);
  prefs.getString("pass", set.pass, sizeof set.pass);
  prefs.getString("place", set.place, sizeof set.place);
  set.lat = prefs.getShort("lat", NOWHERE);
  set.lon = prefs.getShort("lon", NOWHERE);
  changed();
}

void poll(uint32_t now, bool hold) {
  if (asked) { if (done) take(); return; }
  if (looking) { if (done) looking = false; return; }
  if (wantLook && !hold) { lookAround(); return; }
  if (hold || !set.ssid[0] || set.lat == NOWHERE || (int32_t)(now - nextAt) < 0) return;
  ask(now);
}

void run(const uint8_t *c, int n) {
  if (n >= 3 && c[1] == 'N') {
    int len = c[2];
    if (len > 32 || 3 + len > n || n - 3 - len > 64) return;
    text(set.ssid, sizeof set.ssid, c + 3, len);
    text(set.pass, sizeof set.pass, c + 3 + len, len ? n - 3 - len : 0);
    prefs.putString("ssid", set.ssid); prefs.putString("pass", set.pass);
  } else if (n >= 6 && c[1] == 'P') {
    int16_t lat = (int16_t)(c[2] | c[3] << 8), lon = (int16_t)(c[4] | c[5] << 8);
    if (lat < -9000 || lat > 9000 || lon < -18000 || lon > 18000) return;
    set.lat = lat; set.lon = lon;
    text(set.place, sizeof set.place, c + 6, n - 6);
    prefs.putShort("lat", lat); prefs.putShort("lon", lon); prefs.putString("place", set.place);
  } else if (n >= 2 && c[1] == 'S') {
    wantLook = true;
    return;
  } else {
    return;
  }
  changed();
}

int json(char *out, int cap) { return sb_link_net(out, cap, state, set.ssid, set.place); }

int news(char *out, int cap) {
  if (!look || looking) return 0;
  if (told < look->n) { int i = told++; return sb_link_seen(out, cap, i, look->list[i]); }
  int n = sb_link_seen_end(out, cap, look->n);
  delete look; look = nullptr;
  return n;
}

}  // namespace net
