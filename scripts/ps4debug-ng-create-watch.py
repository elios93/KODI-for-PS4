#!/usr/bin/env python3
"""bp-watch of the gameclient create path inside the Kodi eboot.

Diagnostic driver (not part of the PKG).  Attaches to Kodi and arms
breakpoints at the cold entry points of a game launch:

  RetroPlayer::OpenFile   (launch entry, once per game)
  CAddonDll::LoadDll      (wrapper PRX load, once per instance)
  PS4ModuleLoad           (every sceKernelLoadStartModule via the
                           host loader; argument is the module path)
  PS4ModuleResolve        (every sceKernelDlsym via the host loader;
                           argument is the symbol name)

The last hit before a crash localises it: crash inside
PS4ModuleLoad means the kernel loader / module_start of the module
being loaded; crash after the wrapper's Resolve series means the
wrapper Create body (retro_api_version / InitializeEnvironment /
retro_init).  String arguments are read live with proc_read.

Runtime address = EBOOT_BASE (0x400000) + st_value from the .nm
file; prologue bytes are verified against the symbols ELF on the
host and in the live process before arming (GAME-02 discipline:
never arm a breakpoint whose bytes were not verified).

Usage:
  PS4DEBUG_NG_CLIENT_IP=<pi-on-ps4-subnet> \
    ./scripts/ps4debug-ng-create-watch.py [--timeout 300]
  ./scripts/ps4debug-ng-create-watch.py --dry-run   # host-side only
"""

from __future__ import annotations

import argparse
import importlib.util
import os
import re
import socket
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
spec = importlib.util.spec_from_file_location(
    "ps4debug_ng", os.path.join(HERE, "ps4debug-ng-hang-capture.py"))
cap = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cap)
spec_fw = importlib.util.spec_from_file_location(
    "freewatch", os.path.join(HERE, "ps4debug-ng-free-watch.py"))
fw = importlib.util.module_from_spec(spec_fw)
spec_fw.loader.exec_module(fw)

ENV = cap.load_console_env()
CONSOLE = os.environ.get("CONSOLE") or ENV.get("CONSOLE", "192.0.2.11")
CMD_PORT = int(os.environ.get("PS4DEBUG_NG_CMD_PORT", "744"))

EBOOT_BASE = 0x400000
PROLOGUE_LEN = 8
MAX_STR = 256

TARGET_DEFS = [
    ("OpenFile", r"KODI::RETRO::CRetroPlayer::OpenFile\("),
    ("LoadDll", r"ADDON::CAddonDll::LoadDll\(\)"),
    ("ModuleLoad", r"^PS4ModuleLoad\("),
    ("ModuleResolve", r"^PS4ModuleResolve\("),
]

DEFAULT_NM = os.path.join(ROOT, "build", "symbols", "kodi-core-0.1.4cd.nm")
DEFAULT_ELF = os.path.join(ROOT, "build", "symbols", "kodi-core-0.1.4cd.elf")


def resolve_targets(nm_path: str) -> dict[str, int]:
    lines = open(nm_path, encoding="utf-8", errors="replace").read().splitlines()
    targets: dict[str, int] = {}
    for name, pattern in TARGET_DEFS:
        rx = re.compile(pattern)
        for line in lines:
            m = re.match(r"^([0-9a-fA-F]+) [Tt] (.*)$", line)
            if m and rx.search(m.group(2)):
                targets[name] = int(m.group(1), 16)
                break
    missing = [n for n, _ in TARGET_DEFS if n not in targets]
    if missing:
        raise ValueError(f"symbols not found in {nm_path}: {missing}")
    return targets


