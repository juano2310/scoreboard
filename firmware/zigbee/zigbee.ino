// Zigbee board for the Scoreboard: an ESP32-C6 SuperMini that lets Zigbee buttons in and passes their
// presses on to the scoreboard's driver board.
//
// Wires, to header J2 of the button board or to the driver board's 4-pin GPIO connector. They are four
// pins in a row on the C6:
//   GPIO19   IO45 (clock)          GPIO20   IO46 (data)          3V3   3V3          GND   GND
// Clock and data may also be the other way round: the driver board finds out.
// The button board stays on the same four wires: this one answers at 0x42, that one at 0x41.
//
// Arduino IDE: board "ESP32C6 Dev Module", USB CDC On Boot "Enabled", Flash Size 4MB,
// Zigbee Mode "Zigbee ZCZR (coordinator/router)", Partition Scheme "Zigbee ZCZR 4MB with spiffs".
// The esp32 boards package has to be 3.3.13 or newer.
//
// To let a button in: the scoreboard's menu, the app, or a short press of BOOT here. Holding BOOT for
// ten seconds forgets the network and every button. Without a Zigbee button the wires can still be
// tried, over USB: l, b or r plays a press of the left button, the bar or the right one, L, B or R a
// long one. j lets a button in, ? lists them and says why the board last started.

#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>

#include "driver/gpio.h"
#include "esp_zigbee_core.h"
#include "src/core/zb_buttons.h"
#include "version.h"

#ifndef ZIGBEE_MODE_ZCZR
#error "Set Tools > Zigbee Mode to Zigbee ZCZR (coordinator/router)"
#endif
// Before 3.3.13 the ESP32-C6 never answers on the wires: its I2C clock stays off when another board asks
// (arduino-esp32 pull request 12952).
#if ESP_ARDUINO_VERSION < ESP_ARDUINO_VERSION_VAL(3, 3, 13)
#error "Update the esp32 boards package to 3.3.13 or newer"
#endif

// found in the built image by tools/pack_firmware.py, and printed when the board starts
static const char FW_TAG[] = "SCOREBOARD-ZIGBEE-FW=" FW_VERSION ";";

constexpr int PIN_SDA = 20, PIN_SCL = 19, PIN_BOOT = 9;
constexpr int PIN_LIGHT = 8;                   // the RGB light on the board
constexpr uint8_t ENDPOINT = 1;                // ours, and the one Sonoff buttons use
constexpr uint8_t JOIN_S = 60;
constexpr uint32_t ON_OFF = 0x0006, BATTERY = 0x0001;

Preferences prefs;
ZbButtons buttons;
SemaphoreHandle_t lock;                        // guards buttons: three tasks use it
struct Locked { Locked() { xSemaphoreTake(lock, portMAX_DELAY); } ~Locked() { xSemaphoreGive(lock); } };

volatile bool networkUp = false;
volatile uint32_t joinEnds = 0;                // 0 = closed
volatile uint32_t lastPress = 0;

uint8_t joinSeconds() {
  uint32_t e = joinEnds, now = millis();
  return e && (int32_t)(e - now) > 0 ? (uint8_t)((e - now + 999) / 1000) : 0;
}

// ------------------------------------------------------------------ the wires to the scoreboard
void onWrite(int n) {
  uint8_t d[ZBL_WRITE + 1]; int k = 0;
  while (Wire.available()) { uint8_t b = (uint8_t)Wire.read(); if (k <= ZBL_WRITE) d[k++] = b; }
  Locked l;
  buttons.run(d, k);
}
void onRead() {
  uint8_t d[ZBL_READ];
  { Locked l; buttons.answer(d, joinSeconds(), millis()); }
  Wire.write(d, sizeof d);
}
// It does not start while a wire is low, and the scoreboard may be talking to the button board just then.
bool wired = false;
void startWires(uint32_t now) {
  static uint32_t next = 0;
  if (wired || (int32_t)(now - next) < 0) return;
  next = now + 200;
  wired = Wire.begin((uint8_t)ZBL_ADDR, PIN_SDA, PIN_SCL, 50000);
  // The two resistors pull the wires up, not this chip.
  gpio_pullup_dis((gpio_num_t)PIN_SDA);
  gpio_pullup_dis((gpio_num_t)PIN_SCL);
}

