/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

/* Resolve symbols from this program's own dynamic symbol table.
 *
 * The Orbis kernel loads the main executable itself, so it never goes
 * through musl's loader list and dlsym(RTLD_DEFAULT) cannot see its
 * .dynsym (ctypes.CDLL(None) finds nothing). The header is located by
 * scanning down from a code address inside the image, and the symbols come
 * from the image's own PT_DYNAMIC (DT_SYMTAB/DT_STRTAB and DT_HASH or
 * DT_GNU_HASH). Everything is bounded: a malformed header is rejected, never
 * trusted. Header-only so both the runtime and host tests compile it. */

#include <cstddef>
#include <cstdint>
#include <cstring>

#include <elf.h>

namespace ps4self
{

/* 4 KiB steps: the smallest page size in play. Orbis maps at 16 KiB, which
 * is a multiple of 4 KiB, so the real header (always at the image base) is
 * still hit exactly; host tests with 4 KiB pages work too. */
inline constexpr uintptr_t kPageStep = 0x1000;
inline constexpr uintptr_t kScanLimit = 0x10000000;

/* Validate a candidate ELF header found at `candidate`: 64-bit x86-64 ELF
 * with a usable program header table, and `near` must fall inside one of its
 * PT_LOAD segments. That last check rejects embedded ELF blobs that may live
 * in the image data. Returns the header or nullptr. */
inline const Elf64_Ehdr* ParseHeader(const void* candidate, uintptr_t near)
{
  const auto* ehdr = static_cast<const Elf64_Ehdr*>(candidate);
  if (ehdr == nullptr)
    return nullptr;
  if (ehdr->e_ident[EI_MAG0] != ELFMAG0 || ehdr->e_ident[EI_MAG1] != ELFMAG1 ||
      ehdr->e_ident[EI_MAG2] != ELFMAG2 || ehdr->e_ident[EI_MAG3] != ELFMAG3)
    return nullptr;
  if (ehdr->e_ident[EI_CLASS] != ELFCLASS64 || ehdr->e_ident[EI_DATA] != ELFDATA2LSB ||
      ehdr->e_ident[EI_VERSION] != EV_CURRENT || ehdr->e_version != EV_CURRENT)
    return nullptr;
  if (ehdr->e_machine != EM_X86_64 || ehdr->e_phentsize != sizeof(Elf64_Phdr) ||
      ehdr->e_phnum == 0 || ehdr->e_phoff == 0)
    return nullptr;
  const uint64_t phEnd = ehdr->e_phoff + static_cast<uint64_t>(ehdr->e_phnum) * sizeof(Elf64_Phdr);
  if (phEnd > 0x10000)
    return nullptr;

  const uintptr_t base = reinterpret_cast<uintptr_t>(ehdr);
  const auto* phdrs = reinterpret_cast<const Elf64_Phdr*>(base + ehdr->e_phoff);
  bool containsNear = false;
  for (unsigned i = 0; i < ehdr->e_phnum; ++i)
  {
    const Elf64_Phdr& ph = phdrs[i];
    if (ph.p_type != PT_LOAD)
      continue;
    const uintptr_t start = base + ph.p_vaddr;
    const uintptr_t end = start + ph.p_memsz;
    if (near >= start && near < end)
      containsNear = true;
  }
  return containsNear ? ehdr : nullptr;
}

/* Find this image's ELF header by scanning down from `near` (a code address
 * inside the image). Every probed page lies inside the same contiguous load
 * as `near`, and the scan stops at the first valid header. */
inline const Elf64_Ehdr* FindHeader(uintptr_t near)
{
  if (near == 0)
    return nullptr;
  uintptr_t candidate = near & ~(kPageStep - 1);
  for (;;)
  {
    if (const Elf64_Ehdr* ehdr = ParseHeader(reinterpret_cast<const void*>(candidate), near))
      return ehdr;
    if (candidate < kPageStep || near - (candidate - kPageStep) > kScanLimit)
      return nullptr;
    candidate -= kPageStep;
  }
}

/* Dynamic pointer values are already relocated in the loaded image (the
 * kernel applies R_X86_64_RELATIVE), so adding the base again overflows.
 * Accept both forms: values that fall inside the image are absolute,
 * smaller ones are file-style virtual addresses relative to the base. */
inline uintptr_t DynamicAddress(uintptr_t base, Elf64_Addr value)
{
  if (value >= base && value - base < kScanLimit)
    return static_cast<uintptr_t>(value);
  return base + static_cast<uintptr_t>(value);
}

/* Symbol count of a DT_GNU_HASH table (last chain entry ends with bit 0). */
inline uint32_t GnuHashSymbolCount(const uint32_t* gnu)
{
  const uint32_t nbuckets = gnu[0];
  const uint32_t symoffset = gnu[1];
  const uint32_t bloomSize = gnu[2];
  const uint32_t* buckets = gnu + 4 + static_cast<size_t>(bloomSize) * 2;
  const uint32_t* chain = buckets + nbuckets;
  uint32_t last = 0;
  for (uint32_t i = 0; i < nbuckets; ++i)
    if (buckets[i] > last)
      last = buckets[i];
  if (last < symoffset)
    return symoffset;
  uint32_t guard = 0;
  while ((chain[last - symoffset] & 1u) == 0)
  {
    ++last;
    if (++guard > (1u << 24))
      return 0; /* malformed table: give up instead of walking forever */
  }
  return last + 1;
}

/* Resolve `symbol` in this image's .dynsym. Returns nullptr when the header
 * cannot be found or the symbol is not exported by the image. */
inline void* Resolve(uintptr_t near, const char* symbol)
{
  if (symbol == nullptr || symbol[0] == '\0')
    return nullptr;
  const Elf64_Ehdr* ehdr = FindHeader(near);
  if (ehdr == nullptr)
    return nullptr;

  const uintptr_t base = reinterpret_cast<uintptr_t>(ehdr);
  const auto* phdrs = reinterpret_cast<const Elf64_Phdr*>(base + ehdr->e_phoff);
  const Elf64_Dyn* dynamic = nullptr;
  for (unsigned i = 0; i < ehdr->e_phnum; ++i)
  {
    if (phdrs[i].p_type == PT_DYNAMIC)
      dynamic = reinterpret_cast<const Elf64_Dyn*>(base + phdrs[i].p_vaddr);
  }
  if (dynamic == nullptr)
    return nullptr;

  const Elf64_Sym* symtab = nullptr;
  const char* strtab = nullptr;
  size_t strsz = 0;
  const uint32_t* hash = nullptr;
  const uint32_t* gnuHash = nullptr;
  for (const Elf64_Dyn* entry = dynamic; entry->d_tag != DT_NULL; ++entry)
  {
    switch (entry->d_tag)
    {
      case DT_SYMTAB:
        symtab = reinterpret_cast<const Elf64_Sym*>(DynamicAddress(base, entry->d_un.d_ptr));
        break;
      case DT_STRTAB:
        strtab = reinterpret_cast<const char*>(DynamicAddress(base, entry->d_un.d_ptr));
        break;
      case DT_STRSZ:
        strsz = entry->d_un.d_val;
        break;
      case DT_HASH:
        hash = reinterpret_cast<const uint32_t*>(DynamicAddress(base, entry->d_un.d_ptr));
        break;
#ifdef DT_GNU_HASH
      case DT_GNU_HASH:
        gnuHash = reinterpret_cast<const uint32_t*>(DynamicAddress(base, entry->d_un.d_ptr));
        break;
#endif
      default:
        break;
    }
  }
  if (symtab == nullptr || strtab == nullptr || strsz == 0)
    return nullptr;

  uint32_t count = 0;
  if (hash != nullptr)
    count = hash[1]; /* nchain = number of symbols */
  else if (gnuHash != nullptr)
    count = GnuHashSymbolCount(gnuHash);
  if (count == 0 || count > (1u << 20))
    return nullptr;

  const size_t nameLen = std::strlen(symbol);
  for (uint32_t i = 1; i < count; ++i)
  {
    const Elf64_Sym& sym = symtab[i];
    if (sym.st_shndx == SHN_UNDEF || sym.st_value == 0)
      continue;
    if (sym.st_name >= strsz || static_cast<size_t>(sym.st_name) + nameLen >= strsz)
      continue;
    const char* name = strtab + sym.st_name;
    if (std::memcmp(name, symbol, nameLen) == 0 && name[nameLen] == '\0')
      return reinterpret_cast<void*>(base + sym.st_value);
  }
  return nullptr;
}

} // namespace ps4self
