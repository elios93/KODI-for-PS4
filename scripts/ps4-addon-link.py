#!/usr/bin/env python3
"""Create a PS4 add-on linker script with init/fini array boundaries.

The Orbis SDK's link.x places .init_array and .fini_array but does not
export __init_array_start/__init_array_end.  scripts/ps4-addon-crt.cpp
needs those symbols to run the C++ static constructors before the add-on's
module_start() returns.

Usage:
  ./scripts/ps4-addon-link.py --out build/ps4-addon-link.x
  OO_PS4_TOOLCHAIN=/path/to/PS4Toolchain ./scripts/ps4-addon-link.py

The generated file is a copy of the SDK script, so keep using the SDK
version when the toolchain is updated.
"""

from __future__ import annotations

import argparse
import os
import re
import sys

INIT_BLOCK = re.compile(r"(\.init_array\s*:\s*\{)(.*?)(\n\s*\})", re.DOTALL)
FINI_BLOCK = """
\t.fini_array : {
\t\t__fini_array_start = .;
\t\tKEEP (*(SORT_BY_INIT_PRIORITY(.fini_array.*)))
\t\tKEEP (*(.fini_array))
\t\t__fini_array_end = .;
\t}
"""


def default_sdk() -> str:
    return os.environ.get(
        "OO_PS4_TOOLCHAIN", os.path.expanduser("~/ps4sdk/OpenOrbis/PS4Toolchain")
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", default=default_sdk(), help="PS4 SDK root")
    parser.add_argument("--out", default="build/ps4-addon-link.x", help="output linker script")
    args = parser.parse_args()

    source = os.path.join(args.sdk, "link.x")
    if not os.path.isfile(source):
        print(f"error: {source} not found", file=sys.stderr)
        return 1

    with open(source, encoding="utf-8") as handle:
        text = handle.read()

    match = INIT_BLOCK.search(text)
    if not match:
        print(f"error: .init_array block not found in {source}", file=sys.stderr)
        return 1

    body = match.group(2)
    if "__init_array_start" not in body:
        inner = body.strip("\n")
        body = "\n\t\t__init_array_start = .;\n" + inner + "\n\t\t__init_array_end = .;\n\t"

    init_block = match.group(1) + body + match.group(3)
    suffix = "" if ".fini_array" in text else FINI_BLOCK
    result = text[: match.start()] + init_block + suffix + text[match.end() :]

    os.makedirs(os.path.dirname(os.path.abspath(args.out)) or ".", exist_ok=True)
    with open(args.out, "w", encoding="utf-8") as handle:
        handle.write(result)

    print(f"wrote {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