// ------------------------------------------------------------------ asking a button to send its presses here
// A button only talks to those it is tied to. It listens for a moment after it joined, and a request can
// get lost, so each is tried a few times.
struct Tie { uint8_t ieee[8]; uint16_t address; uint8_t tries, cluster; };
Tie ties[8]; uint8_t nextTie = 0;

void sendTie(uint8_t i);
void tieDone(esp_zb_zdp_status_t status, void *context) {
  uint8_t i = (uint8_t)(uintptr_t)context;
  Tie &t = ties[i];
  Serial.printf("[zigbee] 0x%04x tied for cluster %u: %s\n", t.address, t.cluster, status == ESP_ZB_ZDP_STATUS_SUCCESS ? "yes" : "no");
  if (status != ESP_ZB_ZDP_STATUS_SUCCESS && ++t.tries < 4) esp_zb_scheduler_alarm(sendTie, i, 1000);
}
void sendTie(uint8_t i) {
  const Tie &t = ties[i];
  esp_zb_zdo_bind_req_param_t q = {};
  memcpy(q.src_address, t.ieee, 8);
  q.src_endp = ENDPOINT; q.cluster_id = t.cluster;
  q.dst_addr_mode = ESP_ZB_ZDO_BIND_DST_ADDR_MODE_64_BIT_EXTENDED;
  esp_zb_get_long_address(q.dst_address_u.addr_long);
  q.dst_endp = ENDPOINT; q.req_dst_addr = t.address;
  esp_zb_zdo_device_bind_req(&q, tieDone, (void *)(uintptr_t)i);
}
void tie(const uint8_t *ieee, uint16_t address) {
  uint32_t wait = 500;
  for (uint8_t cluster : {(uint8_t)ON_OFF, (uint8_t)BATTERY}) {
    Tie &t = ties[nextTie];
    memcpy(t.ieee, ieee, 8); t.address = address; t.tries = 0; t.cluster = cluster;
    esp_zb_scheduler_alarm(sendTie, nextTie, wait);
    nextTie = (nextTie + 1) % 8; wait += 700;
  }
}

// ------------------------------------------------------------------ what comes in by radio
// Every message passes here first. It is only looked at: the Zigbee stack handles and answers it as usual.
bool onRadio(esp_zb_apsde_data_ind_t m) {
  if (m.status != 0 || m.profile_id != ESP_ZB_AF_HA_PROFILE_ID) return false;
  ZbMessage z = zb_decode(m.cluster_id, m.asdu, (int)m.asdu_length);
  if (z.press == ZBL_NONE && z.battery < 0) return false;
  Locked l;
  int i = buttons.find(m.src_short_addr);
  esp_zb_ieee_addr_t ieee;
  if (i < 0 && z.press != ZBL_NONE && esp_zb_ieee_address_by_short(m.src_short_addr, ieee) == ESP_OK)
    i = buttons.joined(ieee, m.src_short_addr, !buttons.forgotten(ieee));   // it is in the network, so it was let in once
  if (i < 0) return false;
  if (z.battery >= 0) buttons.battery(i, z.battery);
  if (buttons.pressed(i, z.press, z.number, millis())) {
    lastPress = millis();
    Serial.printf("[zigbee] button %d: %s\n", i + 1, z.press == ZBL_SINGLE ? "press" : z.press == ZBL_DOUBLE ? "double" : "long");
  }
  return false;
}

void commission(uint8_t mode) { esp_zb_bdb_start_top_level_commissioning(mode); }

