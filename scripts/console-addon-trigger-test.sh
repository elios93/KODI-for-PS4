#!/usr/bin/env bash
#
# console-addon-trigger-test.sh — run a Python add-on trigger and verify it.
#
# Default target: script.ps4.addontest, a deterministic Python add-on that
# writes /data/kodi-ps4/addontest-ok.log with os.getpid(), sys.version,
# addon path and os.getcwd(). This exercises CPython, xbmcaddon/xbmcgui and
# the Python invoker, not just the ZIP/repository install.
#
# Usage:
#   ./scripts/console-addon-trigger-test.sh [addon-id] [timeout-seconds]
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
ADDON="${1:-script.ps4.addontest}"
TIMEOUT="${2:-60}"
STAMP="$(date +%Y%m%dT%H%M%S)"
OUT="${REPO_ROOT}/build/addon-trigger-${STAMP}"
RESULT="${DATA}/addontest-ok.log"

mkdir -p "$OUT"

log() { printf '\033[1;36m[trigger]\033[0m %s\n' "$*"; }
fail() {
  printf '\033[1;31m[trigger] FAIL:\033[0m %s\n' "$*" >&2
  exit 1
}
tty() { "${REPO_ROOT}/scripts/ps4-tty.sh" --no-upload --timeout 60 --quiet "$1"; }

"${REPO_ROOT}/scripts/ps4-tty.sh" --timeout 30 --quiet --ping >/dev/null 2>&1 ||
  fail "Kodi/TTY no responde; lanza Kodi antes de la prueba"

baseline_lines=$(curl -sS --max-time 30 "${FTP}${LOG}" | wc -l)
log "baseline ${baseline_lines} líneas; add-on ${ADDON}; evidencia en ${OUT}"

# Remove the marker from a previous run.
python3 - "$CONSOLE" "$CONSOLE_PORT" <<'PY' >/dev/null 2>&1 || true
import ftplib, sys
ftp = ftplib.FTP()
ftp.connect(sys.argv[1], int(sys.argv[2]), timeout=10)
ftp.login("anonymous", "anonymous")
ftp.set_pasv(True)
try:
    ftp.delete("/data/kodi-ps4/addontest-ok.log")
except Exception:
    pass
ftp.quit()
PY

log "ejecutando Addons.ExecuteAddon(${ADDON})"
start_ms=$(date +%s%3N)
tty "rpc {\"jsonrpc\":\"2.0\",\"method\":\"Addons.ExecuteAddon\",\"params\":{\"addonid\":\"${ADDON}\",\"wait\":false},\"id\":8}" \
  >"${OUT}/run.log" 2>&1 || true

found=0
for _ in $(seq 1 "$TIMEOUT"); do
  if curl -sS --max-time 10 "${FTP}${RESULT}" -o "${OUT}/addontest-ok.log" 2>/dev/null; then
    found=1
    break
  fi
  sleep 1
done
end_ms=$(date +%s%3N)

if ((found == 0)); then
  curl -sS --max-time 30 "${FTP}${LOG}" -o "${OUT}/kodi.log" 2>/dev/null || true
  tail -60 "${OUT}/kodi.log" | grep -E "CPython|${ADDON}|python|ERROR" >"${OUT}/trigger-timeout.log" || true
  fail "el add-on no escribió ${RESULT} en ${TIMEOUT}s; ver ${OUT}"
fi

log "resultado en $((end_ms - start_ms)) ms"
cat "${OUT}/addontest-ok.log"
grep -q "PS4 addon test OK" "${OUT}/addontest-ok.log" ||
  fail "el resultado no contiene 'PS4 addon test OK'"
grep -q "cwd=" "${OUT}/addontest-ok.log" ||
  fail "el resultado no contiene cwd="

# Collect the log window and check for runtime failures.
curl -sS --max-time 30 "${FTP}${LOG}" -o "${OUT}/kodi-after.log" || fail "no se pudo leer kodi.log"
lines=$(wc -l <"${OUT}/kodi-after.log")
((lines >= baseline_lines)) || fail "kodi.log rotó durante la prueba"
tail -n +$((baseline_lines + 1)) "${OUT}/kodi-after.log" >"${OUT}/kodi-new.log"
grep -nE "alloc-fail|bad_alloc|SIGSEGV|terminate called|CPython.*(error|failed)|${ADDON}.*error" \
  "${OUT}/kodi-new.log" >"${OUT}/failures.log" || true
if [[ -s "${OUT}/failures.log" ]]; then
  cat "${OUT}/failures.log" >&2
  fail "hay fallos en el log del trigger; ver ${OUT}"
fi

if curl -sf --max-time 20 "${FTP}${CRASH}" -o "${OUT}/crash.log"; then
  [[ -s "${OUT}/crash.log" ]] && fail "crash.log tiene contenido; ver ${OUT}"
fi

"${REPO_ROOT}/scripts/ps4-tty.sh" --no-upload --timeout 30 --quiet --ping >/dev/null 2>&1 ||
  fail "JSON-RPC no responde tras el trigger"

grep -E "CPython|${ADDON}|PS4 addon test" "${OUT}/kodi-new.log" >"${OUT}/evidence.log" || true
log "PASS: ${ADDON} ejecutado; evidencia en ${OUT}"
