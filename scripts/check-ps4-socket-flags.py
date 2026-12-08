#!/usr/bin/env python3
"""Report PS4 socket flag ABI mismatches without changing the build.

OpenOrbis' <sys/socket.h> uses Linux values for several MSG_* constants.
The PS4 kernel is FreeBSD 9, so a code path that passes MSG_NOSIGNAL
(0x4000 in that header) actually sets FreeBSD's MSG_NBIO, and
MSG_DONTWAIT (0x40) means MSG_WAITALL.  This check reports the header
values and every use in the Kodi tree; --strict turns it into a gate.

Usage:
  ./scripts/check-ps4-socket-flags.py [--strict]
"""
from __future__ import annotations

import argparse
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FREEBSD_MSG = {
    "MSG_OOB": 0x1,
    "MSG_PEEK": 0x2,
    "MSG_DONTROUTE": 0x4,
    "MSG_EOR": 0x8,
    "MSG_TRUNC": 0x10,
    "MSG_CTRUNC": 0x20,
    "MSG_WAITALL": 0x40,
    "MSG_DONTWAIT": 0x80,
    "MSG_EOF": 0x100,
    "MSG_NBIO": 0x4000,
    "MSG_NOSIGNAL": 0x20000,
}
# Only report the values that change meaning for normal socket code.
CHECKED = ("MSG_EOR", "MSG_TRUNC", "MSG_CTRUNC", "MSG_WAITALL", "MSG_DONTWAIT", "MSG_NOSIGNAL")
USE_PATTERN = re.compile(r"\b(MSG_(?:EOR|TRUNC|CTRUNC|WAITALL|DONTWAIT|NOSIGNAL))\b")
SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".h", ".hpp", ".patch"}


def sdk_header() -> Path | None:
    candidates = []
    for env in ("PS4SDK", "OO_PS4_TOOLCHAIN"):
        value = os.environ.get(env)
        if value:
            candidates.append(Path(value) / "include/sys/socket.h")
    candidates.append(Path.home() / "ps4sdk/OpenOrbis/PS4Toolchain/include/sys/socket.h")
    for path in candidates:
        if path.is_file():
            return path
    return None


def parse_defines(path: Path) -> dict[str, int]:
    values = {}
    pattern = re.compile(r"^\s*#define\s+(MSG_\w+)\s+(0x[0-9a-fA-F]+|\d+)\b")
    for line in path.read_text(errors="replace").splitlines():
        match = pattern.match(line)
        if match:
            values[match.group(1)] = int(match.group(2), 0)
    return values


def runtime_wrapper() -> bool:
    platform = ROOT / "src/kodi/xbmc/platform/ps4/PlatformFreebsd.cpp"
    try:
        data = platform.read_text(errors="replace")
    except OSError:
        return False
    return "__wrap_send" in data and "ToBsdMsgFlags" in data and "signal(SIGPIPE, SIG_IGN)" in data


def scan_uses() -> list[tuple[str, int, str]]:
    uses = []
    roots = [ROOT / "src/kodi", ROOT / "port"]
    for root in roots:
        if not root.is_dir():
            continue
        for path in root.rglob("*"):
            if not path.is_file() or path.suffix.lower() not in SOURCE_SUFFIXES:
                continue
            if ".git" in path.parts or "__pycache__" in path.parts:
                continue
            try:
                data = path.read_text(errors="replace")
            except OSError:
                continue
            for number, line in enumerate(data.splitlines(), 1):
                for match in USE_PATTERN.finditer(line):
                    uses.append((str(path.relative_to(ROOT)), number, match.group(1)))
    return uses


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--strict", action="store_true")
    args = parser.parse_args()

    wrapped = runtime_wrapper()
    header = sdk_header()
    mismatches = 0
    if header is None:
        print("[SKIP] PS4 SDK sys/socket.h not found")
    else:
        values = parse_defines(header)
        print(f"[INFO] header: {header}")
        for name in CHECKED:
            actual = values.get(name)
            expected = FREEBSD_MSG[name]
            level = "INFO" if wrapped else "WARN"
            if actual is None:
                print(f"[{level}] {name} is not defined (FreeBSD expects 0x{expected:x})")
                if not wrapped:
                    mismatches += 1
            elif actual != expected:
                print(
                    f"[{level}] {name}=0x{actual:x}; FreeBSD 9 expects 0x{expected:x}"
                )
                if not wrapped:
                    mismatches += 1
        if values.get("SO_NOSIGPIPE") is None:
            level = "INFO" if wrapped else "WARN"
            print(f"[{level}] SO_NOSIGPIPE is not defined (FreeBSD 0x800)")
            if not wrapped:
                mismatches += 1

    uses = scan_uses()
    if uses:
        level = "INFO" if wrapped else "WARN"
        print(f"[{level}] {len(uses)} use(s) of MSG_* constants in source:")
        for path, line, name in uses[:20]:
            print(f"       {path}:{line}: {name}")
        if len(uses) > 20:
            print(f"       ... {len(uses) - 20} more")
        if wrapped:
            print("[PASS] runtime __wrap_send/recv translates MSG_* and SIGPIPE is ignored")
    else:
        print("[PASS] no MSG_* use found in src/kodi/port")

    if args.strict and (mismatches or (uses and not wrapped)):
        print("socket flags: FAIL (strict)")
        return 1
    if mismatches or (uses and not wrapped):
        print("socket flags: WARN (report only; use --strict for a gate)")
    else:
        print("socket flags: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
