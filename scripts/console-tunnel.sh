#!/usr/bin/env bash
#
# console-tunnel.sh — ruta prioritaria PC -> RPi3 -> PS4.
#
# La RPi3 es el jump host: la PS4 vive en su red eth0 y no es alcanzable
# directamente desde el PC.  Este script abre un túnel SSH con reenvíos
# locales y un proxy SOCKS5, y deja los puertos de la PS4 en localhost.
#
# Uso:
#   ./scripts/console-tunnel.sh start
#   ./scripts/console-tunnel.sh status
#   ./scripts/console-tunnel.sh stop
#   ./scripts/console-tunnel.sh env
#
# Configuración (entorno o build/console.env, que está en .gitignore):
#   RPI3=<rpi3-ip>
#   RPI3_USER=root
#   RPI3_SSH_KEY=~/.ssh/id_ed25519
#   CONSOLE=<ps4-ip>
#   PS4_SHELL_PORT=2323
#   PS4_FTP_PORT=2121
#   PS4_KLOG_PORT=3232
#   PS4_DEBUG_PORT=4646
#   PS4_REMOTE_PORT=9295
#   PS4_SYSCTRL_PORT=744
#   RPI3_PS4_IP=<ip de la Pi en la subred de la PS4>   (opcional)
#
# Puertos locales (se pueden cambiar por entorno):
#   SHELL_LOCAL=14180   FTP_LOCAL=12121   KLOG_LOCAL=13232
#   DEBUG_LOCAL=14646   REMOTE_LOCAL=19295  SOCKS_LOCAL=11080
#   SYSCTRL_LOCAL=1744
#
# sysctrl (ps4debug-NG :744): el reenvío local 1744->744 siempre se abre
# (el sshd de la Pi necesita `PermitOpen <ps4>:744`).  El connect-back
# de attach va al puerto 755 legacy de la IP que declare el cliente en
# el body; definiendo RPI3_PS4_IP se añade además el reverso
# `-R <pi-en-subred-ps4>:755:127.0.0.1:1755` (el sshd de la Pi necesita
# `AllowTcpForwarding yes`, `GatewayPorts clientspecified` y
# `PermitOpen 127.0.0.1:1755`; ver docs/CONSOLE-ACCESS.md).  Sin esa
# variable no se pide ningún reverso y el attach no puede conectar.
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ENV_FILE="${CONSOLE_ENV:-$REPO_ROOT/build/console.env}"
PID_FILE="${TUNNEL_PID_FILE:-$REPO_ROOT/build/console-tunnel.pid}"

# shellcheck disable=SC1090
[[ -f "$ENV_FILE" ]] && source "$ENV_FILE"

: "${RPI3:?define RPI3 (o build/console.env)}"
: "${RPI3_USER:?define RPI3_USER (o build/console.env)}"
: "${CONSOLE:?define CONSOLE (o build/console.env)}"
RPI3_SSH_KEY="${RPI3_SSH_KEY:-$HOME/.ssh/id_ed25519}"

PS4_SHELL_PORT="${PS4_SHELL_PORT:-2323}"
PS4_FTP_PORT="${PS4_FTP_PORT:-2121}"
PS4_KLOG_PORT="${PS4_KLOG_PORT:-3232}"
PS4_DEBUG_PORT="${PS4_DEBUG_PORT:-4646}"
PS4_REMOTE_PORT="${PS4_REMOTE_PORT:-9295}"
PS4_TTY_PORT="${PS4_TTY_PORT:-2324}"
PS4_SYSCTRL_PORT="${PS4_SYSCTRL_PORT:-744}"
RPI3_PS4_IP="${RPI3_PS4_IP:-}"

SHELL_LOCAL="${SHELL_LOCAL:-14180}"
FTP_LOCAL="${FTP_LOCAL:-12121}"
KLOG_LOCAL="${KLOG_LOCAL:-13232}"
DEBUG_LOCAL="${DEBUG_LOCAL:-14646}"
REMOTE_LOCAL="${REMOTE_LOCAL:-19295}"
TTY_LOCAL="${TTY_LOCAL:-12324}"
SOCKS_LOCAL="${SOCKS_LOCAL:-11080}"
SYSCTRL_LOCAL="${SYSCTRL_LOCAL:-1744}"
SYSCTRL_CONNECTBACK_PORT="${SYSCTRL_CONNECTBACK_PORT:-755}"
SYSCTRL_LISTEN_LOCAL="${SYSCTRL_LISTEN_LOCAL:-1755}"

