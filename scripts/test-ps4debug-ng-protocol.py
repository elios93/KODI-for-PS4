#!/usr/bin/env python3
"""Host-only wire-format tests for scripts/ps4debug-ng-hang-capture.py.

No console involved: a fake socket records the bytes the client sends
and replays canned server replies.  The attach-body expectations come
straight from the upstream PROTOCOL.md example (pid 0x55, port 7550;
the client address uses the TEST-NET stand-in 192.0.2.10) and pin the
two bugs the pre-polish script
had: the client IP byte-reversed on the wire and the extended port
field always sent to capability < 1.2 servers that ignore it.
"""

from __future__ import annotations

import importlib.util
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = importlib.util.spec_from_file_location(
    "cap", os.path.join(ROOT, "scripts/ps4debug-ng-hang-capture.py"))
cap = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cap)

FAILURES: list[str] = []


def check(name: str, condition: bool, detail: str = "") -> None:
    print(f"[{'ok' if condition else 'FAIL'}] {name}" + (f" {detail}" if detail and not condition else ""))
    if not condition:
        FAILURES.append(name)


class FakeSocket:
    def __init__(self, replies: bytes = b""):
        self.sent = bytearray()
        self.replies = bytearray(replies)

    def settimeout(self, _timeout):
        pass

    def sendall(self, data: bytes):
        self.sent.extend(data)

    def recv(self, size: int) -> bytes:
        chunk = bytes(self.replies[:size])
        del self.replies[:size]
        return chunk


def proto_with(replies: bytes) -> tuple[cap.Proto, FakeSocket]:
    sock = FakeSocket(replies)
    return cap.Proto(sock), sock  # type: ignore[arg-type]


# --- attach body: upstream PROTOCOL.md example, byte for byte ----------
body = cap.attach_body(0x55, "192.0.2.10", capability=(1, 1))
check("legacy body is 8 bytes", len(body) == 8, f"len={len(body)}")
check("legacy body bytes (pid LE + IP network order)",
      body == bytes.fromhex("55000000c000020a"), body.hex())

body = cap.attach_body(0x55, "192.0.2.10", capability=(1, 2), debug_port=7550)
check("extended body bytes (port 7550 LE)",
      body == bytes.fromhex("55000000c000020a7e1d0000"), body.hex())

try:
    cap.attach_body(0x55, "192.0.2.10", capability=(1, 1), debug_port=1755)
    check("debug_port rejected below capability 1.2", False)
except ValueError:
    check("debug_port rejected below capability 1.2", True)

try:
    cap.attach_body(0x55, "192.0.2.10", capability=(1, 2), debug_port=70000)
    check("debug_port >65535 rejected", False)
except ValueError:
    check("debug_port >65535 rejected", True)

# Regression: the old script wire-packed the byte-reversed IP.
check("IP is not byte-reversed (old bug)",
      cap.attach_body(85, "192.0.2.10", (1, 1))[4:8] != bytes.fromhex("0a0200c0"))

# --- framing -------------------------------------------------------------
p, sock = proto_with(struct.pack("<I", cap.CMD_SUCCESS))
p.attach(85, "192.0.2.10")
magic, code, datalen = struct.unpack_from("<III", sock.sent, 0)
check("attach frame header", (magic, code, datalen) ==
      (cap.MAGIC, cap.CMD_DEBUG_ATTACH, 8),
      f"{magic:#x} {code:#x} len={datalen}")
check("attach frame body == legacy body",
      bytes(sock.sent[12:]) == cap.attach_body(85, "192.0.2.10", None))

# --- branding / capability ----------------------------------------------
brand, capability = cap.parse_branding(
    b"ps4debug-NG by Pharaoh2k v1.3.4" + b"\x00" + b"1.1")
check("branding split", brand == "ps4debug-NG by Pharaoh2k v1.3.4" and capability == (1, 1),
      f"{brand!r} {capability}")
brand, capability = cap.parse_branding(b"ps4debug 1.3")
check("branding without capability", capability is None)
check("capability gate 1.1 < 1.2", not cap.capability_at_least((1, 1), 1, 2))
check("capability gate 1.2 >= 1.2", cap.capability_at_least((1, 2), 1, 2))

# version(): length-prefixed string, no status word.
p, _ = proto_with(struct.pack("<I", 3) + b"1.3")
check("version reply", p.version() == "1.3")

# oversized string reply is rejected before reading it
p, _ = proto_with(struct.pack("<I", cap.MAX_STRING + 1) + b"x" * 16)
try:
    p.version()
    check("oversized version rejected", False)
except RuntimeError:
    check("oversized version rejected", True)