extern "C" void esp_zb_app_signal_handler(esp_zb_app_signal_t *s) {
  uint32_t *p = s->p_app_signal;
  bool ok = s->esp_err_status == ESP_OK;
  switch ((esp_zb_app_signal_type_t)*p) {
    case ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP: commission(ESP_ZB_BDB_MODE_INITIALIZATION); break;
    case ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START:
    case ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT:
      if (!ok) esp_zb_scheduler_alarm(commission, ESP_ZB_BDB_MODE_INITIALIZATION, 500);
      else if (esp_zb_bdb_is_factory_new()) commission(ESP_ZB_BDB_MODE_NETWORK_FORMATION);
      else { networkUp = true; Serial.printf("[zigbee] network is back, channel %u\n", esp_zb_get_current_channel()); }
      break;
    case ESP_ZB_BDB_SIGNAL_FORMATION:
      if (!ok) { esp_zb_scheduler_alarm(commission, ESP_ZB_BDB_MODE_NETWORK_FORMATION, 1000); break; }
      networkUp = true;                        // made, and closed until someone asks to let a button in
      Serial.printf("[zigbee] network made, channel %u\n", esp_zb_get_current_channel());
      break;
    case ESP_ZB_ZDO_SIGNAL_DEVICE_ANNCE: {
      auto *d = (esp_zb_zdo_signal_device_annce_params_t *)esp_zb_app_signal_get_params(p);
      int before, i;
      { Locked l; before = buttons.count(); i = buttons.joined(d->ieee_addr, d->device_short_addr, joinSeconds() > 0); }
      Serial.printf("[zigbee] 0x%04x is here%s\n", d->device_short_addr, i < 0 ? ", but was not asked for" : "");
      if (i < 0) break;
      tie(d->ieee_addr, d->device_short_addr);
      bool isNew; { Locked l; isNew = buttons.count() > before; }
      if (isNew) joinEnds = millis() + 2000;   // one at a time: the door closes behind it
      break;
    }
    default: break;
  }
}

static esp_err_t onAction(esp_zb_core_action_callback_id_t, const void *) { return ESP_OK; }

void zigbeeTask(void *) {
  esp_zb_platform_config_t platform = {};
  platform.radio_config.radio_mode = ZB_RADIO_MODE_NATIVE;
  platform.host_config.host_connection_mode = ZB_HOST_CONNECTION_MODE_NONE;
  ESP_ERROR_CHECK(esp_zb_platform_config(&platform));

  esp_zb_cfg_t cfg = {};
  cfg.esp_zb_role = ESP_ZB_DEVICE_TYPE_COORDINATOR;
  cfg.install_code_policy = false;
  cfg.nwk_cfg.zczr_cfg.max_children = 10;
  esp_zb_init(&cfg);

  esp_zb_attribute_list_t *basic = esp_zb_basic_cluster_create(nullptr);
  esp_zb_basic_cluster_add_attr(basic, ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID, (void *)"\x0C" "Risso Design");
  esp_zb_basic_cluster_add_attr(basic, ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID, (void *)"\x0A" "Scoreboard");
  esp_zb_cluster_list_t *clusters = esp_zb_zcl_cluster_list_create();
  esp_zb_cluster_list_add_basic_cluster(clusters, basic, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
  esp_zb_cluster_list_add_identify_cluster(clusters, esp_zb_identify_cluster_create(nullptr), ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
  esp_zb_cluster_list_add_on_off_cluster(clusters, esp_zb_on_off_cluster_create(nullptr), ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
  esp_zb_cluster_list_add_power_config_cluster(clusters, esp_zb_zcl_attr_list_create(ESP_ZB_ZCL_CLUSTER_ID_POWER_CONFIG), ESP_ZB_ZCL_CLUSTER_CLIENT_ROLE);
  esp_zb_ep_list_t *endpoints = esp_zb_ep_list_create();
  esp_zb_endpoint_config_t ep = {};
  ep.endpoint = ENDPOINT;
  ep.app_profile_id = ESP_ZB_AF_HA_PROFILE_ID;
  ep.app_device_id = ESP_ZB_HA_HOME_GATEWAY_DEVICE_ID;
  esp_zb_ep_list_add_ep(endpoints, clusters, ep);
  esp_zb_device_register(endpoints);
  esp_zb_core_action_handler_register(onAction);
  esp_zb_aps_data_indication_handler_register(onRadio);
  esp_zb_secur_link_key_exchange_required_set(false);      // small buttons do not all finish that step
  esp_zb_set_primary_network_channel_set(ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK);
  ESP_ERROR_CHECK(esp_zb_start(false));
  esp_zb_stack_main_loop();
}

// ------------------------------------------------------------------ the rest
void letIn(uint8_t seconds) {
  if (!networkUp) return;
  esp_zb_lock_acquire(portMAX_DELAY);
  if (seconds) esp_zb_bdb_open_network(seconds); else esp_zb_bdb_close_network();
  esp_zb_lock_release();
  joinEnds = seconds ? millis() + seconds * 1000u : 0;
  Serial.printf("[zigbee] %s\n", seconds ? "waiting for a button" : "closed");
}

void forget(int i) {
  esp_zb_zdo_mgmt_leave_req_param_t q = {};
  {
    Locked l;
    const uint8_t *id = buttons.ieee(i);
    if (!id) return;
    memcpy(q.device_address, id, 8);
    q.dst_nwk_addr = buttons.address(i);
    buttons.forget(i);
  }
  esp_zb_lock_acquire(portMAX_DELAY);
  esp_zb_zdo_device_leave_req(&q, [](esp_zb_zdp_status_t, void *) {}, nullptr);   // asleep? then its presses are ignored
  esp_zb_lock_release();
}

void forgetAll() {
  Serial.println("[zigbee] forgetting the network and every button");
  prefs.clear();
  esp_zb_lock_acquire(portMAX_DELAY);
  esp_zb_factory_reset();                      // restarts the board
}

void save() {
  uint8_t d[200]; int n;
  { Locked l; if (!buttons.dirty()) return; n = buttons.save(d, sizeof d); }
  prefs.putBytes("buttons", d, n);
}

void bootButton(uint32_t now) {
  static uint32_t since = 0; static bool done = false;
  bool down = digitalRead(PIN_BOOT) == LOW;
  if (down && !since) { since = now; done = false; }
  if (down && !done && now - since > 10000) { done = true; forgetAll(); }
  if (!down && since) { if (!done && now - since > 30 && now - since < 2000) letIn(joinSeconds() ? 0 : JOIN_S); since = 0; }
}

// Why the board last started. A button that is awake just then loses it, and is silent for minutes.
const char *lastStart() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power";
    case ESP_RST_BROWNOUT: return "low voltage";
    case ESP_RST_PANIC: case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "a crash";
    default: return "a restart";
  }
}

void serialKeys() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    const char *at = c ? strchr("lbrLBR", c) : nullptr;
    if (at) {
      int k = (int)(at - "lbrLBR");
      Locked l;
      buttons.pretend((uint8_t)(k % 3), k < 3 ? ZBL_SINGLE : ZBL_LONG, millis());
    } else if (c == 'j') letIn(JOIN_S);
    else if (c == '?') {
      Locked l;
      Serial.printf("%s network %s, wires %s, %d buttons, started %lu s ago by %s\n", FW_TAG, networkUp ? "up" : "down",
                    wired ? "ready" : "held low", buttons.count(), (unsigned long)(millis() / 1000), lastStart());
      for (int i = 0; i < buttons.count(); i++) Serial.printf("  %d: 0x%04x\n", i + 1, buttons.address(i));
    }
  }
}

