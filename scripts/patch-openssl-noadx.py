#!/usr/bin/env python3
"""Neutraliza el dispatch ADX/BMI2 de OpenSSL en el ELF de Kodi.

OpenSSL elige las variantes ``*_montx``/``*_mulx`` cuando
``OPENSSL_ia32cap_P[2]`` tiene BMI2 (bit 8) y ADX (bit 19).  El Jaguar de
PS4 no ejecuta ``mulx``/``adcx``/``adox``.

La primera versión solo cubría ``ecp_nistz256_ord_*`` (``mov
$0x80100,%ecx`` + ``and`` + ``cmp``).  El crash de 0.1.2f cayó en
``_montx`` porque quedaban rutas sin parchear:

- ``ecp_nistz256_to_mont`` / ``mul_mont`` / ``sqr_mont``: hacen
  ``and OPENSSL_ia32cap_P+8,%ecx`` sin ``mov`` previo (o el ``mov`` está
  en otra función).
- ``rsaz_512_*`` (RSA), ``bn_mulx4x_mont`` / ``bn_sqr8x_mont``: usan
  ``mov $0x80100,%r11d`` o ``and $0x80100,%r11d/%eax``.

El parche solo toca funciones OpenSSL conocidas (por símbolo), no hace
un barrido ciego del binario.  En cada ``cmp $0x80100`` seguido de rama
neutraliza la instrucción que prepara la máscara:

- ``mov reg,0x80100`` -> ``mov reg,0``.
- ``and reg,0x80100`` -> ``and reg,0``.
- ``and reg,[OPENSSL_ia32cap_P+8]`` -> ``xor reg,reg`` + NOPs.

El ``cmp`` queda intacto: 0 != 0x80100, la rama a ``*_montx`` no se
toma y OpenSSL usa la ruta ``mul/adc``.  Es idempotente.
"""

from __future__ import annotations

import struct
import subprocess
import sys
from collections import Counter
from pathlib import Path

IMM = bytes.fromhex("00 01 08 00")

CMP_PREFIXES = [
    (bytes([0x81, modrm]), 2) for modrm in range(0xF8, 0x100)
] + [(b"\x3d", 1)] + [
    (bytes([0x41, 0x81, modrm]), 3) for modrm in range(0xF8, 0x100)
] + [(b"\x41\x3d", 2)]

MOV_PREFIXES = [(bytes([op]), 1) for op in range(0xB8, 0xC0)] + [
    (bytes([0x41, op]), 2) for op in range(0xB8, 0xC0)
]

AND_IMM_PREFIXES = [
    (bytes([0x81, modrm]), 2) for modrm in range(0xE0, 0xE8)
] + [(b"\x25", 1)] + [
    (bytes([0x41, 0x81, modrm]), 3) for modrm in range(0xE0, 0xE8)
] + [(b"\x41\x25", 2)]

# and r32, [rip+disp32]: 23 /r, any REX prefix, mod=00, rm=101.
AND_RIP = [
    (bytes([0x23, modrm]), 2)
    for modrm in (0x05, 0x0D, 0x15, 0x1D, 0x25, 0x2D, 0x35, 0x3D)
] + [
    (bytes([rex, 0x23, modrm]), 3)
    for rex in range(0x40, 0x50)
    for modrm in (0x05, 0x0D, 0x15, 0x1D, 0x25, 0x2D, 0x35, 0x3D)
]

TARGET_SUBSTR = (
    "ecp_nistz256_",
    "rsaz_512_",
    "rsaz_avx2_eligible",
    "bn_mul4x_mont",
    "bn_mulx4x_mont",
    "bn_sqr8x_mont",
)


def load_segments(data: bytes) -> list[tuple[int, int, int]]:
    if data[:4] != b"\x7fELF":
        return []
    e_phoff = struct.unpack_from("<Q", data, 0x20)[0]
    e_phentsize = struct.unpack_from("<H", data, 0x36)[0]
    e_phnum = struct.unpack_from("<H", data, 0x38)[0]
    segments: list[tuple[int, int, int]] = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, _flags, p_offset, p_vaddr, _paddr, p_filesz, _memsz, _align = (
            struct.unpack_from("<IIQQQQQQ", data, off)
        )
        if p_type == 1:
            segments.append((p_offset, p_filesz, p_vaddr))
    return segments


def file_to_vaddr(segments: list[tuple[int, int, int]], off: int) -> int | None:
    for p_offset, p_filesz, p_vaddr in segments:
        if p_offset <= off < p_offset + p_filesz:
            return p_vaddr + (off - p_offset)
    return None


