#!/usr/bin/env bash
#
# ps4-tty.sh — robust one-shot shell and job runner for the PS4.
#
# The console has no fork/exec.  Commands travel over FTP and are executed by
# the service.ps4.heartbeat interpreter, which writes a framed result.  This
# client never uses Kodi's single RunScript slot unless the caller explicitly
# asks for --fallback: starting tty.py while another RunScript is active kills
# that script (seen with the 2026-12-02 add-on de juego monitor).
#
# Usage:
#   ./scripts/ps4-tty.sh 'uname -a'
#   ./scripts/ps4-tty.sh 'py 1+1' 12
#   ./scripts/ps4-tty.sh --ping
#   ./scripts/ps4-tty.sh --status
#   ./scripts/ps4-tty.sh --job 'py import time; time.sleep(20); print("done")'
#   ./scripts/ps4-tty.sh --jobs
#   ./scripts/ps4-tty.sh --job-status <id>
#   ./scripts/ps4-tty.sh --job-log <id> [lines]
#   ./scripts/ps4-tty.sh --wait <id> [seconds]
#   ./scripts/ps4-tty.sh --cancel <id>
#   ./scripts/ps4-tty.sh --repl
#   ./scripts/ps4-tty.sh --runscript /data/kodi-ps4/test.py
#   ./scripts/ps4-tty.sh --input Select
#   ./scripts/ps4-tty.sh --dismiss
#   ./scripts/ps4-tty.sh --screenshot
#   ./scripts/ps4-tty.sh --klog 20
#
# Options:
#   --timeout N     seconds to wait for a command result (default 12)
#   --no-upload     do not re-upload tty_ops.py/tty.py (faster)
#   --fallback      if the service does not answer, run tty.py via RunScript.
#                   This kills any other RunScript and is NOT the default.
#   --check         exit with the remote rc (0/1/124/...)
#   --quiet         suppress transport notes
#
# Environment: CONSOLE, CONSOLE_PORT (2121), KLOG_PORT (13232),
#              TTY_SYNC_TIMEOUT (passed to tty_ops, default 6s).
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ENV_FILE="${REPO_ROOT}/build/console.env"
if [[ -z "${CONSOLE:-}" && -f "$ENV_FILE" ]]; then
  CONSOLE="$(. "$ENV_FILE" && printf '%s' "${CONSOLE:-}")"
fi
CONSOLE="${CONSOLE:-192.0.2.11}"
CONSOLE_PORT="${CONSOLE_PORT:-2121}"
KLOG_PORT="${KLOG_PORT:-13232}"
FTP="ftp://${CONSOLE}:${CONSOLE_PORT}"
DATA="/data/kodi-ps4"
SERVICE_DIR="${DATA}/.kodi/addons/service.ps4.heartbeat"
TTY_OPS_LOCAL="${REPO_ROOT}/port/diag/console/tty_ops.py"
TTY_PY_LOCAL="${REPO_ROOT}/port/diag/console/tty.py"
TTY_WORKER_LOCAL="${REPO_ROOT}/port/diag/console/tty_worker.py"
TTY_SERVICE_LOCAL="${REPO_ROOT}/port/diag/console/service.py"
LOCK_FILE="${TMPDIR:-/tmp}/ps4-tty.lock"

WAIT=12
FALLBACK=0
NO_UPLOAD=0
CHECK_RC=0
QUIET=0

die() { printf '\033[1;31m[tty]\033[0m %s\n' "$*" >&2; exit 1; }
warn() { printf '\033[1;33m[tty]\033[0m %s\n' "$*" >&2; }
note() { ((QUIET)) || printf '\033[1;36m[tty]\033[0m %s\n' "$*" >&2; }

usage() {
  sed -n '2,45p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
}

bridge_age() {
  local header
  header="$(curl -s --max-time 5 -I "${FTP}${DATA}/bridge-status.txt" 2>/dev/null |
    tr -d '\r' | awk -F': ' 'tolower($1)=="last-modified"{print $2}')"
  [[ -z "$header" ]] && { echo 999999; return; }
  local then now
  then="$(date -d "$header" +%s 2>/dev/null || echo 0)"
  now="$(date +%s)"
  echo $((now - then))
}

