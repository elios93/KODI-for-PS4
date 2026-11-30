#!/usr/bin/env python3
"""Check the PS4 native-library registry against the real ELF.

Usage:
  python3 scripts/check-ps4-native-libs.py [--strict]

Checks:
  - every DT_NEEDED libSce*/libkernel is registered as linked;
  - every registered linked library is in DT_NEEDED;
  - every linked entry has the expected sce* symbols;
  - every used-runtime entry has a load path and its .sprx is referenced;
  - the build link line has no dead -lSce* flags.

Dead link flags are warnings by default because --as-needed already drops
them from the ELF. Use --strict to fail on them before a cleanup build.
"""

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ELF = ROOT / "build/kodi-core.elf"
REGISTRY = ROOT / "docs/ps4-native-libs.json"


def run(cmd):
    return subprocess.check_output(cmd, text=True, stderr=subprocess.DEVNULL)


def needed_libraries():
    out = run(["readelf", "-d", str(ELF)])
    needed = set(re.findall(r"\[(lib[^\]]+)\]", out))
    return {n for n in needed if n.startswith("libSce") or n == "libkernel.so"}


def undefined_sce_symbols():
    out = run(["nm", "-D", str(ELF)])
    symbols = set()
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 2 and parts[0] == "U" and parts[1].startswith("sce"):
            symbols.add(parts[1])
    return symbols


def elf_strings():
    return run(["strings", "-a", str(ELF)])


def link_line_libraries():
    candidates = list(ROOT.glob("build/*/CMakeFiles/kodi.dir/link.txt"))
    home_build = Path.home() / "kodi-build-ps4/CMakeFiles/kodi.dir/link.txt"
    if home_build.exists():
        candidates.append(home_build)
    candidates = sorted(candidates, key=lambda p: p.stat().st_mtime)
    if not candidates:
        return set(), None
    path = candidates[-1]
    libs = set()
    for token in path.read_text(errors="ignore").split():
        if token == "-lkernel":
            libs.add("libkernel.so")
        elif token.startswith("-lSce"):
            libs.add(f"lib{token[2:]}.so")
    return libs, path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--strict", action="store_true", help="fail on dead link flags")
    args = parser.parse_args()

    if not ELF.exists():
        print(f"missing ELF: {ELF}", file=sys.stderr)
        return 2
    if not REGISTRY.exists():
        print(f"missing registry: {REGISTRY}", file=sys.stderr)
        return 2

    data = json.loads(REGISTRY.read_text())
    entries = data["libraries"]
    by_library = {e["library"]: e for e in entries if e.get("library")}
    linked_entries = [e for e in entries if e.get("status") == "linked"]
    runtime_entries = [e for e in entries if e.get("status") == "used-runtime"]
    used_entries = [e for e in entries if e.get("status") == "used"]

    needed = needed_libraries()
    symbols = undefined_sce_symbols()
    strings = elf_strings()
    link_libs, link_path = link_line_libraries()

    errors = []
    warnings = []

    missing = sorted(needed - set(by_library))
    if missing:
        errors.append("DT_NEEDED libraries missing from the registry: " + ", ".join(missing))

    registered_linked = {e["library"] for e in linked_entries}
    not_linked = sorted(registered_linked - needed)
    if not_linked:
        errors.append("registered as linked but not in DT_NEEDED: " + ", ".join(not_linked))

    linked_symbols = 0
    for entry in linked_entries:
        prefixes = entry.get("prefixes") or []
        actual = sum(1 for s in symbols if any(s.startswith(p) for p in prefixes))
        linked_symbols += actual
        if actual == 0:
            errors.append(f"{entry['library']}: linked but no sce* symbol matches {prefixes}")
        if entry.get("symbols") not in (None, actual):
            warnings.append(
                f"{entry['library']}: registry says {entry['symbols']} symbols, ELF has {actual}"
            )

    for entry in used_entries:
        prefixes = entry.get("prefixes") or []
        actual = sum(1 for s in symbols if any(s.startswith(p) for p in prefixes))
        if actual == 0:
            errors.append(f"{entry['library']}: status 'used' but no sce* symbol matches")

    runtime_registered = {e["library"] for e in runtime_entries}
    sprx_libs = {
        f"libSce{name}.so" for name in re.findall(r"libSce([A-Za-z0-9_]+)\.sprx", strings)
    }
    unregistered_runtime = sorted(sprx_libs - needed - runtime_registered)
    if unregistered_runtime:
        errors.append(
            "runtime .sprx libraries missing from the registry: "
            + ", ".join(unregistered_runtime)
        )

    runtime_symbols = 0
    for entry in runtime_entries:
        name = entry["name"]
        load = entry.get("load") or ""
        if not load:
            errors.append(f"{entry['library']}: used-runtime without a load path")
        needle = f"libSce{name}.sprx"
        if needle not in strings:
            errors.append(f"{entry['library']}: {needle} not referenced by the ELF")
        expected = entry.get("symbols") or 0
        if name == "Videodec2":
            actual = len(set(re.findall(r"sceVideodec2[A-Za-z0-9]+", strings)))
            runtime_symbols += actual
            if actual < expected:
                errors.append(
                    f"{entry['library']}: expected {expected} dlsym symbols, found {actual}"
                )
        elif expected:
            errors.append(f"{entry['library']}: runtime entries must have symbols=0 or Videodec2")

    if link_path:
        unused = sorted(link_libs - needed)
        for library in unused:
            warnings.append(f"{library}: linked in {link_path.name} but dropped by --as-needed")
        not_in_link = sorted(needed - link_libs)
        for library in not_in_link:
            warnings.append(f"{library}: DT_NEEDED but absent from {link_path.name}")

    print(f"ELF NEEDED: {len(needed)} native libraries")
    for library in sorted(needed):
        entry = by_library.get(library)
        print(f"  {library:36} {entry['status'] if entry else 'MISSING':12}")
    print(f"Registered linked: {len(linked_entries)} · linked symbols: {linked_symbols}")
    print(f"Registered runtime: {len(runtime_entries)} · dlsym symbols: {runtime_symbols}")
    if link_path:
        try:
            shown = link_path.relative_to(ROOT)
        except ValueError:
            shown = link_path
        print(f"Link line: {shown}")
    else:
        print("Link line: not found (build tree absent)")

    if errors:
        print("\nERRORS:")
        for message in errors:
            print("  " + message)
    if warnings:
        print("\nWARNINGS:")
        for message in warnings:
            print("  " + message)

    failed = bool(errors) or (args.strict and bool(warnings))
    print("\nRESULT:", "FAIL" if failed else ("OK (warnings)" if warnings else "OK"))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
