#!/usr/bin/env python3
"""ps4debug-NG (:744 sysctrl) client: probe, proc maps/read, hang capture.

The console speaks ps4debug-NG v1.3.4.  The attach body and the
connect-back port depend on the capability level advertised by
CMD_BRANDING (see docs/research/ps4debug-ng-attach.md and the upstream
PROTOCOL.md):

- capability < 1.2: legacy 8-byte body ``{pid, client_ip}`` and the
  server connects back to port **755** on ``client_ip``;
- capability >= 1.2: an optional 12-byte body adds ``debug_port``.

``client_ip`` goes on the wire as the raw network-order bytes from
``inet_aton`` (e.g. 192.0.2.10 -> ``C0 00 02 0A``), *not* as a
little-endian integer.  Through the RPi3 tunnel the connect-back lands
on the Pi at :755 and is relayed by ``ssh -R <pi>:755:127.0.0.1:1755``
to the listener this script opens on the PC (see
scripts/console-tunnel.sh and docs/CONSOLE-ACCESS.md).

Safety: a single attach attempt per run.  On failure the script sends
one CMD_DEBUG_DETACH (the server retries releasing a target kept after
a failed attach) and resumes the target if ``--stop-first`` stopped
it; the dump path always resumes and detaches in a ``finally`` block.
Do not loop attaches against Kodi: an older server can leave the
target traced/stopped (close the app from the system menu then).

Usage:
  ./scripts/ps4debug-ng-hang-capture.py --probe [--info PID]
  ./scripts/ps4debug-ng-hang-capture.py --maps PID
  ./scripts/ps4debug-ng-hang-capture.py --read PID 0xADDR 0xLEN
  ./scripts/ps4debug-ng-hang-capture.py --dump-image OUTFILE [--pid PID]
  ./scripts/ps4debug-ng-hang-capture.py --discover
  ./scripts/ps4debug-ng-hang-capture.py [--pid PID] [--stop-first]
      [--client-ip IP] [--debug-port PORT] [--timeout SECONDS]

``--dump-image`` writes the process's first run of contiguous mapped
regions (the main executable image: RX segment followed by its RO/RW
segments) to a file, reading through CMD_PROC_READ with no attach.
The ELF header page is not mapped on PS4 (the loader maps only the
LOAD segments), so the dump is a raw memory image to load in a
disassembler at the printed base address, not a linked ELF file.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import socket
import struct
import sys
import time

MAGIC = 0xFFAABBCC
DISCOVERY_MAGIC = 0xFFFFAAAA
DISCOVERY_PORT = 1010
CMD_VERSION = 0xBD000001
CMD_BRANDING = 0xBD000501
CMD_PROC_LIST = 0xBDAA0001
CMD_PROC_READ = 0xBDAA0002
CMD_PROC_MAPS = 0xBDAA0004
CMD_PROC_INFO = 0xBDAA000A
CMD_PROC_READ_STACK = 0xBDAA0023
CMD_DEBUG_ATTACH = 0xBDBB0001
CMD_DEBUG_DETACH = 0xBDBB0002
CMD_DEBUG_SET_BREAKPOINT = 0xBDBB0003
CMD_DEBUG_GET_THREAD_LIST = 0xBDBB0005
CMD_DEBUG_GETREGS = 0xBDBB0008
CMD_DEBUG_CONTINUE = 0xBDBB0010
CMD_DEBUG_THREAD_INFO = 0xBDBB0011
CMD_DEBUG_PROCESS_STOP = 0xBDBB0500
CMD_SUCCESS = 0x80000000
CMD_ALREADY_DEBUG = 0xF0000004
CMD_ERROR = 0xF0000001
TITLE_ID = "FGNM00012"

# Client-side sanity caps (AGENTS: validate sizes before reading/writing).
MAX_STRING = 4096          # version/branding payloads
MAX_PROC_COUNT = 100000    # PROC_LIST / PROC_MAPS entries
MAX_READ = 4 * 1024 * 1024  # CMD_PROC_READ, one request
MAX_STACK_BUNDLE = 1024 * 1024
MAX_STACK_DEPTH = 64       # server cap for CMD_PROC_READ_STACK


def load_console_env() -> dict[str, str]:
    values: dict[str, str] = {}
    path = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                        "build", "console.env")
    if not os.path.exists(path):
        return values
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            line = line.strip()
            if not line or line.startswith("#") or "=" not in line:
                continue
            key, value = line.split("=", 1)
            values[key.strip()] = value.strip().strip('"').strip("'")
    return values


ENV = load_console_env()
CONSOLE = os.environ.get("CONSOLE") or ENV.get("CONSOLE", "192.0.2.11")
CMD_PORT = int(os.environ.get("PS4DEBUG_NG_CMD_PORT", "744"))
DEBUG_PORT = int(os.environ.get("PS4DEBUG_NG_PORT", "1755"))


def parse_branding(raw: bytes) -> tuple[str, tuple[int, int] | None]:
    """Split a CMD_BRANDING payload into (brand, capability|None).

    Wire format: ``"<brand>\\0<capability>"`` with no trailing NUL on
    the capability (older servers send the brand only).
    """
    brand, sep, cap = raw.partition(b"\0")
    capability: tuple[int, int] | None = None
    if sep:
        parts = cap.split(b".")
        try:
            capability = (int(parts[0]), int(parts[1]) if len(parts) > 1 else 0)
        except ValueError:
            capability = None
    return brand.decode("utf-8", "replace"), capability


def capability_at_least(capability: tuple[int, int] | None,
                        major: int, minor: int) -> bool:
    return capability is not None and capability >= (major, minor)


def attach_body(pid: int, client_ip: str,
                capability: tuple[int, int] | None = None,
                debug_port: int | None = None) -> bytes:
    """Build a CMD_DEBUG_ATTACH body per PROTOCOL.md §1.9/§2.3.

    ``client_ip`` is written as raw network-order bytes (``inet_aton``
    output verbatim); the pid and the optional port are little-endian.
    The extended 12-byte form is only used when the server advertised
    capability >= 1.2 *and* a non-default port was requested.
    """
    if not (0 < pid <= 0xFFFFFFFF):
        raise ValueError(f"pid out of range: {pid}")
    # Raises OSError on a malformed address; callers handle it preflight.
    ip_bytes = socket.inet_aton(client_ip)
    body = struct.pack("<I", pid) + ip_bytes
    if debug_port is not None:
        if not capability_at_least(capability, 1, 2):
            raise ValueError(
                "debug_port requires capability >= 1.2 "
                f"(server: {capability}); use the legacy 755 connect-back")
        if not (1 <= debug_port <= 65535):
            raise ValueError(f"debug_port out of range: {debug_port}")
        body += struct.pack("<I", debug_port)
    return body


class Proto:
    def __init__(self, sock: socket.socket, timeout: float = 8.0):
        self.sock = sock
        self.sock.settimeout(timeout)
        self.capability: tuple[int, int] | None = None

    def recvn(self, size: int) -> bytes:
        if size < 0:
            raise ValueError(f"negative read size: {size}")
        data = bytearray()
        while len(data) < size:
            chunk = self.sock.recv(size - len(data))
            if not chunk:
                raise ConnectionError("ps4debug-ng closed the command socket")
            data.extend(chunk)
        return bytes(data)

    def cmd(self, code: int, body: bytes = b"") -> None:
        self.sock.sendall(struct.pack("<III", MAGIC, code, len(body)) + body)

    def status(self) -> int:
        return struct.unpack("<I", self.recvn(4))[0]

    def _read_string(self, code: int) -> bytes:
        self.cmd(code)
        length = struct.unpack("<I", self.recvn(4))[0]
        if length > MAX_STRING:
            raise RuntimeError(f"string reply too long: {length} > {MAX_STRING}")
        return self.recvn(length)

    def version(self) -> str:
        return self._read_string(CMD_VERSION).decode("utf-8", "replace")

    def branding(self) -> tuple[str, tuple[int, int] | None]:
        brand, capability = parse_branding(self._read_string(CMD_BRANDING))
        self.capability = capability
        return brand, capability

    def processes(self) -> list[tuple[str, int]]:
        self.cmd(CMD_PROC_LIST)
        if self.status() != CMD_SUCCESS:
            raise RuntimeError("CMD_PROC_LIST failed")
        count = struct.unpack("<I", self.recvn(4))[0]
        if count > MAX_PROC_COUNT:
            raise RuntimeError(f"PROC_LIST count too large: {count}")
        result: list[tuple[str, int]] = []
        for _ in range(count):
            entry = self.recvn(36)
            result.append((entry[:32].split(b"\0")[0].decode("utf-8", "replace"),
                           struct.unpack("<i", entry[32:36])[0]))
        return result

    def info(self, pid: int) -> dict[str, str]:
        self.cmd(CMD_PROC_INFO, struct.pack("<I", pid))
        if self.status() != CMD_SUCCESS:
            return {}
        raw = self.recvn(188)
        return {
            "pid": str(struct.unpack_from("<I", raw, 0)[0]),
            "name": raw[4:44].split(b"\0")[0].decode("utf-8", "replace"),
            "path": raw[44:108].split(b"\0")[0].decode("utf-8", "replace"),
            "titleid": raw[108:124].split(b"\0")[0].decode("utf-8", "replace"),
            "contentid": raw[124:188].split(b"\0")[0].decode("utf-8", "replace"),
        }

    def maps(self, pid: int) -> list[dict]:
        """CMD_PROC_MAPS: the process memory map, no attach needed.

        Entry layout depends on the payload generation.  The v1.3.4 /
        capability 1.1 server on the test console sends 58-byte entries
        ``{char name[32]; u64 start; u64 end; u64 offset; u16 prot}``
        (measured live 2026-12-10: 1569 entries x 58 B, name-first,
        start/end chaining between consecutive entries, prot values in
        {0,1,3,5,7}).  Capability >= 1.2 servers follow the current
        upstream PROTOCOL.md: 64-byte ``{u64 start; u64 end; u64
        offset; u64 prot; char name[32]}``.  Entry 0 of the 58-byte
        form is an all-zero slot and is skipped.
        """
        self.cmd(CMD_PROC_MAPS, struct.pack("<I", pid))
        if self.status() != CMD_SUCCESS:
            return []
        count = struct.unpack("<I", self.recvn(4))[0]
        if count > MAX_PROC_COUNT:
            raise RuntimeError(f"PROC_MAPS count too large: {count}")
        if capability_at_least(self.capability, 1, 2):
            entry_size = 64
        else:
            entry_size = 58
        total = count * entry_size
        if total > MAX_READ * 4:
            raise RuntimeError(f"PROC_MAPS payload too large: {total}")
        raw = self.recvn(total)
        result: list[dict] = []
        for index in range(count):
            entry = raw[index * entry_size:(index + 1) * entry_size]
            if entry_size == 58:
                name = entry[:32].split(b"\0")[0].decode("utf-8", "replace")
                start, end, offset = struct.unpack_from("<QQQ", entry, 32)
                prot = struct.unpack_from("<H", entry, 56)[0]
                if start == 0 and end == 0 and not name:
                    continue
            else:
                start, end, offset, prot = struct.unpack_from("<QQQQ", entry, 0)
                name = entry[32:64].split(b"\0")[0].decode("utf-8", "replace")
            result.append({
                "start": start, "end": end, "offset": offset, "prot": prot,
                "name": name,
            })
        return result

    def proc_read(self, pid: int, address: int, length: int) -> bytes:
        """CMD_PROC_READ: bounded read from another process."""
        if not (0 < length <= MAX_READ):
            raise ValueError(f"length out of range (1..{MAX_READ}): {length}")
        if address < 0:
            raise ValueError(f"address out of range: {address}")
        # struct cmd_proc_read_packet {u32 pid; u64 address; u32 length;}
        self.cmd(CMD_PROC_READ, struct.pack("<IQI", pid, address, length))
        if self.status() != CMD_SUCCESS:
            raise RuntimeError("CMD_PROC_READ failed")
        return self.recvn(length)

    def find_kodi(self, pid: int | None = None) -> int | None:
        if pid:
            return pid
        procs = self.processes()
        for name, candidate in procs:
            if name.lower().startswith(("kodi", "eboot", "fgnm")):
                return candidate
        for _, candidate in procs:
            meta = self.info(candidate)
            if meta.get("titleid") == TITLE_ID:
                return candidate
        return None

    def stop(self, pid: int, state: int) -> int:
        self.cmd(CMD_DEBUG_PROCESS_STOP, struct.pack("<IB", pid, state))
        return self.status()

    def attach(self, pid: int, client_ip: str,
               debug_port: int | None = None) -> int:
        self.cmd(CMD_DEBUG_ATTACH,
                 attach_body(pid, client_ip, self.capability, debug_port))
        return self.status()

    def detach(self) -> int:
        self.cmd(CMD_DEBUG_DETACH)
        return self.status()

    def threads(self) -> list[int]:
        self.cmd(CMD_DEBUG_GET_THREAD_LIST)
        if self.status() != CMD_SUCCESS:
            return []
        count = struct.unpack("<I", self.recvn(4))[0]
        if count > MAX_PROC_COUNT:
            raise RuntimeError(f"thread count too large: {count}")
        return [struct.unpack("<I", self.recvn(4))[0] for _ in range(count)]

    def thread_info(self, lwpid: int) -> tuple[int, str]:
        self.cmd(CMD_DEBUG_THREAD_INFO, struct.pack("<I", lwpid))
        if self.status() != CMD_SUCCESS:
            return 0, ""
        raw = self.recvn(40)
        return struct.unpack_from("<I", raw, 4)[0], raw[8:40].split(b"\0")[0].decode("utf-8", "replace")

    def regs_all(self, lwpid: int) -> list[int]:
        """All 22 u64 slots of the 176-byte __reg64 blob (index = offset/8)."""
        self.cmd(CMD_DEBUG_GETREGS, struct.pack("<I", lwpid))
        if self.status() != CMD_SUCCESS:
            return []
        raw = self.recvn(176)
        return list(struct.unpack("<22Q", raw))

    def regs(self, lwpid: int) -> dict[str, int]:
        raw = self.regs_all(lwpid)
        if not raw:
            return {}
        return {"rbp": raw[10], "rip": raw[17], "rsp": raw[20]}

    def set_breakpoint(self, index: int, address: int, enabled: bool = True) -> int:
        # struct cmd_debug_breakpt_packet {index, enabled, address} (16 B)
        self.cmd(CMD_DEBUG_SET_BREAKPOINT,
                 struct.pack("<IIQ", index, 1 if enabled else 0, address))
        return self.status()

    def continue_debug(self, stop: int = 0) -> int:
        # struct cmd_debug_stopgo_packet {stop}; 0 = resume all threads
        self.cmd(CMD_DEBUG_CONTINUE, struct.pack("<I", stop))
        return self.status()

    def stack(self, pid: int, rbp: int, rsp: int, depth: int = 32) -> list[dict]:
        depth = max(1, min(depth, MAX_STACK_DEPTH))
        self.cmd(CMD_PROC_READ_STACK,
                 struct.pack("<IQQI", pid, rbp, rsp, depth))
        if self.status() != CMD_SUCCESS:
            return []
        bundle_len = struct.unpack("<I", self.recvn(4))[0]
        if bundle_len > MAX_STACK_BUNDLE:
            raise RuntimeError(f"stack bundle too large: {bundle_len}")
        bundle = self.recvn(bundle_len)
        frames: list[dict] = []
        if len(bundle) < 4:
            return frames
        n_frames = struct.unpack_from("<I", bundle, 0)[0]
        offset = 4
        for _ in range(min(n_frames, MAX_STACK_DEPTH)):
            if offset + 44 > len(bundle):
                break
            rbp_f, rsp_f, saved_rbp, ret, flags, locals_len, code_len = \
                struct.unpack_from("<QQQQIII", bundle, offset)
            offset += 44
            # Bounds-check before slicing: a bogus length must not drift
            # the parser or fabricate a frame.
            if offset + locals_len + code_len > len(bundle):
                break
            locals_ = bundle[offset:offset + locals_len]
            offset += locals_len
            code = bundle[offset:offset + code_len]
            offset += code_len
            frames.append({
                "rbp": rbp_f, "rsp": rsp_f, "saved_rbp": saved_rbp, "ret": ret,
                "flags": flags, "locals_len": locals_len, "code": code,
            })
        return frames


MAX_DUMP_IMAGE = 256 * 1024 * 1024


def contiguous_image_span(regions: list[dict],
                          max_bytes: int = MAX_DUMP_IMAGE) -> tuple[int, int]:
    """First contiguous run of mapped regions as (start, end).

    The main executable image is mapped as adjacent RX/RO/RW regions
    starting at the lowest address; module and heap regions follow
    after a gap.  Sizes are validated before any read: an empty map,
    a backwards region, or an image over ``max_bytes`` is rejected.
    """
    if not regions:
        raise ValueError("empty process map")
    ordered = sorted(regions, key=lambda r: r["start"])
    start = ordered[0]["start"]
    end = ordered[0]["end"]
    if end <= start:
        raise ValueError(f"backwards first region {start:#x}-{end:#x}")
    if end - start > max_bytes:
        raise ValueError(f"image span {end - start} exceeds cap {max_bytes}")
    for region in ordered[1:]:
        if region["start"] != end:
            break
        if region["end"] - start > max_bytes:
            break
        if region["end"] <= end:
            raise ValueError(f"backwards region {region['start']:#x}-{region['end']:#x}")
        end = region["end"]
    return start, end


def dump_image(proto: Proto, pid: int, regions: list[dict], out_path: str) -> tuple[int, int, str]:
    """Dump the contiguous main image through CMD_PROC_READ (no attach).

    Returns (start, end, sha256).  Every chunk length is validated
    against the span before it is written.
    """
    start, end = contiguous_image_span(regions)
    digest = hashlib.sha256()
    written = 0
    with open(out_path, "wb") as out:
        addr = start
        while addr < end:
            chunk = proto.proc_read(pid, addr, min(1024 * 1024, end - addr))
            if not chunk:
                raise RuntimeError(f"short read at {addr:#x} in dump-image")
            out.write(chunk)
            digest.update(chunk)
            written += len(chunk)
            addr += len(chunk)
    return start, end, digest.hexdigest()


def discover_servers(hosts: list[str], timeout: float = 3.0,
                     sock: socket.socket | None = None) -> list[tuple[str, bytes]]:
    """UDP discovery (PROTOCOL §1.7): send the 4-byte broadcast magic to
    port 1010 on each host (``255.255.255.255`` included by the caller
    for LAN broadcast) and collect echo replies.  Only exact echoes of
    the magic are accepted; anything else is ignored.  Returns a list
    of (responder_ip, payload) within ``timeout`` seconds.
    """
    own_socket = sock is None
    if own_socket:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    assert sock is not None
    payload = struct.pack("<I", DISCOVERY_MAGIC)
    try:
        for host in hosts:
            try:
                sock.sendto(payload, (host, DISCOVERY_PORT))
            except OSError:
                continue
        sock.settimeout(timeout)
        found: list[tuple[str, bytes]] = []
        seen: set[str] = set()
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            try:
                data, addr = sock.recvfrom(64)
            except (socket.timeout, TimeoutError):
                break
            except OSError:
                break
            ip = addr[0]
            if len(data) >= 4 and data[:4] == payload and ip not in seen:
                seen.add(ip)
                found.append((ip, data))
        return found
    finally:
        if own_socket:
            sock.close()


def _best_effort_resume_detach(proto: Proto, pid: int) -> None:
    for label, fn in (("resume", lambda: proto.stop(pid, 0)),
                      ("detach", proto.detach)):
        try:
            print(f"{label} status=0x{fn():08x}")
        except (OSError, ConnectionError, RuntimeError) as exc:
            print(f"{label} failed (best effort): {exc}", file=sys.stderr)


def main() -> int:
    import signal
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--pid", type=int, default=None,
                        help="target pid (default: Kodi FGNM00012)")
    parser.add_argument("--probe", action="store_true",
                        help="version + branding + process list (no attach)")
    parser.add_argument("--info", type=int, default=None, metavar="PID",
                        help="CMD_PROC_INFO for PID (no attach)")
    parser.add_argument("--maps", type=int, default=None, metavar="PID",
                        help="CMD_PROC_MAPS for PID (no attach)")
    parser.add_argument("--read", nargs=3, metavar=("PID", "ADDR", "LEN"),
                        help="CMD_PROC_READ PID ADDR LEN (hex ok, no attach)")
    parser.add_argument("--dump-image", default=None, metavar="OUTFILE",
                        help="dump the contiguous main executable image "
                             "(CMD_PROC_MAPS + CMD_PROC_READ, no attach) to OUTFILE")
    parser.add_argument("--discover", action="store_true",
                        help="UDP discovery on port 1010 (broadcast + CONSOLE), no TCP")
    parser.add_argument("--discover-timeout", type=float, default=3.0,
                        help="seconds to wait for discovery replies (default 3)")
    parser.add_argument("--client-ip", default=None,
                        help="connect-back IP in the attach body "
                             "(default: $PS4DEBUG_NG_CLIENT_IP, then "
                             "$RPI3_PS4_IP from `console-tunnel.sh env`, "
                             "then the command socket's local address; "
                             "loopback is rejected because the server "
                             "would connect back to itself)")
    parser.add_argument("--debug-port", type=int, default=None,
                        help="interrupt-channel port (capability >= 1.2 only)")
    parser.add_argument("--stop-first", action="store_true",
                        help="PROCESS_STOP the target before attaching so "
                             "the post-PT_ATTACH stop is seen in time")
    parser.add_argument("--port", type=int, default=CMD_PORT,
                        help="command port on CONSOLE (744 direct; "
                             "1744 via console-tunnel.sh on 127.0.0.1)")
    parser.add_argument("--timeout", type=int, default=180,
                        help="seconds to wait for the target pid to appear")
    parser.add_argument("--socket-timeout", type=float, default=8.0)
    args = parser.parse_args()

    # Preflight the attach body so a bad IP/port fails before any attach.
    client_ip = (args.client_ip or os.environ.get("PS4DEBUG_NG_CLIENT_IP")
                 or os.environ.get("RPI3_PS4_IP"))
    if client_ip:
        try:
            socket.inet_aton(client_ip)
        except OSError as exc:
            print(f"ERROR: --client-ip inválida: {client_ip}: {exc}", file=sys.stderr)
            return 2

    if args.discover:
        hosts = list(dict.fromkeys(["255.255.255.255", CONSOLE]))
        found = discover_servers(hosts, timeout=args.discover_timeout)
        for ip, payload in found:
            print(f"ps4debug-NG descubierto en {ip}:{DISCOVERY_PORT} "
                  f"payload={payload[:4].hex()}")
        if not found:
            print("ERROR: sin respuestas de discovery (¿payload de ps4debug-NG cargado?)",
                  file=sys.stderr)
            return 1
        return 0

    try:
        command = socket.create_connection((CONSOLE, args.port),
                                           timeout=args.socket_timeout)
    except OSError as exc:
        print(f"ERROR: no se pudo conectar a {CONSOLE}:{args.port}: {exc}", file=sys.stderr)
        return 1
    proto = Proto(command, timeout=args.socket_timeout)
    try:
        brand, capability = proto.branding()
        print(f"ps4debug-NG version={proto.version()} branding={brand!r} "
              f"capability={capability} en {CONSOLE}:{args.port}")

        if args.probe:
            for name, pid in proto.processes():
                print(f"  {pid:6d}  {name}")
            return 0
        if args.info is not None:
            for key, value in proto.info(args.info).items():
                print(f"{key}={value}")
            return 0
        if args.maps is not None:
            regions = proto.maps(args.maps)
            print(f"maps pid={args.maps}: {len(regions)} regions")
            for region in regions:
                print(f"  0x{region['start']:x}-0x{region['end']:x} "
                      f"off=0x{region['offset']:x} prot=0x{region['prot']:x} "
                      f"{region['name']}")
            return 0
        if args.read is not None:
            pid = int(args.read[0], 0)
            address = int(args.read[1], 0)
            length = int(args.read[2], 0)
            try:
                data = proto.proc_read(pid, address, length)
            except ValueError as exc:
                print(f"ERROR: {exc}", file=sys.stderr)
                return 2
            out_dir = os.path.join("build", "ps4debug-ng")
            os.makedirs(out_dir, exist_ok=True)
            out_path = os.path.join(
                out_dir, f"read-{pid}-0x{address:x}-{length}.bin")
            with open(out_path, "wb") as out:
                out.write(data)
            print(f"read pid={pid} addr=0x{address:x} len={len(data)} "
                  f"sha256={hashlib.sha256(data).hexdigest()} -> {out_path}")
            return 0
        if args.dump_image is not None:
            pid = proto.find_kodi(args.pid)
            if pid is None:
                print("ERROR: no se encontró el proceso (usa --pid)", file=sys.stderr)
                return 2
            regions = proto.maps(pid)
            try:
                start, end, sha256 = dump_image(proto, pid, regions, args.dump_image)
            except (ValueError, RuntimeError) as exc:
                print(f"ERROR: dump-image: {exc}", file=sys.stderr)
                return 2
            print(f"dump-image pid={pid} base=0x{start:x} end=0x{end:x} "
                  f"bytes={end - start} sha256={sha256} -> {args.dump_image}")
            return 0

        if args.debug_port is not None and not capability_at_least(capability, 1, 2):
            print(f"ERROR: --debug-port necesita capability >= 1.2 "
                  f"(servidor: {capability}); puerto real del connect-back: 755",
                  file=sys.stderr)
            return 2
        listen_port = args.debug_port or DEBUG_PORT
        listener = socket.socket()
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        listener.bind(("0.0.0.0", listen_port))
        listener.listen(1)
        listener.settimeout(10)
        if client_ip is None:
            client_ip = os.environ.get("RPI3_PS4_IP") or command.getsockname()[0]
        if client_ip in ("127.0.0.1", "::1"):
            print("ERROR: la IP de connect-back es loopback; el servidor "
                  "conectaria de vuelta a si mismo. Via tunnel usa la IP "
                  "de la Pi en la subred PS4: eval \"$(./scripts/"
                  "console-tunnel.sh env)\" o --client-ip <pi-ip>.",
                  file=sys.stderr)
            listener.close()
            return 2
        if args.debug_port:
            print(f"interrupt listener local :{listen_port} "
                  f"(connect-back a {client_ip}:{listen_port})")
        else:
            print(f"interrupt listener local :{listen_port} "
                  f"(connect-back legacy a {client_ip}:755; vía túnel "
                  f"Pi :755 -> PC :{listen_port})")
        deadline = time.time() + args.timeout
        pid = None
        while time.time() < deadline and pid is None:
            pid = proto.find_kodi(args.pid)
            if pid is None:
                time.sleep(2)
        if pid is None:
            print("ERROR: no se encontró Kodi (FGNM00012) en el plazo", file=sys.stderr)
            return 2
        meta = proto.info(pid)
        print(f"target pid={pid} titleid={meta.get('titleid', '?')} "
              f"name={meta.get('name', '?')}; esperando attach...")
        if args.stop_first:
            print(f"stop-first status=0x{proto.stop(pid, 1):08x}")
        status = proto.attach(pid, client_ip, args.debug_port)
        print(f"attach status=0x{status:08x}")
        if status != CMD_SUCCESS:
            if status == CMD_ALREADY_DEBUG:
                print("servidor: sesión/retención previa; se envía un "
                      "DETACH para que reintente liberar el objetivo")
            else:
                print("attach rechazado; se envía un DETACH por si el "
                      "servidor retuvo el objetivo tras el fallo")
            _best_effort_resume_detach(proto, pid)
            return 3
        try:
            try:
                conn, addr = listener.accept()
                conn.settimeout(3)
                packet = conn.recv(1184)
                conn.close()
                print(f"async packet bytes={len(packet)} from {addr}")
            except socket.timeout:
                print("no interrupt connection (async channel)")
            print(f"stop status=0x{proto.stop(pid, 1):08x}")

            stamp = time.strftime("%Y%m%dT%H%M%S")
            out_dir = os.path.join("build", "ps4debug-ng")
            os.makedirs(out_dir, exist_ok=True)
            summary_path = os.path.join(out_dir, f"hang-{stamp}.txt")
            with open(summary_path, "w", encoding="utf-8") as out:
                out.write(f"ps4debug-NG hang capture {stamp}\n")
                out.write(f"console={CONSOLE} pid={pid} "
                          f"client_ip={client_ip} capability={capability}\n\n")
                for lwpid in proto.threads():
                    priority, name = proto.thread_info(lwpid)
                    regs = proto.regs(lwpid)
                    out.write(f"thread {lwpid} name={name!r} prio={priority} "
                              f"rip=0x{regs.get('rip', 0):x} rsp=0x{regs.get('rsp', 0):x} "
                              f"rbp=0x{regs.get('rbp', 0):x}\n")
                    frames = proto.stack(pid, regs.get("rbp", 0), regs.get("rsp", 0))
                    for index, frame in enumerate(frames):
                        out.write(f"  #{index:02d} ret=0x{frame['ret']:x} "
                                  f"rbp=0x{frame['rbp']:x} rsp=0x{frame['rsp']:x} "
                                  f"code={frame['code'][:16].hex()}\n")
                    out.write("\n")
            print(f"guardado {summary_path}")
            return 0
        finally:
            _best_effort_resume_detach(proto, pid)
            listener.close()
    finally:
        command.close()


if __name__ == "__main__":
    raise SystemExit(main())
