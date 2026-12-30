#!/bin/bash
# Host test of qssr.h / qssr.inc (QSSR in place of the game's TAA) on a fake game:
#   bash native/m3b3/tests/run_qssr_test.sh
# QSSR_TEST_IMAGE=<your own flat image of the running 01.003.001>: the game's own PSSR recorder runs in place of the test's.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
# as the module (-O2) and plain; no ASan: the recorder is raw bytes that the hooks jump into
for O in -O0 -O2; do
  "$CXX" -std=c++20 $O -g -Wall -Wextra -Werror -Wno-unused-function -I"$HERE/../fsr4" -o "$B/t" "$HERE/qssr_test.cpp" && "$B/t"
done
