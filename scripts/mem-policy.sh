#!/usr/bin/env bash
#
# mem-policy.sh — Read or change the PS4 memory policy without a rebuild.
#
# The policy lives in /data/kodi-ps4/mem-policy.conf (runtime config, not in
# the PKG) and is read by PS4RamHeap when the heap initialises.  Precedence:
# environment > policy file > built-in default.
#
# Usage:
#   ./scripts/mem-policy.sh show
#   ./scripts/mem-policy.sh set flex_floor_mb=48 flex_critical_mb=16 direct_threshold_kb=8
#   ./scripts/mem-policy.sh reset
#
# Ranges (validated here and in the C++ loader):
#   flex_floor_mb        8..256   default 48
#   flex_critical_mb     4..128   default 16   (must stay below the floor)
#   direct_threshold_kb  0..4096  default 256  (0 = every allocation direct)
#                                  allocations below 16 KB always stay in flex
#
# After `set`, restart Kodi: the heap reads the file once at init.  Verify
# with `show` (the "effective" line comes from ram.log) and with
# /data/kodi-ps4/ram-stats.
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ENV_FILE="${REPO_ROOT}/build/console.env"
if [[ -z "${CONSOLE:-}" && -f "$ENV_FILE" ]]; then
  CONSOLE="$(. "$ENV_FILE" && printf '%s' "${CONSOLE:-}")"
fi
CONSOLE="${CONSOLE:-192.0.2.11}"
CONSOLE_PORT="${CONSOLE_PORT:-2121}"
FTP="ftp://${CONSOLE}:${CONSOLE_PORT}"
REMOTE="/data/kodi-ps4/mem-policy.conf"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

die() { printf '\033[1;31m[mem]\033[0m %s\n' "$*" >&2; exit 1; }
ok()  { printf '\033[1;32m[mem]\033[0m %s\n' "$*"; }

valid() {
  local key="$1" value="$2"
  [[ "$value" =~ ^[0-9]+$ ]] || return 1
  case "$key" in
    flex_floor_mb) [[ "$value" -ge 8 && "$value" -le 256 ]] ;;
    flex_critical_mb) [[ "$value" -ge 4 && "$value" -le 128 ]] ;;
    direct_threshold_kb) [[ "$value" -ge 0 && "$value" -le 4096 ]] ;;
    *) return 1 ;;
  esac
}

show() {
  printf 'console=%s\n' "$CONSOLE"
  local file
  file="$(curl -s --max-time 15 "${FTP}${REMOTE}" 2>/dev/null)"
  if [[ -n "$file" ]]; then
    printf '%s\n' "--- $REMOTE" "$file"
  else
    printf '%s\n' "--- $REMOTE (sin fichero: defaults)"
  fi
  printf '%s\n' "--- marcadores"
  for marker in heap-threshold-kb memory-reserve-mb diag-level; do
    printf '%s=' "$marker"
    curl -s --max-time 10 "${FTP}/data/kodi-ps4/${marker}" 2>/dev/null | head -c 16
    printf '\n'
  done
  printf '%s\n' "--- efectivo (última línea del heap en ram.log)"
  curl -s --max-time 20 "${FTP}/data/kodi-ps4/ram.log" 2>/dev/null |
    grep -a "policy flex_floor" | tail -1
}

set_policy() {
  local line floor="" critical="" threshold=""
  for pair in "$@"; do
    local key="${pair%%=*}" value="${pair#*=}"
    valid "$key" "$value" || die "valor no válido: $pair (ver cabecera para rangos)"
    case "$key" in
      flex_floor_mb) floor="$value" ;;
      flex_critical_mb) critical="$value" ;;
      direct_threshold_kb) threshold="$value" ;;
    esac
    line+="${key}=${value}"$'\n'
  done
  if [[ -n "$floor" && -n "$critical" && "$critical" -ge "$floor" ]]; then
    die "flex_critical_mb (${critical}) debe ser menor que flex_floor_mb (${floor})"
  fi
  printf '%s' "$line" > "${WORK}/mem-policy.conf"
  curl -s --max-time 20 -T "${WORK}/mem-policy.conf" "${FTP}${REMOTE}" ||
    die "no se pudo subir ${REMOTE}"
  ok "política escrita; reinicia Kodi para aplicarla"
  show
}

reset_policy() {
  curl -s --max-time 20 -Q "DELE ${REMOTE}" "${FTP}/" >/dev/null 2>&1 || true
  ok "política borrada; vuelven los defaults (48/16/256)"
}

case "${1:-show}" in
  show) show ;;
  set) shift; [[ $# -ge 1 ]] || die "uso: $0 set clave=valor [clave=valor...]"; set_policy "$@" ;;
  reset) reset_policy ;;
  *) die "uso: $0 [show|set ...|reset]" ;;
esac