def elf_bytes_at(elf_path: str, vaddr: int, length: int) -> bytes:
    with open(elf_path, "rb") as handle:
        handle.seek(0x20)
        phoff = struct.unpack("<Q", handle.read(8))[0]
        handle.seek(0x36)
        phentsize, phnum = struct.unpack("<HH", handle.read(4))
        loads = []
        for i in range(phnum):
            handle.seek(phoff + i * phentsize)
            p_type, _flags, p_offset, p_vaddr, _pa, p_filesz, _ms, _al = (
                struct.unpack("<IIQQQQQQ", handle.read(56)))
            if p_type == 1:
                loads.append((p_vaddr, p_offset, p_filesz))
        for p_vaddr, p_offset, p_filesz in loads:
            if p_vaddr <= vaddr < p_vaddr + p_filesz:
                handle.seek(p_offset + (vaddr - p_vaddr))
                return handle.read(length)
    raise ValueError(f"vaddr 0x{vaddr:x} not in any LOAD segment of {elf_path}")


def host_check(nm_path: str, elf_path: str) -> dict[str, tuple[int, bytes]]:
    targets = resolve_targets(nm_path)
    return {name: (EBOOT_BASE + vaddr, elf_bytes_at(elf_path, vaddr, PROLOGUE_LEN))
            for name, vaddr in targets.items()}


def read_cstring(proto, pid: int, addr: int) -> str:
    if not addr:
        return "(null)"
    try:
        raw = proto.proc_read(pid, addr, MAX_STR)
    except Exception as exc:
        return f"<read failed: {exc}>"
    raw = raw.split(b"\0", 1)[0]
    return raw.decode("utf-8", "replace")


