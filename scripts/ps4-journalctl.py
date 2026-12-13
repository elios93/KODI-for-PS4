#!/usr/bin/env python3
"""ps4-journalctl.py - read the PS4 runtime journal.

The runtime writes one structured entry per line into a bounded ring of
segment files (see port/overlay/xbmc/platform/ps4/PS4Journal.h):

    ts=<wall_ms> up=<mono_ms> boot=<id> prio=<0..7> unit=<token> tid=<hex> seq=<n> <msg>

Usage:
    ./scripts/ps4-journalctl.py [PATH ...] [options]

PATH is a journal directory or segment files; it defaults to
/data/kodi-ps4/journal.  Collected copies work too:

    ./scripts/console-collect-logs.sh build/logs
    ./scripts/ps4-journalctl.py build/logs/kodi-ps4/journal -u module

Options:
    -u, --unit UNIT        only entries from this unit (subsystem/add-on id)
    -p, --priority PRIO    only entries at or above severity (0..7 or name)
    -b, --boot BOOT        only entries from this boot id
    -S, --since WHEN       epoch seconds or "YYYY-MM-DD HH:MM:SS"
    -g, --grep TEXT        only entries whose message contains TEXT
    -r, --reverse          newest first
    -n, --lines N          show at most N entries (after filtering)
    -o, --output MODE      short (default), raw, json
"""

import argparse
import glob
import json
import os
import re
import sys
import time

DEFAULT_DIR = "/data/kodi-ps4/journal"

ENTRY_RE = re.compile(
    r"^ts=(?P<ts>\d+) up=(?P<up>\d+) boot=(?P<boot>\S+) prio=(?P<prio>\d) "
    r"unit=(?P<unit>\S+) tid=(?P<tid>[0-9a-f]+) seq=(?P<seq>\d+) (?P<msg>.*)$"
)

PRIORITY_NAMES = {
    "emerg": 0, "alert": 1, "crit": 2, "err": 3, "error": 3,
    "warning": 4, "warn": 4, "notice": 5, "info": 6, "debug": 7,
}
PRIORITY_LABELS = ["emerg", "alert", "crit", "err", "warning", "notice", "info", "debug"]


def parse_priority(value):
    text = str(value).strip().lower()
    if text in PRIORITY_NAMES:
        return PRIORITY_NAMES[text]
    number = int(text)
    if not 0 <= number <= 7:
        raise argparse.ArgumentTypeError("priority must be 0..7 or a name")
    return number


def parse_since(value):
    text = value.strip()
    try:
        return int(text)
    except ValueError:
        pass
    for pattern in ("%Y-%m-%d %H:%M:%S", "%Y-%m-%dT%H:%M:%S", "%Y-%m-%d"):
        try:
            return int(time.mktime(time.strptime(text, pattern)))
        except ValueError:
            continue
    raise argparse.ArgumentTypeError("since must be epoch seconds or a date")


def parse_entry(line):
    """Return an entry dict for one journal line, or None if malformed."""
    match = ENTRY_RE.match(line.rstrip("\n"))
    if not match:
        return None
    entry = match.groupdict()
    entry["ts"] = int(entry["ts"])
    entry["up"] = int(entry["up"])
    entry["prio"] = int(entry["prio"])
    entry["seq"] = int(entry["seq"])
    return entry


def collect_paths(paths):
    files = []
    for path in paths:
        if os.path.isdir(path):
            files.extend(sorted(glob.glob(os.path.join(path, "journal.*.log"))))
        elif os.path.isfile(path):
            files.append(path)
    return files


def iter_entries(paths):
    """Yield every parseable entry of the given journal paths, oldest first."""
    entries = []
    for path in collect_paths(paths):
        try:
            with open(path, "r", errors="replace") as stream:
                for line in stream:
                    entry = parse_entry(line)
                    if entry is not None:
                        entry["file"] = path
                        entries.append(entry)
        except OSError as error:
            print(f"ps4-journalctl: cannot read {path}: {error}", file=sys.stderr)
    entries.sort(key=lambda entry: (entry["ts"], entry["seq"]))
    return entries


def filter_entries(entries, unit=None, priority=None, boot=None, since=None, grep=None):
    result = []
    for entry in entries:
        if unit is not None and entry["unit"] != unit:
            continue
        if priority is not None and entry["prio"] > priority:
            continue
        if boot is not None and entry["boot"] != boot:
            continue
        if since is not None and entry["ts"] < since * 1000:
            continue
        if grep is not None and grep not in entry["msg"]:
            continue
        result.append(entry)
    return result


def timestamp(entry):
    return time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(entry["ts"] / 1000.0))


def format_short(entry):
    return (f"{timestamp(entry)}.{entry['ts'] % 1000:03d} "
            f"[{entry['unit']}] {entry['msg']}")


def format_raw(entry):
    return (f"ts={entry['ts']} up={entry['up']} boot={entry['boot']} prio={entry['prio']} "
            f"unit={entry['unit']} tid={entry['tid']} seq={entry['seq']} {entry['msg']}")


def main(argv):
    parser = argparse.ArgumentParser(
        prog="ps4-journalctl.py",
        description="Read the PS4 runtime journal (systemd-journald style).",
    )
    parser.add_argument("paths", nargs="*", default=[DEFAULT_DIR],
                        help=f"journal directory or segment files (default {DEFAULT_DIR})")
    parser.add_argument("-u", "--unit", help="only entries from this unit")
    parser.add_argument("-p", "--priority", type=parse_priority,
                        help="only entries at or above severity (0..7 or name)")
    parser.add_argument("-b", "--boot", help="only entries from this boot id")
    parser.add_argument("-S", "--since", type=parse_since, help="epoch seconds or date")
    parser.add_argument("-g", "--grep", help="only messages containing this text")
    parser.add_argument("-r", "--reverse", action="store_true", help="newest first")
    parser.add_argument("-n", "--lines", type=int, help="show at most N entries")
    parser.add_argument("-o", "--output", choices=["short", "raw", "json"], default="short")
    args = parser.parse_args(argv)

    entries = iter_entries(args.paths)
    entries = filter_entries(entries, args.unit, args.priority, args.boot, args.since, args.grep)
    if args.reverse:
        entries.reverse()
    if args.lines is not None and args.lines >= 0:
        entries = entries[: args.lines]

    if args.output == "json":
        print(json.dumps(entries, indent=2))
    elif args.output == "raw":
        for entry in entries:
            print(format_raw(entry))
    else:
        for entry in entries:
            print(format_short(entry))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