def vaddr_to_file(segments: list[tuple[int, int, int]], vaddr: int) -> int | None:
    for p_offset, p_filesz, p_vaddr in segments:
        if p_vaddr <= vaddr < p_vaddr + p_filesz:
            return p_offset + (vaddr - p_vaddr)
    return None


def and_rip_target(
    data: bytearray, pos: int, segments: list[tuple[int, int, int]]
) -> tuple[int, int] | None:
    for prefix, offset in AND_RIP:
        if data[pos : pos + len(prefix)] != prefix:
            continue
        disp = struct.unpack_from("<i", data, pos + offset)[0]
        insn_len = offset + 4
        vaddr = file_to_vaddr(segments, pos)
        if vaddr is None:
            return None
        return insn_len, vaddr + insn_len + disp
    return None


def find_cmp_sites(data: bytearray) -> list[tuple[int, int]]:
    sites: list[tuple[int, int]] = []
    for prefix, offset in CMP_PREFIXES:
        needle = prefix + IMM
        pos = 0
        while True:
            pos = data.find(needle, pos)
            if pos < 0:
                break
            sites.append((pos, offset + 4))
            pos += 1
    return sorted(set(sites))


def is_dispatch_cmp(data: bytearray, pos: int, cmp_len: int) -> bool:
    nxt = data[pos + cmp_len : pos + cmp_len + 2]
    if len(nxt) < 2:
        return False
    if nxt in (b"\x0f\x84", b"\x0f\x85", b"\x0f\x44", b"\x0f\x45"):
        return True
    return nxt[0] in (0x74, 0x75, 0x7C, 0x7D, 0x7E, 0x7F)


def nm_symbols(
    path: Path,
) -> tuple[list[tuple[int, int, str]], int | None]:
    ranges: list[tuple[int, int, str]] = []
    cap: int | None = None
    try:
        out = subprocess.check_output(
            ["nm", "-n", "-S", str(path)], text=True, errors="replace", timeout=180
        )
    except Exception:
        return ranges, cap

    for line in out.splitlines():
        parts = line.split(None, 3)
        if len(parts) < 4:
            continue
        try:
            addr = int(parts[0], 16)
            size = int(parts[1], 16)
        except ValueError:
            continue
        name = parts[3]
        if name == "OPENSSL_ia32cap_P":
            cap = addr + 8
        if size and any(sub in name for sub in TARGET_SUBSTR):
            ranges.append((addr, addr + size, name))
    return ranges, cap


def find_target_range(
    ranges: list[tuple[int, int, str]], vaddr: int | None
) -> tuple[int, int, str] | None:
    if vaddr is None:
        return None
    for lo, hi, name in ranges:
        if lo <= vaddr < hi:
            return lo, hi, name
    return None


def patch_and_rip(
    data: bytearray, addr: int, insn_len: int
) -> bool:
    prefix_len = insn_len - 4
    rex = data[addr] if 0x40 <= data[addr] <= 0x4F else 0
    modrm = data[addr + prefix_len - 1]
    reg = ((modrm >> 3) & 7) + (8 if rex & 4 else 0)
    if reg < 8:
        xor = bytes([0x31, 0xC0 | (reg << 3) | reg])
    else:
        xor = bytes([0x45, 0x31, 0xC0 | ((reg - 8) << 3) | (reg - 8)])
    if data[addr : addr + len(xor)] == xor:
        return False
    replacement = xor + b"\x90" * (insn_len - len(xor))
    data[addr : addr + insn_len] = replacement
    return True


def patch_and_rips_in_range(
    data: bytearray,
    lo_vaddr: int,
    hi_vaddr: int,
    cap_target: int,
    segments: list[tuple[int, int, int]],
) -> int:
    lo = vaddr_to_file(segments, lo_vaddr)
    hi = vaddr_to_file(segments, hi_vaddr - 1)
    if lo is None or hi is None:
        return 0
    changed = 0
    pos = lo
    while pos <= hi:
        for prefix, _ in AND_RIP:
            if data[pos : pos + len(prefix)] != prefix:
                continue
            info = and_rip_target(data, pos, segments)
            if info and info[1] == cap_target:
                if patch_and_rip(data, pos, info[0]):
                    changed += 1
            break
        pos += 1
    return changed


