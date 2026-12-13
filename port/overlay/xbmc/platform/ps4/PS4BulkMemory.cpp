/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PS4BulkMemory.h"

#include "PS4AllocTrace.h"
#include "PS4Perf.h"
#include "PS4RamHeap.h"
#include "utils/MemUtils.h"
#include "utils/log.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <utility>

#include <fmt/format.h>
#include <sys/types.h>
#include <unistd.h>

#if defined(__ORBIS__)
#include <orbis/libkernel.h>
#endif

namespace
{

constexpr uint64_t kMagic = 0x50533442554C4B31ULL; /* PS4BULK1 */
constexpr uint64_t kCanary = 0x5053345341464554ULL; /* PS4SAFET */
constexpr size_t kCanaryBytes = 8;
constexpr size_t kAlign64 = 64;
constexpr size_t kAlign64K = 64 * 1024;
constexpr size_t kAlign2M = 2 * 1024 * 1024;
constexpr size_t kAutoThreshold = 256 * 1024;
constexpr uint64_t kFlexLowBytes = 64ULL * 1024 * 1024;
constexpr uint64_t kFlexCriticalBytes = 32ULL * 1024 * 1024;
constexpr uint64_t kDirectLowBytes = 512ULL * 1024 * 1024;

enum class BulkKind : uint32_t
{
  Flex = 0,
  Direct = 1,
};

struct BulkHeader
{
  uint64_t magic;
  uint64_t canary;
  size_t size;
  size_t mapSize;
  void* base;
  off_t phys;
  const char* tag;
  uint32_t domain;
  uint32_t flags;
  uint32_t kind;
  uint32_t reserved;
};

constexpr size_t kHeaderSize = (sizeof(BulkHeader) + kAlign64 - 1) & ~(kAlign64 - 1);
static_assert(kHeaderSize >= sizeof(BulkHeader), "bulk header does not fit");
static_assert(kHeaderSize % kAlign64 == 0, "bulk header must preserve 64-byte alignment");
static_assert(alignof(BulkHeader) <= kAlign64, "bulk header alignment exceeds 64 bytes");

std::mutex g_mutex;
std::atomic<bool> g_initialized{false};
std::atomic<int> g_auto{-1};
std::atomic<uint64_t> g_used[PS4_BULK_DOMAIN_COUNT]{};
std::atomic<uint64_t> g_reserved[PS4_BULK_DOMAIN_COUNT]{};
std::atomic<uint64_t> g_allocs{0};
std::atomic<uint64_t> g_frees{0};
std::atomic<uint64_t> g_fallbacks{0};
std::atomic<uint64_t> g_failures{0};
std::atomic<uint64_t> g_directBlocks{0};
std::atomic<uint64_t> g_flexBlocks{0};
std::atomic<const char*> g_sessionName{nullptr};
std::atomic<bool> g_sessionActive{false};

template<typename... Args>
void BulkLog(int level, fmt::format_string<Args...> format, Args&&... args)
{
  CLog::Log(level, "PS4BULK {}", fmt::format(format, std::forward<Args>(args)...));
}

size_t AlignUp(size_t value, size_t alignment)
{
  if (alignment == 0 || (alignment & (alignment - 1)) != 0)
    return 0;
  if (value > SIZE_MAX - (alignment - 1))
    return 0;
  return (value + alignment - 1) & ~(alignment - 1);
}

BulkHeader* HeaderFromData(void* ptr)
{
  return reinterpret_cast<BulkHeader*>(static_cast<char*>(ptr) - kHeaderSize);
}

bool ValidHeader(const BulkHeader* header)
{
  if (!header || header->magic != kMagic || header->canary != kCanary ||
      header->base == nullptr)
    return false;
  if (header->kind > static_cast<uint32_t>(BulkKind::Direct))
    return false;
  if (header->domain >= PS4_BULK_DOMAIN_COUNT)
    return false;
  if (header->mapSize < kHeaderSize + kCanaryBytes)
    return false;
  return header->size <= header->mapSize - kHeaderSize - kCanaryBytes;
}

void WriteCanary(void* data, size_t size)
{
  std::memcpy(static_cast<char*>(data) + size, &kCanary, sizeof(kCanary));
}

uint64_t ReadCanary(const void* data, size_t size)
{
  uint64_t value = 0;
  std::memcpy(&value, static_cast<const char*>(data) + size, sizeof(value));
  return value;
}


void AccountAlloc(int domain, size_t bytes, bool direct)
{
  if (domain >= 0 && domain < PS4_BULK_DOMAIN_COUNT)
    g_used[domain].fetch_add(bytes, std::memory_order_relaxed);
  g_allocs.fetch_add(1, std::memory_order_relaxed);
  if (direct)
    g_directBlocks.fetch_add(1, std::memory_order_relaxed);
  else
    g_flexBlocks.fetch_add(1, std::memory_order_relaxed);
}

void AccountFree(const BulkHeader& header)
{
  if (header.domain < PS4_BULK_DOMAIN_COUNT)
    g_used[header.domain].fetch_sub(header.size, std::memory_order_relaxed);
  g_frees.fetch_add(1, std::memory_order_relaxed);
  if (header.kind == static_cast<uint32_t>(BulkKind::Direct))
    g_directBlocks.fetch_sub(1, std::memory_order_relaxed);
  else
    g_flexBlocks.fetch_sub(1, std::memory_order_relaxed);
}

void* AllocFlex(size_t bytes, const char* tag, unsigned flags, int domain)
{
  const size_t total = kHeaderSize + bytes + kCanaryBytes;
  if (total < bytes || total > SIZE_MAX - kAlign64)
    return nullptr;

  void* base = nullptr;
  if (posix_memalign(&base, kAlign64, total) != 0 || !base)
    return nullptr;

  auto* header = static_cast<BulkHeader*>(base);
  std::memset(header, 0, sizeof(*header));
  header->magic = kMagic;
  header->canary = kCanary;
  header->size = bytes;
  header->mapSize = total;
  header->base = base;
  header->phys = 0;
  header->tag = tag ? tag : "?";
  header->domain = static_cast<uint32_t>(domain);
  header->flags = flags;
  header->kind = static_cast<uint32_t>(BulkKind::Flex);

  void* data = static_cast<char*>(base) + kHeaderSize;
  if ((reinterpret_cast<uintptr_t>(data) & (kAlign64 - 1)) != 0)
  {
    BulkLog(LOGERROR, "flex misaligned base={} data={} size={} tag={}", fmt::ptr(base),
            fmt::ptr(data), bytes, tag ? tag : "?");
    std::free(base);
    return nullptr;
  }
  WriteCanary(data, bytes);
  AccountAlloc(domain, bytes, false);
  return data;
}

void* AllocDirect(size_t bytes, const char* tag, unsigned flags, int domain)
{
  /* CPU data goes to the segmented arena: one direct mapping per 64 MB
   * segment, suballocated, with the physical memory released on trim.
   * GPU-read buffers keep a dedicated WC_GARLIC mapping because the arena
   * is WB_ONION and the GPU cannot read it. */
  if ((flags & PS4_BULK_GPU_READ) == 0)
    return ps4_ram_alloc_ex(bytes, tag, PS4_RAM_DEFAULT, domain);

#if defined(__ORBIS__)
  const size_t payload = bytes + kCanaryBytes;
  if (payload < bytes)
    return nullptr;
  const size_t need = kHeaderSize + payload;
  if (need < payload)
    return nullptr;
  /* Direct allocations are granted at 64 KiB granularity; rounding to
   * 2 MiB and then a power of two mapped up to ~2x the request. */
  const size_t mapSize = AlignUp(need, kAlign64K);
  if (mapSize == 0)
    return nullptr;

  off_t phys = 0;
  const int type = ORBIS_KERNEL_WC_GARLIC;
  int rc = sceKernelAllocateDirectMemory(0, static_cast<off_t>(sceKernelGetDirectMemorySize()),
                                         mapSize, kAlign2M, type, &phys);
  if (rc != 0)
  {
    BulkLog(LOGERROR, "direct alloc failed size={} map={} type={} rc=0x{:08x} tag={}", bytes,
            mapSize, type, static_cast<unsigned>(rc), tag ? tag : "?");
    return nullptr;
  }

  void* base = nullptr;
  const int prot = ORBIS_KERNEL_PROT_CPU_RW | ORBIS_KERNEL_PROT_GPU_READ;
  rc = sceKernelMapDirectMemory(&base, mapSize, prot, 0, phys, kAlign2M);
  if (rc != 0 || !base)
  {
    BulkLog(LOGWARNING, "direct map 2M failed size={} map={} rc=0x{:08x} tag={}; retry 64K", bytes,
            mapSize, static_cast<unsigned>(rc), tag ? tag : "?");
    base = nullptr;
    rc = sceKernelMapDirectMemory(&base, mapSize, prot, 0, phys, kAlign64K);
  }
  if (rc != 0 || !base)
  {
    BulkLog(LOGERROR, "direct map failed size={} map={} rc=0x{:08x} tag={}", bytes, mapSize,
            static_cast<unsigned>(rc), tag ? tag : "?");
    sceKernelReleaseDirectMemory(phys, mapSize);
    return nullptr;
  }

  if ((reinterpret_cast<uintptr_t>(base) & (kAlign64K - 1)) != 0)
  {
    BulkLog(LOGERROR, "direct base misaligned base={} map={} tag={}", fmt::ptr(base), mapSize,
            tag ? tag : "?");
    (void)sceKernelMunmap(base, mapSize);
    (void)sceKernelReleaseDirectMemory(phys, mapSize);
    return nullptr;
  }

  auto* header = static_cast<BulkHeader*>(base);
  std::memset(header, 0, sizeof(*header));
  header->magic = kMagic;
  header->canary = kCanary;
  header->size = bytes;
  header->mapSize = mapSize;
  header->base = base;
  header->phys = phys;
  header->tag = tag ? tag : "?";
  header->domain = static_cast<uint32_t>(domain);
  header->flags = flags;
  header->kind = static_cast<uint32_t>(BulkKind::Direct);

  void* data = static_cast<char*>(base) + kHeaderSize;
  if ((reinterpret_cast<uintptr_t>(data) & (kAlign64 - 1)) != 0)
  {
    BulkLog(LOGERROR, "direct data misaligned base={} data={} size={} tag={}", fmt::ptr(base),
            fmt::ptr(data), bytes, tag ? tag : "?");
    (void)sceKernelMunmap(base, mapSize);
    (void)sceKernelReleaseDirectMemory(phys, mapSize);
    return nullptr;
  }
  WriteCanary(data, bytes);
  AccountAlloc(domain, bytes, true);
  return data;
#else
  return nullptr;
#endif
}

void FreeUnlocked(void* ptr)
{
  if (!ptr)
    return;

  if (ps4_ram_owns(ptr))
  {
    ps4_ram_free(ptr);
    return;
  }

  /* Never dereference the header of an unverified pointer: bulk payloads
   * are 64-byte aligned, and the header page must lie inside a live kernel
   * mapping.  A foreign or wild pointer used to fault inside ValidHeader
   * (crash 2026-12-09: rip in ps4_bulk_free, cr2=0x4) instead of taking
   * the bad-header path below. */
  /* Captured for the rejection logs below: FreeUnlocked is inlined into
   * ps4_bulk_free by the Orbis build, so frame 0 names the real caller. */
  void* returnAddress = __builtin_return_address(0);

  if ((reinterpret_cast<uintptr_t>(ptr) & (kAlign64 - 1)) != 0)
  {
    BulkLog(LOGERROR, "free with misaligned ptr={} caller={}", fmt::ptr(ptr),
            fmt::ptr(returnAddress));
    PS4CrashLogStack("bulk-header");
    return;
  }
#if defined(__ORBIS__)
  {
    OrbisKernelVirtualQueryInfo info{};
    if (sceKernelVirtualQuery(HeaderFromData(ptr), 0, &info, sizeof(info)) != 0)
    {
      BulkLog(LOGERROR, "free with unmapped ptr={} caller={}", fmt::ptr(ptr),
              fmt::ptr(returnAddress));
      PS4CrashLogStack("bulk-header");
      return;
    }
  }
#endif

  auto* header = HeaderFromData(ptr);
  if (!ValidHeader(header))
  {
    if (header)
      BulkLog(LOGERROR,
              "free with bad header ptr={} caller={} magic=0x{:016x} canary=0x{:016x} "
              "expected_magic=0x{:016x} expected_canary=0x{:016x} base={} size={}",
              fmt::ptr(ptr), fmt::ptr(returnAddress), header->magic, header->canary, kMagic,
              kCanary, fmt::ptr(header->base), header->size);
    else
      BulkLog(LOGERROR, "free with null header ptr={}", fmt::ptr(ptr));
    PS4CrashLogStack("bulk-header");
    return;
  }

  const uint64_t actualCanary = ReadCanary(ptr, header->size);
  if (actualCanary != kCanary)
  {
    BulkLog(LOGERROR,
            "canary corrupt ptr={} size={} tag={} expected=0x{:016x} actual=0x{:016x}",
            fmt::ptr(ptr), header->size, header->tag, kCanary, actualCanary);
    PS4CrashLogStack("bulk-canary");
  }

  AccountFree(*header);

  void* base = header->base;
  const size_t mapSize = header->mapSize;
  const off_t phys = header->phys;
  const auto kind = header->kind;
  header->magic = 0;

  if (kind == static_cast<uint32_t>(BulkKind::Direct))
  {
#if defined(__ORBIS__)
    const int rc = sceKernelMunmap(base, mapSize);
    if (rc != 0)
      BulkLog(LOGERROR, "munmap failed base={} size={} rc=0x{:08x}", fmt::ptr(base), mapSize,
              static_cast<unsigned>(rc));
    const int rel = sceKernelReleaseDirectMemory(phys, mapSize);
    if (rel != 0)
      BulkLog(LOGERROR, "release direct failed phys=0x{:x} size={} rc=0x{:08x}",
              static_cast<unsigned long long>(phys), mapSize, static_cast<unsigned>(rel));
#endif
  }
  else
  {
    std::free(base);
  }
}

void EnsureInit()
{
  if (!g_initialized.load(std::memory_order_acquire))
    PS4BulkMemoryInit();
}

bool SelfTestRequested()
{
  if (const char* env = std::getenv("PS4_BULK_TEST"))
    return env[0] != '\0' && std::strcmp(env, "0") != 0;
  return access("/data/kodi-ps4/bulk-test", F_OK) == 0;
}

void RunSelfTest()
{
  constexpr size_t kDirectBytes = 64 * 1024 * 1024;
  void* direct =
      ps4_bulk_alloc_ex(kDirectBytes, "selftest-direct", PS4_BULK_DIRECT, PS4_BULK_DOMAIN_P1);
  if (direct)
  {
    auto* bytes = static_cast<unsigned char*>(direct);
    bytes[0] = 0xA5;
    bytes[kDirectBytes - 1] = 0x5A;
    const bool dataOk = bytes[0] == 0xA5 && bytes[kDirectBytes - 1] == 0x5A;
    const bool directOk = ps4_ram_owns(direct);
    const uintptr_t addr = reinterpret_cast<uintptr_t>(direct);
    const bool alignOk = (addr & (kAlign64 - 1)) == 0;
    const bool sizeOk = ps4_ram_usable_size(direct) >= kDirectBytes;
    ps4_bulk_free(direct);
    BulkLog(dataOk && directOk && alignOk && sizeOk ? LOGINFO : LOGERROR,
            "selftest direct size={} data_ok={} arena_ok={} align=0x{:x} align_ok={} size_ok={}",
            kDirectBytes, dataOk, directOk, addr & (kAlign64 - 1), alignOk, sizeOk);
  }
  else
  {
    BulkLog(LOGERROR, "selftest direct size={} alloc failed", kDirectBytes);
    PS4CrashLogStack("bulk-selftest");
  }

  constexpr size_t kFlexBytes = 1024 * 1024;
  void* flex = ps4_bulk_alloc_ex(kFlexBytes, "selftest-flex", PS4_BULK_FLEX, PS4_BULK_DOMAIN_P1);
  if (flex)
  {
    std::memset(flex, 0x3C, kFlexBytes);
    const uintptr_t addr = reinterpret_cast<uintptr_t>(flex);
    const bool alignOk = (addr & (kAlign64 - 1)) == 0;
    const bool canaryOk = ReadCanary(flex, kFlexBytes) == kCanary;
    ps4_bulk_free(flex);
    BulkLog(alignOk && canaryOk ? LOGINFO : LOGERROR,
            "selftest flex size={} ok=true align=0x{:x} align_ok={} canary_ok={}", kFlexBytes,
            addr & (kAlign64 - 1), alignOk, canaryOk);
  }
  else
  {
    BulkLog(LOGERROR, "selftest flex size={} alloc failed", kFlexBytes);
  }
}

} // namespace