show_status() {
  local age
  age="$(bridge_age)"
  printf 'console=%s bridge_age=%ss\n' "$CONSOLE" "$age"
  if ((age > 20)); then
    printf 'bridge=stale (Kodi caído, servicio bloqueado o reiniciando)\n'
  else
    printf 'bridge=alive\n'
  fi
  printf 'status=%s\n' "$(curl -s --max-time 5 "${FTP}${DATA}/bridge-status.txt" 2>/dev/null)"
  local list
  list="$(curl -s --max-time 10 "${FTP}${DATA}/" 2>/dev/null)"
  for marker in ram-heap ram-stats bulk-auto mem-canary diag-level; do
    if grep -q " ${marker}$" <<<"$list"; then printf '%s=present\n' "$marker"; else printf '%s=absent\n' "$marker"; fi
  done
  printf 'service_version=%s\n' "$(curl -s --max-time 5 "${FTP}${DATA}/service-version.txt" 2>/dev/null)"
  printf 'tty_ops=%s\n' "$(curl -s --max-time 5 "${FTP}${SERVICE_DIR}/tty_ops.py" 2>/dev/null | sha256sum | cut -c1-12)"
  printf 'busy=%s\n' "$(curl -s --max-time 5 "${FTP}${DATA}/tty-busy.txt" 2>/dev/null)"
  printf 'last_ack=%s\n' "$(curl -s --max-time 5 "${FTP}${DATA}/tty-ack.txt" 2>/dev/null)"
  printf 'worker=%s\n' "$(curl -s --max-time 5 "${FTP}${DATA}/tty-worker.txt" 2>/dev/null)"
}

klog_tail() {
  local lines="${1:-20}"
  timeout 8 bash -c "cat < /dev/tcp/127.0.0.1/${KLOG_PORT}" 2>/dev/null | tail -n "$lines"
}

lock_console() {
  if command -v flock >/dev/null 2>&1; then
    exec 9>"${LOCK_FILE}"
    flock -w 30 9 || die "otro ps4-tty en curso (lock ${LOCK_FILE})"
  fi
}

sha_local() { sha256sum "$1" | awk '{print $1}'; }
sha_remote() {
  curl -s --max-time 10 "${FTP}$1" 2>/dev/null | sha256sum | awk '{print $1}'
}

upload_if_changed() {
  local local_file="$1" remote="$2"
  ((NO_UPLOAD)) && return 0
  local l r
  l="$(sha_local "$local_file")"
  r="$(sha_remote "$remote")"
  if [[ "$l" != "$r" ]]; then
    curl -s --max-time 20 -T "$local_file" "${FTP}${remote}" || return 1
    note "subido ${remote}"
  fi
  return 0
}

sync_tty() {
  upload_if_changed "$TTY_OPS_LOCAL" "${SERVICE_DIR}/tty_ops.py" || return 1
  upload_if_changed "$TTY_SERVICE_LOCAL" "${SERVICE_DIR}/service.py" || return 1
  upload_if_changed "$TTY_OPS_LOCAL" "${DATA}/tty_ops.py" || return 1
  upload_if_changed "$TTY_PY_LOCAL" "${DATA}/tty.py" || return 1
  upload_if_changed "$TTY_WORKER_LOCAL" "${DATA}/tty_worker.py" || return 1
  return 0
}

new_token() { printf 'tty%s-%s-%s' "$$" "$(date +%s)" "$RANDOM"; }

extract() { sed -n "s/^$1=//p" | head -1; }

send_tty() {
  local command="$1" wait="${2:-$WAIT}"
  ((wait < 3)) && wait=3
  local token framed work body deadline attempt
  token="$(new_token)"
  framed="${command} # ${token}"
  work="$(mktemp -d "${TMPDIR:-/tmp}/ps4-tty.XXXXXX")"
  printf '%s' "$framed" > "$work/tty-cmd.txt"
  printf 'tty %s' "$framed" > "$work/bridge-cmd.txt"

  curl -s --max-time 20 -T "$work/tty-cmd.txt" "${FTP}${DATA}/tty-cmd.txt" || {
    rm -rf "$work"
    die "no se pudo subir tty-cmd.txt"
  }
  sync_tty || {
    rm -rf "$work"
    die "no se pudo sincronizar tty_ops.py/tty.py"
  }

  for attempt in 1 2; do
    curl -s --max-time 20 -T "$work/bridge-cmd.txt" "${FTP}${DATA}/bridge-cmd.txt" || {
      warn "fallo subiendo bridge-cmd.txt (intento ${attempt})"
      sleep 1
      continue
    }
    deadline=$((SECONDS + wait))
    while ((SECONDS < deadline)); do
      body="$(curl -s --max-time 10 "${FTP}${DATA}/tty-out.txt" 2>/dev/null)"
      if [[ "$body" == *"$token"* ]]; then
        printf '%s\n' "$body"
        rm -rf "$work"
        return 0
      fi
      sleep 0.5
    done
    warn "sin respuesta para ${token} (intento ${attempt})"
  done

  if ((FALLBACK)); then
    warn "--fallback: RunScript(tty.py) puede matar el script que esté en curso"
    printf 'builtin RunScript(/data/kodi-ps4/tty.py,%s)' "$token" > "$work/bridge-cmd.txt"
    curl -s --max-time 20 -T "$work/bridge-cmd.txt" "${FTP}${DATA}/bridge-cmd.txt" || true
    deadline=$((SECONDS + wait))
    while ((SECONDS < deadline)); do
      body="$(curl -s --max-time 10 "${FTP}${DATA}/tty-out.txt" 2>/dev/null)"
      if [[ "$body" == *"$token"* ]]; then
        printf '%s\n' "$body"
        rm -rf "$work"
        return 0
      fi
      sleep 0.5
    done
  fi

  rm -rf "$work"
  die "sin respuesta en ${wait}s; servicio ocupado o caído (no se usa fallback por defecto)"
}

