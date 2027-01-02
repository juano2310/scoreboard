// Protocol (the app's side is app/lib/services/board_ble.dart). The way the firmware is sent is the
// one Tap Deck uses.
//
//   info     read, open to all          {"name","board","version","proto":1}
//   status   read, paired only          the state of the game and the settings, see sb_link_status
//   command  write, paired only         first byte says what:
//              T H S G N O W C L V D F A  play and settings, see sb_link_run
//              Z                          wireless buttons, see runWireless in scoreboard.ino
//              Y                          Wi-Fi and the place, see net.h
//              'P'                        list the sports and the screen savers, and tell about the network
//              'R'                        send the picture again
//              'U' size(4, low first) sha256(32)   start an update
//              'E'                        all sent: check it and restart
//              'X'                        give up the update
//   data     write without reply, paired only   offset(4, low first) then a piece of the firmware
//   event    notify    {"t":"st"} the status changed: read it   {"t":"sp",...} {"t":"sports","n"}
//                      {"t":"sv",...} a screen saver  {"t":"net",...} the network, also when it changes
//                      {"t":"wf",...} a network it sees  {"t":"wfs","n"} that were all, -1: it could not look
//                      {"t":"ok","of"[,"max"]} {"t":"err","of","msg"} {"t":"ack","n"}
//   picture  notify    number, part, parts, then a piece of what sb_pack made
//
// "max" in the reply to 'U' is the longest value one data write may have on this connection.
// The app may have WINDOW bytes on the way that were not acknowledged yet. They wait in a buffer,
// so writing to flash never holds up the Bluetooth stack.
#include "ble.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/stream_buffer.h>

#include <atomic>

#include "board_id.h"
#include "src/core/sb_core.h"
#include "src/core/sb_link.h"
#include "updater.h"
#include "version.h"

