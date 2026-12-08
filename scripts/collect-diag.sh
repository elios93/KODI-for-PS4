#!/usr/bin/env bash
#
# collect-diag.sh — Pull every diagnostic artifact from the console into one
# timestamped bundle with a manifest, so several problems can be analysed
# from the same snapshot.
#
# Usage:
#   ./scripts/collect-diag.sh [output-dir]
#
# Environment:
#   CONSOLE       console IP (default: build/console.env CONSOLE, else TEST-NET)
#   CONSOLE_PORT  FTP port (default 2121)
#   KLOG_PORT     klog TCP port on the tunnel (default 13232, empty to skip)
#
# The bundle contains: kodi.log, crash.log, ram.log, mem.log, diag.log,
# diag-ring-last.txt, diag-out.txt, app.json, the marker state, the newest
# PS4 coredump and, when the tunnel is up, the klog ring.  MANIFEST.txt
# records sizes, hashes and the build line so a report can be matched to a
# package without guessing.
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ENV_FILE="${REPO_ROOT}/build/console.env"
if [[ -z "${CONSOLE:-}" && -f "$ENV_FILE" ]]; then
  # shellcheck disable=SC1090
  CONSOLE="$(. "$ENV_FILE" && printf '%s' "${CONSOLE:-}")"
fi
CONSOLE="${CONSOLE:-192.0.2.11}"
CONSOLE_PORT="${CONSOLE_PORT:-2121}"
KLOG_PORT="${KLOG_PORT:-13232}"
FTP="ftp://${CONSOLE}:${CONSOLE_PORT}"
STAMP="$(date +%Y%m%d-%H%M%S)"
OUT="${1:-${REPO_ROOT}/build/diag-${STAMP}}"

log() { printf '\033[1;36m[diag]\033[0m %s\n' "$*"; }
ok()  { printf '\033[1;32m[ ok ]\033[0m %s\n' "$*"; }

mkdir -p "$OUT"
MANIFEST="${OUT}/MANIFEST.txt"

fetch() {
  local remote="$1" local_name="$2"
  if curl -s --max-time 60 -o "${OUT}/${local_name}" "${FTP}${remote}" 2>/dev/null &&
     [[ -s "${OUT}/${local_name}" ]]; then
    return 0
  fi
  rm -f "${OUT}/${local_name}"
  return 1
}

log "consola ${CONSOLE}:${CONSOLE_PORT} -> ${OUT}"

for file in crash.log ram.log mem.log diag.log diag-ring-last.txt diag-out.txt \
            glshim-shim.log thread.log thread-state.log perf.log boot-trace.log; do
  fetch "/data/kodi-ps4/${file}" "${file}" && ok "${file}" || log "sin ${file}"
done

for config in mem-policy.conf owner-limits.conf; do
  fetch "/data/kodi-ps4/${config}" "${config}" && ok "${config}" || log "sin ${config}"
done

fetch "/data/kodi-ps4/.kodi/temp/kodi.log" "kodi.log" && ok "kodi.log" || log "sin kodi.log"
fetch "/user/app/FGNM00012/app.json" "app.json" && ok "app.json" || log "sin app.json"
fetch "/user/app/FGNM00012/app.xml" "app.xml" || true

# Markers: presence is part of the state (heap, stats, bulk, mem-canary).
# Zero-byte marker files fail a RETR on some FTP servers, so list the
# directory once and match names.
MARKER_LIST="$(curl -s --max-time 20 "${FTP}/data/kodi-ps4/" 2>/dev/null)"
{
  for marker in ram-heap ram-stats bulk-auto mem-canary safety alloc-trace ram-arena-max-mb; do
    if grep -q " ${marker}$" <<<"$MARKER_LIST"; then
      printf '%s=present\n' "$marker"
    else
      printf '%s=absent\n' "$marker"
    fi
  done
  if grep -q " diag-level$" <<<"$MARKER_LIST"; then
    printf 'diag-level='
    curl -s --max-time 10 "${FTP}/data/kodi-ps4/diag-level" 2>/dev/null | head -c 16
    printf '\n'
  else
    printf 'diag-level=absent\n'
  fi
} > "${OUT}/markers.txt"

# Newest PS4 coredump (the Crash Reporter deletes them, so grab it early).
COREDUMPS="$(curl -s --max-time 20 "${FTP}/user/data/sce_coredumps/" 2>/dev/null |
  awk '$NF ~ /^FGNM00012_/ {print $NF}' | sort | tail -1)"
if [[ -n "$COREDUMPS" ]]; then
  mkdir -p "${OUT}/coredump"
  for part in report.log orbiscore-report.orbisstate orbiscore-systemcrash.orbisstate; do
    curl -s --max-time 60 -o "${OUT}/coredump/${part}" \
      "${FTP}/user/data/sce_coredumps/${COREDUMPS}/${part}" 2>/dev/null || true
  done
  curl -s --max-time 120 -o "${OUT}/coredump/${COREDUMPS}.sorbisdmp" \
    "${FTP}/user/data/sce_coredumps/${COREDUMPS}/${COREDUMPS}.sorbisdmp" 2>/dev/null || true
  ok "coredump ${COREDUMPS}"
else
  log "sin coredump"
fi

# klog ring: only when the PC -> RPi3 tunnel is up.
if [[ -n "$KLOG_PORT" ]] && timeout 3 bash -c "exec 3<>/dev/tcp/127.0.0.1/${KLOG_PORT}" 2>/dev/null; then
  timeout 8 bash -c "cat < /dev/tcp/127.0.0.1/${KLOG_PORT}" 2>/dev/null > "${OUT}/klog.txt" || true
  [[ -s "${OUT}/klog.txt" ]] && ok "klog.txt" || log "klog vacío"
else
  log "klog no disponible (túnel cerrado)"
fi

{
  echo "bundle=${STAMP}"
  echo "console=${CONSOLE}:${CONSOLE_PORT}"
  echo "host=$(hostname)"
  echo "date=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
  echo "--- build"
  grep -a -m1 "Starting Kodi" "${OUT}/kodi.log" 2>/dev/null || echo "kodi.log missing"
  grep -a -m1 "cat=diag evt=session" "${OUT}/diag.log" 2>/dev/null || true
  echo "--- files"
  (cd "$OUT" && find . -type f ! -name MANIFEST.txt -printf '%10s  %p\n' | sort -k2)
  echo "--- sha256"
  (cd "$OUT" && find . -type f ! -name MANIFEST.txt -print0 | sort -z |
    xargs -0 -r sha256sum)
} > "$MANIFEST" 2>/dev/null

ok "bundle listo: ${OUT}"
log "MANIFEST: ${MANIFEST}"