# --- processes / info / maps parsing -------------------------------------
entry = (b"eboot.bin" + b"\0" * 23)[:32] + struct.pack("<i", 68)
p, _ = proto_with(struct.pack("<I", cap.CMD_SUCCESS) + struct.pack("<I", 1) + entry)
check("proc list parse", p.processes() == [("eboot.bin", 68)])

p, _ = proto_with(struct.pack("<I", cap.CMD_ERROR))
try:
    p.processes()
    check("proc list error raises", False)
except RuntimeError:
    check("proc list error raises", True)

info_raw = struct.pack("<I", 68) + b"SceShellCore\0".ljust(40, b"\0")[:40] \
    + b"/app0/eboot.bin\0".ljust(64, b"\0")[:64] \
    + b"FGNM00012\0".ljust(16, b"\0")[:16] + b"CUSA00000\0".ljust(64, b"\0")[:64]
p, _ = proto_with(struct.pack("<I", cap.CMD_SUCCESS) + info_raw)
meta = p.info(68)
check("proc info parse", meta["pid"] == "68" and meta["titleid"] == "FGNM00012",
      str(meta))

# v1.3.4 / capability 1.1 layout (measured live): 58-byte entries,
# name[32] first, then start/end/offset u64 and prot u16; entry 0 is
# an all-zero slot that maps() must skip.  capability is None here,
# which takes the same < 1.2 branch.
zero_entry = b"\0" * 58
map_entry = b"eboot.bin\0".ljust(32, b"\0")[:32] \
    + struct.pack("<QQQ", 0x400000, 0x500000, 0) + struct.pack("<H", 5)
check("maps entry is 58 bytes", len(map_entry) == 58)
p, _ = proto_with(struct.pack("<I", cap.CMD_SUCCESS) + struct.pack("<I", 2)
                  + zero_entry + map_entry)
regions = p.maps(68)
check("proc maps parse (58B, zero slot skipped)",
      len(regions) == 1 and regions[0]["start"] == 0x400000
      and regions[0]["end"] == 0x500000 and regions[0]["prot"] == 5
      and regions[0]["name"] == "eboot.bin", str(regions))

# --- proc_read bounds ------------------------------------------------------
p, sock = proto_with(struct.pack("<I", cap.CMD_SUCCESS) + b"ABCD")
for bad_length, label in ((0, "zero"), (cap.MAX_READ + 1, "over-cap")):
    try:
        p.proc_read(68, 0x400000, bad_length)
        check(f"proc_read {label} length rejected", False)
    except ValueError:
        check(f"proc_read {label} length rejected", True)
check("proc_read rejected lengths send nothing", len(sock.sent) == 0)
data = p.proc_read(68, 0x400000, 4)
check("proc_read data", data == b"ABCD")
magic, code, datalen = struct.unpack_from("<III", sock.sent, 0)
check("proc_read packet layout {pid,<addr>,len}",
      (code, datalen) == (cap.CMD_PROC_READ, 16)
      and struct.unpack_from("<IQI", sock.sent, 12) == (68, 0x400000, 4),
      bytes(sock.sent[12:]).hex())

# --- stack bundle parsing + bounds -----------------------------------------
frame = struct.pack("<QQQQIII", 0x1000, 0x0FF0, 0x2000, 0x401234, 0, 3, 4) + b"loc" + b"code"
bundle = struct.pack("<I", 1) + frame
reply = struct.pack("<I", cap.CMD_SUCCESS) + struct.pack("<I", len(bundle)) + bundle
p, _ = proto_with(reply)
frames = p.stack(68, 0x1000, 0x0FF0)
check("stack frame parse", len(frames) == 1 and frames[0]["ret"] == 0x401234
      and frames[0]["code"] == b"code", str(frames))

# bogus locals_len running past the bundle: frame dropped, no drift
bad = struct.pack("<QQQQIII", 0x1000, 0x0FF0, 0x2000, 0x401234, 0, 0xFFFFFF, 4) + b"code"
bundle = struct.pack("<I", 1) + bad
reply = struct.pack("<I", cap.CMD_SUCCESS) + struct.pack("<I", len(bundle)) + bundle
p, _ = proto_with(reply)
check("stack truncated frame dropped", p.stack(68, 0x1000, 0x0FF0) == [])

# --- free-watch: interrupt packet + bad-slot predicate -------------------
spec_fw = importlib.util.spec_from_file_location(
    "freewatch", os.path.join(ROOT, "scripts/ps4debug-ng-free-watch.py"))
fw = importlib.util.module_from_spec(spec_fw)
spec_fw.loader.exec_module(fw)

regs = [0x2_0000_0000 + i for i in range(22)]
regs[fw.REG_RBP] = 0x7EE001000
regs[fw.REG_RIP] = 0x412960
regs[fw.REG_RSP] = 0x7EE001800
packet = struct.pack("<II", 101023, 1) + b"RetroPlayer\0".ljust(40, b"\0")[:40] \
    + struct.pack("<22Q", *regs) + b"\0" * (1184 - 48 - 176)
