#!/usr/bin/env python3
"""Host test for ps4-symbolize.py with a synthetic symbol map."""

import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("symbolize",
                                              os.path.join(HERE, "ps4-symbolize.py"))
symbolize = importlib.util.module_from_spec(spec)
spec.loader.exec_module(symbolize)

failures = 0


def check(condition, what):
    global failures
    if not condition:
        print(f"FAIL: {what}", file=sys.stderr)
        failures += 1


NM = """\
0000000000004000 T _start
0000000000010000 T main
0000000000010100 t helper(int)
0000000000010200 T exported_probe
0000000000020000 T late_function
0000000000021000 d data_table
"""


def main():
    table = symbolize.parse_nm(NM.splitlines())
    check(len(table) == 6, f"parses all symbols (got {len(table)})")
    check(table == sorted(table), "table sorted by address")

    name, offset, kind = symbolize.resolve(table, 0x10180)
    check(name == "helper(int)" and offset == 0x80 and kind == "t",
          "resolves inside a local function")

    name, offset, kind = symbolize.resolve(table, 0x21010)
    check(name == "data_table" and kind == "d", "data symbols keep their type")

    name, offset, _kind = symbolize.resolve(table, 0x10000)
    check(name == "main" and offset == 0, "exact match")

    name, offset, _kind = symbolize.resolve(table, 0x1FE00)
    check(name == "exported_probe" and offset == 0xFC00, "nearest below")

    name, offset, _kind = symbolize.resolve(table, 0x100)
    check(name is None, "below the first symbol is unresolved")

    # Runtime addresses: the eboot is linked at 0 and loaded at 0x400000.
    check(symbolize.normalize(0x410180, 0x400000) == 0x10180, "normalize runtime address")
    check(symbolize.normalize(0x10180, 0) == 0x10180, "normalize link address")

    crash = """
  uc-image base=0x400000 end=0x8000000 rip=0x0 rip_off=0x0 stack=0x7ed81c000..0x7ed91c000 rsp=0x7ed9197c8
  uc-scan[00] @0x7ed9197c8 = 0x410180
  uc-scan[01] @0x7ed9197e8 = 0x7ed919800
  mc[31]=0x0000000000410200
"""
    addresses = symbolize.crash_addresses(crash, image=(0x400000, 0x8000000),
                                         stack=(0x7ed81c000, 0x7ed91c000))
    check(0x410180 in addresses, "scan code pointer collected")
    check(0x410200 in addresses, "mc code slot collected")
    check(0x7ed919800 not in addresses, "stack pointer is not treated as code")

    if failures == 0:
        print("test-ps4-symbolize: PASS")
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main())
