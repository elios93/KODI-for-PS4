#!/usr/bin/env python3
"""Verify the port manifests without applying the series.

port/MANIFEST stores patch hashes relative to port/ and overlay hashes
relative to port/overlay/ (a historical mixed layout).  port/diag/MANIFEST
stores everything relative to port/diag/.  This checker resolves each line
accordingly and fails on a missing file or a changed digest.
"""
from __future__ import annotations

import hashlib
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LINE = re.compile(r"^([0-9a-f]{64})  (.+)$")


def digest(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def check_manifest(manifest: Path, resolver) -> list[str]:
    errors: list[str] = []
    count = 0
    try:
        lines = manifest.read_text(errors="replace").splitlines()
    except OSError as exc:
        return [f"{manifest}: {exc}"]
    for line in lines:
        match = LINE.match(line)
        if not match:
            continue
        expected, relative = match.groups()
        path = resolver(relative)
        count += 1
        if not path.is_file():
            errors.append(f"{manifest.parent.name}: missing {relative} -> {path}")
            continue
        actual = digest(path)
        if actual != expected:
            errors.append(f"{manifest.parent.name}: digest mismatch {relative}")
    if count == 0:
        errors.append(f"{manifest}: no digest lines")
    return errors


def main() -> int:
    errors = []
    errors += check_manifest(
        ROOT / "port/MANIFEST",
        lambda rel: (ROOT / "port" / rel)
        if rel.startswith("patches/")
        else (ROOT / "port/overlay" / rel.lstrip("./")),
    )
    diag = ROOT / "port/diag"
    if diag.is_dir():
        errors += check_manifest(
            diag / "MANIFEST",
            lambda rel: diag / rel,
        )
    else:
        print("port manifests: diagnostic series absent, skipped")
    if errors:
        for error in errors[:20]:
            print(f"[FAIL] {error}")
        print(f"port manifests: {len(errors)} error(s)")
        return 1
    print("port manifests: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
