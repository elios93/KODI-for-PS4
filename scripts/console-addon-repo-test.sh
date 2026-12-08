#!/usr/bin/env bash
#
# console-addon-repo-test.sh — install a Python add-on from repository.xbmc.org.
#
# Verifies the runtime repository path end to end: TTY reachable, repository
# catalog loads, InstallAddon resolves/downloads the add-on, the install job
# finishes without alloc-fail/crash, and the add-on is reported as installed.
#
# Usage:
#   ./scripts/console-addon-repo-test.sh [addon-id]
#
# Default: script.module.pysocks (small Python module from the Kodi repo).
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
ADDON="${1:-script.module.pysocks}"
STAMP="$(date +%Y%m%dT%H%M%S)"
OUT="${REPO_ROOT}/build/addon-repo-${STAMP}"

mkdir -p "$OUT"

log() { printf '\033[1;36m[addon]\033[0m %s\n' "$*"; }
fail() {
  printf '\033[1;31m[addon] FAIL:\033[0m %s\n' "$*" >&2
  exit 1
}
tty() { "${REPO_ROOT}/scripts/ps4-tty.sh" --no-upload --timeout 60 --quiet "$1"; }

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
    sleep 2
  done
  return 1
}

"${REPO_ROOT}/scripts/ps4-tty.sh" --timeout 30 --quiet --ping >/dev/null 2>&1 ||
  fail "Kodi/TTY no responde; lanza Kodi antes de la prueba"

baseline_lines=$(curl -sS --max-time 30 "${FTP}${LOG}" | wc -l)
log "baseline ${baseline_lines} líneas; add-on ${ADDON}; evidencia en ${OUT}"

log "actualizando repositorios"
tty "builtin UpdateAddonRepos" >/dev/null 2>&1 || true
sleep 3
capture "${OUT}/repos.log"
grep -E "CRepositoryUpdater|repository" "${OUT}/repos.log.new" >"${OUT}/repos-evidence.log" || true

log "instalando ${ADDON} desde repositorio"
tty "job builtin InstallAddon(${ADDON})" >"${OUT}/install-rpc.log" 2>&1 || true
cat "${OUT}/install-rpc.log" >>"${OUT}/install.log"

if ! wait_new "CAddonMgr: ${ADDON}.*successfully loaded|ADDONS:.*\\[${ADDON}\\]|Addon Manager: Found addon: '${ADDON}" 180 "${OUT}/install.log"; then
  capture "${OUT}/install-timeout.log"
  cp "${OUT}/install.log.new" "${OUT}/install-timeout.log.new" 2>/dev/null || true
  fail "no se vio la instalación de ${ADDON}; ver ${OUT}"
fi

# The install job is async; wait for the terminal log line or the absence of
# an install job for this add-on after a short settle.
sleep 5
capture "${OUT}/install-result.log"
if grep -Eq "CAddonInstallJob\\[${ADDON}\\].*(failed|error)|failed to (download|install).*${ADDON}" "${OUT}/install-result.log.new"; then
  fail "la instalación de ${ADDON} falló; ver ${OUT}/install-result.log.new"
fi
if grep -q "alloc-fail" "${OUT}/install-result.log.new"; then
  fail "alloc-fail durante la instalación de ${ADDON}; ver ${OUT}"
fi

log "consultando estado de ${ADDON}"
if [[ "${CHECK_DETAILS:-0}" == "1" ]]; then
  installed=0
  for attempt in 1 2 3 4 5 6; do
    if tty "rpc {\"jsonrpc\":\"2.0\",\"method\":\"Addons.GetAddonDetails\",\"params\":{\"addonid\":\"${ADDON}\",\"properties\":[\"name\",\"version\",\"enabled\",\"installed\"]},\"id\":7}" \
      >"${OUT}/details-${attempt}.log" 2>&1; then
      cp "${OUT}/details-${attempt}.log" "${OUT}/details.log"
      if grep -q '"installed": *true' "${OUT}/details.log"; then
        installed=1
        break
      fi
    fi
    log "detalles no disponibles todavía (intento ${attempt}); esperando"
    sleep 10
  done
  cat "${OUT}/details.log" 2>/dev/null || true

  if ((installed == 0)); then
    fail "${ADDON} no aparece como instalado tras los reintentos; ver ${OUT}"
  fi
else
  log "detalles omitidos (CHECK_DETAILS=0); la instalación se valida por el log"
fi

sleep 3
if curl -sf --max-time 20 "${FTP}${CRASH}" -o "${OUT}/crash.log"; then
  [[ -s "${OUT}/crash.log" ]] && fail "crash.log tiene contenido; ver ${OUT}"
fi

"${REPO_ROOT}/scripts/ps4-tty.sh" --no-upload --timeout 30 --quiet --ping >/dev/null 2>&1 ||
  fail "JSON-RPC no responde tras instalar ${ADDON}"

log "PASS: ${ADDON} instalado desde repositorio; evidencia en ${OUT}"
