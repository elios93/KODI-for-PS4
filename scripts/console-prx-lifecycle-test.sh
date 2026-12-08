#!/usr/bin/env bash
#
# console-prx-lifecycle-test.sh — RT-06 lifecycle check for the PS4 module host.
#
# Enables the PRX lifecycle test add-on, waits for the module/instance
# handshake, disables it again and asserts that the module is unloaded.  The
# test add-on deliberately reports ReadyToUse=false, so this exercises the
# teardown path that the normal PVR "created client" branch does not cover.
#
# Usage:
#   ./scripts/console-prx-lifecycle-test.sh [--keep-evidence]
#
# Exit codes: 0 PASS, 1 FAIL, 2 setup error.
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ENV_FILE="${REPO_ROOT}/build/console.env"
if [[ -z "${CONSOLE:-}" && -f "$ENV_FILE" ]]; then
  # shellcheck disable=SC1090
  CONSOLE="$(. "$ENV_FILE" && printf '%s' "${CONSOLE:-}")"
fi
CONSOLE="${CONSOLE:-192.0.2.11}"
CONSOLE_PORT="${CONSOLE_PORT:-2121}"
FTP="ftp://${CONSOLE}:${CONSOLE_PORT}"
DATA="/data/kodi-ps4"
LOG="${DATA}/.kodi/temp/kodi.log"
ADDON="pvr.prxtest"
STAMP="$(date +%Y%m%dT%H%M%S)"
OUT="${REPO_ROOT}/build/rt06-disable-${STAMP}"
KEEP="${1:-}"

log() { printf '\033[1;36m[rt06]\033[0m %s\n' "$*"; }
fail() {
  printf '\033[1;31m[rt06] FAIL:\033[0m %s\n' "$*" >&2
  exit 1
}
tty() { "${REPO_ROOT}/scripts/ps4-tty.sh" --timeout 30 --quiet "$1"; }

mkdir -p "$OUT"

curl -sS --max-time 30 "${FTP}${LOG}" -o "${OUT}/kodi-baseline.log" ||
  fail "no se pudo leer ${LOG}"

baseline_lines=$(wc -l <"${OUT}/kodi-baseline.log")
log "baseline ${baseline_lines} líneas; evidencia en ${OUT}"

# Snapshot the lines added since the baseline.  The log only appends while
# Kodi is running; a rotation is treated as a setup error.
capture() {
  local dest="$1"
  curl -sS --max-time 30 "${FTP}${LOG}" -o "${dest}" ||
    fail "no se pudo releer ${LOG}"
  local lines
  lines=$(wc -l <"${dest}")
  ((lines >= baseline_lines)) || fail "kodi.log rotó durante la prueba"
  tail -n +$((baseline_lines + 1)) "${dest}" >"${dest}.new"
}

wait_for() {
  local pattern="$1"
  local seconds="$2"
  local dest="$3"
  local deadline=$((SECONDS + seconds))
  while ((SECONDS < deadline)); do
    capture "${dest}"
    if grep -Eq "${pattern}" "${dest}.new"; then
      return 0
    fi
    if grep -q "duplicate instance handler" "${dest}.new"; then
      return 3
    fi
    sleep 2
  done
  return 1
}

disable_addon() {
  tty "rpc {\"jsonrpc\":\"2.0\",\"method\":\"Addons.SetAddonEnabled\",\"params\":{\"addonid\":\"${ADDON}\",\"enabled\":false},\"id\":99}" >/dev/null 2>&1 || true
}

# Leave the test add-on disabled even when the assertion fails.
trap disable_addon EXIT

# Start from a known state.  Disabling an already-disabled add-on is a
# no-op; with the RT-06 fix it also unloads a stale module from a previous
# failed run.
log "normalizando estado (disable)"
tty "rpc {\"jsonrpc\":\"2.0\",\"method\":\"Addons.SetAddonEnabled\",\"params\":{\"addonid\":\"${ADDON}\",\"enabled\":false},\"id\":91}" >/dev/null || true
sleep 2
baseline_lines=$(curl -sS --max-time 30 "${FTP}${LOG}" | wc -l)

log "habilitando ${ADDON}"
tty "rpc {\"jsonrpc\":\"2.0\",\"method\":\"Addons.SetAddonEnabled\",\"params\":{\"addonid\":\"${ADDON}\",\"enabled\":true},\"id\":92}" >/dev/null ||
  fail "RPC de enable falló"

enable_rc=0
wait_for "PS4MODULE loaded path=.*${ADDON//./\\.}" 40 "${OUT}/enable.log" || enable_rc=$?
if ((enable_rc == 3)); then
  fail "re-enable con instancia viva: duplicate instance handler (reinicia Kodi para un estado limpio)"
elif ((enable_rc != 0)); then
  fail "el módulo no se cargó (falta PS4MODULE loaded)"
fi
wait_for "Created -> Instances \(instance-created\)" 20 "${OUT}/instance.log" ||
  fail "no se creó la instancia PVR"
log "enable OK: módulo cargado e instancia creada"

log "deshabilitando ${ADDON}"
tty "rpc {\"jsonrpc\":\"2.0\",\"method\":\"Addons.SetAddonEnabled\",\"params\":{\"addonid\":\"${ADDON}\",\"enabled\":false},\"id\":93}" >/dev/null ||
  fail "RPC de disable falló"

if wait_for "PS4MODULE unloaded path=.*${ADDON//./\\.}" 30 "${OUT}/disable.log"; then
  log "disable OK: módulo descargado"
  grep -E "PS4MODULE (loaded|unloaded)|lifecycle|Destroying PVR client" "${OUT}/disable.log.new" >"${OUT}/evidence.log" || true
  log "PASS"
  exit 0
fi

capture "${OUT}/disable.log"
grep -E "PS4MODULE (loaded|unloaded)|lifecycle|Destroying PVR client|CAddonMgr" "${OUT}/disable.log.new" >"${OUT}/evidence.log" || true
fail "el módulo sigue cargado tras disable (RT-06); ver ${OUT}/evidence.log"
