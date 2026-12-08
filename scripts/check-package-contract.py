#!/usr/bin/env python3
"""Package contract gate for the Kodi PS4 port.

Checks that a staged package keeps the runtime agnostic and that a built-in
binary add-on is represented by metadata/resources only:

  * slim packages carry no static add-on archives (.a);
  * no provider playlist/EPG payload is embedded in the package;
  * with PS4_BUILTIN_PVR=ON the pvr.iptvsimple metadata is present, its .so
    is absent, and the ELF exposes the built-in ADDON entry points;
  * with PS4_BUILTIN_PVR=OFF the pvr.iptvsimple payload is absent.

Usage:
  ./scripts/check-package-contract.py --stage build/core-stage \
      --elf build/kodi-core.elf --expect-pvr ON --slim 1
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

PROVIDER_SUFFIXES = {".m3u", ".m3u8", ".xmltv", ".epg"}


def fail(message: str) -> None:
    print(f"[FAIL] {message}")
    raise SystemExit(1)


def ok(message: str) -> None:
    print(f"[PASS] {message}")


def skip(message: str) -> None:
    print(f"[SKIP] {message}")


def read_text(path: Path) -> str:
    try:
        return path.read_text(errors="replace")
    except OSError as exc:
        fail(f"cannot read {path}: {exc}")


def nm_symbols(elf: Path) -> str:
    try:
        result = subprocess.run(
            ["nm", "-C", str(elf)],
            capture_output=True,
            text=True,
            timeout=120,
            check=False,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        fail(f"cannot inspect {elf}: {exc}")
    if result.returncode != 0:
        fail(f"nm failed for {elf}: {result.stderr.strip()[:200]}")
    return result.stdout


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--stage", required=True, type=Path)
    parser.add_argument("--elf", type=Path)
    parser.add_argument("--expect-pvr", default="OFF")
    parser.add_argument("--slim", default="0")
    args = parser.parse_args()

    stage = args.stage
    addons = stage / "media" / "kodi" / "addons"
    if not addons.is_dir():
        fail(f"missing staged addons directory: {addons}")

    slim = str(args.slim).lower() in {"1", "on", "true", "yes"}
    expect_pvr = str(args.expect_pvr).upper() == "ON"

    if slim:
        archives = sorted(p for p in addons.rglob("*.a") if p.is_file())
        if archives:
            fail(f"slim package still carries static archives: {archives[0]}")
        ok("slim package has no static add-on archives")

    provider = [
        p for p in addons.rglob("*") if p.is_file() and p.suffix.lower() in PROVIDER_SUFFIXES
    ]
    if provider:
        fail(f"provider payload embedded in the package: {provider[0]}")
    ok("no provider playlist/EPG payload in the package")

    pvr = addons / "pvr.iptvsimple"
    if not expect_pvr:
        if pvr.exists():
            fail("pvr.iptvsimple payload present while the built-in is OFF")
        ok("pvr.iptvsimple built-in is OFF and no payload is staged")
        return 0

    addon_xml = pvr / "addon.xml"
    if not addon_xml.is_file():
        fail(f"missing built-in PVR metadata: {addon_xml}")
    xml = read_text(addon_xml)
    if 'id="pvr.iptvsimple"' not in xml:
        fail("pvr.iptvsimple addon.xml has an unexpected id")
    if 'point="kodi.pvrclient"' not in xml:
        fail("pvr.iptvsimple addon.xml is not a kodi.pvrclient add-on")
    ok("pvr.iptvsimple metadata is staged")

    if not (pvr / "resources" / "settings.xml").is_file() and not (
        pvr / "resources" / "instance-settings.xml"
    ).is_file():
        fail("pvr.iptvsimple has no settings resources")
    ok("pvr.iptvsimple settings resources are staged")

    forbidden = [p for p in pvr.rglob("*") if p.is_file() and p.suffix in {".so", ".a"}]
    if forbidden:
        fail(f"built-in PVR must not carry a loadable library: {forbidden[0]}")
    ok("pvr.iptvsimple carries no .so/.a (built-in)")

    if args.elf is None or not args.elf.is_file():
        fail(f"missing ELF to verify the built-in registry: {args.elf}")
    symbols = nm_symbols(args.elf)
    if not re.search(r"\bADDON_Create\b", symbols):
        fail("ELF does not expose ADDON_Create for the built-in PVR")
    if not re.search(r"\bADDON_GetTypeVersion\b", symbols):
        fail("ELF does not expose ADDON_GetTypeVersion for the built-in PVR")
    ok("ELF exposes the built-in ADDON entry points")

    blob = args.elf.read_bytes()
    if b"pvr.iptvsimple" not in blob:
        fail("ELF does not reference the pvr.iptvsimple built-in id")
    ok("ELF references the pvr.iptvsimple built-in id")

    return 0


if __name__ == "__main__":
    sys.exit(main())
