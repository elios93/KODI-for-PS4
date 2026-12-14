#!/usr/bin/env python3
"""GAME-02 surgical watch inside rc_client_destroy (game.libretro PRX).

Diagnostic driver (not part of the PKG).  Attaches to Kodi, resolves
the game.libretro.prx load base from CMD_PROC_MAPS (executable region
named game.libretro.prx), verifies the bytes at rc_client_destroy
entry against the ELF, then arms software breakpoints at:

  entry            rc_client_destroy+0x00   (rbx := client happens here)
  after_mutex      return of rc_mutex_destroy (before the POST rcmark)
  tail_mov         mov rbx,rdi right before free(client)

Each hit dumps the full register blob; the log highlights slots that
changed since the previous hit, so the call that clobbers the client
pointer (expected signature: rbx becomes a small int like an fd)
identifies itself.  Also arms the host CGameClient::UnloadGame entry
as a context marker.  All hits auto-continue; the process may still
crash at free(client) afterwards — that is the bug under hunt.

Offsets are ELF vaddrs from build/game-build/out/game.libretro.elf
(LOAD1 vaddr 0).  Usage:
  PS4DEBUG_NG_CLIENT_IP=<pi-on-ps4-subnet> \
    ./scripts/ps4debug-ng-destroy-watch.py [--pid PID]
"""

from __future__ import annotations

import argparse
import importlib.util
import os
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

# ELF vaddrs in game.libretro.elf (LOAD1 vaddr 0, .text fileoff 0x4000).
OFF_DESTROY = 0xE2E60
OFF_AFTER_MUTEX = 0xE3025   # lea rcmark POST_MUTEXDESTROY string
OFF_TAIL_MOV = 0xE305F      # mov %rbx,%rdi right before jmp free
OFF_UNLOAD_HOST = 0x1116AD0  # CGameClient::UnloadGame in eboot (0.1.4bj)
EBOOT_BASE = 0x400000
ENTRY_PROLOGUE = bytes.fromhex("4885ff")  # test %rdi,%rdi


def find_prx_base(proto: cap.Proto, pid: int) -> int | None:
    """Lowest executable region named game.libretro.prx = LOAD1 base."""
    regions = [r for r in proto.maps(pid) if r["name"] == "game.libretro.prx"]
    execs = [r for r in regions if r["prot"] & 1]
    if not execs:
        return None
    return min(r["start"] for r in execs)


def main() -> int:
    import signal
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--pid", type=int, default=None)
    parser.add_argument("--base", type=lambda s: int(s, 0), default=None,
                        help="override game.libretro.prx LOAD1 base")
    parser.add_argument("--client-ip",
                        default=os.environ.get("PS4DEBUG_NG_CLIENT_IP"))
    parser.add_argument("--timeout", type=int, default=900)
    parser.add_argument("--log", default=None)
    args = parser.parse_args()

    stamp = time.strftime("%Y%m%dT%H%M%S")
    log_path = args.log or os.path.join(
        ROOT, "build", "ps4debug-ng", f"destroy-watch-{stamp}.log")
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
    fault_captured = False
    try:
        proto.branding()
        pid = proto.find_kodi(args.pid)
        if pid is None:
            log.say("ERROR: Kodi no visible en sysctrl")
            return 2
        base = args.base or find_prx_base(proto, pid)
        if base is None:
            log.say("ERROR: game.libretro.prx no cargado todavia "
                    "(lanza el juego antes de armar)")
            return 2
        entry = base + OFF_DESTROY
        try:
            got = proto.proc_read(pid, entry, len(ENTRY_PROLOGUE))
        except Exception as exc:
            log.say(f"verify prologue failed: {exc}")
            return 2
        if got != ENTRY_PROLOGUE:
            log.say(f"ERROR: bytes en entry 0x{entry:x} = {got.hex()} "
                    f"!= ELF {ENTRY_PROLOGUE.hex()} (base 0x{base:x} mal)")
            return 2
        targets = {
            "host-UnloadGame": EBOOT_BASE + OFF_UNLOAD_HOST,
            "destroy-entry": entry,
            "destroy-after-mutex": base + OFF_AFTER_MUTEX,
            "destroy-tail-mov": base + OFF_TAIL_MOV,
        }
        log.say(f"pid={pid} prx_base=0x{base:x} targets=" +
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
                f"esperando destroy (timeout {args.timeout}s)")

        deadline = time.time() + args.timeout
        prev_regs: list[int] | None = None
        hits = 0
        fault_captured = False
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
            changed = []
            if prev_regs:
                changed = [i for i in range(min(len(prev_regs), len(live)))
                           if prev_regs[i] != live[i]
                           and i not in (fw.REG_RIP, fw.REG_RSP)]
            log.say(f"hit#{hits} {name} lwpid={lwpid} rip=0x{rip:x} "
                    f"changed={changed}")
            log.say(f"  regs: {fw.fmt_regs(live)}")
            if prev_regs and name.startswith("destroy"):
                for i in changed:
                    log.say(f"  r{i}: 0x{prev_regs[i]:x} -> 0x{live[i]:x}")
            prev_regs = live
            if name in ("destroy-entry", "destroy-tail-mov"):
                # Dump memory around whichever slot holds the client pointer
                # (0x20xxxxxxxx range): [client-8] is where free() faults if
                # the payload sits at a mapping base with no header before it.
                rsp_now = live[fw.REG_RSP]
                for slot, value in enumerate(live):
                    if 0x200000000 <= value < 0x210000000:
                        log.say(f"  client-candidate r{slot}=0x{value:x}")
                        try:
                            raw = proto.proc_read(pid, value - 64, 192)
                            for off in range(0, 192, 16):
                                log.say(f"  mem[{off - 64:+d}] "
                                        f"{raw[off:off + 16].hex(' ')}")
                        except Exception as exc:
                            log.say(f"  mem[{value - 64:#x}] read failed: {exc}")
                        break
                try:
                    raw = proto.proc_read(pid, rsp_now, 64)
                    words = struct.unpack("<8Q", raw)
                    log.say("  stack[rsp..]: " +
                            " ".join(f"0x{w:x}" for w in words))
                except Exception as exc:
                    log.say(f"  stack read failed: {exc}")
            if name == "other" and EBOOT_BASE + 0x12960 <= rip < EBOOT_BASE + 0x12970:
                # Fault-stop inside host free() (no bp armed there in this
                # script): capture and stop without continuing the loop.
                log.say("*** FAULT STOP en free: fin sin continue")
                fault_captured = True
                break
            log.say(f"  continue status=0x{proto.continue_debug(0):08x}")
        log.say(f"fin: hits={hits} log={log_path}")
        return 0
    except (ConnectionError, OSError) as exc:
        log.say(f"error de conexión: {exc}")
        return 4
    finally:
        if attached and pid is not None:
            for index in range(4):
                try:
                    proto.set_breakpoint(index, 0, enabled=False)
                except (OSError, ConnectionError):
                    pass
            cleanup_steps = [("detach", proto.detach)]
            if not fault_captured:
                cleanup_steps = [("continue", lambda: proto.continue_debug(0)),
                                 ("resume", lambda: proto.stop(pid, 0)),
                                 ("detach", proto.detach)]
            for label, fn in cleanup_steps:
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