extern "C" void PS4BulkMemoryInit()
{
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_initialized.load(std::memory_order_relaxed))
      return;

    for (auto& used : g_used)
      used.store(0, std::memory_order_relaxed);
    for (auto& reserved : g_reserved)
      reserved.store(0, std::memory_order_relaxed);
    g_allocs.store(0);
    g_frees.store(0);
    g_fallbacks.store(0);
    g_failures.store(0);
    g_directBlocks.store(0);
    g_flexBlocks.store(0);
    g_sessionName.store(nullptr);
    g_sessionActive.store(false);

    g_initialized.store(true, std::memory_order_release);
    PS4RamHeapInit();
    BulkLog(LOGINFO,
            "init header={} threshold={} flex_low={} direct_low={} flex_free={} direct_free={}",
            kHeaderSize, kAutoThreshold, kFlexLowBytes, kDirectLowBytes,
            KODI::MEMORY::GetAvailableFlexibleMemorySize(),
            KODI::MEMORY::GetAvailableDirectMemorySize());
  }

  if (SelfTestRequested())
    RunSelfTest();
}

extern "C" void PS4BulkMemoryShutdown()
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_initialized.exchange(false, std::memory_order_acq_rel))
    return;

  ps4_bulk_log_stats("shutdown");
  PS4RamHeapShutdown();
  const uint64_t flexBlocks = g_flexBlocks.load();
  const uint64_t gpuBlocks = g_directBlocks.load();
  if (flexBlocks != 0 || gpuBlocks != 0)
    BulkLog(LOGERROR, "shutdown with live flex={} gpu={}", flexBlocks, gpuBlocks);
}