// Red: no network yet. Blue, blinking: a button may join. A short white flash: a press.
void light(uint32_t now) {
  static uint32_t shown = 0xFFFFFFFF;
  uint32_t c = now - lastPress < 120 && lastPress ? 0x181818 : joinSeconds() ? (now / 400 % 2 ? 0x000020 : 0) : networkUp ? 0 : 0x100000;
  if (c == shown) return;
  shown = c;
  rgbLedWrite(PIN_LIGHT, (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c);
}

void setup() {
  Serial.begin(115200);
  Serial.println(FW_TAG);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  lock = xSemaphoreCreateMutex();
  prefs.begin("zigbee", false);
  uint8_t d[200];
  size_t n = prefs.getBytes("buttons", d, sizeof d);
  uint8_t first = (uint8_t)esp_random();
  if (!n || !buttons.load(d, (int)n)) buttons.clear();
  buttons.numberFrom(first);                   // so the scoreboard does not take the first press for an old one

  Wire.onReceive(onWrite);
  Wire.onRequest(onRead);
  startWires(millis());

  xTaskCreate(zigbeeTask, "zigbee", 8192, nullptr, 5, nullptr);
}

void loop() {
  uint32_t now = millis();
  startWires(now);
  int join, gone;
  { Locked l; join = buttons.wantJoin(); gone = buttons.wantForget(); }
  if (join >= 0) letIn((uint8_t)join);
  if (gone >= 0) forget(gone);
  if (joinEnds && !joinSeconds()) letIn(0);
  bootButton(now);
  serialKeys();
  save();
  light(now);
  delay(10);
}