def patch_before_cmp(
    data: bytearray,
    cmp_pos: int,
    cap_target: int,
    segments: list[tuple[int, int, int]],
    func_lo: int,
    func_hi: int,
) -> tuple[str, bool]:
    lo = max(0, cmp_pos - 32)
    window = data[lo:cmp_pos]
    candidates: list[tuple[int, int, str, int | None]] = []

    def in_func(file_off: int) -> bool:
        vaddr = file_to_vaddr(segments, file_off)
        return vaddr is not None and func_lo <= vaddr < func_hi

    for prefix, offset in MOV_PREFIXES:
        for kind, imm, prio in (
            ("mov", IMM, 2),
            ("mov-zero", b"\x00\x00\x00\x00", 1),
        ):
            needle = prefix + imm
            start = 0
            while True:
                i = window.find(needle, start)
                if i < 0:
                    break
                addr = lo + i + offset
                if in_func(addr):
                    candidates.append((prio, addr, kind, None))
                start = i + 1

    for prefix, offset in AND_IMM_PREFIXES:
        for kind, imm, prio in (
            ("and-imm", IMM, 2),
            ("and-zero", b"\x00\x00\x00\x00", 1),
        ):
            needle = prefix + imm
            start = 0
            while True:
                i = window.find(needle, start)
                if i < 0:
                    break
                addr = lo + i + offset
                if in_func(addr):
                    candidates.append((prio, addr, kind, None))
                start = i + 1

    for prefix, _ in AND_RIP:
        i = window.rfind(prefix)
        if i >= 0:
            addr = lo + i
            info = and_rip_target(data, addr, segments)
            if info and info[1] == cap_target and in_func(addr):
                candidates.append((2, addr, "and-rip", info[0]))

    if not candidates:
        return "skipped", False
    _prio, addr, kind, extra = max(candidates, key=lambda item: (item[0], item[1]))

    if kind in ("mov-zero", "and-zero"):
        return "already", False

    if kind in ("mov", "and-imm"):
        if data[addr : addr + 4] == b"\x00\x00\x00\x00":
            return "already", False
        data[addr : addr + 4] = b"\x00\x00\x00\x00"
        return "patched", True

    return ("patched", True) if patch_and_rip(data, addr, extra) else ("already", False)


def main() -> int:
    if len(sys.argv) != 2:
        print(f"uso: {sys.argv[0]} <kodi-core.elf>", file=sys.stderr)
        return 2
    path = Path(sys.argv[1])
    data = bytearray(path.read_bytes())
    segments = load_segments(data)
    ranges, cap_target = nm_symbols(path)
    if not ranges:
        # A no-asm OpenSSL has no ecp_nistz256/rsaz assembly symbols.
        print("OpenSSL sin funciones ASM objetivo (no-asm); nada que parchear")
        return 0

    all_sites = find_cmp_sites(data)
    sites = [site for site in all_sites if is_dispatch_cmp(data, site[0], site[1])]
    has_asm_montx = any(
        ("montx" in name or "mulx" in name) for _lo, _hi, name in ranges
    )
    if not sites:
        if not has_asm_montx:
            print("OpenSSL no-asm (sin dispatch ADX/BMI2); nada que parchear")
            return 0
        print("error: hay ASM OpenSSL pero no se encontró dispatch 0x80100", file=sys.stderr)
        return 1
    if cap_target is None:
        print("error: no se encontró OPENSSL_ia32cap_P", file=sys.stderr)
        return 1

    counts = Counter()
    details: list[str] = []

    # Functions such as ecp_nistz256_to_mont have the and-rip dispatch but
    # no cmp; patch those directly inside the known functions.
    for lo, hi, name in ranges:
        changed = patch_and_rips_in_range(data, lo, hi, cap_target, segments)
        if changed:
            counts["patched"] += changed
            details.append(f"{name}+and-rip")

    for pos, cmp_len in find_cmp_sites(data):
        if not is_dispatch_cmp(data, pos, cmp_len):
            continue
        vaddr = file_to_vaddr(segments, pos)
        target = find_target_range(ranges, vaddr)
        if not target:
            continue
        func_lo, func_hi, _name = target
        status, changed = patch_before_cmp(
            data, pos, cap_target, segments, func_lo, func_hi
        )
        counts[status] += 1
        if changed:
            details.append(f"0x{pos:x}")

    if counts["patched"] == 0 and counts["already"] == 0:
        print("error: ningún dispatch ADX neutralizado", file=sys.stderr)
        return 1

    path.write_bytes(data)
    print(
        "OpenSSL ADX/BMI2 neutralizado: "
        f"{counts['patched']} modificados, {counts['already']} ya neutralizados, "
        f"{counts['skipped']} ignorados"
    )
    if details:
        print("  " + ", ".join(details[:20]))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
