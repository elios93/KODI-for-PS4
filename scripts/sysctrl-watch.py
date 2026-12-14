#!/usr/bin/env python3
"""Watch sysctrl (:744) for the Kodi eboot, then optionally launch a game.

Diagnostic driver (not part of the PKG): polls ps4debug-NG for the
Kodi pid (FGNM00012), waits for the TTY heartbeat, launches an IAGL
game through the Kodi TTY (``RunPlugin(plugin://plugin.program.iagl/
play_game/<id>)``) and tails the new PS4DIAG lines from kodi.log over
FTP.  The game id is *user data*: pass it with ``--game-id`` or
``$IAGL_GAME_ID``; nothing title-specific is baked into the script.

Without ``--launch`` it is a pure watcher: it reports when Kodi
appears on sysctrl and exits (rc=0), rc=2 on timeout.

Examples:
  ./scripts/sysctrl-watch.py                      # wait for Kodi, report pid
  ./scripts/sysctrl-watch.py --launch --game-id <iagl-id>
"""

from __future__ import annotations

import argparse
import importlib.util
import os
import re
import socket
import subprocess
import sys
import time
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location(
    "ps4debug_ng", os.path.join(HERE, "ps4debug-ng-hang-capture.py"))
cap = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cap)

ENV = cap.load_console_env()
CONSOLE = os.environ.get("CONSOLE") or ENV.get("CONSOLE", "")
CMD_PORT = int(os.environ.get("PS4DEBUG_NG_CMD_PORT", "744"))
LOG = os.path.join(ROOT, "build", "sysctrl-watch.log")


def say(msg: str, log_path: str = LOG) -> None:
    line = f"[{time.strftime('%H:%M:%S')}] {msg}"
    print(line, flush=True)
    try:
        with open(log_path, "a", encoding="utf-8") as handle:
            handle.write(line + "\n")
    except OSError:
        pass


def kodi_pid() -> int | None:
    try:
        cmd = socket.create_connection((CONSOLE, CMD_PORT), timeout=8)
        try:
            proto = cap.Proto(cmd)
            proto.version()
            return proto.find_kodi()
        finally:
            cmd.close()
    except Exception as exc:  # probe errors are reported, not fatal
        say(f"probe error: {exc}")
        return None


def ftp_get(path: str) -> str:
    url = f"ftp://anonymous@{CONSOLE}:2121{path}"
    req = urllib.request.Request(url, headers={"User-Agent": "sysctrl-watch"})
    with urllib.request.urlopen(req, timeout=20) as response:
        return response.read().decode("utf-8", "replace")


def wait_for_kodi(timeout_s: float, poll_s: float, log_path: str) -> int | None:
    say("watcher start; waiting for eboot on sysctrl...", log_path)
    deadline = time.time() + timeout_s
    pid = None
    while time.time() < deadline:
        pid = kodi_pid()
        if pid:
            break
        time.sleep(poll_s)
    if not pid:
        say("TIMEOUT: Kodi never appeared on sysctrl", log_path)
    return pid


def wait_heartbeat(pid: int, tries: int = 18, delay_s: float = 5.0,
                   log_path: str = LOG) -> bool:
    say(f"Kodi eboot pid={pid}; waiting for heartbeat/boot...", log_path)
    for _ in range(tries):
        time.sleep(delay_s)
        try:
            worker = ftp_get("/data/kodi-ps4/tty-worker.txt")
            if f'"pid": {pid}' in worker or f'"pid":{pid}' in worker:
                say(f"heartbeat up: {worker.strip()[:120]}", log_path)
                return True
        except Exception as exc:
            say(f"tty check error: {exc}", log_path)
    return False


def launch_game(game_id: str, log_path: str) -> int:
    env = dict(os.environ)
    env.update(ENV)
    env.setdefault("CONSOLE", CONSOLE)
    say("launching game via RunPlugin...", log_path)
    code = ("import xbmc; xbmc.executebuiltin("
            f"'RunPlugin(plugin://plugin.program.iagl/play_game/{game_id})'); "
            "print('LAUNCH_SENT')")
    result = subprocess.run(
        [os.path.join(ROOT, "scripts/ps4-tty.sh"), "--no-upload",
         "--timeout", "45", "--py", code],
        capture_output=True, text=True, timeout=120, env=env, cwd=ROOT)
    say("tty rc=%s out=%s" % (result.returncode,
                              (result.stdout or "")[-200:].replace("\n", " | ")),
        log_path)
    return result.returncode


def tail_diag_log(done_markers: list[str], rounds: int = 30,
                  delay_s: float = 3.0, log_path: str = LOG) -> str:
    seen = 0
    outcome = "timeout polling log; Kodi state unknown at exit"
    for _ in range(rounds):
        time.sleep(delay_s)
        try:
            log = ftp_get("/data/kodi-ps4/.kodi/temp/kodi.log")
        except Exception as exc:
            say(f"log fetch error: {exc}", log_path)
            continue
        lines = [line for line in log.splitlines()
                 if "PS4DIAG" in line or "System directory" in line
                 or "Attempting to start game" in line]
        for line in lines[seen:]:
            say("LOG " + line[:260], log_path)
        seen = len(lines)
        if any(marker in line for line in lines for marker in done_markers):
            outcome = f"progressed past {', '.join(done_markers)}"
            break
        if not kodi_pid():
            outcome = "Kodi died during launch (see last PS4DIAG above)"
            break
    else:
        outcome = f"timeout polling log; Kodi alive={bool(kodi_pid())}"
    say(f"RESULT: {outcome}", log_path)
    return outcome


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--launch", action="store_true",
                        help="launch the game after Kodi appears")
    parser.add_argument("--game-id",
                        default=os.environ.get("IAGL_GAME_ID", ""),
                        help="IAGL game id ($IAGL_GAME_ID); required "
                             "with --launch, never baked into the script")
    parser.add_argument("--timeout-min", type=float, default=25.0,
                        help="minutes to wait for Kodi on sysctrl")
    parser.add_argument("--poll", type=float, default=10.0,
                        help="seconds between sysctrl probes")
    parser.add_argument("--done-marker", action="append",
                        default=["buttonmap-done", "retro_init-done"],
                        help="PS4DIAG marker proving launch progressed "
                             "(repeatable)")
    parser.add_argument("--log", default=LOG, help="watch log path")
    args = parser.parse_args()

    if not CONSOLE:
        print("ERROR: define CONSOLE (entorno o build/console.env)",
              file=sys.stderr)
        return 2
    if args.launch:
        if not args.game_id or not re.fullmatch(r"[A-Za-z0-9_-]+", args.game_id):
            print("ERROR: --launch necesita un --game-id válido "
                  "(o $IAGL_GAME_ID)", file=sys.stderr)
            return 2

    pid = wait_for_kodi(args.timeout_min * 60, args.poll, args.log)
    if not pid:
        return 2
    if not args.launch:
        say(f"Kodi pid={pid} visible on sysctrl; watch-only, no launch",
            args.log)
        return 0

    wait_heartbeat(pid, log_path=args.log)
    time.sleep(10)
    launch_game(args.game_id, args.log)
    tail_diag_log(args.done_marker, log_path=args.log)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