namespace ble {

namespace {

const char *const SERVICE = "5c0e0001-b0a2-4d35-9c64-526973736f21";
const char *const INFO = "5c0e0002-b0a2-4d35-9c64-526973736f21";
const char *const STATUS = "5c0e0003-b0a2-4d35-9c64-526973736f21";
const char *const COMMAND = "5c0e0004-b0a2-4d35-9c64-526973736f21";
const char *const DATA = "5c0e0005-b0a2-4d35-9c64-526973736f21";
const char *const EVENT = "5c0e0006-b0a2-4d35-9c64-526973736f21";
const char *const PICTURE = "5c0e0007-b0a2-4d35-9c64-526973736f21";

constexpr size_t WINDOW = 8192;
constexpr size_t ACK_EVERY = 2048;
constexpr uint32_t CODE_MS = 60000;           // the code goes away by itself
constexpr uint32_t STRANGER_MS = 90000;       // a phone that does not pair may not keep the line busy
constexpr uint16_t NOBODY = 0xFFFF;

struct Message { uint8_t n; uint8_t b[sizeof(Command::bytes)]; };
struct News { char json[128]; };              // the longest: a network with a name of 32, all of them quotes

NimBLECharacteristic *event = nullptr, *picture = nullptr;
QueueHandle_t forGame, forLink, forApp;
SemaphoreHandle_t lock;                       // guards the three below
char status[512] = "{}", network[192] = "{}";
uint8_t packed[SB_PACK_MAX]; int packedLen = 0;
std::atomic<bool> newStatus{false}, newPicture{false}, newNet{false};

StreamBufferHandle_t incoming = nullptr;      // only while an update runs
std::atomic<uint32_t> expected{0};            // next offset the data must have
std::atomic<bool> lost{false};                // a piece went missing
std::atomic<bool> gone{false};                // the phone disconnected
std::atomic<bool> updating{false};
std::atomic<bool> restart{false};
std::atomic<uint16_t> longest{20};            // bytes in one write or notification on this connection
std::atomic<int> code{-1};
std::atomic<uint32_t> codeSince{0}, phoneSince{0};
std::atomic<uint16_t> phone{NOBODY};          // handle of the connection
std::atomic<bool> paired{false};

struct Locked { Locked() { xSemaphoreTake(lock, portMAX_DELAY); } ~Locked() { xSemaphoreGive(lock); } };

// How often the two sides meet, in units of 1.25 ms, and how long the link survives silence, in
// units of 10 ms. Quick while an update is sent and good for a remote control the rest of the time.
void pace(bool quick) {
  uint16_t h = phone;
  if (h == NOBODY) return;
  if (quick) NimBLEDevice::getServer()->updateConnParams(h, 12, 24, 0, 600);    // 15 to 30 ms
  else NimBLEDevice::getServer()->updateConnParams(h, 24, 40, 0, 600);          // 30 to 50 ms
}

bool notify(NimBLECharacteristic *c, const uint8_t *d, size_t n) {
  for (int i = 0; i < 40; i++) {
    if (phone == NOBODY) return false;
    if (c->notify(d, n)) return true;
    delay(5);                                 // out of buffers: wait for some
  }
  return false;
}
void send(const char *json) { notify(event, (const uint8_t *)json, strlen(json)); }
void sendOk(const char *of) { char b[40]; snprintf(b, sizeof b, "{\"t\":\"ok\",\"of\":\"%s\"}", of); send(b); }
void sendError(const char *of, const char *text) {
  char b[160]; snprintf(b, sizeof b, "{\"t\":\"err\",\"of\":\"%s\",\"msg\":\"%s\"}", of, text); send(b);
}

struct ServerEvents : NimBLEServerCallbacks {
  void onConnect(NimBLEServer *, NimBLEConnInfo &c) override {
    gone = false; paired = false; longest = 20;
    phone = c.getConnHandle(); phoneSince = millis();
    pace(false);
    Serial.println("[ble] connected");
  }
  void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int reason) override {
    gone = true; paired = false; phone = NOBODY; code = -1;
    Serial.printf("[ble] disconnected (%d)\n", reason);
  }
  void onMTUChange(uint16_t mtu, NimBLEConnInfo &) override { longest = min<int>(512, max<int>(23, mtu) - 3); }
  uint32_t onPassKeyDisplay() override {
    uint32_t n = esp_random() % 1000000;
    codeSince = millis(); code = (int)n;
    return n;
  }
  void onAuthenticationComplete(NimBLEConnInfo &c) override {
    code = -1; paired = c.isAuthenticated();
    Serial.printf("[ble] pairing %s\n", paired ? "ok" : "failed");
    if (!paired) NimBLEDevice::getServer()->disconnect(c.getConnHandle());
  }
} serverEvents;

struct StatusEvents : NimBLECharacteristicCallbacks {
  void onRead(NimBLECharacteristic *c, NimBLEConnInfo &) override {
    Locked l;
    c->setValue((const uint8_t *)status, strlen(status));
  }
} statusEvents;

struct CommandEvents : NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override {
    NimBLEAttValue v = c->getValue();
    if (!v.length() || v.length() > sizeof(Message::b)) return;
    Message m; m.n = (uint8_t)v.length(); memcpy(m.b, v.data(), v.length());
    xQueueSend(strchr("PRUEX", m.b[0]) ? forLink : forGame, &m, 0);
  }
} commandEvents;

struct DataEvents : NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override {
    if (!updating || lost) return;
    NimBLEAttValue v = c->getValue();
    const uint8_t *d = v.data();
    size_t n = v.length();
    if (n <= 4) return;
    uint32_t at = d[0] | d[1] << 8 | d[2] << 16 | (uint32_t)d[3] << 24;
    n -= 4;
    if (at != expected || xStreamBufferSend(incoming, d + 4, n, 0) != n) { lost = true; return; }
    expected += n;
  }
} dataEvents;

void endUpdate() {
  updating = false;
  pace(false);
  vTaskDelay(pdMS_TO_TICKS(50));              // let a write that is under way finish with the buffer
  if (incoming) { vStreamBufferDelete(incoming); incoming = nullptr; }
}