hit = fw.parse_interrupt_packet(packet)
check("interrupt packet parse", hit["lwpid"] == 101023
      and hit["name"] == "RetroPlayer" and hit["regs"][fw.REG_RIP] == 0x412960,
      str(hit)[:120])
check("bad_slot none on sane regs", fw.bad_slot(regs) is None)

bad = list(regs)
bad[13] = 0xC
check("bad_slot catches 0xC", fw.bad_slot(bad) == 13)

small_rip = list(regs)
small_rip[fw.REG_RIP] = 0x500
check("bad_slot ignores known rip slot", fw.bad_slot(small_rip) is None)

try:
    fw.parse_interrupt_packet(b"\0" * 100)
    check("short interrupt packet rejected", False)
except ValueError:
    check("short interrupt packet rejected", True)

# --- dump-image: contiguous span selection + bounded dump ------------------
def region(start, end):
    return {"start": start, "end": end, "offset": 0, "prot": 5, "name": "x"}


check("dump span contiguous run",
      cap.contiguous_image_span([region(0x400000, 0x500000),
                                  region(0x500000, 0x600000),
                                  region(0x80000000, 0x80040000)])
      == (0x400000, 0x600000))
check("dump span stops at gap",
      cap.contiguous_image_span([region(0x400000, 0x500000),
                                  region(0x600000, 0x700000)])
      == (0x400000, 0x500000))
for span_regions, cap_bytes, label in (
        ([], cap.MAX_DUMP_IMAGE, "empty map rejected"),
        ([region(0x500000, 0x400000)], cap.MAX_DUMP_IMAGE, "backwards region rejected"),
        ([region(0x400000, 0x402000)], 0x1000, "oversize span rejected")):
    try:
        cap.contiguous_image_span(span_regions, cap_bytes)
        check(f"dump span {label}", False)
    except ValueError:
        check(f"dump span {label}", True)


class StubProto:
    """Minimal Proto stand-in for dump_image: canned maps + reads."""

    def __init__(self):
        self.regions = [region(0x400000, 0x401000), region(0x401000, 0x402000),
                        region(0x80000000, 0x80001000)]

    def proc_read(self, pid, address, length):
        assert pid == 68 and 0 < length <= cap.MAX_READ
        return bytes([address & 0xFF]) * length


import hashlib
import tempfile

with tempfile.TemporaryDirectory() as tmp:
    out_path = os.path.join(tmp, "img.bin")
    start, end, sha256 = cap.dump_image(StubProto(), 68, StubProto().regions, out_path)
    dumped = open(out_path, "rb").read()
check("dump-image span", (start, end) == (0x400000, 0x402000))
# stub reads fill each 1 MiB chunk with (address & 0xFF); model both chunks
expected = b"".join(bytes([a & 0xFF]) * 0x1000 for a in (0x400000, 0x401000))
check("dump-image content matches model", dumped == expected)
check("dump-image sha256", sha256 == hashlib.sha256(expected).hexdigest())

# --- UDP discovery ---------------------------------------------------------
class FakeUdpSocket:
    def __init__(self, replies):
        self.sent = []
        self.replies = list(replies)

    def setsockopt(self, *args):
        pass

    def settimeout(self, _timeout):
        pass

    def sendto(self, data, addr):
        self.sent.append((data, addr))

    def recvfrom(self, _size):
        if not self.replies:
            raise TimeoutError("no more replies")
        return self.replies.pop(0)


magic_payload = struct.pack("<I", cap.DISCOVERY_MAGIC)
udp = FakeUdpSocket([(magic_payload, ("192.0.2.127", cap.DISCOVERY_PORT)),
                     (b"XXXX", ("192.0.2.99", cap.DISCOVERY_PORT)),
                     (magic_payload, ("192.0.2.127", cap.DISCOVERY_PORT))])
found = cap.discover_servers(["255.255.255.255", "192.0.2.127"],
                             timeout=0.1, sock=udp)
check("discovery sends magic to port 1010",
      udp.sent == [(magic_payload, ("255.255.255.255", cap.DISCOVERY_PORT)),
                   (magic_payload, ("192.0.2.127", cap.DISCOVERY_PORT))],
      str(udp.sent))
check("discovery accepts exact echo, dedupes, ignores junk",
      found == [("192.0.2.127", magic_payload)], str(found))
check("discovery no replies -> empty",
      cap.discover_servers(["192.0.2.127"], timeout=0.1,
                           sock=FakeUdpSocket([])) == [])

print()
if FAILURES:
    print(f"FAIL: {len(FAILURES)} check(s): {', '.join(FAILURES)}")
    sys.exit(1)
print("[ ok ] ps4debug-ng protocol checks PASS")
