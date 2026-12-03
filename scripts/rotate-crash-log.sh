#!/usr/bin/env bash
#
# rotate-crash-log.sh — archiva y rota manualmente /data/kodi-ps4/crash.log.
#
# La rotación normal la hace el runtime al arrancar: InstallPS4CrashHandler
# renombra crash.log a crash.log.old antes de abrir el descriptor nuevo. Este
# script es para archivar una copia con timestamp cuando Kodi está PARADO.
#
# Rotar en caliente es inseguro: el proceso en marcha mantiene abierto el
# descriptor antiguo, así que sus crashes siguen escribiendo en el fichero
# archivado y el log nuevo queda engañoso. Por eso se niega si el bridge está
# vivo; --force solo para diagnóstico consciente.
#
# Uso:
#   ./scripts/rotate-crash-log.sh            # Kodi parado
#   ./scripts/rotate-crash-log.sh --force    # rotación en caliente (no recomendada)
#
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ENV_FILE="${REPO_ROOT}/build/console.env"
if [[ -z "${CONSOLE:-}" && -f "$ENV_FILE" ]]; then
  CONSOLE="$(. "$ENV_FILE" && printf '%s' "${CONSOLE:-}")"
fi
CONSOLE="${CONSOLE:-192.0.2.11}"
CONSOLE_PORT="${CONSOLE_PORT:-2121}"
FTP="ftp://${CONSOLE}:${CONSOLE_PORT}"
DATA="/data/kodi-ps4"
STAMP="$(date +%Y%m%d-%H%M%S)"
ARCHIVE_DIR="${REPO_ROOT}/build/crash-archive"
LOCAL_ARCHIVE="${ARCHIVE_DIR}/crash-${STAMP}.log"
REMOTE_ARCHIVE="${DATA}/crash.log.${STAMP}"
FORCE=0

for arg in "$@"; do
  case "$arg" in
    --force) FORCE=1 ;;
    -h|--help) sed -n '2,25p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "unknown argument: $arg" >&2; exit 2 ;;
  esac
done

log() { printf '\033[1;36m[rotate]\033[0m %s\n' "$*"; }
ok() { printf '\033[1;32m[ ok ]\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33m[aviso]\033[0m %s\n' "$*" >&2; }
die() { printf '\033[1;31m[error]\033[0m %s\n' "$*" >&2; exit 1; }

ftp_reply() {
  local out
  out="$(timeout 60 curl -s -v "${FTP}${DATA}/" "$@" 2>&1)" || true
  grep -q "^< 250" <<<"$out"
}

bridge_age() {
  local header then now
  header="$(curl -sI --max-time 5 "${FTP}${DATA}/bridge-status.txt" 2>/dev/null |
    tr -d '\r' | awk -F': ' 'tolower($1)=="last-modified"{print $2}')"
  [[ -z "$header" ]] && { echo 999999; return; }
  then="$(date -d "$header" +%s 2>/dev/null || echo 0)"
  now="$(date +%s)"
  echo $((now - then))
}

if ! timeout 8 bash -c 'cat < /dev/null > "/dev/tcp/$1/$2"' _ "$CONSOLE" "$CONSOLE_PORT" 2>/dev/null; then
  die "la consola ${CONSOLE}:${CONSOLE_PORT} no responde"
fi

AGE="$(bridge_age)"
if ((AGE < 20)) && ((!FORCE)); then
  die "Kodi está corriendo (bridge age=${AGE}s); páralo antes de rotar. La rotación normal la hace el runtime al arrancar."
fi
((FORCE)) && warn "rotación en caliente: el proceso actual seguirá escribiendo en el archivado hasta reiniciar"

mkdir -p "$ARCHIVE_DIR"

log "descargando crash.log"
curl -s --max-time 120 -o "$LOCAL_ARCHIVE" "${FTP}${DATA}/crash.log" || die "no se pudo descargar crash.log"
[[ -s "$LOCAL_ARCHIVE" ]] || die "crash.log local vacío; no se rota"
SIZE="$(stat -c %s "$LOCAL_ARCHIVE")"
SHA="$(sha256sum "$LOCAL_ARCHIVE" | awk '{print $1}')"
ok "archivo local: ${LOCAL_ARCHIVE} (${SIZE} B, ${SHA:0:12}…)"

log "renombrando remoto a ${REMOTE_ARCHIVE}"
if ftp_reply -Q "RNFR ${DATA}/crash.log" -Q "RNTO ${REMOTE_ARCHIVE}"; then
  ok "renombrado"
else
  die "RNFR/RNTO falló; no se toca crash.log"
fi

# El path ya está libre; crear un fichero vacío nuevo.
: >"${ARCHIVE_DIR}/empty"
if curl -s --max-time 30 -T "${ARCHIVE_DIR}/empty" "${FTP}${DATA}/crash.log"; then
  ok "crash.log nuevo creado (0 B)"
else
  die "no se pudo crear crash.log vacío"
fi
rm -f "${ARCHIVE_DIR}/empty"

log "verificando"
REMOTE_SIZE="$(curl -sI --max-time 20 "${FTP}${REMOTE_ARCHIVE}" | tr -d '\r' | awk -F': ' 'tolower($1)=="content-length"{print $2}')"
NEW_SIZE="$(curl -sI --max-time 20 "${FTP}${DATA}/crash.log" | tr -d '\r' | awk -F': ' 'tolower($1)=="content-length"{print $2}')"
printf '  %-40s %s B\n' "crash.log" "${NEW_SIZE:-?}"
printf '  %-40s %s B\n' "crash.log.${STAMP}" "${REMOTE_SIZE:-?}"

if ((FORCE)); then
  warn "reinicia Kodi para que abra el crash.log nuevo; el proceso actual conserva el descriptor archivado"
else
  warn "Kodi está parado; el próximo arranque abrirá el crash.log nuevo"
fi

log "hecho: ${LOCAL_ARCHIVE}"
