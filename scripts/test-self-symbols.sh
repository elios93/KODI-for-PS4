#!/usr/bin/env bash
#
# test-self-symbols.sh - host test for PS4SelfSymbols.h (CDLL-01): locating
# this image's ELF header and resolving symbols from its own .dynsym.
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${REPO_ROOT}/build/test-self-symbols"
mkdir -p "$OUT_DIR"

# -rdynamic exports the test's own globals to .dynsym, like the Kodi eboot.
c++ -std=c++17 -Wall -Wextra -Werror -rdynamic \
  -I "${REPO_ROOT}/port/overlay/xbmc/platform/ps4" \
  "${REPO_ROOT}/scripts/test-self-symbols.cpp" -o "${OUT_DIR}/test-self-symbols"

"${OUT_DIR}/test-self-symbols"
