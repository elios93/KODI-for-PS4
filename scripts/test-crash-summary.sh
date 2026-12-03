#!/usr/bin/env bash
#
# test-crash-summary.sh — host test for scripts/crash-summary.py.
#
# Uses the real kodi-core.elf when available and a synthetic crash block
# to verify that runtime addresses are normalized with the PS4 image base
# (0x400000) exactly once.  The old code passed rip/uc-scan/uc-stack as
# raw runtime addresses and resolved unrelated inline symbols.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ELF="${ELF:-$REPO_ROOT/build/kodi-core.elf}"
SUMMARY="$REPO_ROOT/scripts/crash-summary.py"

if [[ ! -f "$ELF" ]]; then
  echo "SKIP: $ELF not found (build kodi-core.elf first)"
  exit 0
fi

TMP="$(mktemp -d /tmp/opencode/crash-summary-test.XXXXXX)"
trap 'rm -rf "$TMP"' EXIT

cat >"$TMP/crash.log" <<'EOF'
=== crash-SIGSEGV signal=11 addr=0 thread=123 ===
  bt[00]=0x5766e2
=== crash-regs signal=11(SIGSEGV) code=0 addr=0x0 rip=0x412975 rsp=0x7eeff4998 rbp=0x0 rax=0x6 cr2=0x4 rsp_mod8=0 rbp_mod8=0 stack=unknown 0x0..0x0 signal=0 addr=0 thread=123 ===
  mc[31]=0x0000000000579493
  uc-image base=0x400000 end=0x8000000 rip=0x412975 rip_off=0x12975 stack=0x0..0x0 rsp=0x7eeff4998 rsp_mod8=0
  uc-scan[00] @0x7eeffa488 = 0x4a5652
EOF

cat >"$TMP/kodi.log" <<'EOF'
2026-12-03 12:00:00.000 T:1 info <general>: Starting Kodi (22.0-RC2 (21.90.902) Git:test). Platform: FreeBSD x86 64-bit
EOF

JSON="$("$SUMMARY" "$TMP" --elf "$ELF" --json)"

python3 - "$JSON" <<'PY'
import json
import sys

out = json.loads(sys.argv[1])
regs = out.get("last_regs") or {}
assert regs.get("rip") == "0x412975", regs
resolved = out.get("resolved", {})

free = resolved.get("0x412975", "")
assert free == "free", f"0x412975 -> {free!r}, expected 'free'"
assert "pair" not in free and "CGUIDialog" not in free, free

scan = resolved.get("0x4a5652", "")
assert "chrono" in scan, f"0x4a5652 -> {scan!r}, expected chrono symbol"

print("PASS: crash-summary base normalization")
PY
