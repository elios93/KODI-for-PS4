#!/usr/bin/env python3
"""Attach ps4debug-NG to Kodi and dump the hung thread stacks.

The PS4 is reached through the RPi3.  The interrupt channel is a BusyBox
`nc` listener on the RPi3's PS4-subnet address, carried to this host over
SSH (no Python needed on the RPi3).

Usage:
  ./scripts/ps4debug-ng-hang-capture.py [--pid PID] [--timeout SECONDS]
  ./scripts/ps4debug-ng-hang-capture.py --probe
"""

from __future__ import annotations

import argparse
import os
import socket
import struct
import sys
import time

MAGIC = 0xFFAABBCC
CMD_VERSION = 0xBD000001
CMD_PROC_LIST = 0xBDAA0001
CMD_PROC_INFO = 0xBDAA000A
CMD_PROC_READ_STACK = 0xBDAA0023
CMD_DEBUG_ATTACH = 0xBDBB0001
CMD_DEBUG_DETACH = 0xBDBB0002
CMD_DEBUG_GET_THREAD_LIST = 0xBDBB0005
CMD_DEBUG_GETREGS = 0xBDBB0008
CMD_DEBUG_THREAD_INFO = 0xBDBB0011
CMD_DEBUG_PROCESS_STOP = 0xBDBB0500
CMD_SUCCESS = 0x80000000
CMD_ALREADY_DEBUG = 0xF0000004
CMD_ERROR = 0xF0000001
TITLE_ID = "FGNM00012"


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
DEBUG_PORT = int(os.environ.get("PS4DEBUG_NG_PORT", "1755"))


