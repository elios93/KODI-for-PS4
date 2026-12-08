#!/usr/bin/env bash
#
# console-crash05-inflight-test.sh — CRASH-05 with a deterministic in-flight
# disable.
#
# The normal `tty rpc Addons.SetAddonEnabled` path can take longer than the
# add-on playlist, so the disable lands after `ConnectionEstablished` and does
# not exercise the connection-thread race.  This test schedules the disable
# from a timer thread in the service interpreter while the playlist is still
# loading, then checks that CPVRClient::Destroy waited for the connection
# attempt and unloaded the module without a crash.
#
# Usage: ./scripts/console-crash05-inflight-test.sh [delay] [cycles]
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
CRASH="${DATA}/crash.log"
ADDON="pvr.iptvsimple"
# The timer is scheduled before the enable command because the TTY bridge can
# take seconds to deliver the later command.  With the 370-channel playlist
# (~11 s) and the delay above, the disable lands during ConnectionEstablished.
DELAY="${1:-20}"
CYCLES="${2:-1}"
STAMP="$(date +%Y%m%dT%H%M%S)"
OUT="${REPO_ROOT}/build/crash05-inflight-${STAMP}"

mkdir -p "$OUT"

log() { printf '\033[1;36m[crash05-inflight]\033[0m %s\n' "$*"; }
fail() {
  printf '\033[1;31m[crash05-inflight] FAIL:\033[0m %s\n' "$*" >&2
  exit 1
}
tty() { "${REPO_ROOT}/scripts/ps4-tty.sh" --no-upload --timeout 30 --quiet "$1"; }
rpc() {
  local method="$1" params="$2" id="$3"
  tty "rpc {\"jsonrpc\":\"2.0\",\"method\":\"${method}\",\"params\":${params},\"id\":${id}}"
}
enable_addon() { rpc "Addons.SetAddonEnabled" "{\"addonid\":\"${ADDON}\",\"enabled\":true}" 90; }
disable_json="{\"jsonrpc\":\"2.0\",\"method\":\"Addons.SetAddonEnabled\",\"params\":{\"addonid\":\"${ADDON}\",\"enabled\":false},\"id\":99}"

"${REPO_ROOT}/scripts/ps4-tty.sh" --timeout 30 --quiet --ping >/dev/null 2>&1 ||
  fail "Kodi/TTY no responde"

fetch_log() { curl -sS --max-time 30 "${FTP}${LOG}" -o "$1" || fail "no se pudo leer kodi.log"; }
baseline_lines=0
capture_new() {
  local dest="$1"
  fetch_log "$dest"
  tail -n +$((baseline_lines + 1)) "$dest" >"${dest}.new"
}
wait_new() {
  local pattern="$1" seconds="$2" dest="$3"
  local deadline=$((SECONDS + seconds))
  while ((SECONDS < deadline)); do
    capture_new "$dest" || return 1
    if grep -Eq "$pattern" "${dest}.new"; then
      return 0
    fi
    sleep 1
  done
  return 1
}
ping_ok() { rpc "JSONRPC.Ping" "{}" 100 >/dev/null 2>&1; }

for ((cycle = 1; cycle <= CYCLES; cycle++)); do
  tag="cycle-${cycle}"
  log "${tag}: normalizando"
  tty "rpc ${disable_json}" >/dev/null 2>&1 || true
  sleep 3
  baseline_lines=$(curl -sS --max-time 30 "${FTP}${LOG}" | wc -l)

  log "${tag}: programando disable en ${DELAY}s (antes del enable)"
  tty "later ${DELAY} rpc ${disable_json}" >/dev/null ||
    fail "no se pudo programar el disable"

  log "${tag}: enable en job (sin esperar la respuesta)"
  tty "job rpc {\"jsonrpc\":\"2.0\",\"method\":\"Addons.SetAddonEnabled\",\"params\":{\"addonid\":\"${ADDON}\",\"enabled\":true},\"id\":90}" >/dev/null ||
    fail "no se pudo lanzar el enable"

  wait_new "PS4MODULE loaded path=.*${ADDON//./\\.}" 40 "${OUT}/${tag}-enable.log" ||
    fail "el módulo no se cargó"
  wait_new "PVR Manager: Starting" 20 "${OUT}/${tag}-phase.log" ||
    fail "no llegó PVR Manager: Starting"

  if ! wait_new "PS4MODULE unloaded path=.*${ADDON//./\\.}" 60 "${OUT}/${tag}-disable.log"; then
    capture_new "${OUT}/${tag}-final.log"
    curl -s --max-time 20 "${FTP}${CRASH}" -o "${OUT}/${tag}-crash.log" 2>/dev/null || true
    fail "el módulo no se descargó; Kodi puede haber caído; ver ${OUT}"
  fi

  capture_new "${OUT}/${tag}-final.log"
  grep -q "Waiting for the add-on connection attempt" "${OUT}/${tag}-final.log.new" ||
    fail "no se ejerció la espera de conexión (el disable llegó tarde); reduce el delay"
  grep -q "Destroyed PVR add-on instance" "${OUT}/${tag}-final.log.new" ||
    fail "no aparece Destroyed PVR add-on instance"

  if curl -sf --max-time 20 "${FTP}${CRASH}" -o "${OUT}/${tag}-crash.log"; then
    [[ -s "${OUT}/${tag}-crash.log" ]] && fail "crash.log tiene contenido"
  fi
  rm -f "${OUT}/${tag}-crash.log"

  ping_ok || fail "JSON-RPC no responde tras ${tag}"
  grep -E "PVR Manager: (Starting|Started|Start aborted|Stopping|Stopped)|Destroying PVR add-on instance|Destroyed PVR add-on instance|PS4MODULE (loaded|unloaded)|Waiting for the add-on connection attempt|ConnectionEstablished|LoadPlayList" \
    "${OUT}/${tag}-final.log.new" >"${OUT}/${tag}-evidence.log" || true
  log "PASS ${tag}"
done

log "TODO PASS; evidencia en ${OUT}"
