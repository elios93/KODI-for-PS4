#!/usr/bin/env bash
#
# link-ps4-addon.sh — link a static Kodi add-on archive as a PS4 SELF.
#
# The archive must have been compiled with the PS4 toolchain.  The link uses
# the common CRT, libps4addonshim.a (one heap with the host) and
# libc-hostalloc.a (the toolchain libc without its allocator objects).
#
# Usage:
#   ./scripts/link-ps4-addon.sh --archive pvr.iptvsimple.a --out build/.../pvr.iptvsimple
#   ./scripts/link-ps4-addon.sh --archive foo.a --out /tmp/foo --libs "-lpugixml -llzma -lz"
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLCHAIN="${PS4SDK:-${OO_PS4_TOOLCHAIN:-$HOME/ps4sdk/OpenOrbis/PS4Toolchain}}"
DEPS="${DEPS_PS4:-$HOME/kodi-deps-ps4}"
SHIM_DIR="${SHIM_DIR:-$REPO_ROOT/build/ps4-addon-shim}"
ARCHIVE=""
OUT=""
LIBS="-lpugixml -llzma -lz"
PAID="${PS4_ADDON_PAID:-0x3800000000000035}"

log() { printf '\033[1;36m[link]\033[0m %s\n' "$*"; }
die() {
  printf '\033[1;31m[link] FAIL:\033[0m %s\n' "$*" >&2
  exit 1
}

while (($#)); do
  case "$1" in
    --archive) ARCHIVE="${2:?}"; shift 2 ;;
    --out) OUT="${2:?}"; shift 2 ;;
    --libs) LIBS="${2:?}"; shift 2 ;;
    --deps) DEPS="${2:?}"; shift 2 ;;
    -h|--help) sed -n '2,20p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) die "opción desconocida: $1" ;;
  esac
done

[[ -n "$ARCHIVE" && -f "$ARCHIVE" ]] || die "falta --archive"
[[ -n "$OUT" ]] || die "falta --out"
[[ -d "$TOOLCHAIN/lib" ]] || die "toolchain no encontrado: $TOOLCHAIN"
[[ -d "$SHIM_DIR" ]] || die "shim no construido: ejecuta scripts/build-ps4-addon-shim.sh"
[[ -f "$SHIM_DIR/libps4addonshim.a" && -f "$SHIM_DIR/libc-hostalloc.a" ]] ||
  die "faltan libps4addonshim.a/libc-hostalloc.a en $SHIM_DIR"

mkdir -p "$(dirname "$OUT")"

log "enlazando $(basename "$ARCHIVE")"
ld.lld -m elf_x86_64 -pie --script "$SHIM_DIR/ps4-addon-link.x" -e _init \
  --eh-frame-hdr -L"$TOOLCHAIN/lib" -L"$DEPS/lib" \
  -u ADDON_Create -u ADDON_GetTypeVersion -u ADDON_GetTypeMinVersion \
  "$SHIM_DIR/crtprx.o" "$SHIM_DIR/ps4-addon-crt.o" "$ARCHIVE" \
  "$SHIM_DIR/libps4addonshim.a" \
  --start-group -lc++ -lunwind "$SHIM_DIR/libc-hostalloc.a" -lkernel \
  $LIBS --end-group \
  -o "${OUT}.elf"

if ! llvm-readelf -h "${OUT}.elf" | grep -q 'ELF64'; then
  die "el ELF no es de 64 bits"
fi
if ! llvm-readelf -h "${OUT}.elf" | grep -q 'Advanced Micro Devices X86-64'; then
  die "el ELF no es x86-64"
fi

if llvm-nm -u "${OUT}.elf" 2>/dev/null |
  grep -Eq ' U (malloc|free|calloc|realloc|posix_memalign)$'; then
  die "el ELF conserva malloc/free sin resolver"
fi

log "creando SELF"
(
  cd "$(dirname "$OUT")"
  OO_PS4_TOOLCHAIN="$TOOLCHAIN" "$TOOLCHAIN/bin/linux/create-fself" \
    -in="$(basename "${OUT}.elf")" -out="$(basename "${OUT}.oelf")" \
    --lib="$(basename "${OUT}.prx")" --paid "$PAID" >/dev/null
)
log "hecho: ${OUT}.prx"
