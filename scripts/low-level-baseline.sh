#!/usr/bin/env bash
#
# low-level-baseline.sh — capture the ELF/eboot facts needed by GDB and REA.
#
# Usage: ./scripts/low-level-baseline.sh [ELF] [OUT_DIR]
#
# Writes hashes, program headers, dynamic deps, sections, relocations,
# symbols, native-library strings, a native-library check and the
# disassembly of the runtime functions that are audited first.  The output
# is a build artifact (build/ is ignored), not a release document.
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ELF="${1:-$REPO_ROOT/build/kodi-core.elf}"
OUT="${2:-$REPO_ROOT/build/low-level-baseline}"

[[ -f "$ELF" ]] || { echo "low-level-baseline: missing $ELF" >&2; exit 2; }

mkdir -p "$OUT"
sha256sum "$ELF" >"$OUT/sha256.txt"

readelf -h "$ELF" >"$OUT/elf-header.txt"
readelf -l "$ELF" >"$OUT/program-headers.txt"
readelf -d "$ELF" >"$OUT/dynamic.txt"
readelf -S "$ELF" >"$OUT/sections.txt"
readelf -r "$ELF" >"$OUT/relocations.txt"
nm -C "$ELF" >"$OUT/symbols.txt"
nm -D "$ELF" >"$OUT/dynamic-symbols.txt"
strings -a "$ELF" 2>/dev/null |
  grep -E 'libSce|libkernel|Videodec|sce[A-Z]|ps4http|ps4_ram' \
  >"$OUT/native-strings.txt" || true

# The native-library checker uses build/kodi-core.elf; run it only when the
# baseline is that artifact, otherwise leave a note.
if [[ "$(realpath "$ELF")" == "$(realpath "$REPO_ROOT/build/kodi-core.elf" 2>/dev/null || true)" ]]; then
  python3 "$REPO_ROOT/scripts/check-ps4-native-libs.py" >"$OUT/native-check.txt" 2>&1 || true
fi

FUNCTIONS=(
  PS4ModuleLoad
  PS4ModuleResolve
  PS4ModuleUnload
  __wrap_pthread_create
  ThreadStartTrampoline
  PS4RuntimeOwnerPushIndex
  ps4_ram_alloc
  ps4_ram_free
  ps4_ram_realloc
)

: >"$OUT/disasm.txt"
if command -v llvm-objdump >/dev/null 2>&1; then
  SYMBOL_TABLE="$(nm -S -C "$ELF" 2>/dev/null || true)"
  for function in "${FUNCTIONS[@]}"; do
    line="$(printf '%s\n' "$SYMBOL_TABLE" | grep -F -- "$function" | head -1 || true)"
    if [[ -z "$line" ]]; then
      printf '\n===== %s (not found) =====\n' "$function" >>"$OUT/disasm.txt"
      continue
    fi
    read -r address size _ <<<"$line"
    if [[ ! "$address" =~ ^[0-9a-fA-F]+$ || ! "$size" =~ ^[0-9a-fA-F]+$ ]]; then
      printf '\n===== %s (bad symbol line: %s) =====\n' "$function" "$line" >>"$OUT/disasm.txt"
      continue
    fi
    start=$((16#$address))
    stop=$((start + 16#$size))
    printf '\n===== %s @0x%x +0x%x =====\n' "$function" "$start" "$((16#$size))" >>"$OUT/disasm.txt"
    llvm-objdump -d --demangle --start-address="$start" --stop-address="$stop" "$ELF" \
      >>"$OUT/disasm.txt" 2>/dev/null || true
  done
fi

printf 'low-level baseline: %s\n' "$OUT"
printf '  elf: %s\n' "$(head -1 "$OUT/sha256.txt")"
printf '  functions: %s\n' "${#FUNCTIONS[@]}"
printf '  native-check: %s\n' "$([[ -f "$OUT/native-check.txt" ]] && tail -1 "$OUT/native-check.txt" || echo 'skipped')"
