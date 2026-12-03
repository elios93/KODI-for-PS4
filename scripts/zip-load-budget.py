#!/usr/bin/env python3
"""Estimate the load budget of a ZIP archive on PS4 (add-on package,
asset pack, compressed export).

Host-side only: reads the ZIP central directory and prints compressed/
uncompressed sizes plus first-order time estimates for the internal HDD,
an SSD and the inflate step. It does not touch the console and does not
replace the on-console measurements in the port load-budget notes.

Examples:
    ./scripts/zip-load-budget.py addon.zip
    ./scripts/zip-load-budget.py addon.zip --disk-mbps 192 --inflate-mbps 300
    ./scripts/zip-load-budget.py addon.zip --json
"""

from __future__ import annotations

import argparse
import json
import sys
import zipfile
from pathlib import Path

METHODS = {
    0: "stored",
    8: "deflate",
    9: "deflate64",
    12: "bzip2",
    14: "lzma",
    93: "zstd",
    95: "xz",
    98: "ppmd",
}


def human(n: int) -> str:
    value = float(n)
    for unit in ("B", "KiB", "MiB", "GiB"):
        if abs(value) < 1024.0 or unit == "GiB":
            return f"{value:.2f} {unit}"
        value /= 1024.0
    return f"{value:.2f} GiB"


def seconds(n: int, mbps: float) -> float:
    if mbps <= 0:
        return float("inf")
    return (n / 1_000_000.0) / mbps


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description="Estimate ZIP load time for the Kodi PS4 port.",
    )
    parser.add_argument("zip", type=Path, help="ZIP file to inspect")
    parser.add_argument(
        "--disk-mbps",
        type=float,
        default=116.5,
        help="sequential read speed in MB/s (10^6; default: 116.5, stock PS4 HDD)",
    )
    parser.add_argument(
        "--inflate-mbps",
        type=float,
        default=133.0,
        help="inflate speed in MB/s (10^6; default: 133, Jaguar zlib estimate)",
    )
    parser.add_argument(
        "--json",
        action="store_true",
        help="emit machine-readable JSON instead of a table",
    )
    args = parser.parse_args(argv)

    path = args.zip
    if not path.is_file():
        parser.error(f"not a file: {path}")

    try:
        archive = zipfile.ZipFile(path)
    except zipfile.BadZipFile as exc:
        parser.error(f"bad ZIP: {exc}")

    with archive:
        entries = [info for info in archive.infolist() if not info.is_dir()]

    compressed = sum(info.compress_size for info in entries)
    uncompressed = sum(info.file_size for info in entries)
    deflated = [info for info in entries if info.compress_type == 8]
    stored = [info for info in entries if info.compress_type == 0]
    encrypted = [info for info in entries if info.flag_bits & 0x1]

    read_s = seconds(compressed, args.disk_mbps)
    inflate_s = seconds(uncompressed, args.inflate_mbps)
    serial_s = read_s + inflate_s
    overlap_s = max(read_s, inflate_s)

    payload = {
        "file": str(path),
        "entries": len(entries),
        "compressed_bytes": compressed,
        "uncompressed_bytes": uncompressed,
        "compressed_human": human(compressed),
        "uncompressed_human": human(uncompressed),
        "ratio": (compressed / uncompressed) if uncompressed else None,
        "deflate_entries": len(deflated),
        "stored_entries": len(stored),
        "encrypted_entries": len(encrypted),
        "disk_mbps": args.disk_mbps,
        "inflate_mbps": args.inflate_mbps,
        "read_seconds": read_s,
        "inflate_seconds": inflate_s,
        "serial_seconds": serial_s,
        "overlap_seconds": overlap_s,
        "entries_detail": [
            {
                "name": info.filename,
                "method": METHODS.get(info.compress_type, str(info.compress_type)),
                "compressed": info.compress_size,
                "uncompressed": info.file_size,
            }
            for info in entries
        ],
    }

    if args.json:
        json.dump(payload, sys.stdout, indent=2, ensure_ascii=False)
        sys.stdout.write("\n")
        return 0

    print(f"ZIP: {path}")
    print(f"Entries: {len(entries)} ({len(deflated)} deflate, {len(stored)} stored)")
    if encrypted:
        print(f"WARNING: {len(encrypted)} encrypted entries (not loadable)")
    print(f"Compressed:   {human(compressed)} ({compressed} B)")
    print(f"Uncompressed: {human(uncompressed)} ({uncompressed} B)")
    if uncompressed:
        print(f"Ratio:        {compressed / uncompressed:.1%}")
    print()
    print(f"Read {args.disk_mbps:.1f} MB/s:    {read_s:.3f} s")
    print(f"Inflate {args.inflate_mbps:.1f} MB/s: {inflate_s:.3f} s")
    print(f"Serial (read+inflate): {serial_s:.3f} s")
    print(f"Overlapped (max):      {overlap_s:.3f} s")
    print()
    print(f"{'Name':40} {'Method':8} {'Compressed':>12} {'Uncompressed':>14}")
    print(f"{'-' * 40} {'-' * 8} {'-' * 12} {'-' * 14}")
    for info in sorted(entries, key=lambda i: i.compress_size, reverse=True):
        method = METHODS.get(info.compress_type, str(info.compress_type))
        print(
            f"{info.filename[:40]:40} {method:8} "
            f"{info.compress_size:12d} {info.file_size:14d}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
