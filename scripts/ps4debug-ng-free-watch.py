#!/usr/bin/env python3
"""GAME-02 hunt: catch the bad ``free(0xC)`` at the moment it happens.

Diagnostic driver (not part of the PKG).  Attaches to Kodi with
``--stop-first`` semantics, arms a software breakpoint at
``CGameClient::UnloadGame`` (module-relative offset, default from the
0.1.4bj symbols), and when the stop path enters it, arms a second
breakpoint at the host ``free`` entry.  From then on every ``free``
hit is logged with its full register blob and the return address at
``[rsp]``; a hit whose registers hold a small wild pointer (the crash
signature ``free(0xC)``) dumps the raw stack and the process maps as
evidence before the faulting instruction runs.  The corrupting call
is the last sane ``free`` caller before the bad one.

The register-blob slot of ``rdi`` is not assumed: every slot is
printed (indices 10/17/20 are rbp/rip/rsp, validated by the hang
capture), so the bad slot identifies itself against the sane hits.

Usage (attach once, then stop the game from the UI or TTY):
  PS4DEBUG_NG_CLIENT_IP=<pi-on-ps4-subnet> \
    ./scripts/ps4debug-ng-free-watch.py [--pid PID] [--timeout SECONDS]
  # then, in another shell:
  ./scripts/ps4-tty.sh "import xbmc; xbmc.Player().stop()"

Exit codes: 0 = bad hit captured, 2 = setup error, 3 = timeout with
no bad hit, 4 = target died (crash) before a bad hit was captured.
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

ENV = cap.load_console_env()
CONSOLE = os.environ.get("CONSOLE") or ENV.get("CONSOLE", "192.0.2.11")
CMD_PORT = int(os.environ.get("PS4DEBUG_NG_CMD_PORT", "744"))
INTERRUPT_SIZE = 1184  # DEBUG_INTERRUPT_PACKET_SIZE (0x4A0)
REG_RBP, REG_RIP, REG_RSP = 10, 17, 20
KNOWN_SLOTS = {REG_RBP, REG_RIP, REG_RSP}


def parse_interrupt_packet(data: bytes) -> dict:
    """struct debug_interrupt_packet {u32 lwpid; u32 status; char name[40];
    struct __reg64 regs@48 (176 B); ...} — only the head is read."""
    if len(data) < 48 + 176:
        raise ValueError(f"short interrupt packet: {len(data)} B")
    lwpid, status = struct.unpack_from("<II", data, 0)
    name = data[8:48].split(b"\0")[0].decode("utf-8", "replace")
    regs = list(struct.unpack_from("<22Q", data, 48))
    return {"lwpid": lwpid, "status": status, "name": name, "regs": regs}


def bad_slot(regs: list[int]) -> int | None:
    """First register slot holding the wild-pointer signature (small,
    non-null) excluding the known rip/rsp/rbp slots."""
    for index, value in enumerate(regs):
        if index in KNOWN_SLOTS:
            continue
        if value == 0xC or (0 < value < 0x1000):
            return index
    return None


def fmt_regs(regs: list[int]) -> str:
    return " ".join(f"r{i}=0x{v:x}" for i, v in enumerate(regs))


class Logger:
    def __init__(self, path: str):
        self.path = path
        os.makedirs(os.path.dirname(path), exist_ok=True)

    def say(self, msg: str) -> None:
        line = f"[{time.strftime('%H:%M:%S')}] {msg}"
        print(line, flush=True)
        with open(self.path, "a", encoding="utf-8") as handle:
            handle.write(line + "\n")


def recvn(sock: socket.socket, size: int) -> bytes:
    data = bytearray()
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise ConnectionError("async channel closed")
        data.extend(chunk)
    return bytes(data)


def main() -> int:
    import signal
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--pid", type=int, default=None,
                        help="target pid (default: Kodi FGNM00012)")
    parser.add_argument("--base", type=lambda s: int(s, 0), default=0x400000,
                        help="eboot load base (default 0x400000)")
    parser.add_argument("--arm-offset", type=lambda s: int(s, 0), default=0x1116AD0,
                        help="CGameClient::UnloadGame offset in eboot "
                             "(0.1.4bj symbols)")
    parser.add_argument("--free-offset", type=lambda s: int(s, 0), default=0x12960,
                        help="host free() offset in eboot (0.1.4bj symbols)")
    parser.add_argument("--client-ip",
                        default=os.environ.get("PS4DEBUG_NG_CLIENT_IP"),
                        help="connect-back IP (Pi on the PS4 subnet via tunnel)")
    parser.add_argument("--timeout", type=int, default=900,
                        help="overall watch seconds")
    parser.add_argument("--full-hits", type=int, default=8,
                        help="dump full registers for the first N free hits")
    parser.add_argument("--log", default=None, help="evidence log path")
    args = parser.parse_args()

    stamp = time.strftime("%Y%m%dT%H%M%S")
    log_path = args.log or os.path.join(
        ROOT, "build", "ps4debug-ng", f"free-watch-{stamp}.log")
    log = Logger(log_path)
    arm_addr = args.base + args.arm_offset
    free_addr = args.base + args.free_offset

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
    bad_captured = False
    try:
        brand, capability = proto.branding()
        log.say(f"target {CONSOLE}:{CMD_PORT} version={proto.version()} "
                f"branding={brand!r} capability={capability}")
        pid = proto.find_kodi(args.pid)
        if pid is None:
            log.say("ERROR: Kodi (FGNM00012) no visible en sysctrl")
            return 2
        meta = proto.info(pid)
        log.say(f"pid={pid} titleid={meta.get('titleid')} "
                f"arm=0x{arm_addr:x} free=0x{free_addr:x}")

        listener = socket.socket()
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        listener.bind(("0.0.0.0", cap.DEBUG_PORT))
        listener.listen(1)
        listener.settimeout(10)
        client_ip = args.client_ip or command.getsockname()[0]
        log.say(f"stop-first pid={pid} status=0x{proto.stop(pid, 1):08x}")
        status = proto.attach(pid, client_ip)
        log.say(f"attach status=0x{status:08x} client_ip={client_ip}")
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

        status = proto.set_breakpoint(0, arm_addr)
        log.say(f"bp0 UnloadGame status=0x{status:08x}")
        if status != cap.CMD_SUCCESS:
            return 2
        log.say(f"continue status=0x{proto.continue_debug(0):08x}; "
                f"esperando parada del juego (timeout {args.timeout}s)")

        deadline = time.time() + args.timeout
        # free is armed only when UnloadGame is entered (the thread is
        # stopped at that hit, so no destroy-path free can slip through);
        # arming it during gameplay would stall on every free.  The server
        # reports hits with rip stepped past the int3 (arm+1 observed), so
        # detection below uses ranges, not equality.
        free_armed = False
        free_hits = 0
        bad_captured = False
        maps_saved = False
        while time.time() < deadline:
            async_sock.settimeout(max(1.0, deadline - time.time()))
            try:
                packet = recvn(async_sock, INTERRUPT_SIZE)
            except (socket.timeout, TimeoutError):
                break
            except (ConnectionError, OSError) as exc:
                log.say(f"async channel ended: {exc}")
                return 4 if not bad_captured else 0
            hit = parse_interrupt_packet(packet)
            lwpid = hit["lwpid"]
            live = proto.regs_all(lwpid) or hit["regs"]
            rip = live[REG_RIP] if len(live) > REG_RIP else 0
            rsp = live[REG_RSP] if len(live) > REG_RSP else 0
            log.say(f"hit lwpid={lwpid} name={hit['name']!r} "
                    f"status=0x{hit['status']:x} rip=0x{rip:x}")
            if arm_addr <= rip < arm_addr + 16 and not free_armed:
                log.say(f"LOAD UnloadGame regs: {fmt_regs(live)}")
                status = proto.set_breakpoint(1, free_addr)
                log.say(f"bp1 free status=0x{status:08x} (armado)")
                free_armed = status == cap.CMD_SUCCESS
                log.say(f"continue status=0x{proto.continue_debug(0):08x}")
                continue
            if free_armed and free_addr <= rip < free_addr + 16:
                free_hits += 1
                retaddr = 0
                try:
                    raw = proto.proc_read(pid, rsp, 8)
                    retaddr = struct.unpack("<Q", raw)[0]
                except Exception as exc:  # evidence path must not die here
                    log.say(f"retaddr read failed: {exc}")
                slot = bad_slot(live)
                if free_hits <= args.full_hits or slot is not None:
                    log.say(f"free#{free_hits} ret=0x{retaddr:x} "
                            f"bad_slot={slot} regs: {fmt_regs(live)}")
                else:
                    log.say(f"free#{free_hits} ret=0x{retaddr:x} ok")
                if slot is not None and not bad_captured:
                    bad_captured = True
                    log.say(f"*** BAD HIT free#{free_hits} slot r{slot}="
                            f"0x{live[slot]:x} ret=0x{retaddr:x}")
                    try:
                        raw = proto.proc_read(pid, max(0, rsp - 64), 512)
                        words = struct.unpack("<64Q", raw)
                        log.say("raw stack [rsp-64..rsp+448]: " +
                                " ".join(f"0x{w:x}" for w in words))
                    except Exception as exc:
                        log.say(f"raw stack read failed: {exc}")
                    try:
                        frames = proto.stack(pid, live[REG_RBP], rsp)
                        for i, frame in enumerate(frames):
                            log.say(f"  frame#{i:02d} ret=0x{frame['ret']:x} "
                                    f"rbp=0x{frame['rbp']:x}")
                    except Exception as exc:
                        log.say(f"stack walk failed: {exc}")
                    if not maps_saved:
                        maps_saved = True
                        try:
                            regions = proto.maps(pid)
                            mpath_dir = os.path.dirname(log_path)
                            mpath = os.path.join(
                                mpath_dir, f"free-watch-maps-{stamp}.txt")
                            with open(mpath, "w", encoding="utf-8") as out:
                                out.write(f"maps pid={pid} at bad free hit\n")
                                for r in regions:
                                    out.write(
                                        f"0x{r['start']:x}-0x{r['end']:x} "
                                        f"off=0x{r['offset']:x} "
                                        f"prot=0x{r['prot']:x} {r['name']}\n")
                            log.say(f"maps guardados en {mpath} "
                                    f"({len(regions)} regiones)")
                        except Exception as exc:
                            log.say(f"maps failed: {exc}")
                if slot is not None and live[slot] == 0xC:
                    log.say("BAD HIT exacto 0xC: fin de vigilancia sin "
                            "continue (el hilo queda en el fault ya "
                            "evidenciado; el finally solo desarma/detacha)")
                    break
                log.say(f"continue status=0x{proto.continue_debug(0):08x}")
                continue
            log.say(f"continue (hit ajeno) status=0x{proto.continue_debug(0):08x}")

        log.say(f"fin de vigilancia: free_hits={free_hits} "
                f"bad_captured={bad_captured} log={log_path}")
        return 0 if bad_captured else 3
    except (ConnectionError, OSError) as exc:
        log.say(f"error de conexión: {exc}")
        return 4
    finally:
        if attached and pid is not None:
            for index in (0, 1):
                try:
                    proto.set_breakpoint(index, 0, enabled=False)
                except (OSError, ConnectionError):
                    pass
            cleanup_steps = [("detach", proto.detach)]
            if not bad_captured:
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