extern "C" void* ps4_bulk_alloc(size_t bytes, const char* tag)
{
  return ps4_bulk_alloc_ex(bytes, tag, PS4_BULK_AUTO, PS4_BULK_DOMAIN_P2);
}

extern "C" void* ps4_bulk_alloc_ex(size_t bytes, const char* tag, unsigned flags, int domain)
{
  if (bytes == 0)
    return nullptr;
  if (domain < 0 || domain >= PS4_BULK_DOMAIN_COUNT)
    domain = PS4_BULK_DOMAIN_P2;

  EnsureInit();
  std::lock_guard<std::mutex> lock(g_mutex);

  const bool forcedDirect = (flags & PS4_BULK_DIRECT) != 0;
  const bool forcedFlex = (flags & PS4_BULK_FLEX) != 0;
  const bool gpuRead = (flags & PS4_BULK_GPU_READ) != 0;

  /* Flex memory is not GPU-visible.  A GPU-read request must be direct;
   * silently falling back to flex would hand the GPU a bogus pointer. */
  if (gpuRead && forcedFlex)
  {
    g_failures.fetch_add(1, std::memory_order_relaxed);
    BulkLog(LOGERROR, "GPU-read request cannot use flex size={} tag={} domain={}", bytes,
            tag ? tag : "?", domain);
    PS4CrashLogStack("bulk-gpu-read-fail");
    return nullptr;
  }

  bool direct = forcedDirect || gpuRead;
  if (forcedFlex)
  {
    direct = false;
  }
  else if (!forcedDirect && !gpuRead)
  {
    direct = bytes >= kAutoThreshold;
    const unsigned pressure = ps4_bulk_pressure();
    if ((pressure & PS4_BULK_PRESSURE_FLEX_CRITICAL) && domain != PS4_BULK_DOMAIN_P0)
      direct = true;
    if ((pressure & PS4_BULK_PRESSURE_DIRECT_LOW) && domain <= PS4_BULK_DOMAIN_P1)
      direct = false;
  }

  if (direct)
  {
    if (void* ptr = AllocDirect(bytes, tag, flags, domain))
      return ptr;
    if (gpuRead)
    {
      g_failures.fetch_add(1, std::memory_order_relaxed);
      BulkLog(LOGERROR, "GPU-read direct allocation failed; no flex fallback size={} tag={} domain={}",
              bytes, tag ? tag : "?", domain);
      PS4CrashLogStack("bulk-gpu-read-fail");
      return nullptr;
    }
    g_fallbacks.fetch_add(1, std::memory_order_relaxed);
    BulkLog(LOGERROR, "direct fallback to flex size={} tag={} domain={}", bytes, tag ? tag : "?",
            domain);
  }

  if (void* ptr = AllocFlex(bytes, tag, flags, domain))
    return ptr;

  g_failures.fetch_add(1, std::memory_order_relaxed);
  BulkLog(LOGERROR, "alloc failed size={} tag={} domain={}", bytes, tag ? tag : "?", domain);
  PS4CrashLogStack("bulk-alloc-fail");
  return nullptr;
}

