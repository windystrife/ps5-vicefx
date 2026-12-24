#!/bin/bash
# Host test of where the game's address is written into the module (native/one/game_base.h; firmware 14 and later).
#   bash native/one/tests/run_game_base_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/t" "$HERE/game_base_test.c"
"$B/t"
