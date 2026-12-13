#!/usr/bin/env bash
#
# test-procfs.sh — host test for the /proc synthesis layer (KERN-01).
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${REPO_ROOT}/build/test-procfs"

mkdir -p "${OUT_DIR}"
c++ -std=c++17 -Wall -Wextra -Werror \
  -I "${REPO_ROOT}/port/overlay" \
  "${REPO_ROOT}/port/overlay/xbmc/platform/ps4/PS4ProcFs.cpp" \
  "${REPO_ROOT}/scripts/test-procfs.cpp" \
  -o "${OUT_DIR}/test-procfs"

"${OUT_DIR}/test-procfs"