log() { printf '\033[1;36m[tunnel]\033[0m %s\n' "$*"; }
fail() { printf '\033[1;31m[tunnel]\033[0m %s\n' "$*" >&2; exit 1; }

tunnel_pid() {
  [[ -f "$PID_FILE" ]] || return 1
  local pid
  pid="$(cat "$PID_FILE" 2>/dev/null || true)"
  [[ -n "$pid" ]] && kill -0 "$pid" 2>/dev/null && echo "$pid"
}

port_listening() {
  local port="$1"
  (exec 3<>"/dev/tcp/127.0.0.1/$port") 2>/dev/null && exec 3>&- && return 0
  return 1
}

cmd_start() {
  local pid
  if pid="$(tunnel_pid)"; then
    log "túnel ya activo pid=$pid"
    cmd_status
    return 0
  fi
  rm -f "$PID_FILE"

  for port in "$SHELL_LOCAL" "$FTP_LOCAL" "$KLOG_LOCAL" "$DEBUG_LOCAL" "$REMOTE_LOCAL" "$TTY_LOCAL" "$SOCKS_LOCAL" "$SYSCTRL_LOCAL"; do
    port_listening "$port" && fail "127.0.0.1:$port ya está ocupado; cambia el puerto local por entorno"
  done

  local -a ssh_forwards=(
    -L "127.0.0.1:${SHELL_LOCAL}:${CONSOLE}:${PS4_SHELL_PORT}"
    -L "127.0.0.1:${FTP_LOCAL}:${CONSOLE}:${PS4_FTP_PORT}"
    -L "127.0.0.1:${KLOG_LOCAL}:${CONSOLE}:${PS4_KLOG_PORT}"
    -L "127.0.0.1:${DEBUG_LOCAL}:${CONSOLE}:${PS4_DEBUG_PORT}"
    -L "127.0.0.1:${REMOTE_LOCAL}:${CONSOLE}:${PS4_REMOTE_PORT}"
    -L "127.0.0.1:${TTY_LOCAL}:${CONSOLE}:${PS4_TTY_PORT}"
    -L "127.0.0.1:${SYSCTRL_LOCAL}:${CONSOLE}:${PS4_SYSCTRL_PORT}"
    -D "127.0.0.1:${SOCKS_LOCAL}"
  )
  # Reverso del connect-back de ps4debug-NG (capability < 1.2: la PS4
  # conecta a <RPI3_PS4_IP>:755; la Pi lo entrega en el PC :1755).
  if [[ -n "$RPI3_PS4_IP" ]]; then
    ssh_forwards+=(-R "${RPI3_PS4_IP}:${SYSCTRL_CONNECTBACK_PORT}:127.0.0.1:${SYSCTRL_LISTEN_LOCAL}")
  fi

  log "abriendo PC -> $RPI3 ($RPI3_USER) -> PS4 $CONSOLE"
  nohup ssh -N \
    -o BatchMode=yes \
    -o ExitOnForwardFailure=yes \
    -o ServerAliveInterval=15 \
    -o ServerAliveCountMax=3 \
    -o StrictHostKeyChecking=accept-new \
    -i "$RPI3_SSH_KEY" \
    "${ssh_forwards[@]}" \
    "${RPI3_USER}@${RPI3}" >/dev/null 2>&1 &
  pid=$!
  echo "$pid" >"$PID_FILE"
  sleep 1

  if ! kill -0 "$pid" 2>/dev/null; then
    rm -f "$PID_FILE"
    fail "el túnel no arrancó (revisa RPI3/RPI3_USER/RPI3_SSH_KEY)"
  fi
  log "túnel activo pid=$pid"
  cmd_status
}