cmd_repl() {
  local line code body
  printf 'Kodi PS4 TTY (py persistente). :help, :quit; línea vacía ejecuta.\n'
  while true; do
    if [[ -n "$code" ]]; then printf '... '; else printf '>>> '; fi
    IFS= read -r line || break
    case "$line" in
      :quit|:exit|:q)
        break
        ;;
      :help)
        printf '%s\n' "Python normal; línea vacía ejecuta el bloque."
        printf '%s\n' ":py <code>   ejecuta una línea ya"
        printf '%s\n' ":raw <cmd>   comando del TTY (ls, cat, stat, rpc, ...)"
        printf '%s\n' ":quit        salir"
        continue
        ;;
      :py\ *)
        body="$(send_tty "py ${line#:py }" "$WAIT")" || continue
        printf '%s\n' "$body"
        continue
        ;;
      :raw\ *)
        body="$(send_tty "${line#:raw }" "$WAIT")" || continue
        printf '%s\n' "$body"
        continue
        ;;
    esac
    if [[ -z "$line" ]]; then
      [[ -z "$code" ]] && continue
      body="$(send_tty "py ${code}" "$WAIT")" || { code=""; continue; }
      printf '%s\n' "$body"
      code=""
    else
      code+="$line"$'\n'
    fi
  done
}

maybe_check_rc() {
  local body="$1" rc
  ((CHECK_RC)) || return 0
  rc="$(printf '%s\n' "$body" | extract rc)"
  [[ -n "$rc" ]] && exit "$rc"
}

wait_job() {
  local job="$1" timeout="${2:-60}" start body state
  [[ -n "$job" ]] || die "job id vacío"
  start=$SECONDS
  while ((SECONDS - start < timeout)); do
    body="$(send_tty "job-status ${job}" 10 2>/dev/null)" || { sleep 1; continue; }
    state="$(printf '%s\n' "$body" | sed -n 's/^ *"state": "\([^"]*\)".*/\1/p' | head -1)"
    if [[ -n "$state" && "$state" != "running" ]]; then
      printf '%s\n' "$body"
      return 0
    fi
    sleep 1
  done
  printf '%s\n' "${body:-}"
  warn "job ${job} sigue en running tras ${timeout}s"
}

start_job() {
  local command="$1" wait="${2:-$WAIT}" body job
  body="$(send_tty "job ${command}" "$wait")" || exit $?
  printf '%s\n' "$body"
  job="$(printf '%s\n' "$body" | extract job)"
  [[ -n "$job" ]] || die "el servicio no devolvió job id"
  printf '%s\n' "$job"
}

# ---------------------------------------------------------------------------

if [[ "${1:-}" == "--help" || "${1:-}" == "-h" ]]; then usage; exit 0; fi
if [[ "${1:-}" == "--status" ]]; then lock_console; show_status; exit 0; fi
if [[ "${1:-}" == "--klog" ]]; then lock_console; klog_tail "${2:-20}"; exit 0; fi

lock_console

# Parse common options from anywhere in the argument list.
ARGS=()
while (($#)); do
  case "$1" in
    --timeout) WAIT="${2:-12}"; shift 2 ;;
    --timeout=*) WAIT="${1#*=}"; shift ;;
    --no-upload) NO_UPLOAD=1; shift ;;
    --fallback) FALLBACK=1; shift ;;
    --check) CHECK_RC=1; shift ;;
    --quiet) QUIET=1; shift ;;
    --help|-h) usage; exit 0 ;;
    --) shift; ARGS+=("$@"); break ;;
    *) ARGS+=("$1"); shift ;;
  esac
