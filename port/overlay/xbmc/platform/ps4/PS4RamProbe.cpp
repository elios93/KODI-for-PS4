/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PS4RamProbe.h"

#if defined(__ORBIS__) && PS4_DIAG

#include "PS4Perf.h"
#include "PS4RamHeap.h"
#include "utils/MemUtils.h"

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <fcntl.h>
#include <orbis/libkernel.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <unistd.h>

#if defined(__clang__)
/* See MemUtils.cpp: OpenOrbis libkernel.h has the wrong prototype for the
 * available-memory queries; the cast matches the console ABI. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wcast-function-type-mismatch"
#endif

namespace
{

constexpr size_t kPage = 16 * 1024;
constexpr size_t kMegabyte = 1024 * 1024;
constexpr size_t kProbeMmapBytes = 64 * kMegabyte;
constexpr size_t kProbeFlexBytes = 64 * kMegabyte;

int g_fd = -1;

struct Faults
{
  long minor;
  long major;
};

Faults ReadFaults()
{
  struct rusage usage = {};
  if (getrusage(RUSAGE_SELF, &usage) != 0)
    return {0, 0};
  return {usage.ru_minflt, usage.ru_majflt};
}

void Print(const char* format, ...)
{
  if (g_fd < 0)
    return;

  char line[512];
  int length = std::snprintf(line, sizeof(line), "RAMPROBE ");
  if (length <= 0 || length >= static_cast<int>(sizeof(line)))
    return;

  va_list args;
  va_start(args, format);
  const int written = std::vsnprintf(line + length, sizeof(line) - length, format, args);
  va_end(args);
  if (written <= 0)
    return;

  length += written;
  if (length >= static_cast<int>(sizeof(line) - 1))
    length = static_cast<int>(sizeof(line) - 1);
  line[length++] = '\n';
  (void)write(g_fd, line, static_cast<size_t>(length));
}

bool ProbeEnabled()
{
  if (const char* env = std::getenv("PS4_RAM_PROBE"))
    return env[0] != '\0' && std::strcmp(env, "0") != 0;
  return access("/data/kodi-ps4/ram-probe", F_OK) == 0;
}

uint64_t AvailableDirect(size_t alignment)
{
  const uint64_t total = sceKernelGetDirectMemorySize();
  uint64_t physical = 0;
  uint64_t available = 0;
  using AvailableDirectFn = int32_t (*)(int64_t, int64_t, uint64_t, uint64_t*, uint64_t*);
  const auto availableDirect =
      reinterpret_cast<AvailableDirectFn>(&sceKernelAvailableDirectMemorySize);
  const int32_t rc =
      availableDirect(0, static_cast<int64_t>(total), alignment, &physical, &available);
  return rc == 0 ? available : 0;
}

uint64_t AvailableFlexible()
{
  uint64_t available = 0;
  using AvailableFlexibleFn = int32_t (*)(uint64_t*);
  const auto availableFlexible =
      reinterpret_cast<AvailableFlexibleFn>(&sceKernelAvailableFlexibleMemorySize);
  return availableFlexible(&available) == 0 ? available : 0;
}

void Query(const char* label, const void* address)
{
  if (!address || address == reinterpret_cast<void*>(-1))
    return;

  OrbisKernelVirtualQueryInfo info{};
  if (sceKernelVirtualQuery(address, 0, &info, sizeof(info)) != 0)
  {
    Print("vquery label=%s addr=%p rc=error", label, address);
    return;
  }

  Print("vquery label=%s addr=%p start=%p end=%p off=0x%llx flex=%u direct=%u stack=%u "
        "pooled=%u committed=%u name=%.32s",
        label, address, info.unk01, info.unk02, static_cast<unsigned long long>(info.offset),
        info.isFlexibleMemory, info.isDirectMemory, info.isStack, info.isPooledMemory,
        info.isCommitted, info.name);
}

void TouchWrite(void* base, size_t bytes)
{
  auto* pointer = static_cast<volatile unsigned char*>(base);
  for (size_t offset = 0; offset < bytes; offset += kPage)
    pointer[offset] = static_cast<unsigned char>((offset / kPage) & 0xFF);
}

uint64_t TouchRead(const void* base, size_t bytes)
{
  const auto* pointer = static_cast<const volatile unsigned char*>(base);
  uint64_t sum = 0;
  for (size_t offset = 0; offset < bytes; offset += kPage)
    sum += pointer[offset];
  return sum;
}

void ReportBandwidth(const char* tag, size_t bytes, uint64_t microseconds, const char* operation)
{
  if (microseconds == 0)
    microseconds = 1;
  const double megabytes = static_cast<double>(bytes) / static_cast<double>(kMegabyte);
  const double seconds = static_cast<double>(microseconds) / 1000000.0;
  const double mbps = seconds > 0.0 ? megabytes / seconds : 0.0;
  const double nsPerPage =
      static_cast<double>(microseconds) * 1000.0 / static_cast<double>(bytes / kPage);
  Print("%s %s bytes=%zu us=%llu MBps=%.1f ns_page=%.1f", tag, operation, bytes,
        static_cast<unsigned long long>(microseconds), mbps, nsPerPage);
}

void ProbeBasics()
{
  const long pageSize = sysconf(_SC_PAGESIZE);
  const long physicalPages = sysconf(_SC_PHYS_PAGES);
  const long availablePages = sysconf(_SC_AVPHYS_PAGES);
  const int getPageSize = getpagesize();

  const uint64_t directTotal = sceKernelGetDirectMemorySize();
  Print("basics page_size=%ld getpagesize=%d phys_pages=%ld avphys_pages=%ld", pageSize,
        getPageSize, physicalPages, availablePages);
  Print("pools direct_total=%lluKB direct_avail_16k=%lluKB direct_avail_64k=%lluKB "
        "direct_avail_2m=%lluKB flex_avail=%lluKB",
        static_cast<unsigned long long>(directTotal / 1024),
        static_cast<unsigned long long>(AvailableDirect(16 * 1024) / 1024),
        static_cast<unsigned long long>(AvailableDirect(64 * 1024) / 1024),
        static_cast<unsigned long long>(AvailableDirect(2 * kMegabyte) / 1024),
        static_cast<unsigned long long>(AvailableFlexible() / 1024));

  const Faults faults = ReadFaults();
  Print("virtual sbrk=%p faults_minor=%ld faults_major=%ld", sbrk(0), faults.minor, faults.major);

#ifdef RLIMIT_DATA
  struct rlimit data = {};
  if (getrlimit(RLIMIT_DATA, &data) == 0)
    Print("limit data cur=%lld max=%lld", static_cast<long long>(data.rlim_cur),
          static_cast<long long>(data.rlim_max));
#endif
#ifdef RLIMIT_AS
  struct rlimit addressSpace = {};
  if (getrlimit(RLIMIT_AS, &addressSpace) == 0)
    Print("limit as cur=%lld max=%lld", static_cast<long long>(addressSpace.rlim_cur),
          static_cast<long long>(addressSpace.rlim_max));
#endif
}

void ProbeVirtual()
{
  int marker = 0;
  Query("stack", &marker);
  Query("heap", sbrk(0));
  Query("data", &g_fd);
}

void ProbeAnonymousMmap()
{
  const uint64_t flexBefore = AvailableFlexible();
  void* base =
      mmap(nullptr, kProbeMmapBytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (base == MAP_FAILED || !base)
  {
    Print("anon mmap failed bytes=%zu flex=%lluKB", kProbeMmapBytes,
          static_cast<unsigned long long>(flexBefore / 1024));
    return;
  }

  const uint64_t flexMapped = AvailableFlexible();
  const Faults faultsBefore = ReadFaults();
  const uint64_t writeStart = PS4PerfNowUs();
  TouchWrite(base, kProbeMmapBytes);
  const uint64_t writeUs = PS4PerfNowUs() - writeStart;
  const Faults faultsAfter = ReadFaults();
  const uint64_t flexTouched = AvailableFlexible();

  const size_t pages = kProbeMmapBytes / kPage;
  auto* residency = static_cast<unsigned char*>(std::malloc(pages));
  size_t resident = 0;
  int mincoreRc = -1;
  if (residency)
  {
    std::memset(residency, 0, pages);
    mincoreRc = mincore(base, kProbeMmapBytes, residency);
    if (mincoreRc == 0)
    {
      for (size_t i = 0; i < pages; ++i)
        resident += (residency[i] & 1) != 0 ? 1 : 0;
    }
    std::free(residency);
  }

  const int adviseRc = madvise(base, kProbeMmapBytes, MADV_DONTNEED);
  const uint64_t readStart = PS4PerfNowUs();
  const uint64_t sum = TouchRead(base, kProbeMmapBytes);
  const uint64_t readUs = PS4PerfNowUs() - readStart;
  const uint64_t flexAfter = AvailableFlexible();
  Query("anon", base);
  (void)munmap(base, kProbeMmapBytes);

  Print("anon mmap bytes=%zu flex_before=%lluKB flex_mapped=%lluKB flex_touched=%lluKB "
        "flex_after=%lluKB mincore_rc=%d resident=%zu/%zu madvise_rc=%d sum=%llu faults_minor=%ld "
        "faults_major=%ld",
        kProbeMmapBytes, static_cast<unsigned long long>(flexBefore / 1024),
        static_cast<unsigned long long>(flexMapped / 1024),
        static_cast<unsigned long long>(flexTouched / 1024),
        static_cast<unsigned long long>(flexAfter / 1024), mincoreRc, resident, pages, adviseRc,
        static_cast<unsigned long long>(sum), faultsAfter.minor - faultsBefore.minor,
        faultsAfter.major - faultsBefore.major);
  ReportBandwidth("anon", kProbeMmapBytes, writeUs, "write");
  ReportBandwidth("anon", kProbeMmapBytes, readUs, "read-after-dontneed");
}

void ProbeFlexibleMap()
{
  void* base = nullptr;
  const uint64_t flexBefore = AvailableFlexible();
  const int mapRc = sceKernelMapFlexibleMemory(&base, kProbeFlexBytes, 0x1 | 0x2, 0);
  if (mapRc != 0 || !base)
  {
    Print("flex map failed bytes=%zu rc=0x%08x flex=%lluKB", kProbeFlexBytes,
          static_cast<unsigned>(mapRc), static_cast<unsigned long long>(flexBefore / 1024));
    return;
  }

  const uint64_t flexMapped = AvailableFlexible();
  const Faults faultsBefore = ReadFaults();
  const uint64_t writeStart = PS4PerfNowUs();
  TouchWrite(base, kProbeFlexBytes);
  const uint64_t writeUs = PS4PerfNowUs() - writeStart;
  const Faults faultsAfter = ReadFaults();
  const uint64_t flexTouched = AvailableFlexible();
  Query("flexmap", base);

  const uint64_t readStart = PS4PerfNowUs();
  const uint64_t sum = TouchRead(base, kProbeFlexBytes);
  const uint64_t readUs = PS4PerfNowUs() - readStart;
  const int releaseRc = sceKernelReleaseFlexibleMemory(base, kProbeFlexBytes);
  const uint64_t flexAfter = AvailableFlexible();

  Print("flex map bytes=%zu flex_before=%lluKB flex_mapped=%lluKB flex_touched=%lluKB "
        "flex_after=%lluKB release_rc=0x%08x sum=%llu faults_minor=%ld faults_major=%ld",
        kProbeFlexBytes, static_cast<unsigned long long>(flexBefore / 1024),
        static_cast<unsigned long long>(flexMapped / 1024),
        static_cast<unsigned long long>(flexTouched / 1024),
        static_cast<unsigned long long>(flexAfter / 1024), static_cast<unsigned>(releaseRc),
        static_cast<unsigned long long>(sum), faultsAfter.minor - faultsBefore.minor,
        faultsAfter.major - faultsBefore.major);
  ReportBandwidth("flex", kProbeFlexBytes, writeUs, "write");
  ReportBandwidth("flex", kProbeFlexBytes, readUs, "read");
}

void ProbeDirectOne(size_t bytes, size_t alignment, int type, const char* typeName)
{
  const uint64_t availableBefore = AvailableDirect(alignment);
  if (availableBefore != 0 && availableBefore < bytes + 512 * kMegabyte)
  {
    Print("direct skip type=%s size=%zu align=%zu available=%lluKB", typeName, bytes, alignment,
          static_cast<unsigned long long>(availableBefore / 1024));
    return;
  }

  off_t physical = 0;
  int rc = sceKernelAllocateDirectMemory(0, static_cast<off_t>(sceKernelGetDirectMemorySize()),
                                         bytes, alignment, type, &physical);
  if (rc != 0)
  {
    Print("direct alloc type=%s size=%zu align=%zu rc=0x%08x", typeName, bytes, alignment,
          static_cast<unsigned>(rc));
    return;
  }

  void* base = nullptr;
  int prot = ORBIS_KERNEL_PROT_CPU_RW;
  if (type == ORBIS_KERNEL_WC_GARLIC)
    prot |= ORBIS_KERNEL_PROT_GPU_READ;
  rc = sceKernelMapDirectMemory(&base, bytes, prot, 0, physical, alignment);
  size_t mappedAlignment = alignment;
  if (rc != 0 || !base)
  {
    base = nullptr;
    rc = sceKernelMapDirectMemory(&base, bytes, prot, 0, physical, 64 * 1024);
    mappedAlignment = 64 * 1024;
  }
  if (rc != 0 || !base)
  {
    Print("direct map type=%s size=%zu align=%zu rc=0x%08x", typeName, bytes, alignment,
          static_cast<unsigned>(rc));
    (void)sceKernelReleaseDirectMemory(physical, bytes);
    return;
  }

  Query("direct", base);
  const Faults faultsBefore = ReadFaults();
  const uint64_t writeStart = PS4PerfNowUs();
  TouchWrite(base, bytes);
  const uint64_t writeUs = PS4PerfNowUs() - writeStart;
  const Faults faultsAfter = ReadFaults();

  const uint64_t readStart = PS4PerfNowUs();
  const uint64_t sum = TouchRead(base, bytes);
  const uint64_t readUs = PS4PerfNowUs() - readStart;

  const int protectNone = mprotect(base, bytes, PROT_NONE);
  const int protectRw = mprotect(base, bytes, PROT_READ | PROT_WRITE);
  uint64_t retouchUs = 0;
  if (protectNone == 0 && protectRw == 0)
  {
    const uint64_t retouchStart = PS4PerfNowUs();
    TouchWrite(base, bytes);
    retouchUs = PS4PerfNowUs() - retouchStart;
  }

  int adviseRc = -1;
  uint64_t sumAfterAdvise = 0;
  uint64_t afterAdviseUs = 0;
  const bool accessible = protectNone != 0 || protectRw == 0;
  if (accessible)
  {
    adviseRc = madvise(base, bytes, MADV_DONTNEED);
    const uint64_t afterAdviseStart = PS4PerfNowUs();
    sumAfterAdvise = TouchRead(base, bytes);
    afterAdviseUs = PS4PerfNowUs() - afterAdviseStart;
  }

  const uint64_t availableAfter = AvailableDirect(alignment);
  (void)sceKernelMunmap(base, bytes);
  (void)sceKernelReleaseDirectMemory(physical, bytes);

  Print("direct type=%s size=%zu align=%zu mapped_align=%zu available_before=%lluKB "
        "available_after=%lluKB mprotect_none=%d mprotect_rw=%d madvise=%d sum=%llu "
        "sum_after=%llu faults_minor=%ld faults_major=%ld",
        typeName, bytes, alignment, mappedAlignment,
        static_cast<unsigned long long>(availableBefore / 1024),
        static_cast<unsigned long long>(availableAfter / 1024), protectNone, protectRw, adviseRc,
        static_cast<unsigned long long>(sum), static_cast<unsigned long long>(sumAfterAdvise),
        faultsAfter.minor - faultsBefore.minor, faultsAfter.major - faultsBefore.major);
  ReportBandwidth("direct", bytes, writeUs, "write");
  ReportBandwidth("direct", bytes, readUs, "read");
  ReportBandwidth("direct", bytes, retouchUs, "retouch-after-mprotect");
  ReportBandwidth("direct", bytes, afterAdviseUs, "read-after-dontneed");
}

void ProbeDirect()
{
  const size_t onionSizes[] = {1 * kMegabyte, 16 * kMegabyte, 64 * kMegabyte};
  const size_t garlicSizes[] = {1 * kMegabyte, 16 * kMegabyte};
  const size_t alignments[] = {64 * 1024, 2 * kMegabyte};

  for (const size_t alignment : alignments)
  {
    for (const size_t bytes : onionSizes)
      ProbeDirectOne(bytes, alignment, ORBIS_KERNEL_WB_ONION, "onion");
    for (const size_t bytes : garlicSizes)
      ProbeDirectOne(bytes, alignment, ORBIS_KERNEL_WC_GARLIC, "garlic");
  }
}

void ProbePowerOfTwo()
{
  const size_t sizes[] = {3 * kMegabyte, 48 * kMegabyte, 64 * kMegabyte, 96 * kMegabyte,
                          100 * kMegabyte};
  for (const size_t bytes : sizes)
  {
    off_t physical = 0;
    const int rc =
        sceKernelAllocateDirectMemory(0, static_cast<off_t>(sceKernelGetDirectMemorySize()), bytes,
                                      64 * 1024, ORBIS_KERNEL_WB_ONION, &physical);
    Print("pow2 size=%zu align=64K rc=0x%08x", bytes, static_cast<unsigned>(rc));
    if (rc == 0)
      (void)sceKernelReleaseDirectMemory(physical, bytes);
  }

  const size_t alignments[] = {16 * 1024,   32 * 1024,     64 * 1024,    128 * 1024,
                               1024 * 1024, 2 * kMegabyte, 4 * kMegabyte};
  for (const size_t alignment : alignments)
  {
    off_t physical = 0;
    const int rc =
        sceKernelAllocateDirectMemory(0, static_cast<off_t>(sceKernelGetDirectMemorySize()),
                                      16 * kMegabyte, alignment, ORBIS_KERNEL_WB_ONION, &physical);
    Print("pow2 size=16MB align=%zu rc=0x%08x", alignment, static_cast<unsigned>(rc));
    if (rc == 0)
      (void)sceKernelReleaseDirectMemory(physical, 16 * kMegabyte);
  }
}

void ProbeArena()
{
  const size_t sizes[] = {1 * kMegabyte, 16 * kMegabyte, 64 * kMegabyte, 256 * kMegabyte};
  for (const size_t bytes : sizes)
  {
    void* block = ps4_ram_alloc(bytes, "probe");
    if (!block)
    {
      Print("arena alloc failed bytes=%zu used=%zuKB mapped=%zuKB segments=%d", bytes,
            ps4_ram_used(-1) / 1024, ps4_ram_mapped() / 1024, ps4_ram_segment_count());
      continue;
    }
    std::memset(block, 0x5A, bytes);
    const uint64_t sum = TouchRead(block, bytes);
    Print("arena alloc bytes=%zu sum=%llu used=%zuKB mapped=%zuKB segments=%d", bytes,
          static_cast<unsigned long long>(sum), ps4_ram_used(-1) / 1024, ps4_ram_mapped() / 1024,
          ps4_ram_segment_count());
    ps4_ram_free(block);
  }

  constexpr int kBlocks = 256;
  constexpr size_t kBlockBytes = 256 * 1024;
  void* blocks[kBlocks] = {};
  int allocated = 0;
  for (int i = 0; i < kBlocks; ++i)
  {
    blocks[i] = ps4_ram_alloc(kBlockBytes, "probe-frag");
    if (!blocks[i])
      break;
    std::memset(blocks[i], i & 0xFF, kBlockBytes);
    ++allocated;
  }

  for (int i = 0; i < allocated; i += 2)
  {
    ps4_ram_free(blocks[i]);
    blocks[i] = nullptr;
  }

  int refilled = 0;
  for (int i = 0; i < allocated / 2; ++i)
  {
    void* block = ps4_ram_alloc(512 * 1024, "probe-refill");
    if (!block)
      break;
    std::memset(block, 0x33, 512 * 1024);
    ps4_ram_free(block);
    ++refilled;
  }

  for (int i = 0; i < allocated; ++i)
  {
    if (blocks[i])
      ps4_ram_free(blocks[i]);
  }

  Print("arena frag blocks=%d refilled=%d used=%zuKB mapped=%zuKB segments=%d", allocated, refilled,
        ps4_ram_used(-1) / 1024, ps4_ram_mapped() / 1024, ps4_ram_segment_count());
  ps4_ram_trim();
  Print("arena trim used=%zuKB mapped=%zuKB segments=%d", ps4_ram_used(-1) / 1024,
        ps4_ram_mapped() / 1024, ps4_ram_segment_count());
}

} // namespace

void PS4RamProbeStart()
{
  if (!ProbeEnabled())
    return;

  (void)rename("/data/kodi-ps4/ram-probe.log", "/data/kodi-ps4/ram-probe.old.log");
  g_fd = open("/data/kodi-ps4/ram-probe.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (g_fd < 0)
    return;

  Print("start pid=%d tsc_mhz=%u", static_cast<int>(getpid()), PS4PerfTscMHz());
  ProbeBasics();
  ProbeVirtual();
  ProbeAnonymousMmap();
  ProbeFlexibleMap();
  ProbeDirect();
  ProbePowerOfTwo();
  ProbeArena();
  Print("done");
  close(g_fd);
  g_fd = -1;
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#else

/* Non-Orbis or release builds use the inline no-op from PS4RamProbe.h. */

#endif
