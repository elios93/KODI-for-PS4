#!/usr/bin/env bash
#
# package-variants.sh — build the development and production packages.
#
#   DEV_LETTER=h ./scripts/package-variants.sh <base-version> [--dev-only|--prod-only]
#                                [--upload|--no-upload]
#
# Development (diagnostics, full media):
#   PORT_DIR=port/diag, APP_VER=<base><letter>, SLIM_PKG=0
#   e.g. 0.1.2h, 0.1.2i, ...
#
# Production (release series, slim media):
#   PORT_DIR=port,      APP_VER=<base>,         SLIM_PKG=1
#   e.g. 0.1.2 (numbers only)
#
# Both are uploaded to /user/data/pkg and /data/FPKGi/Downloads with
# -dev/-prod names when --upload is given.
#
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BASE="${1:-}"
shift || true
if [[ -z "$BASE" ]]; then
  echo "uso: $0 <base-version> [--dev-only|--prod-only] [--upload|--no-upload]" >&2
  exit 2
fi
if [[ ! "$BASE" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
  echo "ERROR: base version must be numeric (e.g. 0.1.3); dev suffixes are letters" >&2
  exit 2
fi
DEV_LETTER="${DEV_LETTER:-}"
if [[ -z "$DEV_LETTER" ]]; then
  echo "ERROR: set DEV_LETTER to the next free letter (e.g. DEV_LETTER=h)" >&2
  exit 2
fi
if [[ ! "$DEV_LETTER" =~ ^[a-z]$ ]]; then
  echo "ERROR: DEV_LETTER must be one lowercase letter (a-z)" >&2
  exit 2
fi

DEV_ONLY=0
PROD_ONLY=0
UPLOAD=0
for arg in "$@"; do
  case "$arg" in
    --dev-only) DEV_ONLY=1 ;;
    --prod-only) PROD_ONLY=1 ;;
    --upload) UPLOAD=1 ;;
    --no-upload) UPLOAD=0 ;;
    *) echo "opción desconocida: $arg" >&2; exit 2 ;;
  esac
done
if (( DEV_ONLY && PROD_ONLY )); then
  echo "ERROR: --dev-only y --prod-only son excluyentes" >&2
  exit 2
fi

log() { printf '\033[1;36m[variants]\033[0m %s\n' "$*"; }

build_variant() {
  local kind="$1" port_dir="$2" version="$3" slim="$4"
  local name="kodi-ps4-${BASE}-${kind}.pkg"
  log "construyendo ${kind}: PORT_DIR=${port_dir} APP_VER=${version} SLIM_PKG=${slim}"
  PORT_DIR="$ROOT_DIR/${port_dir}" \
  PORT_FORCE_APPLY=1 \
  VERSION="$version" \
  SLIM_PKG="$slim" \
    "$ROOT_DIR/scripts/package-port.sh" "$kind"
  local built="$ROOT_DIR/dist/kodi-ps4-${version}.pkg"
  [[ -f "$built" ]] || { echo "ERROR: no se generó $built" >&2; exit 1; }
  cp -f "$built" "$ROOT_DIR/dist/$name"
  log "paquete ${kind}: dist/$name"
  if (( UPLOAD )); then
    local console="${CONSOLE:-192.0.2.11}"
    log "subiendo ${name} a ${console}"
    CONSOLE="$console" "$ROOT_DIR/scripts/console-pkg.sh" push \
      "$ROOT_DIR/dist/$name" "$name"
    timeout 900 curl -sS --ftp-create-dirs -T "$ROOT_DIR/dist/$name" \
      "ftp://${console}:2121/data/FPKGi/Downloads/$name" && log "FPKGi OK"
  fi
}

if (( ! PROD_ONLY )); then
  build_variant dev "port/diag" "${BASE}${DEV_LETTER}" 0
fi
if (( ! DEV_ONLY )); then
  build_variant prod "port" "${BASE}" 1
fi

log "hecho"
