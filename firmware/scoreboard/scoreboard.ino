// Scoreboard firmware for the Waveshare ESP32-S3-RGB-Matrix driver board and a 64 x 32 HUB75 panel.
//
// All the rules, the menu and the picture live in src/core (plain C++, tested on a PC and shared
// with the website). This file only connects that core to the hardware:
//   - the LED panel            ESP32-HUB75-MatrixPanel-DMA
//   - the button board         PCA9536 on GPIO45 (clock) and GPIO46 (data), address 0x41, see wires.h
//   - wireless buttons         an ESP32-C6 with firmware/zigbee on the same four wires, address 0x42
//   - saving the game          Preferences, so a power cut does not lose the score
//   - the app                  Bluetooth: remote control and firmware updates, see ble.cpp
//   - time and weather         Wi-Fi, optional, for the screen savers, see net.cpp
//
// Arduino IDE: board "ESP32S3 Dev Module", USB CDC On Boot "Enabled", Flash Size 16MB or larger,
// PSRAM "OPI PSRAM", Partition Scheme "16M Flash (3MB APP/9.9MB FATFS)". Libraries: "ESP32 HUB75
// LED MATRIX PANEL DMA Display" by mrcodetastic and "NimBLE-Arduino" by h2zero.
//
// Without the button board you can still try it: send l, b or r over serial for a press of the
// left button, the bar or the right button, and L, B or R for a hold.

#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include "ble.h"
#include "board_id.h"
#include "net.h"
#include "src/core/sb_core.h"
#include "src/core/sb_link.h"
#include "updater.h"
#include "version.h"
#include "wireless.h"
#include "wires.h"

// found in the built image by tools/pack_firmware.py, and printed when the board starts
static const char FW_TAG[] = "SCOREBOARD-FW=" FW_VERSION ";";

// HUB75 pins of the Waveshare ESP32-S3-RGB-Matrix (the values its own examples use)
constexpr int PIN_R1 = 4, PIN_G1 = 5, PIN_B1 = 6, PIN_R2 = 7, PIN_G2 = 15, PIN_B2 = 16;
constexpr int PIN_A = 18, PIN_B = 8, PIN_C = 3, PIN_D = 42, PIN_E = 9;
constexpr int PIN_LAT = 40, PIN_OE = 2, PIN_CLK = 41;

// button board
constexpr uint8_t PCA9536_ADDR = wires::BUTTON_BOARD;
constexpr uint8_t RAW_LEFT = 0x01, RAW_BAR_L = 0x02, RAW_BAR_R = 0x04, RAW_RIGHT = 0x08;

constexpr uint8_t BRIGHTNESS[4] = {24, 64, 128, 255};
// Bench test: 0 to 3 holds that brightness and ignores the menu and the saved one. -1 for normal use.
constexpr int FORCE_BRIGHTNESS = -1;
constexpr uint32_t SAVE_AFTER_MS = 2000;  // write to flash at most this often
constexpr uint32_t PROVEN_AFTER_MS = 15000;   // a new firmware that runs this long is kept

MatrixPanel_I2S_DMA *panel = nullptr;
TwoWire buttonBus = TwoWire(1);
Preferences prefs;

bool buttonsFound = false;
uint8_t stable = 0, last = 0, same = 0;
uint32_t savedChanges = 0, changedAt = 0, serialUp[3] = {0, 0, 0};
int shownBrightness = -1;
uint32_t savedSaver = 0;

// 1 bit per button: bit 0 left, bit 1 bar, bit 2 right. Either switch under the bar is the bar.
bool readButtons(uint8_t &out) {
  buttonBus.beginTransmission(PCA9536_ADDR);
  buttonBus.write(0x00);
  if (buttonBus.endTransmission(false) != 0) return false;
  if (buttonBus.requestFrom(PCA9536_ADDR, (uint8_t)1) != 1) return false;
  uint8_t raw = ~buttonBus.read() & 0x0F;
  out = 0;
  if (raw & RAW_LEFT) out |= 1;
  if (raw & (RAW_BAR_L | RAW_BAR_R)) out |= 2;
  if (raw & RAW_RIGHT) out |= 4;
  return true;
}

void pollButtons(uint32_t now) {
  uint8_t b;
  if (!readButtons(b)) {
    if (buttonsFound) { buttonsFound = false; Serial.println("button board stopped answering"); }
    return;
  }
  if (!buttonsFound) { buttonsFound = true; Serial.printf("button board found, data on GPIO%d\n", wires::dataPin()); }
  if (b == last) { if (same < 3) same++; } else { last = b; same = 0; }
  if (same < 3 || b == stable) return;                 // unchanged for 3 reads, 10 ms apart
  for (int i = 0; i < 3; i++)
    if ((b ^ stable) & (1 << i)) sb_button(i, (b >> i) & 1, now);
  stable = b;
}

// A wireless button does what the button it stands for does, and can also start a new game: see sb_presses.
void pollWireless(uint32_t now) {
  wireless::poll(now);
  sb_set_wireless(wireless::found() ? 1 + wireless::freeRole() : 0);
  if (int chosen = sb_wants_button()) wireless::letIn(chosen > 0 ? 60 : 0, chosen - 1);
  uint8_t role, press;
  while (wireless::next(role, press)) {
    if (role > SB_RIGHT) continue;
    if (press == ZBL_LONG) sb_long_press(role, now);
    else sb_presses(role, press == ZBL_DOUBLE ? 2 : 1, now);
  }
}

// From the app: 'Z' 'J' seconds, 'Z' 'M' button role, 'Z' 'X' button
void runWireless(const uint8_t *c, int n) {
  if (n >= 3 && c[1] == 'J') wireless::letIn(c[2]);
  else if (n >= 4 && c[1] == 'M') wireless::setRole(c[2], c[3]);
  else if (n >= 3 && c[1] == 'X') wireless::forget(c[2]);
}

