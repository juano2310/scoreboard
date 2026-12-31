#!/bin/sh
# Builds the cores for this computer and runs their tests: the Zigbee board, the
# screen savers, and the rules.
set -e
cd "$(dirname "$0")"
for f in zb_frames.h zb_frames.cpp; do
  cmp ../scoreboard/src/core/$f ../zigbee/src/core/$f || { echo "the two firmwares need the same $f"; exit 1; }
done
CC="g++ -std=c++17 -O1 -Wall -Wextra -fsanitize=address,undefined"
$CC -Istub -o /tmp/zb_test test_zigbee.cpp ../scoreboard/wireless.cpp ../scoreboard/wires.cpp ../zigbee/src/core/zb_buttons.cpp ../zigbee/src/core/zb_frames.cpp
/tmp/zb_test
$CC -o /tmp/saver_test test_saver.cpp ../scoreboard/src/core/sb_*.cpp
/tmp/saver_test
$CC -o /tmp/sb_test test_core.cpp ../scoreboard/src/core/sb_*.cpp
/tmp/sb_test
