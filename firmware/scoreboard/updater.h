// Firmware update: takes a new image in pieces and switches to it only when all of it arrived, its
// checksum is right and it is a Scoreboard firmware. The same way Tap Deck does it.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace updater {

// size of the image and its sha256 (32 bytes). On failure *error says why, in plain words.
bool begin(uint32_t size, const uint8_t *sha256, const char **error);
bool write(const uint8_t *data, size_t n, const char **error);
bool finish(const char **error);      // true: the new firmware runs after a restart
void abort();
int percent();                        // 0..100, -1 when no update is running
uint32_t received();

// A new version is on trial until this is called. If it crashes or hangs before that, the old one
// comes back at the next start.
void confirmRunning();

}  // namespace updater