def main() -> int:
    import signal
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--pid", type=int, default=None)
    parser.add_argument("--nm", default=DEFAULT_NM)
    parser.add_argument("--elf", default=DEFAULT_ELF)
    parser.add_argument("--client-ip",
                        default=os.environ.get("PS4DEBUG_NG_CLIENT_IP"))
    parser.add_argument("--timeout", type=int, default=300)
    parser.add_argument("--log", default=None)
    parser.add_argument("--dry-run", action="store_true",
                        help="resolve symbols and verify ELF bytes, no attach")
    args = parser.parse_args()

    try:
        checked = host_check(args.nm, args.elf)
    except (OSError, ValueError) as exc:
        print(f"ERROR: host check failed: {exc}", file=sys.stderr)
        return 2
    for name, (addr, raw) in checked.items():
        print(f"{name}: runtime=0x{addr:x} bytes={raw.hex(' ')}")
    if args.dry_run:
        print("dry-run OK (no connection, no attach)")
        return 0

    stamp = time.strftime("%Y%m%dT%H%M%S")
    log_path = args.log or os.path.join(
        ROOT, "build", "ps4debug-ng", f"create-watch-{stamp}.log")
    log = fw.Logger(log_path)

    try:
        command = socket.create_connection((CONSOLE, CMD_PORT), timeout=8)
    except OSError as exc:
        print(f"ERROR: no se pudo conectar a {CONSOLE}:{CMD_PORT}: {exc}",
              file=sys.stderr)
        return 2
    proto = cap.Proto(command, timeout=8)
    listener = None
    async_sock = None
    attached = False
    pid = None
    try:
        proto.branding()
        pid = proto.find_kodi(args.pid)
        if pid is None:
            log.say("ERROR: Kodi no visible en sysctrl")
            return 2
        for name, (addr, raw) in checked.items():
            got = proto.proc_read(pid, addr, len(raw))
            if got != raw:
                log.say(f"ERROR: bytes en {name} 0x{addr:x} = {got.hex()} "
                        f"!= ELF {raw.hex()} (base mal)")
                return 2
        targets = {name: addr for name, (addr, _raw) in checked.items()}
        log.say(f"pid={pid} targets=" +
                ", ".join(f"{k}=0x{v:x}" for k, v in targets.items()))

        listener = socket.socket()
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        listener.bind(("0.0.0.0", cap.DEBUG_PORT))
        listener.listen(1)
        listener.settimeout(10)
        client_ip = args.client_ip or command.getsockname()[0]
        log.say(f"stop-first status=0x{proto.stop(pid, 1):08x}")
        status = proto.attach(pid, client_ip)
        log.say(f"attach status=0x{status:08x}")
        if status != cap.CMD_SUCCESS:
            log.say("attach rechazado; DETACH de liberación:")
            try:
                proto.stop(pid, 0)
                log.say(f"detach status=0x{proto.detach():08x}")
            except (OSError, ConnectionError) as exc:
                log.say(f"cleanup: {exc}")
            return 2
        attached = True
        async_sock, addr = listener.accept()
        async_sock.settimeout(10)
        log.say(f"async channel from {addr}")
        for index, want in enumerate(targets.values()):
            status = proto.set_breakpoint(index, want)
            log.say(f"bp{index} 0x{want:x} status=0x{status:08x}")
            if status != cap.CMD_SUCCESS:
                return 2
        log.say(f"continue status=0x{proto.continue_debug(0):08x}; "
                f"esperando launch (timeout {args.timeout}s)")

        deadline = time.time() + args.timeout
        hits = 0
        tally: dict[str, int] = {}
        while time.time() < deadline:
            async_sock.settimeout(max(1.0, deadline - time.time()))
            try:
                packet = fw.recvn(async_sock, fw.INTERRUPT_SIZE)
            except (socket.timeout, TimeoutError):
                break
            except (ConnectionError, OSError) as exc:
                log.say(f"async channel ended: {exc}")
                return 4
            hit = fw.parse_interrupt_packet(packet)
            lwpid = hit["lwpid"]
            live = proto.regs_all(lwpid) or hit["regs"]
            if not live:
                log.say(f"hit lwpid={lwpid} sin regs; continue")
                proto.continue_debug(0)
                continue
            rip = live[fw.REG_RIP]
            name = next((k for k, v in targets.items()
                         if v <= rip < v + 16), "other")
            hits += 1
            tally[name] = tally.get(name, 0) + 1
            extra = ""
            if name == "ModuleLoad":
                # (const char* path, void** handle): rdi=path
                extra = f" path={read_cstring(proto, pid, live[8])!r}"
            elif name == "ModuleResolve":
                # (void* handle, const char* symbol, void** out): rsi=symbol
                extra = f" symbol={read_cstring(proto, pid, live[9])!r}"
            log.say(f"hit#{hits} {name} (#{tally[name]}) lwpid={lwpid} "
                    f"rip=0x{rip:x}{extra}")
            log.say(f"  regs: {fw.fmt_regs(live)}")
            try:
                raw = proto.proc_read(pid, live[fw.REG_RSP], 64)
                words = struct.unpack("<8Q", raw)
                ret = words[0]
                log.say(f"  stack[rsp..]: " +
                        " ".join(f"0x{w:x}" for w in words) +
                        f" ret=0x{ret:x} ret_off=0x{ret - EBOOT_BASE:x}")
            except Exception as exc:
                log.say(f"  stack read failed: {exc}")
            log.say(f"  continue status=0x{proto.continue_debug(0):08x}")
        log.say(f"fin: hits={hits} tally={tally} log={log_path}")
        return 0
    except (ConnectionError, OSError) as exc:
        log.say(f"error de conexión: {exc}")
        return 4
    finally:
        if attached and pid is not None:
            for index in range(len(checked)):
                try:
                    proto.set_breakpoint(index, 0, enabled=False)
                except (OSError, ConnectionError):
                    pass
            for label, fn in [("continue", lambda: proto.continue_debug(0)),
                              ("resume", lambda: proto.stop(pid, 0)),
                              ("detach", proto.detach)]:
                try:
                    log.say(f"{label} status=0x{fn():08x}")
                except (OSError, ConnectionError) as exc:
                    log.say(f"{label} falló (best effort): {exc}")
        if async_sock is not None:
            async_sock.close()
        if listener is not None:
            listener.close()
        command.close()


if __name__ == "__main__":
    raise SystemExit(main())