void startUpdate(const Message &m) {
  if (m.n != 37) return sendError("U", "Bad request.");
  uint32_t size = m.b[1] | m.b[2] << 8 | m.b[3] << 16 | (uint32_t)m.b[4] << 24;
  const char *error = "";
  if (!updater::begin(size, m.b + 5, &error)) return sendError("U", error);
  incoming = xStreamBufferCreate(WINDOW + 1024, 1);
  if (!incoming) { updater::abort(); return sendError("U", "Not enough memory. Restart the scoreboard and try again."); }
  expected = 0; lost = false; updating = true;
  pace(true);
  char b[48]; snprintf(b, sizeof b, "{\"t\":\"ok\",\"of\":\"U\",\"max\":%u}", (unsigned)longest);
  send(b);
}

void sendNet() {
  char b[sizeof network];
  { Locked l; memcpy(b, network, sizeof b); }
  send(b);
}

void listSports() {
  char b[256];
  for (int i = 0; i < sb_sport_count(); i++)
    if (sb_link_sport(i, b, sizeof b, longest)) send(b);
  for (int i = 0; i < sb_saver_count(); i++)
    if (sb_link_saver(i, b, sizeof b)) send(b);
  sendNet();
  snprintf(b, sizeof b, "{\"t\":\"sports\",\"n\":%d}", sb_sport_count());
  send(b);
}

void sendPicture() {
  static uint8_t copy[SB_PACK_MAX], part[512];
  static uint8_t number = 0;
  int n;
  { Locked l; n = packedLen; memcpy(copy, packed, (size_t)n); }
  if (!n) return;
  int room = longest - 3, parts = (n + room - 1) / room;
  if (parts > 255) return;
  number++;
  for (int i = 0; i < parts; i++) {
    int k = min(room, n - i * room);
    part[0] = number; part[1] = (uint8_t)i; part[2] = (uint8_t)parts;
    memcpy(part + 3, copy + i * room, (size_t)k);
    if (!notify(picture, part, (size_t)k + 3)) return;
  }
}

void run(const Message &m) {
  switch (m.b[0]) {
    case 'P': listSports(); break;
    case 'R': newPicture = true; break;
    case 'U': startUpdate(m); break;
    case 'X': if (updating) { endUpdate(); updater::abort(); } break;
  }
}

void task(void *) {
  static uint8_t piece[1024];
  uint32_t acked = 0, lastData = 0;
  bool finishing = false;
  for (;;) {
    Message m;
    if (xQueueReceive(forLink, &m, updating ? 0 : pdMS_TO_TICKS(20)) == pdTRUE) {
      if (m.b[0] == 'E' && updating) finishing = true;
      else { run(m); if (updating) { acked = 0; finishing = false; lastData = millis(); } }
    }
    if (code >= 0 && millis() - codeSince > CODE_MS) code = -1;
    if (!updating) {
      uint16_t h = phone;
      if (!connected()) xQueueReset(forApp);  // it was for a phone that is gone
      if (h == NOBODY) continue;
      if (!paired) { if (millis() - phoneSince > STRANGER_MS) { phoneSince = millis(); NimBLEDevice::getServer()->disconnect(h); } continue; }
      if (newStatus.exchange(false)) send("{\"t\":\"st\"}");
      if (newNet.exchange(false)) sendNet();
      for (News w; xQueueReceive(forApp, &w, 0) == pdTRUE;) send(w.json);
      if (newPicture.exchange(false)) sendPicture();
      continue;
    }

    const char *error = "";
    size_t n = xStreamBufferReceive(incoming, piece, sizeof piece, pdMS_TO_TICKS(20));
    if (n) {
      lastData = millis();
      if (!updater::write(piece, n, &error)) { endUpdate(); sendError("U", error); continue; }
      if (updater::received() - acked >= ACK_EVERY) {
        acked = updater::received();
        char b[40]; snprintf(b, sizeof b, "{\"t\":\"ack\",\"n\":%u}", (unsigned)acked);
        send(b);
      }
      continue;
    }
    if (finishing) {
      endUpdate();
      if (!updater::finish(&error)) { sendError("E", error); continue; }
      sendOk("E");
      delay(800);                             // the answer is on its way before the restart
      restart = true;
      vTaskSuspend(nullptr);
    }
    if (gone || lost || millis() - lastData > 20000) {
      endUpdate();
      updater::abort();
      if (!gone) sendError("U", "Part of the update was lost on the way. Try again, closer to the scoreboard.");
    }
  }
}

}  // namespace

