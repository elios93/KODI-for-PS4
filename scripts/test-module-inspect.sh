#!/usr/bin/env bash
#
# test-module-inspect.sh — host test for the PS4 SELF/ELF inspector.
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${REPO_ROOT}/build/test-module-inspect"

mkdir -p "${OUT_DIR}"
c++ -std=c++17 -Wall -Wextra -Werror \
  -I "${REPO_ROOT}/port/overlay" \
  "${REPO_ROOT}/port/overlay/xbmc/platform/ps4/PS4ModuleFile.cpp" \
  "${REPO_ROOT}/scripts/test-module-inspect.cpp" \
  -o "${OUT_DIR}/test-module-inspect"

"${OUT_DIR}/test-module-inspect"
