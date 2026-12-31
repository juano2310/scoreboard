#!/bin/sh
# Builds the scoreboard core as WebAssembly for the website: site/assets/scoreboard.wasm
# Needs clang and wasm-ld (Ubuntu: apt install clang lld).
set -e
cd "$(dirname "$0")/.."
OUT=../site/assets/scoreboard.wasm
mkdir -p ../site/assets
EXPORTS="sb_init sb_button sb_tick sb_frame sb_sound sb_sport_count sb_sport_name sb_sport_group sb_sport_note sb_sport sb_select sb_new_game sb_brightness sb_changes sb_save sb_load sb_get"
FLAGS=""
for e in $EXPORTS; do FLAGS="$FLAGS -Wl,--export=$e"; done
clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-exceptions -fno-rtti -fno-builtin \
  -Wl,--no-entry -Wl,--strip-all -Wl,--export=__heap_base $FLAGS \
  -o "$OUT" scoreboard/src/core/sb_core.cpp scoreboard/src/core/sb_draw.cpp scoreboard/src/core/sb_saver.cpp -x c tools/wasm_shim.c
ls -l "$OUT" | awk '{print "scoreboard.wasm", $5, "bytes"}'