void begin() {
  lock = xSemaphoreCreateMutex();
  forGame = xQueueCreate(16, sizeof(Message));
  forLink = xQueueCreate(4, sizeof(Message));
  forApp = xQueueCreate(SB_SEEN_MAX + 2, sizeof(News));
  NimBLEDevice::init(DEVICE_NAME);
  NimBLEDevice::setMTU(515);                                        // values of 512 bytes, the most there is
  NimBLEDevice::setSecurityAuth(true, true, true);                  // remember the phone, ask for the code, secure connections
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);

  NimBLEServer *server = NimBLEDevice::createServer();
  server->setCallbacks(&serverEvents, false);
  server->advertiseOnDisconnect(true);
  NimBLEService *s = server->createService(SERVICE);
  const uint32_t trusted = NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN;
  s->createCharacteristic(INFO, NIMBLE_PROPERTY::READ)
      ->setValue("{\"name\":\"" DEVICE_NAME "\",\"board\":\"" BOARD_ID "\",\"version\":\"" FW_VERSION "\",\"proto\":1}");
  s->createCharacteristic(STATUS, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::READ_AUTHEN, 512)
      ->setCallbacks(&statusEvents);
  s->createCharacteristic(COMMAND, NIMBLE_PROPERTY::WRITE | trusted, sizeof(Message::b))->setCallbacks(&commandEvents);
  s->createCharacteristic(DATA, NIMBLE_PROPERTY::WRITE_NR | trusted, 512)->setCallbacks(&dataEvents);
  event = s->createCharacteristic(EVENT, NIMBLE_PROPERTY::NOTIFY, 256);
  picture = s->createCharacteristic(PICTURE, NIMBLE_PROPERTY::NOTIFY, 512);

  NimBLEAdvertising *a = NimBLEDevice::getAdvertising();
  a->addServiceUUID(SERVICE);
  a->enableScanResponse(true);
  a->setName(DEVICE_NAME);
  xTaskCreatePinnedToCore(task, "ble", 6 * 1024, nullptr, 1, nullptr, 0);
  a->start();
  Serial.printf("[ble] on, %u free memory\n", (unsigned)ESP.getFreeHeap());
}

bool connected() { return phone != NOBODY && paired; }

bool next(Command &c) {
  Message m;
  if (xQueueReceive(forGame, &m, 0) != pdTRUE) return false;
  c.n = min<int>(m.n, sizeof c.bytes);
  memcpy(c.bytes, m.b, (size_t)c.n);
  return true;
}

void setStatus(const char *json) {
  Locked l;
  if (strcmp(status, json) == 0) return;
  strlcpy(status, json, sizeof status);
  newStatus = true;
}

void setNet(const char *json) {
  Locked l;
  if (strcmp(network, json) == 0) return;
  strlcpy(network, json, sizeof network);
  newNet = true;
}

void tell(const char *json) {
  News w;
  if (strlcpy(w.json, json, sizeof w.json) < sizeof w.json) xQueueSend(forApp, &w, 0);
}

void setPicture(const uint8_t *p, int n) {
  Locked l;
  if (n > (int)sizeof packed || (n == packedLen && memcmp(packed, p, (size_t)n) == 0)) return;
  memcpy(packed, p, (size_t)n); packedLen = n;
  newPicture = true;
}

int pairingCode() { return code; }
bool restartWanted() { return restart; }

}  // namespace ble
