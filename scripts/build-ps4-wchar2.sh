#!/usr/bin/env bash
#
# build-ps4-wchar2.sh - build the generic 2-byte wchar_t shim for Orbis
# binary add-ons.
#
# The shim is not needed by add-ons that only use UTF-8 (the Kodi add-on API
# is char*).  It is for C/C++ add-ons that call wcs*/wmem*/mb* directly and
# therefore must match the Orbis 2-byte wchar_t ABI instead of Kodi's patched
# 4-byte libc.
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEPS="${KODI_DEPS:-/tmp/kodi-deps-ps4}"
SDK="${OO_PS4_TOOLCHAIN:-${HOME}/ps4sdk/OpenOrbis/PS4Toolchain}"
CLANG="${CLANG:-clang}"
CLANG_RES="$("$CLANG" -print-resource-dir)"

[[ -f "$SDK/include/wchar.h" ]] || {
  echo "Orbis SDK headers not found at $SDK/include" >&2
  exit 1
}

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

CFLAGS=(
  --target=x86_64-pc-freebsd12-elf
  -fPIC
  -fshort-wchar
  -fno-builtin
  -funwind-tables
  -nostdinc
  -isysroot "$SDK"
  -isystem "$SDK/include"
  -isystem "$SDK/include/c++/v1"
  -isystem /tmp/ps4sdk-include-copy
  -isystem "$CLANG_RES/include"
  -I"$DEPS/include"
  -D__ORBIS__
  -D_BSD_SOURCE
  -D_XOPEN_SOURCE=700
  -D_POSIX_C_SOURCE=200809L
)

"$CLANG" "${CFLAGS[@]}" -c "$REPO_ROOT/tools/ps4-wchar2/ps4_wchar2.c" \
  -o "$TMP/ps4_wchar2.o"

mkdir -p "$DEPS/lib" "$DEPS/include/ps4-wchar2"
llvm-ar rcs "$DEPS/lib/libps4wchar2.a" "$TMP/ps4_wchar2.o"
cp "$REPO_ROOT/tools/ps4-wchar2/ps4_wchar2.h" "$DEPS/include/ps4-wchar2/"

# A TU that uses wcslen with the header must reference the 2-byte symbol,
# never the 4-byte libc symbol.
cat > "$TMP/check.c" <<'EOF'
#include <wchar.h>
size_t check_wcslen(const wchar_t *s) { return wcslen(s); }
EOF
"$CLANG" "${CFLAGS[@]}" -include "$DEPS/include/ps4-wchar2/ps4_wchar2.h" \
  -DPS4_WCHAR2_RENAME_STANDARD -c "$TMP/check.c" -o "$TMP/check.o"
if ! nm -u "$TMP/check.o" | grep -q 'ps4wchar2_wcslen'; then
  echo "wchar2 check failed: wcslen did not map to ps4wchar2_wcslen" >&2
  nm -u "$TMP/check.o" >&2
  exit 1
fi

echo "installed: $DEPS/lib/libps4wchar2.a"
echo "header:    $DEPS/include/ps4-wchar2/ps4_wchar2.h"
nm -g --defined-only "$DEPS/lib/libps4wchar2.a" | awk '{print $3}' |
  grep '^ps4wchar2_' | sort | tr '\n' ' '
echo
