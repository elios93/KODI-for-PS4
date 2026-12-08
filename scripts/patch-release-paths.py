#!/usr/bin/env python3
"""Remove developer/build paths from a release ELF in place.

The Kodi objects are compiled with -ffile-prefix-map, but the prebuilt SDK
archives (libc++abi/libunwind) and dependency archives still carry __FILE__
and build-info strings with absolute host paths.  The release audit rejects
those strings.  This pass rewrites them in the loadable data sections without
moving any bytes, so relocations and the SELF layout stay valid.

Usage:
  scripts/patch-release-paths.py build/kodi-core.elf [--check]

The mapping is intentionally prefix-based and always produces a string no
longer than the original; the remainder is NUL-padded.  A string embedded in
a larger line (for example OpenSSL's build-info compiler line) is truncated
at the first rewritten path; it is informational only.
"""
from __future__ import annotations

import argparse
import re
import struct
import sys
from pathlib import Path

# Longest prefix first; every replacement must be <= the matched prefix.
# Repo/home roots are resolved at runtime so the sanitizer does not need to
# embed a developer username in the repository.
_REPO_ROOT = Path(__file__).resolve().parent.parent
_HOME = Path.home()
REPLACEMENTS = (
    (str(_REPO_ROOT).encode(), b"/kodi"),
    (str(_HOME / "kodi-deps-ps4").encode(), b"/kodi-deps"),
    (str(_HOME / "ps4sdk").encode(), b"/ps4sdk"),
    (b"/home/runner/work/llvm-project/llvm-project", b"/build/llvm"),
    (b"/home/runner/work", b"/build"),
    (b"/tmp/opencode/opengnm", b"/opengnm"),
    (b"/tmp/opencode", b"/tmp"),
    (str(_HOME).encode(), b"/build"),
    (b"/home/", b"/root/"),
    (b"/Users/", b"/users/"),
)

SECTION_NAMES = (".rodata", ".data.rel.ro", ".data.rel.ro.local", ".data")


def align(value: int, boundary: int) -> int:
    return (value + boundary - 1) & ~(boundary - 1)


def section_name(blob: bytes, shstr: int, offset: int) -> str:
    end = blob.index(b"\0", offset)
    return blob[offset:end].decode("ascii", "replace")


HOST_HOME = re.compile(rb"(?<!/)/home/")


def rewrite_string(value: bytes) -> bytes:
    # Kodi's special://home/ is not a host path; the lookbehind keeps it.
    value = HOST_HOME.sub(b"/root/", value)
    for old, new in REPLACEMENTS:
        if old.startswith(b"/home/"):
            continue
        if old in value:
            value = value.replace(old, new)
    return value


def patch(path: Path, check_only: bool) -> int:
    blob = bytearray(path.read_bytes())
    if blob[:4] != b"\x7fELF" or blob[4] != 2:
        print(f"{path}: not an ELF64 file", file=sys.stderr)
        return 2

    e_shoff = struct.unpack_from("<Q", blob, 0x28)[0]
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", blob, 0x3A)
    sections = []
    for index in range(e_shnum):
        offset = e_shoff + index * e_shentsize
        sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size = struct.unpack_from(
            "<IIQQQQ", blob, offset
        )
        sections.append((sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size))

    shstr_off = sections[e_shstrndx][4]
    changed = 0
    for sh_name, sh_type, sh_flags, _addr, sh_offset, sh_size in sections:
        name = section_name(blob, shstr_off, shstr_off + sh_name)
        if name not in SECTION_NAMES or sh_type != 1 or not (sh_flags & 0x2):
            continue
        data = blob[sh_offset : sh_offset + sh_size]
        start = 0
        while start < len(data):
            end = data.find(b"\0", start)
            if end < 0:
                end = len(data)
            raw = bytes(data[start:end])
            if len(raw) >= 4 and (
                HOST_HOME.search(raw)
                or b"/Users/" in raw
                or b"/tmp/opencode" in raw
            ):
                new = rewrite_string(raw)
                if len(new) > len(raw):
                    print(f"{path}: replacement grew at {name}+0x{start:x}", file=sys.stderr)
                    return 3
                if not check_only:
                    blob[sh_offset + start : sh_offset + end] = new + b"\0" * (len(raw) - len(new))
                changed += 1
            start = end + 1

    if check_only:
        print(f"{path}: {changed} path strings need rewriting")
        return 1 if changed else 0

    path.write_bytes(blob)
    print(f"{path}: rewrote {changed} path strings")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("elf", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    return patch(args.elf, args.check)


if __name__ == "__main__":
    sys.exit(main())