cmd_status() {
  local pid
  if pid="$(tunnel_pid)"; then
    log "pid=$pid  PC -> $RPI3_USER@$RPI3 -> $CONSOLE"
  else
    log "túnel no activo"
  fi

  printf '  %-22s -> %s:%s\n' "127.0.0.1:${SHELL_LOCAL}" "$CONSOLE" "$PS4_SHELL_PORT"
  printf '  %-22s -> %s:%s\n' "127.0.0.1:${FTP_LOCAL}" "$CONSOLE" "$PS4_FTP_PORT"
  printf '  %-22s -> %s:%s\n' "127.0.0.1:${KLOG_LOCAL}" "$CONSOLE" "$PS4_KLOG_PORT"
  printf '  %-22s -> %s:%s\n' "127.0.0.1:${DEBUG_LOCAL}" "$CONSOLE" "$PS4_DEBUG_PORT"
  printf '  %-22s -> %s:%s\n' "127.0.0.1:${REMOTE_LOCAL}" "$CONSOLE" "$PS4_REMOTE_PORT"
  printf '  %-22s -> %s:%s (Kodi Python TTY)\n' "127.0.0.1:${TTY_LOCAL}" "$CONSOLE" "$PS4_TTY_PORT"
  printf '  %-22s -> %s:%s (sysctrl/ps4debug-NG)\n' "127.0.0.1:${SYSCTRL_LOCAL}" "$CONSOLE" "$PS4_SYSCTRL_PORT"
  if [[ -n "$RPI3_PS4_IP" ]]; then
    printf '  %-22s <- PS4 connect-back (Pi -> PC :%s)\n' "${RPI3_PS4_IP}:${SYSCTRL_CONNECTBACK_PORT}" "$SYSCTRL_LISTEN_LOCAL"
    if ssh -i "$RPI3_SSH_KEY" -o BatchMode=yes -o ConnectTimeout=5 \
         "${RPI3_USER}@${RPI3}" \
         "ss -ltn | grep -q ':${SYSCTRL_CONNECTBACK_PORT} '" 2>/dev/null; then
      log "reverso sysctrl OK: la Pi escucha en :${SYSCTRL_CONNECTBACK_PORT}"
    else
      log "reverso sysctrl AUSENTE en la Pi (reinicia el tunel: start)"
    fi
  else
    printf '  %-22s (sin reverso: define RPI3_PS4_IP para el attach)\n' "Pi:${SYSCTRL_CONNECTBACK_PORT}"
  fi
  printf '  %-22s -> SOCKS5\n' "127.0.0.1:${SOCKS_LOCAL}"

  echo
  echo "Ejemplos:"
  echo "  telnet 127.0.0.1 ${SHELL_LOCAL}"
  echo "  nc 127.0.0.1 ${TTY_LOCAL}    # TTY Python dentro de Kodi"
  echo "  CONSOLE=127.0.0.1 ./scripts/ps4debug-ng-hang-capture.py --probe --port ${SYSCTRL_LOCAL}  # sysctrl vía túnel"
  echo "  # FTP con transferencia de datos: usar la ruta IP"
  echo "  CONSOLE=<ps4-ip> CONSOLE_PORT=2121 ./scripts/console-collect-logs.sh build/logs"
}

cmd_stop() {
  local pid
  if pid="$(tunnel_pid)"; then
    kill "$pid" 2>/dev/null || true
    log "túnel detenido pid=$pid"
  else
    log "no hay túnel activo"
  fi
  rm -f "$PID_FILE"
}

cmd_env() {
  cat <<EOF
RPI3=${RPI3}
RPI3_USER=${RPI3_USER}
RPI3_SSH_KEY=${RPI3_SSH_KEY}
CONSOLE=${CONSOLE}
PS4_SHELL_PORT=${PS4_SHELL_PORT}
PS4_FTP_PORT=${PS4_FTP_PORT}
PS4_KLOG_PORT=${PS4_KLOG_PORT}
PS4_DEBUG_PORT=${PS4_DEBUG_PORT}
PS4_REMOTE_PORT=${PS4_REMOTE_PORT}
PS4_TTY_PORT=${PS4_TTY_PORT}
PS4_SYSCTRL_PORT=${PS4_SYSCTRL_PORT}
RPI3_PS4_IP=${RPI3_PS4_IP}
SHELL_LOCAL=${SHELL_LOCAL}
FTP_LOCAL=${FTP_LOCAL}
KLOG_LOCAL=${KLOG_LOCAL}
DEBUG_LOCAL=${DEBUG_LOCAL}
REMOTE_LOCAL=${REMOTE_LOCAL}
TTY_LOCAL=${TTY_LOCAL}
SOCKS_LOCAL=${SOCKS_LOCAL}
SYSCTRL_LOCAL=${SYSCTRL_LOCAL}
SYSCTRL_CONNECTBACK_PORT=${SYSCTRL_CONNECTBACK_PORT}
SYSCTRL_LISTEN_LOCAL=${SYSCTRL_LISTEN_LOCAL}
EOF
}

case "${1:-start}" in
  start) cmd_start ;;
  status) cmd_status ;;
  stop) cmd_stop ;;
  env) cmd_env ;;
  *) fail "uso: $0 {start|status|stop|env}" ;;
esac