class Proto:
    def __init__(self, sock: socket.socket):
        self.sock = sock
        self.sock.settimeout(8)

    def recvn(self, size: int) -> bytes:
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

    def version(self) -> str:
        self.cmd(CMD_VERSION)
        length = struct.unpack("<I", self.recvn(4))[0]
        return self.recvn(length).decode("utf-8", "replace")

    def processes(self) -> list[tuple[str, int]]:
        self.cmd(CMD_PROC_LIST)
        if self.status() != CMD_SUCCESS:
            raise RuntimeError("CMD_PROC_LIST failed")
        count = struct.unpack("<I", self.recvn(4))[0]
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

    def find_kodi(self, pid: int | None = None) -> int | None:
        if pid:
            return pid
        for name, candidate in self.processes():
            if name.lower().startswith(("kodi", "eboot", "fgnm")):
                return candidate
        for _, candidate in self.processes():
            meta = self.info(candidate)
            if meta.get("titleid") == TITLE_ID:
                return candidate
        return None

    def stop(self, pid: int, state: int) -> int:
        self.cmd(CMD_DEBUG_PROCESS_STOP, struct.pack("<IB", pid, state))
        return self.status()

    def attach(self, pid: int, client_ip: str) -> int:
        # The wire field is a uint32_t holding the network-order address
        # (the value inet_addr returns), packed little-endian.
        ip_value = struct.unpack(">I", socket.inet_aton(client_ip))[0]
        self.cmd(CMD_DEBUG_ATTACH,
                 struct.pack("<II", pid, ip_value) +
                 struct.pack("<I", DEBUG_PORT))
        return self.status()

    def detach(self) -> int:
        self.cmd(CMD_DEBUG_DETACH)
        return self.status()

    def threads(self) -> list[int]:
        self.cmd(CMD_DEBUG_GET_THREAD_LIST)
        if self.status() != CMD_SUCCESS:
            return []
        count = struct.unpack("<I", self.recvn(4))[0]
        return [struct.unpack("<I", self.recvn(4))[0] for _ in range(count)]

    def thread_info(self, lwpid: int) -> tuple[int, str]:
        self.cmd(CMD_DEBUG_THREAD_INFO, struct.pack("<I", lwpid))
        if self.status() != CMD_SUCCESS:
            return 0, ""
        raw = self.recvn(40)
        return struct.unpack_from("<I", raw, 4)[0], raw[8:40].split(b"\0")[0].decode("utf-8", "replace")

    def regs(self, lwpid: int) -> dict[str, int]:
        self.cmd(CMD_DEBUG_GETREGS, struct.pack("<I", lwpid))
        if self.status() != CMD_SUCCESS:
            return {}
        raw = self.recvn(176)
        return {
            "rbp": struct.unpack_from("<Q", raw, 80)[0],
            "rip": struct.unpack_from("<Q", raw, 136)[0],
            "rsp": struct.unpack_from("<Q", raw, 160)[0],
        }

    def stack(self, pid: int, rbp: int, rsp: int, depth: int = 32) -> list[dict]:
        self.cmd(CMD_PROC_READ_STACK,
                 struct.pack("<IQQI", pid, rbp, rsp, depth))
        if self.status() != CMD_SUCCESS:
            return []
        bundle_len = struct.unpack("<I", self.recvn(4))[0]
        bundle = self.recvn(bundle_len)
        frames: list[dict] = []
        if len(bundle) < 4:
            return frames
        n_frames = struct.unpack_from("<I", bundle, 0)[0]
        offset = 4
        for _ in range(n_frames):
            if offset + 44 > len(bundle):
                break
            rbp, rsp, saved_rbp, ret, flags, locals_len, code_len = struct.unpack_from(
                "<QQQQIII", bundle, offset)
            offset += 44
            locals_ = bundle[offset:offset + locals_len]
            offset += locals_len
            code = bundle[offset:offset + code_len]
            offset += code_len
            frames.append({
                "rbp": rbp, "rsp": rsp, "saved_rbp": saved_rbp, "ret": ret,
                "flags": flags, "locals_len": locals_len, "code": code,
            })
        return frames


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--pid", type=int, default=None)
    parser.add_argument("--probe", action="store_true")
    parser.add_argument("--timeout", type=int, default=180)
    args = parser.parse_args()

    try:
        command = socket.create_connection((CONSOLE, 744), timeout=8)
    except OSError as exc:
        print(f"ERROR: no se pudo conectar a {CONSOLE}:744: {exc}", file=sys.stderr)
        return 1
    proto = Proto(command)
    print(f"ps4debug-NG {proto.version()} en {CONSOLE}:744")
    if args.probe:
        for name, pid in proto.processes():
            print(f"  {pid:6d}  {name}")
        return 0

    listener = socket.socket()
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind(("0.0.0.0", DEBUG_PORT))
    listener.listen(1)
    listener.settimeout(10)
    client_ip = command.getsockname()[0]
    client_ip = os.environ.get("PS4DEBUG_NG_CLIENT_IP", client_ip)
    print(f"interrupt listener {client_ip}:{DEBUG_PORT}")
    deadline = time.time() + args.timeout
    pid = None
    try:
        while time.time() < deadline and pid is None:
            pid = proto.find_kodi(args.pid)
            if pid is None:
                time.sleep(2)
        if pid is None:
            print("ERROR: no se encontró Kodi (FGNM00012) en el plazo", file=sys.stderr)
            return 2
        print(f"Kodi pid={pid}; esperando attach...")
        status = proto.attach(pid, client_ip)
        print(f"attach status=0x{status:08x}")
        if status != CMD_SUCCESS:
            return 3
        try:
            conn, addr = listener.accept()
            conn.settimeout(3)
            packet = conn.recv(1184)
            conn.close()
            print(f"async packet bytes={len(packet)} from {addr}")
        except socket.timeout:
            print("no interrupt connection (async channel)")
        status = proto.stop(pid, 1)
        print(f"stop status=0x{status:08x}")

        stamp = time.strftime("%Y%m%dT%H%M%S")
        out_dir = os.path.join("build", "ps4debug-ng")
        os.makedirs(out_dir, exist_ok=True)
        summary_path = os.path.join(out_dir, f"hang-{stamp}.txt")
        with open(summary_path, "w", encoding="utf-8") as out:
            out.write(f"ps4debug-NG hang capture {stamp}\n")
            out.write(f"console={CONSOLE} pid={pid}\n\n")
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
        proto.stop(pid, 0)
        proto.detach()
        return 0
    finally:
        listener.close()
        command.close()


if __name__ == "__main__":
    raise SystemExit(main())
