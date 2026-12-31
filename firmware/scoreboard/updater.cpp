#include "updater.h"

#include <Arduino.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>

#include <atomic>

#include "board_id.h"
#include "mark_finder.h"

// The Arduino core asks this at start: true means a new version is not accepted yet, see
// confirmRunning(). The core is C, so without extern "C" it would never find this one.
extern "C" bool verifyRollbackLater() { return true; }

namespace updater {

namespace {

const char MARK[] = "SCOREBOARD-BOARD=" BOARD_ID ";";
MarkFinder finder(MARK);
mbedtls_sha256_context sha;
uint8_t want[32];
uint32_t total = 0;
std::atomic<uint32_t> got{0};
std::atomic<bool> running{false};

bool fail(const char **error, const char *text) {
  *error = text;
  Serial.printf("[update] %s (%s)\n", text, Update.errorString());
  abort();
  return false;
}

}  // namespace

bool begin(uint32_t size, const uint8_t *sha256, const char **error) {
  bool idle = false;
  if (!running.compare_exchange_strong(idle, true)) { *error = "An update is already running."; return false; }
  got = 0;
  total = size;
  memcpy(want, sha256, 32);
  finder.reset();
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  if (size < 100000) return fail(error, "That is not a Scoreboard firmware file.");
  if (!Update.begin(size)) return fail(error, "The file is too big for this board.");
  Serial.printf("[update] %u bytes, %u free memory\n", (unsigned)size, (unsigned)ESP.getFreeHeap());
  return true;
}

bool write(const uint8_t *data, size_t n, const char **error) {
  if (!running) { *error = "No update is running."; return false; }
  if (got + n > total) return fail(error, "More data arrived than expected.");
  if (got == 0 && n && data[0] != 0xE9) return fail(error, "That is not a Scoreboard firmware file.");
  finder.feed(data, n);
  mbedtls_sha256_update(&sha, data, n);
  if (Update.write(const_cast<uint8_t *>(data), n) != n) return fail(error, "Writing the new firmware failed.");
  got += n;
  return true;
}

bool finish(const char **error) {
  if (!running) { *error = "No update is running."; return false; }
  if (got != total) return fail(error, "The update is incomplete.");
  uint8_t sum[32];
  mbedtls_sha256_finish(&sha, sum);
  if (memcmp(sum, want, 32) != 0) return fail(error, "The update was damaged on the way.");
  if (!finder.found()) return fail(error, "This firmware is for a different board.");
  if (!Update.end()) return fail(error, "The new firmware was not accepted.");
  mbedtls_sha256_free(&sha);
  Serial.println("[update] done");
  running = false;
  return true;
}

void abort() {
  if (!running) return;
  Update.abort();
  mbedtls_sha256_free(&sha);
  running = false;
}

int percent() { return running && total ? (int)((uint64_t)got * 100 / total) : -1; }
uint32_t received() { return got; }

void confirmRunning() {
  esp_ota_img_states_t s;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_ota_mark_app_valid_cancel_rollback();
    Serial.println("[update] new version accepted");
  }
}

}  // namespace updater
