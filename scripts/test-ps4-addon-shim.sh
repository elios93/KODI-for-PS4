#!/usr/bin/env bash
#
# test-ps4-addon-shim.sh — host ABI/logic test for libps4addonshim.
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${REPO_ROOT}/build/test-ps4-addon-shim"

# The add-on CRT is plain C: the host/shim ABI header must stay consumable
# from C, not only from C++ (it regressed once when the header grew
# <cstddef> and a namespace-only struct).
printf '#include "xbmc/platform/ps4/PS4AddonAllocator.h"\nint main(void) { return 0; }\n' |
  cc -std=c17 -Wall -Wextra -Werror -I "${REPO_ROOT}/port/overlay" -x c -fsyntax-only -
mkdir -p "$OUT_DIR"

cc -std=c17 -Wall -Wextra -Werror -DPS4_SHIM_NO_C_SYMBOLS \
  -I "${REPO_ROOT}/tools/ps4-addon-shim" \
  -c "${REPO_ROOT}/tools/ps4-addon-shim/ps4_shim_alloc.c" \
  -o "${OUT_DIR}/ps4_shim_alloc.o"

c++ -std=c++17 -Wall -Wextra -Werror -DPS4_SHIM_NO_C_SYMBOLS \
  -I "${REPO_ROOT}/tools/ps4-addon-shim" \
  -I "${REPO_ROOT}/port/overlay" \
  "${OUT_DIR}/ps4_shim_alloc.o" \
  "${REPO_ROOT}/tools/ps4-addon-shim/ps4_shim_bits.S" \
  "${REPO_ROOT}/scripts/test-ps4-addon-shim.cpp" \
  -o "${OUT_DIR}/test-ps4-addon-shim"

"${OUT_DIR}/test-ps4-addon-shim"
