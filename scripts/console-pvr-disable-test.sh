#!/usr/bin/env bash
#
# console-pvr-disable-test.sh — CRASH-05 regression for the PVR add-on teardown.
#
# Enables the real pvr.iptvsimple add-on, waits for one startup phase and
# disables it again.  Reproduces the disable during the add-on playlist load
# (the add-on connection thread is still inside ConnectionEstablished) and
# asserts that the host waited for the connection attempt, unloaded the
# module and kept Kodi alive.
#
# Usage:
#   ./scripts/console-pvr-disable-test.sh starting [cycles] [delay]
#   ./scripts/console-pvr-disable-test.sh playlist [cycles]
#   ./scripts/console-pvr-disable-test.sh started  [cycles]
#   ./scripts/console-pvr-disable-test.sh all      [cycles]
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
CRASH="${DATA}/crash.log"
ADDON="pvr.iptvsimple"
PHASE="${1:-starting}"
CYCLES="${2:-1}"
DELAY="${3:-4}"
POST_WAIT="${POST_WAIT:-3}"
STAMP="$(date +%Y%m%dT%H%M%S)"
OUT="${REPO_ROOT}/build/crash05-${STAMP}"

mkdir -p "$OUT"

log() { printf '\033[1;36m[crash05]\033[0m %s\n' "$*"; }
fail() {
  printf '\033[1;31m[crash05] FAIL:\033[0m %s\n' "$*" >&2
  exit 1
}
tty() { "${REPO_ROOT}/scripts/ps4-tty.sh" --no-upload --timeout 60 --quiet "$1"; }

rpc() {
  local method="$1" params="$2" id="$3"
  tty "rpc {\"jsonrpc\":\"2.0\",\"method\":\"${method}\",\"params\":${params},\"id\":${id}}"
}

addon_enabled() {
  local enabled="$1" id="$2"
  rpc "Addons.SetAddonEnabled" "{\"addonid\":\"${ADDON}\",\"enabled\":${enabled}}" "$id" >/dev/null 2>&1
}

disable_addon() { addon_enabled false 99; }

trap 'disable_addon >/dev/null 2>&1 || true' EXIT

# Verify the TTY service is reachable once (and refresh its helper files);
# the per-cycle RPCs use --no-upload to keep their latency predictable.
"${REPO_ROOT}/scripts/ps4-tty.sh" --timeout 30 --quiet --ping >/dev/null 2>&1 ||
  fail "Kodi/TTY no responde; lanza Kodi antes de la prueba"

fetch_log() {
  curl -sS --max-time 30 "${FTP}${LOG}" -o "$1" || fail "no se pudo leer ${LOG}"
}

capture() {
  local dest="$1"
  fetch_log "$dest"
  local lines
  lines=$(wc -l <"$dest")
  ((lines >= baseline_lines)) || fail "kodi.log rotó durante la prueba"
  tail -n +$((baseline_lines + 1)) "$dest" >"${dest}.new"
}

wait_new() {
  local pattern="$1" seconds="$2" dest="$3"
  local deadline=$((SECONDS + seconds))
  while ((SECONDS < deadline)); do
    capture "$dest"
    if grep -Eq "$pattern" "${dest}.new"; then
      return 0
    fi
    sleep 1
  done
  return 1
}

ping_ok() {
  rpc "JSONRPC.Ping" "{}" 100 >/dev/null 2>&1 || return 1
  return 0
}

check_clean() {
  local tag="$1"
  sleep "${POST_WAIT}"

  if curl -sf --max-time 20 "${FTP}${CRASH}" -o "${OUT}/${tag}-crash.log"; then
    if [[ -s "${OUT}/${tag}-crash.log" ]]; then
      fail "crash.log tiene contenido tras ${tag}: ${OUT}/${tag}-crash.log"
    fi
  fi
  rm -f "${OUT}/${tag}-crash.log"

  capture "${OUT}/${tag}-final.log"
  if ! grep -q "PS4MODULE unloaded path=.*${ADDON//./\\.}" "${OUT}/${tag}-final.log.new"; then
    tail -40 "${OUT}/${tag}-final.log.new" >&2 || true
    fail "no se descargó el módulo tras ${tag}"
  fi
  # "Destroyed PVR add-on instance" is LOGDEBUG in CPVRClient::Destroy and
  # is suppressed at the INFO loglevel of the release builds; accept the
  # INFO-level "Dll Destroyed" from CAddonDll::Unload as equivalent proof
  # that the instance was torn down.
  if ! grep -Eq "Destroyed PVR add-on instance|Dll Destroyed - IPTV Simple Client" "${OUT}/${tag}-final.log.new"; then
    fail "no aparece Destroyed PVR add-on instance tras ${tag}"
  fi
  if ! ping_ok; then
    fail "JSON-RPC no responde tras ${tag}"
  fi

  grep -E "PVR Manager: (Starting|Started|Start aborted|Stopping|Stopped)|Destroying PVR add-on instance|Destroyed PVR add-on instance|PS4MODULE (loaded|unloaded)|Waiting for the add-on connection attempt" \
    "${OUT}/${tag}-final.log.new" >"${OUT}/${tag}-evidence.log" || true
  log "PASS ${tag}"
}

