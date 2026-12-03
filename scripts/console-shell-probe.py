#!/usr/bin/env python3
"""Sondeo de memoria y paginación a través del telnet shell de la PS4.

Conecta al puerto del shell (por defecto el túnel local 14180 → PS4:2323),
ejecuta una lista de comandos de solo lectura y guarda la salida.

Uso:
  ./scripts/console-shell-probe.py [destino]

Variables:
  CONSOLE       host del shell (por defecto 127.0.0.1)
  SHELL_PORT    puerto del shell (por defecto 14180)
  SHELL_TIMEOUT segundos por comando (por defecto 4)
"""

from __future__ import annotations

import os
import socket
import sys
import time

HOST = os.environ.get("CONSOLE", "127.0.0.1")
PORT = int(os.environ.get("SHELL_PORT", "14180"))
TIMEOUT = float(os.environ.get("SHELL_TIMEOUT", "4"))
MAX_OUTPUT = 256 * 1024

COMMANDS = [
    "pwd",
    "cat /proc/meminfo",
    "cat /proc/vmstat",
    "cat /proc/self/status",
    "cat /proc/self/statm",
    "cat /proc/self/maps",
]


def recv_until_idle(sock: socket.socket, idle: float = 1.5) -> bytes:
    data = bytearray()
    sock.settimeout(idle)
    while len(data) < MAX_OUTPUT:
        try:
            chunk = sock.recv(65536)
        except socket.timeout:
            break
        except OSError:
            break
        if not chunk:
            break
        data.extend(chunk)
    return bytes(data)


def main() -> int:
    dest = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        "build", f"console-probe-{time.strftime('%Y%m%d-%H%M%S')}.log"
    )
    os.makedirs(os.path.dirname(dest) or ".", exist_ok=True)

    try:
        sock = socket.create_connection((HOST, PORT), timeout=6)
    except OSError as exc:
        print(f"ERROR: no se pudo conectar a {HOST}:{PORT}: {exc}", file=sys.stderr)
        return 1

    transcript = bytearray()
    try:
        for command in COMMANDS:
            header = f"\n===== {command} =====\n".encode()
            transcript.extend(header)
            try:
                sock.sendall(command.encode() + b"\r\n")
            except OSError as exc:
                transcript.extend(f"[connection closed: {exc}]\n".encode())
                break
            transcript.extend(recv_until_idle(sock, 1.5))
    finally:
        sock.close()

    with open(dest, "wb") as handle:
        handle.write(transcript)

    text = transcript.decode(errors="replace")
    print(f"Guardado: {dest} ({len(transcript)} bytes)")
    if not transcript.strip():
        print("AVISO: el shell no devolvió datos; ¿está cargado el binario sin fork?")
    else:
        print(text[:2000])
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
