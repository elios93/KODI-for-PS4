#!/usr/bin/env bash
#
# console-hang-stop-select.sh — reproduce the Stop → Select → Stop hang.
#
# Requires a video already playing (PVR channel or video).  The script uses
# Kodi's JSON-RPC TCP service (:9090), which stays alive when the GUI/player
# main thread is blocked, so it can detect the HANG-03 failure even when the
# TTY worker is gone.
#
# Usage:
#   ./scripts/console-hang-stop-select.sh [--keep]
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ENV_FILE="${REPO_ROOT}/build/console.env"
if [[ -z "${CONSOLE:-}" && -f "$ENV_FILE" ]]; then
  # shellcheck disable=SC1090
  CONSOLE="$(. "$ENV_FILE" && printf '%s' "${CONSOLE:-}")"
fi
CONSOLE="${CONSOLE:-192.0.2.11}"
JSONRPC_TIMEOUT="${JSONRPC_TIMEOUT:-30}"
export CONSOLE JSONRPC_TIMEOUT
RPC="${REPO_ROOT}/scripts/console-jsonrpc.py"
STAMP="$(date +%Y%m%d-%H%M%S)"
OUT="${REPO_ROOT}/build/hang-stop-select-${STAMP}.log"

log() { printf '\033[1;36m[hang]\033[0m %s\n' "$*"; }
fail() { printf '\033[1;31m[hang]\033[0m %s\n' "$*" >&2; exit 1; }

player_count() {
  python3 -c 'import json,sys; print(len(json.load(sys.stdin).get("result", [])))' <<<"$1"
}

player_id() {
  python3 -c 'import json,sys; a=json.load(sys.stdin).get("result", []); print(a[0]["playerid"] if a else -1)' <<<"$1"
}

active="$("$RPC" Player.GetActivePlayers)"
count="$(player_count "$active")"
if [[ "$count" -eq 0 ]]; then
  fail "no hay ningún vídeo activo; abre un canal y vuelve a ejecutar"
fi
pid="$(player_id "$active")"
log "player activo id=${pid}; Stop inicial"

"$RPC" Player.Stop "{\"playerid\":${pid}}" >/dev/null
sleep 2
active="$("$RPC" Player.GetActivePlayers)"
if [[ "$(player_count "$active")" -ne 0 ]]; then
  log "el primer Stop ya dejó el player activo: HANG-03"
  echo "$active" >"$OUT"
  exit 1
fi

log "Stop OK; Select sobre Home/PVR"
"$RPC" Input.Select >/dev/null
sleep 4

active="$("$RPC" Player.GetActivePlayers)"
count="$(player_count "$active")"
if [[ "$count" -eq 0 ]]; then
  fail "Select no arrancó ningún player; repite desde el canal PVR"
fi
pid="$(player_id "$active")"
log "segundo player id=${pid}; Stop final"

"$RPC" Player.Stop "{\"playerid\":${pid}}" >/dev/null
sleep 2
active="$("$RPC" Player.GetActivePlayers)"
if [[ "$(player_count "$active")" -ne 0 ]]; then
  {
    echo "HANG-03 reproduced at ${STAMP}"
    echo "active after final Stop: ${active}"
    echo "GUI: $("$RPC" GUI.GetProperties '{"properties":["currentwindow","fullscreen"]}')"
    echo "props: $("$RPC" Player.GetProperties "{\"playerid\":${pid},\"properties\":[\"speed\",\"time\",\"totaltime\",\"percentage\"]}")"
  } | tee "$OUT"
  log "fallo: Player.Stop devuelve OK pero el player sigue activo"
  if [[ -x "${REPO_ROOT}/scripts/console-thread-state.sh" ]]; then
    log "capturando thread-state"
    "${REPO_ROOT}/scripts/console-thread-state.sh" "${REPO_ROOT}/build/thread-state-hang-${STAMP}.log" || true
  fi
  exit 1
fi

log "PASS: Stop + Select + Stop vuelve a Home sin bloqueo"
echo "PASS at ${STAMP}" >"$OUT"
