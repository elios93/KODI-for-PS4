#!/usr/bin/env python3
"""Resolve PS4 runtime addresses to symbols with the build's .nm map.

The eboot is linked at ELF address 0 and loaded at 0x400000, so a runtime
address minus the base is the link-time value that llvm-nm lists. The
script can also pull the candidate code pointers out of a crash.log
(uc-scan/uc-caller lines and mc[] slots), which is the manual step that
used to be done by hand when a crash is collected.

Usage:
  ./scripts/ps4-symbolize.py --nm build/symbols/kodi-core-0.1.4ci.nm 0x47e04c 0x1edd911
  ./scripts/ps4-symbolize.py --nm ... --crash build/crash-.../crash.log
"""

import argparse
import bisect
import re
import sys


def parse_nm(lines):
    symbols = []
    for line in lines:
        parts = line.split(None, 2)
        if len(parts) < 3:
            continue
        try:
            address = int(parts[0], 16)
        except ValueError:
            continue
        symbols.append((address, parts[1], parts[2].strip()))
    symbols.sort()
    return symbols


CODE_TYPES = set("TtWwIi")


def resolve(symbols, address):
    """Return (symbol, offset, type) for the greatest symbol <= address."""
    if not symbols:
        return None, 0, None
    keys = [entry[0] for entry in symbols]
    index = bisect.bisect_right(keys, address) - 1
    if index < 0:
        return None, 0, None
    base, kind, name = symbols[index]
    return name, address - base, kind


def normalize(address, base):
    return address - base if address >= base else address


def crash_addresses(text, image, stack):
    """Code-looking pointers from a crash.log: scan/caller lines and mc[]."""
    image_start, image_end = image
    stack_start, stack_end = stack
    found = []
    for value in re.findall(r"uc-(?:scan|caller)\[\d+\][^=]*= 0x([0-9a-f]+)", text):
        found.append(int(value, 16))
    for value in re.findall(r"mc\[\d+\]=0x([0-9a-f]+)", text):
        found.append(int(value, 16))
    result = []
    for address in found:
        if stack_start <= address < stack_end:
            continue
        if image_start <= address < image_end and address not in result:
            result.append(address)
    return result


def parse_crash_ranges(text):
    image = (0x400000, 0x8000000)
    stack = (0, 0)
    match = re.search(r"uc-image base=0x([0-9a-f]+) end=0x([0-9a-f]+)", text)
    if match:
        image = (int(match.group(1), 16), int(match.group(2), 16))
    match = re.search(r"stack=(?:unknown )?0x([0-9a-f]+)\.\.0x([0-9a-f]+)", text)
    if match:
        stack = (int(match.group(1), 16), int(match.group(2), 16))
    return image, stack


def main(argv):
    parser = argparse.ArgumentParser(description="Resolve PS4 addresses to symbols")
    parser.add_argument("--nm", required=True, help="llvm-nm output of the build")
    parser.add_argument("--base", default="0x400000", help="runtime image base")
    parser.add_argument("--crash", help="crash.log to take candidate pointers from")
    parser.add_argument("addresses", nargs="*", help="runtime addresses (hex)")
    args = parser.parse_args(argv)

    with open(args.nm, errors="replace") as stream:
        symbols = parse_nm(stream)
    base = int(args.base, 16)

    addresses = [int(value, 16) for value in args.addresses]
    if args.crash:
        with open(args.crash, errors="replace") as stream:
            text = stream.read()
        image, stack = parse_crash_ranges(text)
        addresses += crash_addresses(text, image, stack)

    if not addresses:
        parser.error("no addresses: pass them or --crash")
    for address in addresses:
        name, offset, kind = resolve(symbols, normalize(address, base))
        if not name:
            print(f"0x{address:x} -> ?")
            continue
        section = "code" if kind in CODE_TYPES else "data"
        print(f"0x{address:x} -> {name}+0x{offset:x} [{section}]")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