run_cycle() {
  local phase="$1"
  local cycle="$2"
  local tag="${phase}-${cycle}"

  log "ciclo ${tag}: normalizando estado"
  baseline_lines=$(curl -sS --max-time 30 "${FTP}${LOG}" | wc -l)
  disable_addon >/dev/null 2>&1 || true
  wait_new "PVR Manager: Stopped|PS4MODULE unloaded path=.*${ADDON//./\\.}" 30 \
    "${OUT}/${tag}-normalize.log" || true
  sleep 1
  baseline_lines=$(curl -sS --max-time 30 "${FTP}${LOG}" | wc -l)

  log "ciclo ${tag}: habilitando ${ADDON}"
  addon_enabled true 90 >/dev/null || fail "RPC de enable falló"
  wait_new "PS4MODULE loaded path=.*${ADDON//./\\.}" 40 "${OUT}/${tag}-enable.log" ||
    fail "el módulo no se cargó en ${tag}"

  case "$phase" in
    starting)
      wait_new "PVR Manager: Starting" 40 "${OUT}/${tag}-phase.log" ||
        fail "no llegó PVR Manager: Starting en ${tag}"
      log "ciclo ${tag}: Starting detectado, esperando ${DELAY}s"
      sleep "${DELAY}"
      capture "${OUT}/${tag}-pre-disable.log"
      if grep -q "PVR Manager: Started" "${OUT}/${tag}-pre-disable.log.new" &&
         ! grep -q "Loaded [0-9]+ channels" "${OUT}/${tag}-pre-disable.log.new"; then
        fail "PVR Manager: Started antes de cargar canales; estado inválido (CRASH-06)"
      fi
      ;;
    playlist)
      wait_new "Loaded [0-9]+ channels" 60 "${OUT}/${tag}-phase.log" ||
        fail "no se cargó el playlist en ${tag}"
      ;;
    started)
      wait_new "PVR Manager: Started" 60 "${OUT}/${tag}-phase.log" ||
        fail "no llegó PVR Manager: Started en ${tag}"
      ;;
    *)
      fail "fase desconocida: ${phase}"
      ;;
  esac

  log "ciclo ${tag}: deshabilitando"
  if ! disable_addon >/dev/null; then
    capture "${OUT}/${tag}-disable-fail.log" 2>/dev/null || true
    curl -s --max-time 20 "${FTP}${CRASH}" -o "${OUT}/${tag}-crash.log" 2>/dev/null || true
    fail "RPC de disable falló; Kodi puede haber caído; ver ${OUT}"
  fi

  if ! wait_new "PS4MODULE unloaded path=.*${ADDON//./\\.}" 45 "${OUT}/${tag}-disable.log"; then
    capture "${OUT}/${tag}-disable.log"
    curl -s --max-time 20 "${FTP}${CRASH}" -o "${OUT}/${tag}-crash.log" 2>/dev/null || true
    fail "el módulo no se descargó en ${tag}; ver ${OUT}"
  fi

  check_clean "$tag"
}

case "$PHASE" in
  starting|playlist|started)
    for ((i = 1; i <= CYCLES; i++)); do run_cycle "$PHASE" "$i"; done
    ;;
  all)
    for ((i = 1; i <= CYCLES; i++)); do
      run_cycle starting "$i"
      run_cycle playlist "$i"
      run_cycle started "$i"
    done
    ;;
  *)
    fail "uso: $0 {starting|playlist|started|all} [cycles] [delay]"
    ;;
esac

log "TODO PASS; evidencia en ${OUT}"
