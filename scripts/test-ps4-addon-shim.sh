#!/usr/bin/env bash
#
# test-ps4-addon-shim.sh — host ABI/logic test for libps4addonshim.
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${REPO_ROOT}/build/test-ps4-addon-shim"
mkdir -p "$OUT_DIR"

c++ -std=c++17 -Wall -Wextra -Werror -DPS4_SHIM_NO_C_SYMBOLS \
  -I "${REPO_ROOT}/tools/ps4-addon-shim" \
  -I "${REPO_ROOT}/port/overlay" \
  "${REPO_ROOT}/tools/ps4-addon-shim/ps4_shim_alloc.cpp" \
  "${REPO_ROOT}/tools/ps4-addon-shim/ps4_shim_bits.S" \
  "${REPO_ROOT}/scripts/test-ps4-addon-shim.cpp" \
  -o "${OUT_DIR}/test-ps4-addon-shim"

"${OUT_DIR}/test-ps4-addon-shim"
