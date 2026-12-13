#!/usr/bin/env python3
"""Host test for ps4-ucontext-align.py with synthetic crash logs."""

import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("ucontext_align",
                                              os.path.join(HERE, "ps4-ucontext-align.py"))
align = importlib.util.module_from_spec(spec)
spec.loader.exec_module(align)

failures = 0


def check(condition, what):
    global failures
    if not condition:
        print(f"FAIL: {what}", file=sys.stderr)
        failures += 1


def crash_log(mc_values, stack="0x7ee0bc000..0x7ee1bc000",
              image="base=0x400000 end=0x8000000"):
    lines = []
    for index, value in mc_values.items():
        lines.append(f"  mc[{index:02d}]=0x{value:016x}")
    lines.append(f"  uc-image {image} rip=0x0 rip_off=0x0 stack={stack} rsp=0x0")
    return "\n".join(lines)


def main():
    # named-freebsd12 layout at 0x20: rip at index 24, rsp at 27 as absolute
    # mcontext indices; the handler dumps word i at 0x28 + 8i, so
    # mc[23] = mcontext[24] (rip) and mc[26] = mcontext[27] (rsp).
    values = {23: 0x47E04C, 26: 0x7EE0BC800}
    crash = align.parse_crash(crash_log(values))
    fits = align.evaluate(crash)
    names = [name for name, _rsp, _rip in fits]
    check("named-freebsd12@0x20" in names, "named FreeBSD 12 layout detected")
    check(any(name == "named-freebsd9@0x40" for name in names),
          "the shifted FreeBSD 9 shape explains the same words")
    fit = next((f for f in fits if f[0] == "named-freebsd12@0x20"), None)
    check(fit is not None and fit[1] == 0x7EE0BC800, "rsp reported from the stack")
    check(fit is not None and fit[2] == 0x47E04C, "rip reported from the image")

    # A null rip (call through a null pointer) fits no layout.
    null_crash = align.parse_crash(crash_log({23: 0x0, 26: 0x7ED9197C8},
                                            stack="0x7ed81c000..0x7ed91c000"))
    check(align.evaluate(null_crash) == [], "null rip fits no hypothesis")

    # Raw dumps (newer builds) take precedence over mc[].
    raw = crash_log({23: 0xDEAD, 26: 0xDEAD}) + "\n" + \
        "\n".join(f"  uc-raw[{i:02d}]=0x{0:016x}" for i in range(64)) + \
        "\n  uc-raw[28]=0x000000000047e04c\n  uc-raw[31]=0x00000007ee0bc800\n"
    raw_crash = align.parse_crash(raw)
    raw_fits = align.evaluate(raw_crash)
    check(any(name == "named-freebsd12@0x20" for name, _r, _i in raw_fits),
          "raw context is used when present")

    if failures == 0:
        print("test-ps4-ucontext-align: PASS")
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main())
