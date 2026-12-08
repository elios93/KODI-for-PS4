#!/usr/bin/env python3
"""Check relative Markdown links in the internal documentation tree.

The public templates under docs/public/ and docs/PUBLIC-README.md are
intentionally written for the generated snapshot, where the relative root
is different; they are excluded here and checked by public-snapshot.sh.
"""

from __future__ import annotations

import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LINK = re.compile(r"\[[^\]]*\]\(([^)#\s]+)(?:#[^)]*)?\)")
SKIP_DIRS = {ROOT / "docs" / "public"}
SKIP_FILES = {ROOT / "docs" / "PUBLIC-README.md"}


def is_skipped(path: Path) -> bool:
    if path in SKIP_FILES:
        return True
    return any(parent == path or parent in path.parents for parent in SKIP_DIRS)


def main() -> int:
    failures = 0
    checked = 0

    candidates = list((ROOT / "docs").rglob("*.md"))
    candidates += [ROOT / "README.md", ROOT / "AGENTS.md", ROOT / "port" / "README.md"]

    for source in candidates:
        if not source.is_file() or is_skipped(source):
            continue
        text = source.read_text(encoding="utf-8", errors="ignore")
        for match in LINK.finditer(text):
            target = match.group(1).strip()
            if target.startswith(("http://", "https://", "mailto:", "#")):
                continue
            destination = (source.parent / target).resolve()
            checked += 1
            if not destination.exists():
                print(f"{source.relative_to(ROOT)}: missing {target}")
                failures += 1

    print(f"docs link check: {checked} links, {failures} broken")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
