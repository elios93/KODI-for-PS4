#!/usr/bin/env bash
#
# test-ps4-journal.sh - host tests for the runtime journal: the pure core
# (format/rotation policy), the sink ring and the journalctl-style reader.
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${REPO_ROOT}/build/test-ps4-journal"
INCLUDES=(-I "${REPO_ROOT}/port/overlay/xbmc/platform/ps4")
mkdir -p "$OUT_DIR"

c++ -std=c++17 -Wall -Wextra -Werror "${INCLUDES[@]}" \
  "${REPO_ROOT}/scripts/test-ps4-journal.cpp" -o "${OUT_DIR}/test-ps4-journal"
"${OUT_DIR}/test-ps4-journal"

c++ -std=c++17 -Wall -Wextra -Werror -pthread "${INCLUDES[@]}" \
  "${REPO_ROOT}/scripts/test-ps4-journal-sink.cpp" -o "${OUT_DIR}/test-ps4-journal-sink"
python3 "${REPO_ROOT}/scripts/test-ps4-journal.py" "${OUT_DIR}/test-ps4-journal-sink"
