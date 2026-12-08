#!/usr/bin/env python3
"""Minimal Kodi JSON-RPC over TCP client for the PS4.

Kodi exposes its JSON-RPC service as newline-delimited JSON on TCP port
9090; it is not the HTTP web server.  This helper is for console scripts
that need to inspect or drive the player when the TTY worker is blocked.

Usage:
  ./scripts/console-jsonrpc.py JSONRPC.Ping
  ./scripts/console-jsonrpc.py Player.GetActivePlayers
  ./scripts/console-jsonrpc.py Player.Stop '{"playerid":1}'
"""

from __future__ import annotations

import json
import os
import socket
import sys

CONSOLE = os.environ.get("CONSOLE", "192.0.2.11")
PORT = int(os.environ.get("JSONRPC_PORT", "9090"))
TIMEOUT = float(os.environ.get("JSONRPC_TIMEOUT", "30"))


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2

    method = sys.argv[1]
    params = None
    if len(sys.argv) >= 3:
        try:
            params = json.loads(sys.argv[2])
        except json.JSONDecodeError as exc:
            print(f"invalid params JSON: {exc}", file=sys.stderr)
            return 2

    request = {"jsonrpc": "2.0", "id": 1, "method": method}
    if params is not None:
        request["params"] = params

    try:
        with socket.create_connection((CONSOLE, PORT), TIMEOUT) as sock:
            sock.settimeout(TIMEOUT)
            sock.sendall((json.dumps(request) + "\n").encode("utf-8"))
            data = bytearray()
            while True:
                chunk = sock.recv(4096)
                if not chunk:
                    break
                data.extend(chunk)
                if b"\n" in chunk:
                    break
    except OSError as exc:
        print(f"JSON-RPC connection failed: {exc}", file=sys.stderr)
        return 1

    text = data.decode("utf-8", "replace").strip()
    if not text:
        print("empty JSON-RPC response", file=sys.stderr)
        return 1
    print(text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
