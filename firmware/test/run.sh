#!/bin/sh
# Builds the core for this computer and runs the rule tests.
set -e
cd "$(dirname "$0")"
g++ -std=c++17 -O1 -Wall -Wextra -fsanitize=address,undefined -o /tmp/sb_test test_core.cpp ../scoreboard/src/core/sb_core.cpp ../scoreboard/src/core/sb_link.cpp
/tmp/sb_test