extern "C" size_t ps4_bulk_usable_size(void* ptr)
{
  if (ptr == nullptr || (reinterpret_cast<uintptr_t>(ptr) & (kAlign64 - 1)) != 0)
    return 0;
#if defined(__ORBIS__)
  {
    OrbisKernelVirtualQueryInfo info{};
    if (sceKernelVirtualQuery(HeaderFromData(ptr), 0, &info, sizeof(info)) != 0)
      return 0;
  }
#endif
  const BulkHeader* header = HeaderFromData(ptr);
  return ValidHeader(header) ? static_cast<size_t>(header->size) : 0;
}

extern "C" void* ps4_bulk_realloc(void* ptr, size_t bytes, const char* tag)
{
  if (!ptr)
    return ps4_bulk_alloc(bytes, tag);
  if (bytes == 0)
  {
    ps4_bulk_free(ptr);
    return nullptr;
  }

  if (ps4_ram_owns(ptr))
    return ps4_ram_realloc(ptr, bytes, tag);

  /* Same guard as FreeUnlocked: never dereference the header of an
   * unverified pointer (wild/unaligned values faulted in ValidHeader). */
  if (ps4_bulk_usable_size(ptr) == 0)
  {
    BulkLog(LOGERROR, "realloc with invalid ptr={}", fmt::ptr(ptr));
    PS4CrashLogStack("bulk-header");
    return nullptr;
  }

  size_t oldSize = 0;
  int domain = PS4_BULK_DOMAIN_P2;
  unsigned flags = PS4_BULK_AUTO;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto* header = HeaderFromData(ptr);
    if (!ValidHeader(header))
    {
      if (header)
        BulkLog(LOGERROR,
                "realloc with bad header ptr={} magic=0x{:016x} canary=0x{:016x} "
                "expected_magic=0x{:016x} expected_canary=0x{:016x} base={} size={}",
                fmt::ptr(ptr), header->magic, header->canary, kMagic, kCanary,
                fmt::ptr(header->base), header->size);
      else
        BulkLog(LOGERROR, "realloc with null header ptr={}", fmt::ptr(ptr));
      PS4CrashLogStack("bulk-header");
      return nullptr;
    }
    oldSize = header->size;
    domain = static_cast<int>(header->domain);
    flags = header->flags;
  }

  if (oldSize == bytes && (flags & PS4_BULK_TRANSIENT) == 0)
    return ptr;

  void* out = ps4_bulk_alloc_ex(bytes, tag, flags, domain);
  if (!out)
    return nullptr;
  std::memcpy(out, ptr, std::min(oldSize, bytes));
  ps4_bulk_free(ptr);
  return out;
}

