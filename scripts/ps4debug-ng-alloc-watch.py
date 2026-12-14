#!/usr/bin/env python3
"""GAME-02: catch rc_client_t at birth (calloc return in rc_client_create).

Diagnostic driver (not part of the PKG).  Attaches to Kodi, waits for
game.libretro.prx to appear in CMD_PROC_MAPS, verifies the entry bytes
of rc_client_create against the ELF, then arms a breakpoint at the
instruction right after its calloc(1, sizeof(rc_client_t)) call
(ELF vaddr 0xe2d8f; the size immediate 0x2c0 is checked in the bytes
before it).  On hit it dumps rax (the fresh client pointer), the
containing map region (offset of the payload inside the mapping
identifies the allocator: 0 = mapping base, 128 = bulk header,
16 = musl mmap chunk, ~448 = RAM arena segment) and 192 bytes around
the pointer.  Note the server zero-fills unreadable addresses on
proc_read, so the region-offset from maps is the authoritative part.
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
spec_dw = importlib.util.spec_from_file_location(
    "destroywatch", os.path.join(HERE, "ps4debug-ng-destroy-watch.py"))
dw = importlib.util.module_from_spec(spec_dw)
spec_dw.loader.exec_module(dw)

ENV = cap.load_console_env()
CONSOLE = os.environ.get("CONSOLE") or ENV.get("CONSOLE", "192.0.2.11")
CMD_PORT = int(os.environ.get("PS4DEBUG_NG_CMD_PORT", "744"))

OFF_CREATE = 0xE2D70          # rc_client_create entry (test prologue below)
OFF_CALLOC_RET = 0xE2D8F      # mov %rax,%rbx right after call calloc
EXPECTED_ENTRY = bytes.fromhex("55")          # push rbp
EXPECTED_CALLSITE = bytes.fromhex("bf01000000bec0020000")  # mov $1,%edi; mov $0x2c0,%esi (call follows)


def host_calloc_watch(proto: cap.Proto, pid: int, client_ip_arg: str | None,
                      log: fw.Logger, timeout_s: int, wrap_offset: int) -> int:
    """Arm __wrap_calloc in the host before the game launches (no race with
    PRX load).  A hit whose return address is rc_client_create's calloc
    return site (resolved against the live PRX base from maps) earns a
    second breakpoint there; that hit dumps every register slot with its
    map region, so the fresh client pointer's allocator offset is visible
    whichever slot carries rax."""
    wrap_addr = dw.EBOOT_BASE + wrap_offset
    listener = socket.socket()
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind(("0.0.0.0", cap.DEBUG_PORT))
    listener.listen(1)
    listener.settimeout(10)
    async_sock = None
    attached = False
    try:
        client_ip = client_ip_arg or proto.sock.getsockname()[0]
        log.say(f"host-calloc: stop-first status=0x{proto.stop(pid, 1):08x}")
        status = proto.attach(pid, client_ip)
        log.say(f"host-calloc: attach status=0x{status:08x}")
        if status != cap.CMD_SUCCESS:
            try:
                proto.stop(pid, 0)
                proto.detach()
            except (OSError, ConnectionError):
                pass
            return 2
        attached = True
        async_sock, addr = listener.accept()
        async_sock.settimeout(10)
        log.say(f"host-calloc: async channel from {addr}")
        status = proto.set_breakpoint(0, wrap_addr)
        log.say(f"host-calloc: bp0 __wrap_calloc@0x{wrap_addr:x} "
                f"status=0x{status:08x}")
        if status != cap.CMD_SUCCESS:
            return 2
        log.say(f"host-calloc: continue status=0x{proto.continue_debug(0):08x}; "
                f"lanza el juego ahora")
        prx_base: int | None = None
        candidate_ret: int | None = None
        deadline = time.time() + timeout_s
        while time.time() < deadline:
            async_sock.settimeout(max(1.0, deadline - time.time()))
            try:
                packet = fw.recvn(async_sock, fw.INTERRUPT_SIZE)
            except (socket.timeout, TimeoutError):
                break
            except (ConnectionError, OSError) as exc:
                log.say(f"host-calloc: async ended: {exc}")
                return 4
            hit = fw.parse_interrupt_packet(packet)
            lwpid = hit["lwpid"]
            live = proto.regs_all(lwpid) or hit["regs"]
            if not live:
                proto.continue_debug(0)
                continue
            rip = live[fw.REG_RIP]
            rsp = live[fw.REG_RSP]
            if candidate_ret is not None and candidate_ret <= rip < candidate_ret + 16:
                log.say(f"host-calloc: RETURN hit lwpid={lwpid} rip=0x{rip:x}")
                log.say(f"  regs: {fw.fmt_regs(live)}")
                regions = proto.maps(pid)
                for slot, value in enumerate(live):
                    for r in regions:
                        if r["start"] <= value < r["end"]:
                            log.say(f"  r{slot}=0x{value:x} region "
                                    f"0x{r['start']:x}-0x{r['end']:x} "
                                    f"off={value - r['start']:#x} "
                                    f"prot=0x{r['prot']:x} name={r['name']}")
                            break
                log.say("host-calloc: CAPTURADO")
                return 0
            if wrap_addr <= rip < wrap_addr + 16:
                # __wrap_calloc(count, size): find the SysV arg slots by
                # value (count==1, size==0x2c0 for rc_client_t).  The return
                # address here is the shim's call site, not rc_client_create,
                # so the size pair is the filter; any PRX-range return is
                # then armed for the value dump.
                size_slots = [i for i, v in enumerate(live) if v == 0x2C0]
                count_slots = [i for i, v in enumerate(live) if v == 1]
                if not size_slots or not count_slots:
                    proto.continue_debug(0)
                    continue
                try:
                    raw = proto.proc_read(pid, rsp, 8)
                    retaddr = struct.unpack("<Q", raw)[0]
                except Exception as exc:
                    log.say(f"host-calloc: retaddr read failed: {exc}")
                    proto.continue_debug(0)
                    continue
                if not (0x800000000 <= retaddr < 0x801000000):
                    proto.continue_debug(0)
                    continue
                if prx_base is None:
                    prx_base = dw.find_prx_base(proto, pid)
                candidate_ret = retaddr
                log.say(f"host-calloc: calloc(1,0x2c0) ret=0x{retaddr:x} "
                        f"prx_base={prx_base} size_slots={size_slots} "
                        f"count_slots={count_slots}; armando bp1")
                st = proto.set_breakpoint(1, candidate_ret)
                log.say(f"host-calloc: bp1 status=0x{st:08x}")
                proto.continue_debug(0)
                continue
            proto.continue_debug(0)
        log.say("host-calloc: timeout sin hit")
        return 3
    finally:
        if attached:
            for index in (0, 1):
                try:
                    proto.set_breakpoint(index, 0, enabled=False)
                except (OSError, ConnectionError):
                    pass
            for label, fn in (("continue", lambda: proto.continue_debug(0)),
                              ("resume", lambda: proto.stop(pid, 0)),
                              ("detach", proto.detach)):
                try:
                    log.say(f"host-calloc: {label} status=0x{fn():08x}")
                except (OSError, ConnectionError) as exc:
                    log.say(f"host-calloc: {label} falló (best effort): {exc}")
        if async_sock is not None:
            async_sock.close()
        listener.close()


def host_alloc_watch(proto: cap.Proto, pid: int, client_ip_arg: str | None,
                     log: fw.Logger, timeout_s: int) -> int:
    """Breakpoints on host __wrap_calloc / __wrap_malloc entry, armed
    before launch.  Only hits carrying size 592 (rc_client_t) pay for a
    return-address read; a return breakpoint then captures rax (slot14)
    and the containing map region — the allocator's payload offset in
    one shot.  Real-entry breakpoints were tried first and strangled the
    process (every internal malloc stops), hence the wrap-level pair."""
    targets = {
        "wrap_calloc": dw.EBOOT_BASE + 0x17D330,
        "wrap_malloc": dw.EBOOT_BASE + 0x17D200,
    }
    listener = socket.socket()
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind(("0.0.0.0", cap.DEBUG_PORT))
    listener.listen(1)
    listener.settimeout(10)
    async_sock = None
    attached = False
    try:
        client_ip = client_ip_arg or proto.sock.getsockname()[0]
        log.say(f"host-alloc: stop-first status=0x{proto.stop(pid, 1):08x}")
        status = proto.attach(pid, client_ip)
        log.say(f"host-alloc: attach status=0x{status:08x}")
        if status != cap.CMD_SUCCESS:
            try:
                proto.stop(pid, 0)
                proto.detach()
            except (OSError, ConnectionError):
                pass
            return 2
        attached = True
        async_sock, addr = listener.accept()
        async_sock.settimeout(10)
        log.say(f"host-alloc: async channel from {addr}")
        for index, want in enumerate(targets.values()):
            status = proto.set_breakpoint(index, want)
            log.say(f"host-alloc: bp{index} 0x{want:x} status=0x{status:08x}")
            if status != cap.CMD_SUCCESS:
                return 2
        log.say(f"host-alloc: continue status=0x{proto.continue_debug(0):08x}; "
                f"lanza el juego ahora")
        ret_bp: int | None = None
        hit_counts: dict[str, int] = {}
        deadline = time.time() + timeout_s
        while time.time() < deadline:
            async_sock.settimeout(max(1.0, deadline - time.time()))
            try:
                packet = fw.recvn(async_sock, fw.INTERRUPT_SIZE)
            except (socket.timeout, TimeoutError):
                break
            except (ConnectionError, OSError) as exc:
                log.say(f"host-alloc: async ended: {exc}")
                return 4
            hit = fw.parse_interrupt_packet(packet)
            lwpid = hit["lwpid"]
            live = proto.regs_all(lwpid) or hit["regs"]
            if not live:
                proto.continue_debug(0)
                continue
            rip = live[fw.REG_RIP]
            name = next((k for k, v in targets.items()
                         if v <= rip < v + 16), None)
            rsp = live[fw.REG_RSP]
            if ret_bp is not None and ret_bp <= rip < ret_bp + 16:
                rax = live[14]
                log.say(f"host-alloc: RETURN rax=0x{rax:x} rip=0x{rip:x}")
                log.say(f"  regs: {fw.fmt_regs(live)}")
                for r in proto.maps(pid):
                    if r["start"] <= rax < r["end"]:
                        log.say(f"  region 0x{r['start']:x}-0x{r['end']:x} "
                                f"off={rax - r['start']:#x} "
                                f"prot=0x{r['prot']:x} name={r['name']}")
                        break
                return 0
            if name is not None:
                hit_counts[name] = hit_counts.get(name, 0) + 1
                rdi, rsi = live[8], live[9]
                is_candidate = (name == "wrap_malloc" and rdi == 0x2C0) or \
                               (name == "wrap_calloc" and rsi == 0x2C0)
                if is_candidate and ret_bp is None:
                    try:
                        raw = proto.proc_read(pid, rsp, 8)
                        retaddr = struct.unpack("<Q", raw)[0]
                    except Exception as exc:
                        log.say(f"host-alloc: retaddr read failed: {exc}")
                        proto.continue_debug(0)
                        continue
                    ret_bp = retaddr
                    log.say(f"host-alloc: CANDIDATE {name} lwpid={lwpid} "
                            f"rdi=0x{rdi:x} rsi=0x{rsi:x} ret=0x{retaddr:x}")
                    st = proto.set_breakpoint(3, ret_bp)
                    log.say(f"host-alloc: bp3 retorno status=0x{st:08x}")
                elif hit_counts[name] % 1000 == 0:
                    log.say(f"host-alloc: {name} hits={hit_counts[name]} "
                            f"(sin candidatos aun)")
            proto.continue_debug(0)
        log.say("host-alloc: timeout sin captura")
        return 3
    finally:
        if attached:
            for index in range(4):
                try:
                    proto.set_breakpoint(index, 0, enabled=False)
                except (OSError, ConnectionError):
                    pass
            for label, fn in (("continue", lambda: proto.continue_debug(0)),
                              ("resume", lambda: proto.stop(pid, 0)),
                              ("detach", proto.detach)):
                try:
                    log.say(f"host-alloc: {label} status=0x{fn():08x}")
                except (OSError, ConnectionError) as exc:
                    log.say(f"host-alloc: {label} falló: {exc}")
        if async_sock is not None:
            async_sock.close()
        listener.close()


def prx_calloc_ret_watch(proto: cap.Proto, pid: int, client_ip_arg: str | None,
                         log: fw.Logger, timeout_s: int) -> int:
    """Pre-attach at Home, poll maps fast for the PRX, arm only the
    calloc-return breakpoint inside rc_client_create.  No host allocator
    breakpoints (step-over races there corrupt the process)."""
    targets_entry = None
    listener = socket.socket()
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind(("0.0.0.0", cap.DEBUG_PORT))
    listener.listen(1)
    listener.settimeout(10)
    async_sock = None
    attached = False
    try:
        client_ip = client_ip_arg or proto.sock.getsockname()[0]
        log.say(f"prx-calloc: stop-first status=0x{proto.stop(pid, 1):08x}")
        status = proto.attach(pid, client_ip)
        log.say(f"prx-calloc: attach status=0x{status:08x}")
        if status != cap.CMD_SUCCESS:
            try:
                proto.stop(pid, 0)
                proto.detach()
            except (OSError, ConnectionError):
                pass
            return 2
        attached = True
        async_sock, addr = listener.accept()
        async_sock.settimeout(10)
        log.say(f"prx-calloc: async channel from {addr}; polling maps")
        base = None
        t0 = time.time()
        while time.time() - t0 < 600:
            base = dw.find_prx_base(proto, pid)
            if base is not None:
                break
            time.sleep(0.25)
        if base is None:
            log.say("prx-calloc: PRX no apareció en 600s")
            return 3
        entry = base + OFF_CREATE
        got = proto.proc_read(pid, entry, 1)
        if got != EXPECTED_ENTRY:
            log.say(f"prx-calloc: entry bytes {got.hex()} en 0x{entry:x} mal")
            return 2
        callsite = base + OFF_CALLOC_RET - 15
        got = proto.proc_read(pid, callsite, 10)
        if got != EXPECTED_CALLSITE:
            log.say(f"prx-calloc: callsite bytes {got.hex()} en 0x{callsite:x} mal")
            return 2
        ret_addr = base + OFF_CALLOC_RET
        status = proto.set_breakpoint(0, ret_addr)
        log.say(f"prx-calloc: base=0x{base:x} bp calloc_ret=0x{ret_addr:x} "
                f"status=0x{status:08x} ARMADO")
        if status != cap.CMD_SUCCESS:
            return 2
        log.say(f"prx-calloc: continue status=0x{proto.continue_debug(0):08x}")
        deadline = time.time() + timeout_s
        while time.time() < deadline:
            async_sock.settimeout(max(1.0, deadline - time.time()))
            try:
                packet = fw.recvn(async_sock, fw.INTERRUPT_SIZE)
            except (socket.timeout, TimeoutError):
                break
            except (ConnectionError, OSError) as exc:
                log.say(f"prx-calloc: async ended: {exc}")
                return 4
            hit = fw.parse_interrupt_packet(packet)
            lwpid = hit["lwpid"]
            live = proto.regs_all(lwpid) or hit["regs"]
            if not live:
                proto.continue_debug(0)
                continue
            rip = live[fw.REG_RIP]
            if ret_addr <= rip < ret_addr + 16:
                rax = live[14]
                log.say(f"prx-calloc: CAPTURED rax=0x{rax:x} rip=0x{rip:x} "
                        f"lwpid={lwpid}")
                log.say(f"  regs: {fw.fmt_regs(live)}")
                for r in proto.maps(pid):
                    if r["start"] <= rax < r["end"]:
                        log.say(f"  region 0x{r['start']:x}-0x{r['end']:x} "
                                f"off={rax - r['start']:#x} "
                                f"prot=0x{r['prot']:x} name={r['name']}")
                        break
                try:
                    raw = proto.proc_read(pid, rax - 64, 192)
                    for off in range(0, 192, 16):
                        log.say(f"  mem[{off - 64:+d}] "
                                f"{raw[off:off + 16].hex(' ')}")
                except Exception as exc:
                    log.say(f"  mem dump failed: {exc}")
                return 0
            proto.continue_debug(0)
        log.say("prx-calloc: timeout sin hit")
        return 3
    finally:
        if attached:
            try:
                proto.set_breakpoint(0, 0, enabled=False)
            except (OSError, ConnectionError):
                pass
            for label, fn in (("continue", lambda: proto.continue_debug(0)),
                              ("resume", lambda: proto.stop(pid, 0)),
                              ("detach", proto.detach)):
                try:
                    log.say(f"prx-calloc: {label} status=0x{fn():08x}")
                except (OSError, ConnectionError) as exc:
                    log.say(f"prx-calloc: {label} falló: {exc}")
        if async_sock is not None:
            async_sock.close()
        listener.close()


def main() -> int:
    import signal
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--pid", type=int, default=None)
    parser.add_argument("--client-ip",
                        default=os.environ.get("PS4DEBUG_NG_CLIENT_IP"))
    parser.add_argument("--timeout", type=int, default=900)
    parser.add_argument("--host-calloc", action="store_true",
                        help="arm host __wrap_calloc before launch "
                             "(no PRX-load race)")
    parser.add_argument("--wrap-calloc-offset", type=lambda s: int(s, 0),
                        default=0x17D330,
                        help="__wrap_calloc offset in eboot (0.1.4bj symbols)")
    parser.add_argument("--host-alloc", action="store_true",
                        help="watch host wrap/real calloc+malloc entries")
    parser.add_argument("--prx-calloc-ret", action="store_true",
                        help="pre-attach, poll maps for PRX, bp at "
                             "rc_client_create calloc return")
    parser.add_argument("--log", default=None)
    args = parser.parse_args()

    stamp = time.strftime("%Y%m%dT%H%M%S")
    log_path = args.log or os.path.join(
        ROOT, "build", "ps4debug-ng", f"alloc-watch-{stamp}.log")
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
        if args.prx_calloc_ret:
            log.say(f"pid={pid}; modo prx-calloc-ret")
            return prx_calloc_ret_watch(proto, pid, args.client_ip, log,
                                        args.timeout)
        if args.host_alloc:
            log.say(f"pid={pid}; modo host-alloc")
            return host_alloc_watch(proto, pid, args.client_ip, log,
                                    args.timeout)
        if args.host_calloc:
            log.say(f"pid={pid}; modo host-calloc")
            return host_calloc_watch(proto, pid, args.client_ip, log,
                                     args.timeout, args.wrap_calloc_offset)
        log.say(f"pid={pid}; esperando game.libretro.prx en mapas...")
        base = None
        t0 = time.time()
        while time.time() - t0 < 300:
            base = dw.find_prx_base(proto, pid)
            if base is not None:
                break
            time.sleep(2)
        if base is None:
            log.say("ERROR: PRX no apareció en 300s (lanza el juego)")
            return 2
        entry = base + OFF_CREATE
        got = proto.proc_read(pid, entry, 1)
        if got != EXPECTED_ENTRY:
            log.say(f"ERROR: entry bytes {got.hex()} != {EXPECTED_ENTRY.hex()} "
                    f"en 0x{entry:x} (base 0x{base:x} mal)")
            return 2
        callsite = base + OFF_CALLOC_RET - 15
        got = proto.proc_read(pid, callsite, 10)
        if got != EXPECTED_CALLSITE:
            log.say(f"ERROR: callsite bytes {got.hex()} != "
                    f"{EXPECTED_CALLSITE.hex()} en 0x{callsite:x}")
            return 2
        ret_addr = base + OFF_CALLOC_RET
        log.say(f"prx_base=0x{base:x} create=0x{entry:x} "
                f"calloc_ret=0x{ret_addr:x} (verificado)")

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
            try:
                proto.stop(pid, 0)
                proto.detach()
            except (OSError, ConnectionError):
                pass
            return 2
        attached = True
        async_sock, addr = listener.accept()
        async_sock.settimeout(10)
        log.say(f"async channel from {addr}")
        status = proto.set_breakpoint(0, ret_addr)
        log.say(f"bp calloc_ret status=0x{status:08x} ARMADO — lanza el juego")
        if status != cap.CMD_SUCCESS:
            return 2
        log.say(f"continue status=0x{proto.continue_debug(0):08x}")

        deadline = time.time() + args.timeout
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
                proto.continue_debug(0)
                continue
            rip = live[fw.REG_RIP]
            if not (ret_addr <= rip < ret_addr + 16):
                log.say(f"hit ajeno lwpid={lwpid} rip=0x{rip:x}; continue")
                proto.continue_debug(0)
                continue
            # rax is blob slot r0 in the sane-hit correlation (arg return).
            rax = live[0]
            log.say(f"CALLOC RET rax=0x{rax:x} rip=0x{rip:x} lwpid={lwpid}")
            log.say(f"  regs: {fw.fmt_regs(live)}")
            regions = [r for r in proto.maps(pid)
                       if r["start"] <= rax < r["end"]]
            for r in regions:
                log.say(f"  region 0x{r['start']:x}-0x{r['end']:x} "
                        f"off={rax - r['start']:#x} prot=0x{r['prot']:x} "
                        f"name={r['name']}")
            try:
                raw = proto.proc_read(pid, rax - 64, 192)
                for off in range(0, 192, 16):
                    log.say(f"  mem[{off - 64:+d}] {raw[off:off + 16].hex(' ')}")
            except Exception as exc:
                log.say(f"  mem dump failed: {exc}")
            log.say("CAPTURADO: fin de vigilancia (sin continue)")
            return 0
        log.say("timeout sin hit")
        return 3
    except (ConnectionError, OSError) as exc:
        log.say(f"error de conexión: {exc}")
        return 4
    finally:
        if attached and pid is not None:
            try:
                proto.set_breakpoint(0, 0, enabled=False)
            except (OSError, ConnectionError):
                pass
            # If we stopped at the calloc return, let the thread continue
            # its normal path so the game load completes, then detach.
            for label, fn in (("continue", lambda: proto.continue_debug(0)),
                              ("resume", lambda: proto.stop(pid, 0)),
                              ("detach", proto.detach)):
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