done
set -- "${ARGS[@]}"

case "${1:-}" in
  --ping)
    body="$(send_tty ping 8)" || exit $?
    printf '%s\n' "$body"
    maybe_check_rc "$body"
    ;;
  --jobs)
    body="$(send_tty jobs 10)" || exit $?
    printf '%s\n' "$body"
    maybe_check_rc "$body"
    ;;
  --job-status)
    [[ -n "${2:-}" ]] || die "uso: --job-status <id>"
    body="$(send_tty "job-status ${2}" 10)" || exit $?
    printf '%s\n' "$body"
    maybe_check_rc "$body"
    ;;
  --job-log)
    [[ -n "${2:-}" ]] || die "uso: --job-log <id> [lineas]"
    body="$(send_tty "job-log ${2} ${3:-60}" 10)" || exit $?
    printf '%s\n' "$body"
    maybe_check_rc "$body"
    ;;
  --wait)
    [[ -n "${2:-}" ]] || die "uso: --wait <id> [segundos]"
    wait_job "${2}" "${3:-60}"
    ;;
  --cancel)
    [[ -n "${2:-}" ]] || die "uso: --cancel <id>"
    body="$(send_tty "job-cancel ${2}" 10)" || exit $?
    printf '%s\n' "$body"
    ;;
  --clean)
    body="$(send_tty "job-clean ${2:-1}" 10)" || exit $?
    printf '%s\n' "$body"
    ;;
  --job)
    [[ -n "${2:-}" ]] || die "uso: --job '<comando>'"
    body="$(send_tty "job ${2}" "${3:-$WAIT}")" || exit $?
    printf '%s\n' "$body"
    maybe_check_rc "$body"
    ;;
  --runscript)
    [[ -n "${2:-}" ]] || die "uso: --runscript <ruta.py>"
    body="$(send_tty "script ${2}" "$WAIT")" || exit $?
    printf '%s\n' "$body"
    maybe_check_rc "$body"
    ;;
  --worker)
    body="$(send_tty ping 8 2>/dev/null)" || true
    age="$(printf '%s\n' "$body" | sed -n 's/.*"worker_age": \([0-9.]*\).*/\1/p' | head -1)"
    if [[ -n "$age" ]] && awk -v a="$age" 'BEGIN{exit !(a < 10)}'; then
      die "el worker ya está vivo (age=${age}s)"
    fi
    warn "arrancando tty_worker.py; no debe haber otro RunScript activo"
    printf 'builtin RunScript(/data/kodi-ps4/tty_worker.py)' > /tmp/ps4-tty-worker.cmd
    curl -s --max-time 20 -T /tmp/ps4-tty-worker.cmd "${FTP}${DATA}/bridge-cmd.txt" || die "no se pudo arrancar el worker"
    sleep 3
    curl -s --max-time 10 "${FTP}${DATA}/tty-worker.txt" || true
    ;;
  --builtin)
    [[ -n "${2:-}" ]] || die "uso: --builtin '<comando>'"
    body="$(send_tty "builtin ${2}" "$WAIT")" || exit $?
    printf '%s\n' "$body"
    maybe_check_rc "$body"
    ;;
  --input)
    [[ -n "${2:-}" ]] || die "uso: --input <accion>"
    body="$(send_tty "input ${2}" 10)" || exit $?
    printf '%s\n' "$body"
    ;;
  --dismiss)
    body="$(send_tty dismiss 10)" || exit $?
    printf '%s\n' "$body"
    ;;
  --screenshot)
    body="$(send_tty screenshot 10)" || exit $?
    printf '%s\n' "$body"
    ;;
  --repl)
    cmd_repl
    ;;
  --py)
    [[ -n "${2:-}" ]] || die "uso: --py '<codigo>'"
    body="$(send_tty "py ${2}" "$WAIT")" || exit $?
    printf '%s\n' "$body"
    maybe_check_rc "$body"
    ;;
  "")
    usage >&2
    exit 2
    ;;
  *)
    body="$(send_tty "$1" "${2:-$WAIT}")" || exit $?
    printf '%s\n' "$body"
    maybe_check_rc "$body"
    ;;
esac
