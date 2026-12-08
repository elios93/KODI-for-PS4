#!/usr/bin/env python3
"""Verify the OpenOrbis support modules copied into the Kodi PS4 PKG.

The three files are not built by this project: they come from the OpenOrbis
samples.  Pin their hashes so a different SDK or a replaced sample cannot
silently change the packaged modules.  Values match the OpenOrbis v0.5.4
samples and the OpenOrbis-ARM64-Kit reference.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import sys
from pathlib import Path

EXPECTED = {
    "sce_sys/about/right.sprx":
        "e3416f9c6152276b494982baf7b65ebcd8052274ffc42f95a776318022842b64",
    "sce_module/libc.prx":
        "39ad53672bb0b14895f8465eb1619478ab935f5afe5dbf69c15f02cfc0a75ce6",
    "sce_module/libSceFios2.prx":
        "3f8236c5996cf8e9917b8d27706d9743f6603d89de3b9859eacbb9f466b19c01",
}


def sdk_root(explicit: str | None) -> Path | None:
    candidates = [
        explicit,
        os.environ.get("OO_PS4_TOOLCHAIN"),
        os.environ.get("PS4SDK"),
        str(Path.home() / "ps4sdk/OpenOrbis/PS4Toolchain"),
    ]
    for candidate in candidates:
        if candidate and (Path(candidate) / "samples").is_dir():
            return Path(candidate)
    return None


def find_module(root: Path, relative: str) -> Path | None:
    matches = sorted(root.glob(f"samples/*/{relative}"))
    return matches[0] if matches else None


def digest(path: Path) -> str:
    value = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            value.update(chunk)
    return value.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--sdk", help="OpenOrbis SDK root")
    parser.add_argument("--strict", action="store_true",
                        help="fail instead of skipping when the SDK is absent")
    args = parser.parse_args()

    root = sdk_root(args.sdk)
    if root is None:
        message = "support modules: OpenOrbis SDK not found"
        if args.strict:
            print(f"[FAIL] {message}")
            return 1
        print(f"[SKIP] {message}")
        return 0

    failed = 0
    for relative, expected in EXPECTED.items():
        path = find_module(root, relative)
        if path is None:
            print(f"[FAIL] support modules: missing {relative}")
            failed += 1
            continue
        actual = digest(path)
        if actual != expected:
            print(f"[FAIL] support modules: {relative} {actual}")
            failed += 1
        else:
            print(f"[PASS] support modules: {relative} {actual[:12]}…")

    print(f"support modules: {'FAIL' if failed else 'PASS'} ({root})")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