extern "C" void ps4_bulk_free(void* ptr)
{
  if (!ptr)
    return;
  EnsureInit();
  std::lock_guard<std::mutex> lock(g_mutex);
  FreeUnlocked(ptr);
}

extern "C" void ps4_bulk_trim()
{
  EnsureInit();
  std::lock_guard<std::mutex> lock(g_mutex);
  ps4_ram_trim();
  BulkLog(LOGINFO, "trim used={} flex_blocks={} ram_mapped={} ram_segments={}",
          ps4_bulk_used(-1), g_flexBlocks.load(), ps4_ram_mapped(), ps4_ram_segment_count());
}

extern "C" size_t ps4_bulk_used(int domain)
{
  size_t total = ps4_ram_used(domain);
  if (domain >= 0 && domain < PS4_BULK_DOMAIN_COUNT)
    return total + g_used[domain].load(std::memory_order_relaxed);
  for (const auto& used : g_used)
    total += used.load(std::memory_order_relaxed);
  return total;
}

extern "C" unsigned ps4_bulk_pressure()
{
  unsigned pressure = 0;
  /* Reuse the allocator's short-lived samples: a bulk allocation is not a
   * reason to pay two kernel calls when the same decision was just made. */
  const uint64_t flex = ps4_ram_available_flexible();
  const uint64_t direct = ps4_ram_available_direct();
  if (flex < kFlexLowBytes)
    pressure |= PS4_BULK_PRESSURE_FLEX_LOW;
  if (flex < kFlexCriticalBytes)
    pressure |= PS4_BULK_PRESSURE_FLEX_CRITICAL;
  if (direct > 0 && direct < kDirectLowBytes)
    pressure |= PS4_BULK_PRESSURE_DIRECT_LOW;
  return pressure;
}

