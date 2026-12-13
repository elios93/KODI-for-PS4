#!/usr/bin/env python3
"""Align the Orbis kernel's mcontext layout from a collected crash.log.

The delivered ucontext layout does not match the SDK's gregs array, so the
handler's mc[] labels cannot be trusted directly. This script tests layout
hypotheses against facts that must hold for the true registers:

  - rsp points inside the thread stack range (printed by the handler),
  - rip points inside the core image (0x400000..0x8000000).

It reads the `mc[]` dump (or `uc-raw[]` from newer builds) plus the stack and
image lines, and reports which hypothesis fits.

Usage: ./scripts/ps4-ucontext-align.py <crash.log>
"""

import argparse
import re
import sys

# FreeBSD ucontext_t: uc_flags, uc_link, uc_sigmask, uc_mcontext.
# sigset_t is 16 bytes on FreeBSD, so mcontext can start at 0x20.
# Two mcontext shapes are commonly seen on amd64:
#   gregs[]   (sigcontext order): rsp=15, rip=16
#   named     (FreeBSD 9/12):      rsp=23, rip=20  (9)  or rsp=27, rip=24 (12)
NAMED_LAYOUTS = {"freebsd9": {"rsp": 23, "rip": 20}, "freebsd12": {"rsp": 27, "rip": 24}}
GREG_LAYOUT = {"rsp": 15, "rip": 16}


def parse_crash(text):
    words = {}
    for index, value in re.findall(r"mc\[(\d+)\]=0x([0-9a-f]+)", text):
        words.setdefault(int(index), int(value, 16))
    raw = {}
    for index, value in re.findall(r"uc-raw\[(\d+)\]=0x([0-9a-f]+)", text):
        raw[int(index)] = int(value, 16)
    stack = re.search(r"stack=(?:unknown )?0x([0-9a-f]+)\.\.0x([0-9a-f]+)", text)
    image = re.search(r"uc-image base=0x([0-9a-f]+) end=0x([0-9a-f]+)", text)
    return {
        "words": words,
        "raw": raw,
        "stack": (int(stack.group(1), 16), int(stack.group(2), 16)) if stack else None,
        "image": (int(image.group(1), 16), int(image.group(2), 16)) if image else None,
    }


def word_at(crash, real_index):
    """Value the kernel wrote at mcontext word `real_index` (absolute from uc)."""
    if crash["raw"]:
        return crash["raw"].get(real_index)
    # Older logs only dump mc[], which the handler reads at 0x28 + 8*i
    # (uc_flags, uc_link, stack_t = 40 bytes before gregs).
    return crash["words"].get(real_index - 5)


def evaluate(crash):
    if not crash["stack"] or not crash["image"]:
        return []
    results = []
    hypotheses = [("gregs@0x28", 0x28, GREG_LAYOUT)]
    for name, layout in NAMED_LAYOUTS.items():
        for base in range(0x00, 0x60, 0x8):
            hypotheses.append((f"named-{name}@0x{base:02x}", base, layout))
    stack_start, stack_end = crash["stack"]
    image_start, image_end = crash["image"]
    for name, base, layout in hypotheses:
        rsp = word_at(crash, (base + 8 * layout["rsp"]) // 8)
        rip = word_at(crash, (base + 8 * layout["rip"]) // 8)
        if rsp is None or rip is None:
            continue
        rsp_ok = stack_start <= rsp < stack_end
        rip_ok = image_start <= rip < image_end
        if rsp_ok and rip_ok:
            results.append((name, rsp, rip))
    return results


def main(argv):
    parser = argparse.ArgumentParser(description="Align the Orbis mcontext layout")
    parser.add_argument("logs", nargs="+", help="crash.log files")
    args = parser.parse_args(argv)

    for path in args.logs:
        with open(path, "r", errors="replace") as stream:
            crash = parse_crash(stream.read())
        fits = evaluate(crash)
        print(f"{path}: stack={'yes' if crash['stack'] else 'no'} "
              f"image={'yes' if crash['image'] else 'no'} raw={len(crash['raw'])} words")
        if not fits:
            print("  no hypothesis fits both rsp-in-stack and rip-in-image")
        for name, rsp, rip in fits:
            print(f"  FITS {name}: rsp=0x{rsp:x} rip=0x{rip:x}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
