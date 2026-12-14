#!/usr/bin/env python3
"""ps4-tls-timeline.py - reconstruct PS4 TLS handshakes from a Kodi log.

The port can trace the OpenSSL handshake (CurlFile.cpp): create the marker
/data/kodi-ps4/tls-trace on the console (or set PS4_TLS_TRACE=1) and the log
gets, for every handshake:

    PS4TLS phase=handshake-start t=<us>
    PS4TLS msg t=<us> dir=out ct=22 type=1 len=...
    PS4TLS msg t=<us> dir=in  ct=22 type=2 len=...
    ...
    PS4TLS phase=handshake-done t=<us> ver=... group=... cipher=... reused=...

This script prints each handshake as a timeline with per-message deltas and
flags stalls, which tells apart a lost/retransmitted flight (time waits on
the network between two messages) from certificate work or CA setup.

Usage: ./scripts/ps4-tls-timeline.py <kodi.log> [--stall-ms 200]
"""

import argparse
import re
import sys

MSG_RE = re.compile(
    r"PS4TLS msg t=(?P<t>\d+) dir=(?P<dir>in|out) ct=(?P<ct>\d+) "
    r"type=(?P<type>\d+) len=(?P<len>\d+)")
START_RE = re.compile(r"PS4TLS phase=handshake-start t=(?P<t>\d+)")
DONE_RE = re.compile(
    r"PS4TLS phase=handshake-done t=(?P<t>\d+) ver=(?P<ver>\S+) "
    r"group=(?P<group>\S+) cipher=(?P<cipher>\S+) reused=(?P<reused>\d+)")
CTX_RE = re.compile(r"PS4TLS phase=ctx t=(?P<t>\d+)")

HANDSHAKE_TYPES = {
    1: "client_hello",
    2: "server_hello",
    4: "new_session_ticket",
    8: "encrypted_extensions",
    11: "certificate",
    12: "server_key_exchange",
    13: "certificate_request",
    14: "server_hello_done",
    15: "certificate_verify",
    16: "client_key_exchange",
    20: "finished",
}


def parse_log(text):
    """Return a list of handshakes: {events: [(t_us, label)], done: dict|None}."""
    handshakes = []
    current = None
    for line in text.splitlines():
        if CTX_RE.search(line):
            # A new SSL_CTX means CA/context setup happens here; start a group
            # only if the next lines carry handshake messages.
            current = None
            continue
        if START_RE.search(line):
            current = {"events": [(int(START_RE.search(line).group("t")), "start")],
                       "done": None}
            handshakes.append(current)
            continue
        match = MSG_RE.search(line)
        if match:
            t = int(match.group("t"))
            ct = int(match.group("ct"))
            msg_type = int(match.group("type"))
            if ct == 22:
                kind = HANDSHAKE_TYPES.get(msg_type, f"handshake_{msg_type}")
            elif ct == 20:
                kind = "change_cipher_spec"
            elif ct == 21:
                kind = "alert"
            else:
                kind = f"ct{ct}"
            # Post-handshake messages belong to the handshake that just
            # finished, not to a new one.
            post = ct == 22 and msg_type in (4, 24) and handshakes and handshakes[-1]["done"]
            if post:
                handshakes[-1]["events"].append(
                    (t, f"{match.group('dir')} {kind} len={match.group('len')} (post)"))
                continue
            if current is None:
                current = {"events": [], "done": None}
                handshakes.append(current)
            current["events"].append(
                (t, f"{match.group('dir')} {kind} len={match.group('len')}"))
            continue
        done = DONE_RE.search(line)
        if done and current is not None:
            current["done"] = {
                "t": int(done.group("t")),
                "ver": done.group("ver"),
                "group": done.group("group"),
                "cipher": done.group("cipher"),
                "reused": done.group("reused"),
            }
            handshakes[-1] = current
            current = None
    return [h for h in handshakes if h["events"] or h["done"]]


def format_handshake(index, handshake, stall_ms=200):
    events = list(handshake["events"])
    done = handshake["done"]
    if done is not None:
        events.append((done["t"], "done"))
    if not events:
        return []
    events.sort(key=lambda event: event[0])
    start = events[0][0]
    end = done["t"] if done is not None else events[-1][0]
    header = f"handshake {index}: {(end - start) / 1000.0:.1f} ms"
    if done is not None:
        header += (f"  ver={done['ver']} group={done['group']} "
                   f"cipher={done['cipher']} reused={done['reused']}")
    else:
        header += "  (incomplete: no handshake-done in the log window)"
    lines = [header]
    previous = None
    for t, label in events:
        delta = 0 if previous is None else (t - previous) / 1000.0
        stall = "  <<< STALL" if previous is not None and delta >= stall_ms else ""
        lines.append(f"  +{delta:9.1f} ms  {label}{stall}")
        previous = t
    return lines


def main(argv):
    parser = argparse.ArgumentParser(
        prog="ps4-tls-timeline.py",
        description="Reconstruct PS4 TLS handshake timelines from a Kodi log.")
    parser.add_argument("log", nargs="?", default="-",
                        help="kodi.log path, or - for stdin")
    parser.add_argument("--stall-ms", type=float, default=200.0,
                        help="flag gaps at or above this (default 200)")
    args = parser.parse_args(argv)

    if args.log == "-":
        text = sys.stdin.read()
    else:
        with open(args.log, "r", errors="replace") as stream:
            text = stream.read()

    handshakes = parse_log(text)
    if not handshakes:
        print("no PS4TLS handshake trace found "
              "(enable /data/kodi-ps4/tls-trace and reproduce)", file=sys.stderr)
        return 1
    for index, handshake in enumerate(handshakes, 1):
        for line in format_handshake(index, handshake, args.stall_ms):
            print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
