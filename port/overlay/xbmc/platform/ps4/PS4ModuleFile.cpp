/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PS4ModuleFile.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include <fcntl.h>
#include <unistd.h>

namespace
{

constexpr uint32_t kElfMagic = 0x464c457f;
constexpr unsigned char kSelfMagic[4] = {0x4f, 0x15, 0x3d, 0x1d};
constexpr size_t kElfHeaderSize = 64;
constexpr size_t kScanChunk = 32 * 1024;
constexpr size_t kScanLimit = 64 * 1024;
constexpr uint16_t kPtTls = 7;

template<typename T>
T ReadLe(const unsigned char* data)
{
  T value{};
  std::memcpy(&value, data, sizeof(value));
  return value;
}

bool ReadExactAt(int fd, uint64_t offset, void* buffer, size_t size)
{
  if (offset > static_cast<uint64_t>(INT64_MAX))
    return false;
  if (lseek(fd, static_cast<off_t>(offset), SEEK_SET) < 0)
    return false;

  auto* dest = static_cast<unsigned char*>(buffer);
  size_t done = 0;
  while (done < size)
  {
    const ssize_t readBytes = read(fd, dest + done, size - done);
    if (readBytes <= 0)
      return false;
    done += static_cast<size_t>(readBytes);
  }
  return true;
}

bool ParseElfAt(int fd, uint64_t offset, int64_t fileSize, PS4ModuleFileInfo& info)
{
  if (fileSize < 0 || offset > static_cast<uint64_t>(fileSize))
    return false;
  if (static_cast<uint64_t>(fileSize) - offset < kElfHeaderSize)
    return false;

  unsigned char ehdr[kElfHeaderSize];
  if (!ReadExactAt(fd, offset, ehdr, sizeof(ehdr)))
    return false;
  if (ReadLe<uint32_t>(ehdr) != kElfMagic)
    return false;

  /* Only the 64-bit little-endian format used by Orbis is relevant here.
   * The class/data/version bytes also reject an ELF magic found by chance
   * in a SELF header or payload. */
  if (ehdr[4] != 2 || ehdr[5] != 1 || ehdr[6] != 1)
    return false;

  const uint64_t phoff = ReadLe<uint64_t>(ehdr + 32);
  const uint16_t phentsize = ReadLe<uint16_t>(ehdr + 54);
  const uint16_t phnum = ReadLe<uint16_t>(ehdr + 56);
  if (phentsize < 56 || phentsize > 256 || phnum == 0 || phnum > 1024)
    return false;

  const uint64_t available = static_cast<uint64_t>(fileSize) - offset;
  const uint64_t tableSize = static_cast<uint64_t>(phentsize) * phnum;
  if (phoff > available || tableSize > available - phoff)
    return false;

  info.magic = kElfMagic;
  info.type = ReadLe<uint16_t>(ehdr + 16);
  info.machine = ReadLe<uint16_t>(ehdr + 18);
  info.phnum = phnum;
  info.elfOffset = static_cast<uint32_t>(offset);
  info.elf = true;
  info.tls = false;

  for (uint16_t i = 0; i < phnum; ++i)
  {
    unsigned char ptype[4];
    const uint64_t at = offset + phoff + static_cast<uint64_t>(i) * phentsize;
    if (!ReadExactAt(fd, at, ptype, sizeof(ptype)))
      break;
    if (ReadLe<uint32_t>(ptype) == kPtTls)
    {
      info.tls = true;
      break;
    }
  }
  return true;
}

bool FindEmbeddedElf(int fd, int64_t fileSize, PS4ModuleFileInfo& info)
{
  if (fileSize <= 0)
    return false;

  const uint64_t limit =
      std::min<uint64_t>(static_cast<uint64_t>(fileSize), kScanLimit);
  unsigned char buffer[kScanChunk + 3];
  uint64_t base = 0;
  size_t carry = 0;

  while (base < limit)
  {
    const size_t want = static_cast<size_t>(std::min<uint64_t>(kScanChunk, limit - base));
    if (!ReadExactAt(fd, base, buffer + carry, want))
      return false;

    const size_t total = carry + want;
    for (size_t i = 0; i + 4 <= total; ++i)
    {
      if (std::memcmp(buffer + i, "\x7f" "ELF", 4) != 0)
        continue;
      const uint64_t candidate = base - carry + i;
      if (candidate <= static_cast<uint64_t>(INT32_MAX) &&
          ParseElfAt(fd, candidate, fileSize, info))
      {
        info.self = true;
        return true;
      }
    }

    carry = std::min<size_t>(3, total);
    std::memmove(buffer, buffer + total - carry, carry);
    base += want;
  }
  return false;
}

} // namespace

PS4ModuleFileInfo PS4InspectModuleFile(const char* path)
{
  PS4ModuleFileInfo info{};
  if (path == nullptr || path[0] == '\0')
    return info;

  const int fd = open(path, O_RDONLY);
  if (fd < 0)
    return info;

  const off_t end = lseek(fd, 0, SEEK_END);
  if (end >= 0)
    info.size = end;

  unsigned char ehdr[kElfHeaderSize];
  if (info.size >= static_cast<int64_t>(sizeof(ehdr)) &&
      ReadExactAt(fd, 0, ehdr, sizeof(ehdr)))
  {
    info.magic = ReadLe<uint32_t>(ehdr);
    info.type = ReadLe<uint16_t>(ehdr + 16);
    info.machine = ReadLe<uint16_t>(ehdr + 18);
    info.phnum = ReadLe<uint16_t>(ehdr + 56);

    if (info.magic == kElfMagic)
    {
      (void)ParseElfAt(fd, 0, info.size, info);
    }
    else if (std::memcmp(ehdr, kSelfMagic, sizeof(kSelfMagic)) == 0)
    {
      info.self = true;
      (void)FindEmbeddedElf(fd, info.size, info);
    }
  }

  close(fd);
  return info;
}
