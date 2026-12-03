#!/usr/bin/env python3
"""Summarize a Kodi PS4 crash/log bundle.

Reads the files produced by console-collect-logs.sh (crash.log, kodi.log,
mem.log, thread.log) and symbolizes crash addresses against a kodi-core
ELF.  Host-side only; no console access.

The PS4 loader maps the executable at 0x400000, while the ELF symbol table
is linked at 0.  Crash-log addresses are runtime addresses, so the default
symbolization subtracts --image-base (0x400000) before resolving them.

Usage:
    ./scripts/crash-summary.py build/logs-crash-20261130-2053
    ./scripts/crash-summary.py build/logs-crash-20261130-2053 \
        --elf build/kodi-core.elf
    ./scripts/crash-summary.py build/logs-crash-20261130-2053 --json
"""

from __future__ import annotations

import argparse
import bisect
import json
import re
import subprocess
import sys
from pathlib import Path

IMAGE_BASE = 0x400000
IMAGE_END = 0x8000000


def find_log(root: Path, name: str) -> Path | None:
    """console-collect-logs.sh uses two layouts: flat and kodi-ps4/."""
    for candidate in (root / name, root / "kodi-ps4" / name):
        if candidate.is_file():
            return candidate
    for candidate in root.rglob(name):
        if candidate.is_file():
            return candidate
    return None


def read(path: Path | None) -> str:
    if path is None:
        return ""
    try:
        return path.read_text(errors="replace")
    except OSError:
        return ""


def count(text: str, needle: str) -> int:
    return text.count(needle)


def flex_range(mem: str) -> tuple[int | None, int | None]:
    values = [int(v) for v in re.findall(r"PS4MEM .*? flex=(\d+)KB", mem)]
    if not values:
        return None, None
    return min(values), max(values)


def last_fault_block(crash: str) -> str:
    """Return the last original fault registers (SIGSEGV/SIGBUS).

    A crash writes SIGSEGV/SIGABRT blocks and the handler can re-enter.  The
    last crash-regs is usually the SIGABRT from abort(); the useful evidence
    is the last crash-regs with signal 11 or 10.
    """
    starts = [
        match.start()
        for match in re.finditer(r"^=== crash-regs signal=(?:11|10)\b", crash, re.MULTILINE)
    ]
    if starts:
        start = starts[-1]
        end = crash.find("\n=== ", start + 1)
        return crash[start:] if end < 0 else crash[start:end]

    starts = [m.start() for m in re.finditer(r"^=== crash-regs ", crash, re.MULTILINE)]
    if not starts:
        return ""
    start = starts[-1]
    end = crash.find("\n=== ", start + 1)
    return crash[start:] if end < 0 else crash[start:end]


def collect_addresses(crash: str, image_base: int, all_entries: bool) -> list[tuple[str, int]]:
    """Return (kind, runtime address) pairs from the crash log.

    By default only the final fault is used: the 159-entry log from the old
    build repeats the same crash and otherwise floods the symbol table with
    stack words from the crash handler itself.
    """
    source = crash if all_entries else last_fault_block(crash)
    found: list[tuple[str, int]] = []
    for match in re.finditer(r"\brip=(0x[0-9a-fA-F]+)", source):
        found.append(("rip", int(match.group(1), 16)))
    for match in re.finditer(r"\bbt\[\d+\]=(0x[0-9a-fA-F]+)", source):
        found.append(("bt", int(match.group(1), 16)))
    for match in re.finditer(r"uc-stack\[\d+\]=(0x[0-9a-fA-F]+) code", source):
        found.append(("stack", int(match.group(1), 16)))
    for match in re.finditer(r"uc-scan\[\d+\] @0x[0-9a-fA-F]+ = (0x[0-9a-fA-F]+)", source):
        found.append(("scan", int(match.group(1), 16)))
    # mc[31] is a code pointer in the observed Orbis mcontext layout and is
    # often the caller of the faulting function.
    for match in re.finditer(r"mc\[31\]=(0x[0-9a-fA-F]+)", source):
        found.append(("caller", int(match.group(1), 16)))

    unique: list[tuple[str, int]] = []
    seen: set[tuple[str, int]] = set()
    for kind, address in found:
        # rip/uc-stack/uc-scan are runtime addresses.  bt and mc[31] are
        # usually ELF offsets, but mc[31] can also be a runtime pointer;
        # normalise by value so both forms resolve against the same base.
        if address < image_base and kind in ("bt", "caller"):
            address += image_base
        if address < image_base or address >= IMAGE_END:
            continue
        key = (kind, address)
        if key not in seen:
            seen.add(key)
            unique.append(key)
    return unique