void pollSerial(uint32_t now) {
  for (int i = 0; i < 3; i++)
    if (serialUp[i] && now >= serialUp[i]) { sb_button(i, 0, now); serialUp[i] = 0; }
  while (Serial.available()) {
    char c = (char)Serial.read();
    int id = (c == 'l' || c == 'L') ? SB_LEFT : (c == 'b' || c == 'B') ? SB_BAR : (c == 'r' || c == 'R') ? SB_RIGHT : -1;
    if (id < 0) continue;
    sb_button(id, 1, now);
    serialUp[id] = now + (c < 'a' ? 900 : 60);         // capitals hold
  }
}

void show() {
  const uint8_t *f = sb_frame();
  for (int y = 0; y < SB_H; y++)
    for (int x = 0; x < SB_W; x++, f += 3) panel->drawPixelRGB888(x, y, f[0], f[1], f[2]);
  int b = FORCE_BRIGHTNESS >= 0 ? FORCE_BRIGHTNESS : sb_brightness();
  if (b != shownBrightness) { panel->setBrightness8(BRIGHTNESS[b & 3]); shownBrightness = b; }
}

void save() {
  uint8_t buf[160];
  int n = sb_save(buf, sizeof buf);
  if (n > 0) prefs.putBytes("game", buf, n);
  if (sb_saver_settings() != savedSaver) prefs.putUInt("saver", savedSaver = sb_saver_settings());
  savedChanges = sb_changes(); changedAt = 0;
}

void saveIfChanged(uint32_t now) {
  if (sb_changes() == savedChanges) return;
  if (changedAt == 0) { changedAt = now ? now : 1; return; }
  if (now - changedAt >= SAVE_AFTER_MS) save();
}

// What covers the game: the code while a phone pairs, how far an update is, and a wireless button joining.
void showNotes(uint32_t now) {
  int done = updater::percent(), code = ble::pairingCode();
  if (done >= 0) sb_note(SB_NOTE_UPDATE, done);
  else if (code >= 0) sb_note(SB_NOTE_CODE, code);
  else if (wireless::added(now) >= 0) sb_note(SB_NOTE_ADDED, wireless::added(now));
  else if (wireless::joinSeconds() > 0) sb_note(SB_NOTE_JOIN, wireless::joinSeconds() | (wireless::joinRole() + 1) << 8);
  else sb_note(SB_NOTE_NONE, 0);
}

// The app shows this same picture, and names its buttons after the state of the game.
void tellApp() {
  static uint8_t packed[SB_PACK_MAX];
  static char json[512], zb[160], network[192], seen[128];
  if (!ble::connected()) return;
  ble::setPicture(packed, sb_pack(packed, sizeof packed));
  wireless::json(zb, sizeof zb);
  if (sb_link_status(json, sizeof json, BOARD_ID, FW_VERSION, buttonsFound, zb)) ble::setStatus(json);
  if (net::json(network, sizeof network)) ble::setNet(network);
  while (net::news(seen, sizeof seen)) ble::tell(seen);
}

// The sounds are decided by the core; the driver board's codec is not wired up here yet.
void playSounds() { while (sb_sound()) {} }

void setup() {
  Serial.begin(115200);
  Serial.println(FW_TAG);

  HUB75_I2S_CFG::i2s_pins pins = {PIN_R1, PIN_G1, PIN_B1, PIN_R2, PIN_G2, PIN_B2,
                                  PIN_A, PIN_B, PIN_C, PIN_D, PIN_E, PIN_LAT, PIN_OE, PIN_CLK};
  HUB75_I2S_CFG cfg(SB_W, SB_H, 1, pins);
  cfg.clkphase = false;
  panel = new MatrixPanel_I2S_DMA(cfg);
  panel->begin();
  panel->clearScreen();

  wires::begin(buttonBus);
  wireless::begin(buttonBus);

  sb_init();
  prefs.begin("scoreboard", false);
  uint8_t buf[160];
  size_t n = prefs.getBytes("game", buf, sizeof buf);
  if (n) sb_load(buf, (int)n);
  savedSaver = prefs.getUInt("saver", 0);
  sb_load_saver_settings(savedSaver);
  savedChanges = sb_changes();
  net::begin();
  ble::begin();
}

void loop() {
  static uint32_t nextPoll = 0, nextFrame = 0, nextTell = 0;
  static bool proven = false;
  uint32_t now = millis();
  if (ble::restartWanted()) { save(); ESP.restart(); }
  bool updating = updater::percent() >= 0;
  if (now >= nextPoll && !updating) {                  // nobody can see the score during an update
    nextPoll = now + 10;
    pollButtons(now); pollWireless(now); pollSerial(now);
    if (wires::poll(now, buttonsFound || wireless::found())) wireless::begin(buttonBus);
    ble::Command c;
    while (ble::next(c)) {
      if (c.bytes[0] == 'Z') runWireless(c.bytes, c.n);
      else if (c.bytes[0] == 'Y') net::run(c.bytes, c.n);
      else sb_link_run(c.bytes, c.n, now);
    }
  }
  net::poll(now, updating || ble::pairingCode() >= 0);
  if (now >= nextFrame) {
    nextFrame = now + 20;                              // 50 pictures a second
    showNotes(now);
    sb_tick(now);
    show();
    playSounds();
    saveIfChanged(now);
  }
  if (now >= nextTell && !updating) { nextTell = now + 100; tellApp(); }
  if (!proven && now > PROVEN_AFTER_MS) { proven = true; updater::confirmRunning(); }
  delay(1);
}
