#!/bin/bash
# Host test of skip_hist.h / skip_hist.inc (SKIP: the game's TAA history on pause, map, effects, Focus):
#   bash native/m3b3/tests/run_skip_hist_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
# -O2 as the module; no ASan: the fake game's frame code is raw bytes that call into the hook
for O in -O0 -O2; do
  "$CXX" -std=c++20 $O -g -Wall -Wextra -Werror -o "$B/t" "$HERE/skip_hist_test.cpp" && "$B/t"
done
