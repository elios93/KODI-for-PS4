#!/usr/bin/env python3
"""Host test for the journal reader and the sink ring (ps4-journalctl.py).

Usage: test-ps4-journal.py <sink-binary>
"""

import glob
import importlib.util
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("ps4_journalctl",
                                              os.path.join(HERE, "ps4-journalctl.py"))
journalctl = importlib.util.module_from_spec(spec)
spec.loader.exec_module(journalctl)

failures = 0


def check(condition, what):
    global failures
    if not condition:
        print(f"FAIL: {what}", file=sys.stderr)
        failures += 1


def main():
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    sink = sys.argv[1]

    with tempfile.TemporaryDirectory(prefix="ps4-journal-") as tmp:
        env = dict(os.environ)
        env["PS4_JOURNAL_DIR"] = tmp
        env["PS4_JOURNAL_LEVEL"] = "7"
        result = subprocess.run([sink, tmp], env=env, capture_output=True, text=True, timeout=300)
        check(result.returncode == 0, f"sink exits 0 ({result.stderr.strip()})")

        segments = sorted(glob.glob(os.path.join(tmp, "journal.*.log")))
        check(len(segments) == 8, f"ring keeps exactly 8 segments (got {len(segments)})")

        entries = journalctl.iter_entries([tmp])
        check(len(entries) > 30000, f"reader sees most entries ({len(entries)})")
        check(all(len(journalctl.format_raw(e)) <= 1024 for e in entries),
              "every entry fits the line bound")
        check(entries == sorted(entries, key=lambda e: (e["ts"], e["seq"])),
              "entries sorted oldest first")
        boots = {e["boot"] for e in entries}
        check(len(boots) == 1, "single boot id across the ring")

        last = entries[-1]
        check(last["unit"] == "crash" and "evt=signal-async" in last["msg"],
              "newest entry is the async crash event")
        check(any("evt=test i=0 " in e["msg"] for e in entries) is False,
              "oldest segment was overwritten by the ring")

        indexed = [e for e in entries if "evt=test i=" in e["msg"]]
        first_kept = min(int(e["msg"].split("i=")[1].split()[0]) for e in indexed)
        check(first_kept > 0, f"first entries dropped (first kept i={first_kept})")

        for unit in ("module", "owner", "runtime", "crash"):
            filtered = journalctl.filter_entries(entries, unit=unit)
            check(len(filtered) > 0 and all(e["unit"] == unit for e in filtered),
                  f"unit filter keeps only {unit}")

        severe = journalctl.filter_entries(entries, priority=2)
        check(all(e["prio"] <= 2 for e in severe),
              "priority filter keeps severities <= 2")
        check(any(e["prio"] == 2 for e in severe), "priority filter keeps the crash")

        by_boot = journalctl.filter_entries(entries, boot=last["boot"])
        check(len(by_boot) == len(entries), "boot filter matches the only boot")

        since = journalctl.filter_entries(entries, since=last["ts"] / 1000.0)
        check(len(since) < len(entries) and since, "since filter drops older entries")

        grep = journalctl.filter_entries(entries, grep="evt=signal sig=11")
        check(len(grep) == 1, "grep finds the synchronous crash entry")

        # CLI end to end: short, raw and json output parse.
        cli = subprocess.run([sys.executable, os.path.join(HERE, "ps4-journalctl.py"),
                              tmp, "-u", "crash", "-o", "json"],
                             capture_output=True, text=True, timeout=60)
        check(cli.returncode == 0, "CLI json output exits 0")
        import json
        parsed = json.loads(cli.stdout)
        check(len(parsed) == 2 and all(e["unit"] == "crash" for e in parsed),
              "CLI json honours the unit filter")

        cli = subprocess.run([sys.executable, os.path.join(HERE, "ps4-journalctl.py"),
                              tmp, "-n", "5", "-o", "short"],
                             capture_output=True, text=True, timeout=60)
        check(cli.returncode == 0 and len(cli.stdout.strip().splitlines()) == 5,
              "CLI lines limit")

    if failures == 0:
        print("test-ps4-journal: PASS")
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main())
