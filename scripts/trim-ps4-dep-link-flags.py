#!/usr/bin/env python3
"""Remove dead PS4 native-library link flags from dependency metadata.

The PS4 dependency builds bake `-lSceAppContent -lSceRtc
-lSceShellCoreUtil` into libcurl.pc, CURLConfig.cmake, freetype, zlib,
pcre2 and pugixml targets.  The libraries are not referenced by the
artifacts and `--as-needed` drops them, but they make
`check-ps4-native-libs.py --strict` fail and add noise to every link.

Usage:
  python3 scripts/trim-ps4-dep-link-flags.py [DEPS_DIR ...]

Default DEPS_DIR is $DEPS_PS4 or $HOME/kodi-deps-ps4.  The rewrite is
idempotent; files are only replaced when their content changes.
"""

from __future__ import annotations

import os
import re
import sys
from pathlib import Path

DEAD = ("SceAppContent", "SceRtc", "SceShellCoreUtil")
DEAD_FLAGS = tuple(f"-l{name}" for name in DEAD)
CMAKE_RE = re.compile(r'(?:(?<=^)|(?<=[;\s"(]))(?:%s)(?=[;\s")]|$)' % "|".join(DEAD))


def candidates(root: Path):
    for pattern in (
        "lib/pkgconfig/*.pc",
        "lib/cmake/**/*.cmake",
        "bin/curl-config",
    ):
        yield from root.glob(pattern)


def clean_text(text: str, path: Path) -> str:
    original = text
    for flag in DEAD_FLAGS:
        text = re.sub(rf"(?<!\S){re.escape(flag)}(?!\S)", "", text)
    # CMake target properties use semicolon-separated names, sometimes
    # quoted or embedded in a longer string.
    text = CMAKE_RE.sub("", text)
    text = re.sub(r";{2,}", ";", text)
    text = re.sub(r'";+', '"', text)
    text = re.sub(r';"', '"', text)
    if path.suffix == ".pc" or path.name == "curl-config":
        text = re.sub(r"[ \t]{2,}", " ", text)
        text = re.sub(r"[ \t]+$", "", text, flags=re.MULTILINE)
    return text


def main() -> int:
    roots = sys.argv[1:]
    if not roots:
        roots = [os.environ.get("DEPS_PS4") or os.path.expanduser("~/kodi-deps-ps4")]

    changed = 0
    scanned = 0
    for root_arg in roots:
        root = Path(root_arg).expanduser().resolve()
        if not root.is_dir():
            print(f"trim-deps: missing {root}", file=sys.stderr)
            return 2
        for path in candidates(root):
            if not path.is_file():
                continue
            scanned += 1
            text = path.read_text(encoding="utf-8", errors="surrogateescape")
            updated = clean_text(text, path)
            if updated == text:
                continue
            path.write_text(updated, encoding="utf-8", errors="surrogateescape")
            print(f"trim-deps: cleaned {path}")
            changed += 1

    print(f"trim-deps: {scanned} files scanned, {changed} changed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