extern "C" int ps4_bulk_reserve(int domain, size_t bytes)
{
  if (domain < 0 || domain >= PS4_BULK_DOMAIN_COUNT)
    return -1;
  g_reserved[domain].store(bytes, std::memory_order_relaxed);
  BulkLog(LOGINFO, "reserve domain={} bytes={} (recorded)", domain, bytes);
  return 0;
}

extern "C" void ps4_bulk_session_begin(const char* name)
{
  g_sessionName.store(name ? name : "session", std::memory_order_relaxed);
  g_sessionActive.store(true, std::memory_order_relaxed);
  BulkLog(LOGINFO, "session begin name={}", name ? name : "session");
}

extern "C" void ps4_bulk_session_end()
{
  if (!g_sessionActive.exchange(false, std::memory_order_acq_rel))
    return;
  BulkLog(LOGINFO, "session end name={}", g_sessionName.load());
  ps4_bulk_trim();
}

extern "C" void ps4_bulk_log_stats(const char* reason)
{
  size_t flexUsed = 0;
  for (const auto& used : g_used)
    flexUsed += used.load(std::memory_order_relaxed);
  const size_t ramUsed = ps4_ram_used(-1);
  BulkLog(LOGINFO,
          "stats reason={} used={} wrapper_used={} ram_used={} ram_mapped={} ram_segments={} "
          "allocs={} frees={} flex_blocks={} fallbacks={} failures={} flex_free={} "
          "direct_free={} pressure=0x{:x}",
          reason ? reason : "?", flexUsed + ramUsed, flexUsed, ramUsed, ps4_ram_mapped(),
          ps4_ram_segment_count(), g_allocs.load(), g_frees.load(), g_flexBlocks.load(),
          g_fallbacks.load(), g_failures.load(), KODI::MEMORY::GetAvailableFlexibleMemorySize(),
          KODI::MEMORY::GetAvailableDirectMemorySize(), ps4_bulk_pressure());
  for (int i = 0; i < PS4_BULK_DOMAIN_COUNT; ++i)
    BulkLog(LOGINFO, "domain={} used={} ram={} reserved={}", i,
            g_used[i].load(std::memory_order_relaxed), ps4_ram_used(i),
            g_reserved[i].load(std::memory_order_relaxed));
}

extern "C" bool ps4_bulk_auto_enabled()
{
  const int cached = g_auto.load(std::memory_order_relaxed);
  if (cached >= 0)
    return cached != 0;

  /* AUTO is the generic default: buffers above the flex/direct threshold
   * belong in the direct arena.  Opt out with PS4_BULK_AUTO=0 or
   * /data/kodi-ps4/bulk-auto-off for an A/B run. */
  bool enabled = true;
  if (const char* env = std::getenv("PS4_BULK_AUTO"))
    enabled = env[0] != '\0' && std::strcmp(env, "0") != 0;
  else if (access("/data/kodi-ps4/bulk-auto-off", F_OK) == 0)
    enabled = false;

  g_auto.store(enabled ? 1 : 0, std::memory_order_relaxed);
  return enabled;
}