def load_nm(elf: Path) -> tuple[list[int], list[str]]:
    """Load text symbols from nm for a fallback when DWARF is absent."""
    try:
        result = subprocess.run(
            ["nm", "-n", "-C", "--defined-only", str(elf)],
            text=True,
            capture_output=True,
            check=False,
        )
    except OSError:
        return [], []
    if result.returncode != 0:
        return [], []
    addresses: list[int] = []
    names: list[str] = []
    for line in result.stdout.splitlines():
        parts = line.split(None, 2)
        if len(parts) != 3 or parts[1] not in ("t", "T", "w", "W"):
            continue
        try:
            address = int(parts[0], 16)
        except ValueError:
            continue
        addresses.append(address)
        names.append(parts[2])
    return addresses, names


def nm_lookup(addresses: list[int], names: list[str], offset: int) -> str | None:
    if not addresses:
        return None
    index = bisect.bisect_right(addresses, offset) - 1
    if index < 0:
        return None
    return names[index]


def symbolize(
    elf: Path, addresses: list[int], image_base: int
) -> dict[int, str]:
    """Resolve runtime addresses with addr2line + nm (DWARF may be absent)."""
    if not addresses:
        return {}
    offsets = [address - image_base for address in addresses]
    cmd = ["addr2line", "-f", "-C", "-e", str(elf)]
    cmd.extend(f"0x{offset:x}" for offset in offsets)
    try:
        result = subprocess.run(cmd, text=True, capture_output=True, check=False)
    except OSError:
        return {}
    lines = result.stdout.splitlines() if result.returncode == 0 else []
    nm_addresses, nm_names = load_nm(elf)
    resolved: dict[int, str] = {}
    for index, address in enumerate(addresses):
        function = "??"
        location = "??:?"
        base = index * 2
        if base + 1 < len(lines):
            function = lines[base].strip() or "??"
            location = lines[base + 1].strip()
        if function == "??":
            fallback = nm_lookup(nm_addresses, nm_names, offsets[index])
            if fallback:
                function = fallback
        if function == "??":
            continue
        if location in ("??:0", "??:?"):
            resolved[address] = function
        else:
            resolved[address] = f"{function} ({location})"
    return resolved


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Summarize a Kodi PS4 log bundle.")
    parser.add_argument("bundle", type=Path)
    parser.add_argument("--elf", type=Path, help="kodi-core ELF matching the package")
    parser.add_argument(
        "--image-base",
        type=lambda value: int(value, 0),
        default=IMAGE_BASE,
        help="runtime load base of the executable (default: 0x400000)",
    )
    parser.add_argument(
        "--all",
        action="store_true",
        help="symbolize every crash entry, not only the final fault",
    )
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--top", type=int, default=16, help="number of symbols to print")
    args = parser.parse_args(argv)

    root = args.bundle
    if not root.is_dir():
        parser.error(f"not a directory: {root}")

    crash = read(find_log(root, "crash.log"))
    kodi = read(find_log(root, "kodi.log"))
    mem = read(find_log(root, "mem.log"))
    thread = read(find_log(root, "thread.log"))

    signals = re.findall(r"^=== (\S+) signal=(-?\d+)", crash, re.MULTILINE)
    regs = re.findall(
        r"crash-regs signal=(\d+)\(([^)]+)\).*?rip=(0x[0-9a-f]+).*?rsp=(0x[0-9a-f]+)",
        crash,
    )
    fault_block = last_fault_block(crash)
    fault_regs = re.findall(
        r"crash-regs signal=(\d+)\(([^)]+)\).*?rip=(0x[0-9a-f]+).*?rsp=(0x[0-9a-f]+)",
        fault_block,
    )
    effective_regs = fault_regs[-1] if fault_regs else (regs[-1] if regs else None)
    flex_min, flex_max = flex_range(mem)

    addresses = collect_addresses(crash, args.image_base, args.all)
    symbols: dict[str, int] = {}
    resolved: dict[int, str] = {}
    elf: Path | None = args.elf
    if elf is None:
        default_elf = Path("build/kodi-core.elf")
        if default_elf.is_file():
            elf = default_elf
    if elf is not None and elf.is_file():
        # rip/uc-stack/uc-scan are runtime addresses; bt and mc[31] are
        # normalised to runtime in collect_addresses().  symbolize() subtracts
        # the image base once for every address.
        resolved = symbolize(elf, [address for _, address in addresses], args.image_base)
        for name in resolved.values():
            symbols[name] = symbols.get(name, 0) + 1

    build = re.search(r"Starting Kodi .*?\((.*?)\)", kodi)
    out = {
        "bundle": str(root),
        "crash_entries": len(signals),
        "crash_entries_note": (
            "cumulative blocks; includes historical builds, reboots and "
            "handler re-entry; not distinct crashes"
        ),
        "signals": [sig for sig, _ in signals],
        "last_signal": effective_regs[1] if effective_regs else None,
        "last_regs": {
            "signal": effective_regs[1],
            "rip": effective_regs[2],
            "rsp": effective_regs[3],
        }
        if effective_regs
        else None,
        "bt_frames": count(crash, "  bt["),
        "uc_caller": count(crash, "uc-caller"),
        "uc_stack": count(crash, "uc-stack"),
        "uc_scan": count(crash, "uc-scan"),
        "ps4stack": count(crash, "PS4STACK"),
        "bulk_canary": count(crash, "bulk-canary"),
        "bulk_alloc_fail": count(crash, "bulk-alloc-fail"),
        "bulk_selftest": count(crash, "bulk-selftest"),
        "safety_canary": count(crash, "safety-canary"),
        "ps4runtime": count(kodi, "PS4RUNTIME"),
        "ps4bulk": count(kodi, "PS4BULK"),
        "ps4perf": count(kodi, "PS4PERF"),
        "texture_defer": count(kodi, "texture-defer"),
        "alloc_fail": count(kodi, "alloc-fail") + count(crash, "alloc-fail"),
        "sqlite_nomem": count(kodi, "SQLITE_NOMEM"),
        "thread_canary_lines": count(thread, "THREAD"),
        "flex_min_kb": flex_min,
        "flex_max_kb": flex_max,
        "elf": str(elf) if elf and elf.is_file() else None,
        "image_base": f"0x{args.image_base:x}",
        "build_id": build.group(1) if build else None,
        "symbols": dict(sorted(symbols.items(), key=lambda item: (-item[1], item[0]))),
        "resolved": {f"0x{address:x}": name for address, name in sorted(resolved.items())},
    }

    if args.json:
        json.dump(out, sys.stdout, indent=2)
        sys.stdout.write("\n")
        return 0

    print(f"Bundle: {root}")
    if out["build_id"]:
        print(f"Kodi build: {out['build_id']}")
    print(
        "Crash blocks (cumulative; historical + re-entry, not distinct crashes): "
        f"{out['crash_entries']}  last={out['last_signal']}"
    )
    if out["last_regs"]:
        print(
            "Last regs: signal={} rip={} rsp={}".format(
                out["last_regs"]["signal"], out["last_regs"]["rip"], out["last_regs"]["rsp"]
            )
        )
    print(
        "Stacks: bt={} uc-caller={} uc-stack={} uc-scan={}".format(
            out["bt_frames"], out["uc_caller"], out["uc_stack"], out["uc_scan"]
        )
    )
    print(
        "Canaries: PS4STACK={} bulk={} bulk-alloc={} selftest={} safety={}".format(
            out["ps4stack"],
            out["bulk_canary"],
            out["bulk_alloc_fail"],
            out["bulk_selftest"],
            out["safety_canary"],
        )
    )
    print(
        "Runtime: PS4RUNTIME={} PS4BULK={} PS4PERF={} texture-defer={} alloc-fail={} SQLITE_NOMEM={}".format(
            out["ps4runtime"],
            out["ps4bulk"],
            out["ps4perf"],
            out["texture_defer"],
            out["alloc_fail"],
            out["sqlite_nomem"],
        )
    )
    print(
        "Memory: flex={}..{} KB  thread-canary-lines={}".format(
            out["flex_min_kb"], out["flex_max_kb"], out["thread_canary_lines"]
        )
    )
    if out["symbols"]:
        print(f"Symbols (base {out['image_base']}, elf {out['elf']}):")
        for name, hits in list(out["symbols"].items())[: args.top]:
            print(f"  {hits:3d}  {name}")
    elif elf:
        print(f"Symbols: none resolved (elf {elf})")
    else:
        print("Symbols: no ELF supplied (use --elf build/kodi-core.elf)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
