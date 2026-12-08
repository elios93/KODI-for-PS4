#!/usr/bin/env bash
#
# test-owner-registry.sh — host test for the PS4 owner ledger and quotas.
#
# Builds PS4OwnerRegistry.h with ASan/UBSan and verifies lifecycle
# transitions, byte accounting, soft/hard admission and owner isolation.
# This does not need the Orbis toolchain.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${OUT:-/tmp/opencode/owner_registry_test}"
CXX="${CXX:-g++}"
PLATFORM_DIR="${PLATFORM_DIR:-$REPO_ROOT/src/kodi/xbmc/platform/ps4}"
if [[ ! -f "$PLATFORM_DIR/PS4OwnerRegistry.h" ]]; then
  PLATFORM_DIR="$REPO_ROOT/port/overlay/xbmc/platform/ps4"
fi
[[ -f "$PLATFORM_DIR/PS4OwnerRegistry.h" ]] || {
  echo "ERROR: PS4OwnerRegistry.h not found; initialize src/kodi or apply port/" >&2
  exit 2
}

mkdir -p "$(dirname "$OUT")"
"$CXX" -std=c++17 -O1 -g -pthread -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I"$PLATFORM_DIR" \
  "$REPO_ROOT/tools/owner-registry-test/owner_registry_test.cpp" \
  -o "$OUT"

"$OUT"
