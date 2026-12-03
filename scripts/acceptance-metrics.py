#!/usr/bin/env python3
"""Check the PS4 Kodi runtime gates against the logs collected from a session.

The script reads the files written by scripts/collect-diag.sh:
  glshim-shim.log  present/frame/GPU counters
  kodi.log         RetroPlayer pacing and add-on errors
  mem.log          flexible memory samples
  thread.log       pthread create/retry/guard records
  crash.log        crash-reg block count

It returns 0 only when every requested gate passes.  Thresholds are
deliberately generic; override them on the command line for a specific run.
"""

import argparse
import json
import re
import sys
from pathlib import Path

FPS_RE = re.compile(r"ms \(([0-9.]+) fps\)")
GPU_RE = re.compile(r"gpu ([0-9.]+) ms")
FRAME_RE = re.compile(r"frame ([0-9.]+) max_frame")
PROC_RE = re.compile(r"proc-cpu ([0-9.]+)%")
DRAW_RE = re.compile(r"draws/frame ([0-9.]+)")
FLIPS_RE = re.compile(r"flips (\d+) \(([0-9.]+) fps\)")
PACING_RE = re.compile(r"(\d+) of the last (\d+) refreshes had no new frame")
FLEX_RE = re.compile(r"flex=(\d+)KB")
THREAD_RE = re.compile(r"THREAD create .*?stack=(\d+) .*?count=(\d+)")
RETRY_RE = re.compile(r"retry after reserve release result=(\d+)")
CRASH_RE = re.compile(r"^=== crash-regs", re.MULTILINE)


def read(path):
    try:
        return path.read_text(errors="replace")
    except OSError:
        return ""


def matches(regex, lines):
    return [float(v) for line in lines for v in regex.findall(line)]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("log_dir", type=Path)
    parser.add_argument("--mode", choices=("ui", "game", "all"), default="all")
    parser.add_argument("--min-fps", type=float, default=59.5)
    parser.add_argument("--max-gpu-ms", type=float, default=8.0)
    parser.add_argument("--max-frame-ms", type=float, default=20.0)
    parser.add_argument("--max-missed-ratio", type=float, default=0.10)
    parser.add_argument("--min-flex-mb", type=float, default=24.0)
    parser.add_argument("--max-threads", type=int, default=48)
    parser.add_argument("--max-crash-blocks", type=int, default=0)
    parser.add_argument("--crash-baseline", type=Path,
                        help="crash.log copy taken before the session")
    parser.add_argument("--allow-missing", action="store_true")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()

    failures = []
    warnings = []
    metrics = {}

    glshim = read(args.log_dir / "glshim-shim.log")
    kodi = read(args.log_dir / "kodi.log")
    mem = read(args.log_dir / "mem.log")
    thread = read(args.log_dir / "thread.log")
    crash = read(args.log_dir / "crash.log")

    perf_lines = [line for line in glshim.splitlines() if "perf: t=" in line]
    if perf_lines:
        tail = perf_lines[-30:]
        fps = matches(FPS_RE, tail)
        gpu = matches(GPU_RE, tail)
        frame = matches(FRAME_RE, tail)
        proc = matches(PROC_RE, tail)
        draws = matches(DRAW_RE, tail)
        metrics["glshim_samples"] = len(tail)
        metrics["fps_last"] = fps[-1] if fps else None
        metrics["fps_min"] = min(fps) if fps else None
        metrics["gpu_ms_max"] = max(gpu) if gpu else None
        metrics["frame_ms_max"] = max(frame) if frame else None
        metrics["proc_cpu_max"] = max(proc) if proc else None
        metrics["draws_last"] = draws[-1] if draws else None
        if min(fps) < args.min_fps:
            failures.append("fps_min {:.2f} < {:.2f}".format(min(fps), args.min_fps))
        if max(gpu) > args.max_gpu_ms:
            failures.append("gpu_ms_max {:.2f} > {:.2f}".format(max(gpu), args.max_gpu_ms))
        if max(frame) > args.max_frame_ms:
            failures.append("frame_ms_max {:.2f} > {:.2f}".format(max(frame), args.max_frame_ms))
    elif not args.allow_missing:
        failures.append("glshim-shim.log has no perf samples")

    pacing = [(int(missed), int(total)) for missed, total in PACING_RE.findall(kodi)]
    if pacing:
        missed, total = pacing[-1]
        ratio = missed / total if total else 1.0
        metrics["pacing_missed"] = missed
        metrics["pacing_total"] = total
        metrics["pacing_ratio"] = ratio
        if ratio > args.max_missed_ratio:
            failures.append("pacing missed {}/{} = {:.3f} > {:.3f}".format(
                missed, total, ratio, args.max_missed_ratio))
    elif args.mode in ("game", "all") and not args.allow_missing:
        warnings.append("kodi.log has no RetroPlayer[PACING] report")

    flex_kb = [int(v) for v in FLEX_RE.findall(mem)]
    if flex_kb:
        flex_mb = min(flex_kb) / 1024.0
        metrics["flex_min_mb"] = flex_mb
        if flex_mb < args.min_flex_mb:
            failures.append("flex_min {:.1f} MB < {:.1f} MB".format(flex_mb, args.min_flex_mb))
    elif not args.allow_missing:
        warnings.append("mem.log has no flex samples")

    thread_pairs = [(int(stack), int(count)) for stack, count in THREAD_RE.findall(thread)]
    stacks = [stack for stack, _ in thread_pairs]
    counts = [count for _, count in thread_pairs]
    retries = [int(v) for v in RETRY_RE.findall(thread)]
    if counts:
        metrics["thread_max"] = max(counts)
        if max(counts) > args.max_threads:
            failures.append("thread_max {} > {}".format(max(counts), args.max_threads))
    if stacks:
        metrics["thread_stack_min"] = min(stacks)
        if min(stacks) < 512 * 1024:
            failures.append("thread_stack_min {} < 512 KiB".format(min(stacks)))
    if retries:
        metrics["thread_eagain"] = len(retries)
        failures.append("pthread_create EAGAIN retries: {}".format(len(retries)))
    if "thread constructor failed" in kodi:
        failures.append("thread constructor failed in kodi.log")
    if "guard-exit status=corrupt" in thread:
        failures.append("thread stack canary corrupt")

    crash_blocks = len(CRASH_RE.findall(crash))
    baseline_blocks = 0
    if args.crash_baseline:
        baseline_blocks = len(CRASH_RE.findall(read(args.crash_baseline)))
    new_crash_blocks = max(0, crash_blocks - baseline_blocks)
    metrics["crash_blocks"] = crash_blocks
    metrics["crash_blocks_new"] = new_crash_blocks
    if new_crash_blocks > args.max_crash_blocks:
        failures.append("new crash blocks {} > {}".format(new_crash_blocks,
                                                          args.max_crash_blocks))

    if "game-create-ok" in kodi:
        failures.append("release log contains the game-create-ok bypass")

    report = {"pass": not failures, "failures": failures, "warnings": warnings, "metrics": metrics}
    if args.json:
        print(json.dumps(report, indent=2, sort_keys=True))
    else:
        print("PS4 runtime acceptance: {}".format("PASS" if report["pass"] else "FAIL"))
        for key in sorted(metrics):
            print("  {:<20} {}".format(key, metrics[key]))
        for warning in warnings:
            print("  warn: {}".format(warning))
        for failure in failures:
            print("  fail: {}".format(failure))
    return 0 if report["pass"] else 1


if __name__ == "__main__":
    sys.exit(main())
