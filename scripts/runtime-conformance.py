#!/usr/bin/env python3
"""Log-based runtime conformance checks for the PS4 Kodi port.

This is the first layer of the runtime conformance suite: it reads a bundle
produced by scripts/collect-diag.sh and checks the invariants that can be
proven from logs. Active tests (add-on create/destroy cycles, PRX load,
OOM injection) run separately on the console.

Usage:
  ./scripts/runtime-conformance.sh build/logs-<date> [--mode boot|addon|soak]
  ./scripts/runtime-conformance.sh build/logs-<date> --crash-baseline old.log
  ./scripts/runtime-conformance.sh build/logs-<date> --json

Exit code: 0 all checks pass, 1 any FAIL, 2 invalid bundle.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

REQUIRED = (
    "kodi.log",
    "mem.log",
    "thread.log",
    "ram.log",
    "diag.log",
)

MIN_STACK = 512 * 1024
FLEX_FLOOR_IDLE = 48 * 1024
FLEX_FLOOR_PVR = 24 * 1024
MAX_THREADS = 48


@dataclass
class Result:
    name: str
    status: str  # PASS, WARN, FAIL
    detail: str


@dataclass
class Report:
    results: list[Result] = field(default_factory=list)

    def add(self, name: str, status: str, detail: str) -> None:
        self.results.append(Result(name, status, detail))

    @property
    def failed(self) -> bool:
        return any(r.status == "FAIL" for r in self.results)

    def as_text(self) -> str:
        lines = []
        for r in self.results:
            lines.append(f"[{r.status:4}] {r.name}: {r.detail}")
        return "\n".join(lines)


def read_text(path: Path, limit: int | None = None) -> str:
    try:
        data = path.read_bytes()
    except OSError:
        return ""
    if limit is not None:
        data = data[-limit:]
    return data.decode("utf-8", "replace")


def count_matches(pattern: str, text: str) -> int:
    return len(re.findall(pattern, text, re.MULTILINE))


def last_session_start(text: str, marker: str) -> int:
    index = text.rfind(marker)
    return 0 if index < 0 else index


def parse_threads(text: str) -> dict:
    start = last_session_start(text, "THREAD canary start")
    session = text[start:]
    live: dict[int, int] = {}
    created: list[tuple[int, int]] = []
    exited = 0
    max_live = 0
    budget_rejected = 0
    for line in session.splitlines():
        m = re.match(r"t=(\d+) THREAD create id=(\d+) stack=(\d+)", line)
        if m:
            tid = int(m.group(2))
            stack = int(m.group(3))
            live[tid] = stack
            created.append((tid, stack))
            max_live = max(max_live, len(live))
            continue
        m = re.match(r"t=(\d+) THREAD exit id=(\d+)", line)
        if m:
            live.pop(int(m.group(2)), None)
            exited += 1
            continue
        m = re.match(r"t=\d+ THREAD budget reject .*rejected=(\d+)", line)
        if m:
            budget_rejected = max(budget_rejected, int(m.group(1)))
    return {
        "created": len(created),
        "exited": exited,
        "live": len(live),
        "max_live": max_live,
        "min_stack": min((s for _, s in created), default=0),
        "stacks": sorted({s for _, s in created}),
        "eagain": count_matches(r"result=35|EAGAIN", session),
        "guard_corrupt": count_matches(r"guard-exit .* status=corrupt", session),
        "budget_rejected": budget_rejected,
    }


def parse_flex(text: str) -> list[int]:
    rows = [(int(ts), int(flex)) for ts, flex in
            re.findall(r"PS4MEM ts=(\d+).*?tag=tick flex=(\d+)KB", text)]
    if not rows:
        return []
    latest = max(ts for ts, _ in rows)
    # Keep the current boot (logs are append-only across sessions).
    return [flex for ts, flex in rows if ts >= latest - 12 * 3600 * 1000]


def parse_crash_blocks(text: str) -> int:
    return count_matches(r"^=== (?:terminate|crash|crash-regs)", text)


def new_crash_text(current: bytes, baseline: bytes | None) -> str:
    if baseline is None:
        return current.decode("utf-8", "replace")
    if len(current) <= len(baseline):
        return ""
    return current[len(baseline):].decode("utf-8", "replace")


def parse_addons(text: str) -> dict:
    initializing = re.findall(r"ADDON: Dll Initializing - (.+)", text)
    destroyed = re.findall(r"ADDON: Dll Destroyed - (.+)", text)
    events = {
        key: count_matches(rf"PS4RUNTIME addon=[^ ]+ event={key}", text)
        for key in (
            "create-begin",
            "create-end",
            "instance-begin",
            "instance-end",
            "destroy",
        )
    }
    return {
        "initializing": initializing,
        "destroyed": destroyed,
        "events": events,
    }


def parse_modules(text: str) -> dict:
    loads = re.findall(r"PS4MODULE loaded path=(\S+) handle=(\d+)", text)
    unloads = re.findall(r"PS4MODULE unloaded path=(\S+)", text)
    failures = count_matches(r"PS4MODULE (?:load|resolve|unload) failed", text)
    cycles = [int(value) for value in re.findall(r"PS4ADDON cycles=(\d+)", text)]
    return {
        "loads": loads,
        "unloads": unloads,
        "failures": failures,
        "cycles": cycles,
    }


def parse_owners(text: str) -> dict:
    events = re.findall(
        r"PS4OWNER id=(\S+) event=(\S+) active=(\d+) instances=(\d+) "
        r"creates=(\d+) destroys=(\d+)",
        text,
    )
    dumps = re.findall(
        r"PS4OWNER owner id=(\S+) active=(\d+) instances=(\d+) peak=(\d+) "
        r"creates=(\d+) destroys=(\d+) bytes=(\d+) peak_bytes=(\d+) "
        r"soft_mb=(\d+) hard_mb=(\d+) denied=(\d+)",
        text,
    )
    return {
        "events": events,
        "dumps": dumps,
        "duplicate": count_matches(r"PS4OWNER duplicate create", text),
        "orphan_destroy": count_matches(r"PS4OWNER orphan destroy", text),
        "orphan_instance": count_matches(r"PS4OWNER orphan instance-end", text),
        "limits": count_matches(r"PS4OWNER limits", text),
        "quota_denied": count_matches(r"PS4OWNER quota denied", text),
    }


def parse_alloc_errors(ram_text: str) -> dict:
    rows = [(int(ts), line) for ts, line in
            re.findall(r"PS4RAM ts=(\d+) ([^\n]*)", ram_text)]
    if not rows:
        return {"failures": 0, "bad_block": 0, "free_ignored": 0, "owner_quota": 0}
    latest = max(ts for ts, _ in rows)
    # Ignore entries from earlier sessions (the file is append-only).
    session = "\n".join(line for ts, line in rows
                        if ts >= latest - 2 * 3600 * 1000)
    return {
        "failures": count_matches(r"alloc failed|failures=[1-9]", session),
        "bad_block": count_matches(r"bad block|bad prefix", session),
        "free_ignored": count_matches(r"free ignored", session),
        "owner_quota": count_matches(r"owner quota denied", session),
    }


def parse_free_trace(text: str) -> list[str]:
    return [line for line in text.splitlines() if line.startswith("seq=")][-8:]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log_dir", type=Path)
    parser.add_argument("--mode", choices=("boot", "addon", "soak"), default="boot")
    parser.add_argument("--min-flex-mb", type=int, default=None)
    parser.add_argument("--require-destroy", action="store_true")
    parser.add_argument("--crash-baseline", type=Path)
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--allow-missing", action="store_true")
    args = parser.parse_args()

    log_dir: Path = args.log_dir
    if not log_dir.is_dir():
        print(f"runtime-conformance: not a directory: {log_dir}", file=sys.stderr)
        return 2

    report = Report()
    missing = [name for name in REQUIRED if not (log_dir / name).is_file()]
    if missing:
        status = "WARN" if args.allow_missing else "FAIL"
        report.add("bundle", status, f"missing: {', '.join(missing)}")
        if not args.allow_missing:
            if args.json:
                print(json.dumps({"results": report.results}, default=vars, indent=2))
            else:
                print(report.as_text())
            return 2
    else:
        report.add("bundle", "PASS", f"{len(REQUIRED)} required logs present")

    kodi = read_text(log_dir / "kodi.log")
    crash = read_text(log_dir / "crash.log")
    mem = read_text(log_dir / "mem.log")
    thread = read_text(log_dir / "thread.log")
    ram = read_text(log_dir / "ram.log")
    shim = read_text(log_dir / "glshim-shim.log")
    diag = read_text(log_dir / "diag.log", 2 * 1024 * 1024)

    # Version and runtime identity.
    version = re.search(r"Starting Kodi \(([^\n]*)\)", kodi)
    report.add(
        "kodi-version",
        "PASS" if version else "WARN",
        version.group(1) if version else "version line not found",
    )

    crypto = "PS4 crypto: direct allocator installed" in kodi
    report.add(
        "crypto-direct",
        "PASS" if crypto else "WARN",
        "OpenSSL allocator installed" if crypto else "marker not found (pre-0.1.3an?)",
    )

    # Boot/runtime markers.
    for marker in ("PS4RUNTIME profile", "PS4BULK init"):
        report.add(
            marker,
            "PASS" if marker in kodi else "WARN",
            "present" if marker in kodi else "not found",
        )

    # Add-on lifecycle.
    addons = parse_addons(kodi)
    require_destroy = args.mode == "addon" or args.require_destroy
    if require_destroy:
        balanced = len(addons["destroyed"]) == len(addons["initializing"])
        report.add(
            "addon-lifecycle",
            "PASS" if balanced else "FAIL",
            f"initialized={len(addons['initializing'])} destroyed={len(addons['destroyed'])}",
        )
        for key, value in addons["events"].items():
            report.add(f"event-{key}", "PASS" if value else "WARN", str(value))

        modules = parse_modules(kodi)
        report.add(
            "module-load",
            "PASS" if modules["loads"] else "FAIL",
            f"loaded={len(modules['loads'])}",
        )
        report.add(
            "module-unload",
            "PASS"
            if modules["loads"] and len(modules["unloads"]) == len(modules["loads"])
            else "FAIL",
            f"loaded={len(modules['loads'])} unloaded={len(modules['unloads'])}",
        )
        report.add(
            "module-errors",
            "PASS" if modules["failures"] == 0 else "FAIL",
            f"failures={modules['failures']}",
        )
        if modules["cycles"]:
            max_cycles = max(modules["cycles"])
            report.add(
                "module-cycles",
                "PASS" if max_cycles >= 100 else "WARN",
                f"max={max_cycles}",
            )
    else:
        report.add(
            "addon-lifecycle",
            "PASS" if addons["initializing"] else "WARN",
            f"initialized={len(addons['initializing'])} (destroy not required at boot)",
        )

    owners = parse_owners(kodi)
    report.add(
        "owner-events",
        "PASS" if owners["events"] or not owners["duplicate"] else "WARN",
        f"events={len(owners['events'])} limits={owners['limits']} dumps={len(owners['dumps'])}",
    )
    owner_errors = owners["duplicate"] + owners["orphan_destroy"] + owners["orphan_instance"]
    report.add(
        "owner-errors",
        "PASS" if owner_errors == 0 else "FAIL",
        f"duplicate={owners['duplicate']} orphan_destroy={owners['orphan_destroy']} "
        f"orphan_instance={owners['orphan_instance']}",
    )
    accounted = [row for row in owners["dumps"] if int(row[6]) > 0 or int(row[7]) > 0]
    owner_memory_status = "PASS" if accounted or args.mode == "boot" else "WARN"
    owner_memory_note = " (boot: no owners yet)" if args.mode == "boot" and not accounted else ""
    report.add(
        "owner-memory",
        owner_memory_status,
        f"owners_with_bytes={len(accounted)} dumps={len(owners['dumps'])}{owner_memory_note}",
    )
    report.add(
        "owner-quota",
        "PASS" if owners["quota_denied"] == 0 else "WARN",
        f"quota_denied={owners['quota_denied']}",
    )

    # Thread invariants.
    threads = parse_threads(thread)
    report.add(
        "threads",
        "PASS" if threads["max_live"] <= MAX_THREADS else "FAIL",
        f"created={threads['created']} exited={threads['exited']} "
        f"live={threads['live']} max_live={threads['max_live']}",
    )
    if require_destroy:
        report.add(
            "thread-exit-balance",
            "PASS" if threads["live"] == 0 else "WARN",
            f"live={threads['live']} created={threads['created']} exited={threads['exited']}",
        )
    report.add(
        "thread-eagain",
        "PASS" if threads["eagain"] == 0 else "FAIL",
        f"eagain={threads['eagain']}",
    )
    report.add(
        "thread-stacks",
        "PASS" if threads["min_stack"] >= MIN_STACK else "FAIL",
        f"min={threads['min_stack'] // 1024}KB sizes={[s // 1024 for s in threads['stacks']]}",
    )
    report.add(
        "thread-guard",
        "PASS" if threads["guard_corrupt"] == 0 else "FAIL",
        f"corrupt={threads['guard_corrupt']}",
    )
    report.add(
        "thread-budget",
        "PASS" if threads["budget_rejected"] == 0 else "FAIL",
        f"rejected={threads['budget_rejected']}",
    )

    # Memory floor.
    flex = parse_flex(mem)
    if flex:
        floor = FLEX_FLOOR_PVR if args.mode == "soak" else FLEX_FLOOR_IDLE
        if args.min_flex_mb is not None:
            floor = args.min_flex_mb * 1024
        minimum = min(flex)
        status = "PASS" if minimum >= floor else ("WARN" if minimum >= FLEX_FLOOR_PVR else "FAIL")
        report.add(
            "flex-floor",
            status,
            f"min={minimum // 1024}MB floor={floor // 1024}MB samples={len(flex)}",
        )
    else:
        report.add("flex-floor", "WARN", "no PS4MEM tick samples")

    # Kernel internal memory (threads, mutexes, condition variables).  This is
    # a separate pool from flexible/direct; when it runs out pthread_create
    # and pthread_mutex_init fail with ENOMEM.
    internal = [int(match) for match in re.findall(r"internal=(\d+)KB", mem)]
    if internal:
        minimum = min(internal)
        report.add(
            "kernel-internal",
            "PASS" if minimum >= 2048 else "WARN",
            f"min={minimum // 1024}MB samples={len(internal)}",
        )
    else:
        report.add("kernel-internal", "PASS", "not reported in this bundle")

    # Allocator/arena errors.
    alloc = parse_alloc_errors(ram)
    report.add(
        "arena-failures",
        "PASS" if alloc["failures"] == 0 else "FAIL",
        f"failures={alloc['failures']}",
    )
    report.add(
        "arena-bad-block",
        "PASS" if alloc["bad_block"] == 0 else "FAIL",
        f"bad_block={alloc['bad_block']}",
    )
    report.add(
        "arena-free-ignored",
        "PASS" if alloc["free_ignored"] == 0 else "WARN",
        f"free_ignored={alloc['free_ignored']}",
    )
    report.add(
        "arena-owner-quota",
        "PASS" if alloc["owner_quota"] == 0 else "WARN",
        f"owner_quota={alloc['owner_quota']}",
    )

    # Crash evidence.  A clean run may not create crash.log at all; treat
    # absence as empty rather than crashing the parser.
    crash_path = log_dir / "crash.log"
    crash_current = crash_path.read_bytes() if crash_path.exists() else b""
    if not crash_path.exists():
        report.add("crash-log", "PASS", "crash.log absent (no crash evidence)")
    baseline_bytes = None
    if args.crash_baseline:
        try:
            baseline_bytes = args.crash_baseline.read_bytes()
            grew = len(crash_current) > len(baseline_bytes)
            report.add(
                "crash-baseline",
                "PASS" if not grew else "FAIL",
                f"baseline={len(baseline_bytes)}B current={len(crash_current)}B",
            )
        except OSError as exc:
            report.add("crash-baseline", "WARN", f"cannot compare: {exc}")
    crash_blocks = parse_crash_blocks(new_crash_text(crash_current, baseline_bytes))
    report.add(
        "crash-blocks",
        "PASS" if crash_blocks == 0 else "FAIL",
        f"new_blocks={crash_blocks}",
    )

    # Fatal runtime signatures.
    fatal_patterns = {
        "terminate": r"terminate called|std::__terminate",
        "thread-create-fail": r"CThread::Create|std::__throw_system_error",
        "alloc-fail": r"alloc-fail|alloc failed",
        "sigabrt": r"SIGABRT|signal=6",
    }
    for name, pattern in fatal_patterns.items():
        hits = count_matches(pattern, kodi)
        report.add(name, "PASS" if hits == 0 else "FAIL", f"hits={hits}")

    # Optional free trace.
    free_trace_path = log_dir / "free-trace.log"
    if free_trace_path.is_file():
        lines = parse_free_trace(read_text(free_trace_path))
        report.add("free-trace", "WARN" if lines else "PASS", f"entries={len(lines)}")
    else:
        report.add("free-trace", "PASS", "not enabled")

    # Font atlas contract: the generic preload/rescale should not need a
    # deferred cache flush during normal navigation.  A font/skin change can
    # still force one, so keep this as WARN rather than FAIL.
    font_flushes = count_matches(
        r"PS4 font: deferred cache flush after atlas resize", kodi
    )
    report.add(
        "font-atlas-flush",
        "PASS" if font_flushes == 0 else "WARN",
        f"deferred_flushes={font_flushes}",
    )
    atlas_rows = [
        int(match.group(1))
        for match in re.finditer(r"tex: font alpha R8 \d+x(\d+)", shim)
    ]
    if atlas_rows:
        report.add(
            "font-atlas-initial",
            "PASS" if min(atlas_rows) >= 512 else "WARN",
            f"min_rows={min(atlas_rows)} sizes={sorted(set(atlas_rows))}",
        )
    else:
        report.add("font-atlas-initial", "PASS", "no glshim font rows in bundle")

    # Kernel thread state (DIAG-02): thread-state.log is written on request
    # by a dedicated watcher thread, so it is also available when the TTY
    # worker is blocked.
    thread_state = read_text(log_dir / "thread-state.log")
    if thread_state:
        states = [line for line in thread_state.splitlines() if line.startswith("tid=")]
        on_lock = sum(1 for line in states if "on_lock=1" in line)
        if states:
            report.add("thread-state", "PASS", f"threads={len(states)} on_lock={on_lock}")
        else:
            report.add("thread-state", "WARN", "file present but no thread records")
    else:
        report.add("thread-state", "PASS", "not present")

    # PS4Perf probes: frame, add-on script and texture upload.  perf.log is
    # append-only; the last block is the most recent dump.
    perf_log = read_text(log_dir / "perf.log")
    if perf_log:
        block = perf_log.split("PS4PERF tsc_mhz=")[-1]
        slots = re.findall(r"slot=(\w+) samples=(\d+)", block)
        samples = sum(int(count) for _, count in slots)
        if samples:
            report.add("perf-probes", "PASS", f"slots={len(slots)} samples={samples}")
        else:
            report.add("perf-probes", "WARN", "perf.log present but no samples")
    else:
        report.add("perf-probes", "PASS", "not present")

    # Diagnostics session.  diag.log is append-only; use the last marker,
    # not the first one from an old boot.
    sessions = re.findall(r"cat=diag evt=session .*", diag)
    session = sessions[-1] if sessions else None
    report.add(
        "diag-session",
        "PASS" if session else "WARN",
        session[:160] if session else "no session marker",
    )

    if args.json:
        print(json.dumps({"results": [r.__dict__ for r in report.results]}, indent=2))
    else:
        print(report.as_text())
    return 1 if report.failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
