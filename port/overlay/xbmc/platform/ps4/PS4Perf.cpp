/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PS4Perf.h"

#include "utils/log.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>

#include <fcntl.h>
#include <fmt/format.h>
#include <sys/time.h>
#include <unistd.h>

#if defined(__ORBIS__)
#include <orbis/libkernel.h>
#endif

#if defined(__x86_64__) || defined(_M_X64)
#include <x86intrin.h>
#endif

#if PS4_DIAG

namespace
{

constexpr uint32_t kDefaultTscMHz = 1600;
constexpr uint32_t kBuckets = 32;

struct PerfSlot
{
  const char* name{};
  uint64_t budgetUs{};
  std::atomic<uint64_t> samples{0};
  std::atomic<uint64_t> totalUs{0};
  std::atomic<uint64_t> maxUs{0};
  std::atomic<uint64_t> overruns{0};
  std::atomic<uint64_t> events{0};
  std::atomic<uint32_t> buckets[kBuckets]{};

  PerfSlot() = default;
  PerfSlot(const char* n, uint64_t budget) : name(n), budgetUs(budget) {}
};

PerfSlot g_slots[PS4_PERF_COUNT] = {
    {"frame", 16700}, {"decode", 6000},   {"render", 4000},   {"audio", 10000}, {"io", 100000},
    {"pvr", 3000000}, {"python", 150000}, {"texture", 16000}, {"install", 0},
};

std::atomic<uint32_t> g_tscMHz{kDefaultTscMHz};

uint64_t ReadTsc()
{
#if defined(__x86_64__) || defined(_M_X64)
  return __rdtsc();
#else
  timeval tv{};
  gettimeofday(&tv, nullptr);
  return static_cast<uint64_t>(tv.tv_sec) * 1000000ULL + static_cast<uint64_t>(tv.tv_usec);
#endif
}

uint64_t NowUs()
{
  timeval tv{};
  gettimeofday(&tv, nullptr);
  return static_cast<uint64_t>(tv.tv_sec) * 1000000ULL + static_cast<uint64_t>(tv.tv_usec);
}

uint32_t BucketFor(uint64_t us)
{
  if (us == 0)
    return 0;
  const uint32_t bit = 63u - static_cast<uint32_t>(__builtin_clzll(us));
  return std::min(bit + 1, kBuckets - 1);
}

uint64_t Percentile(const PerfSlot& slot, uint32_t percent)
{
  const uint64_t samples = slot.samples.load(std::memory_order_relaxed);
  if (samples == 0)
    return 0;
  const uint64_t target = std::max<uint64_t>(1, (samples * percent + 99) / 100);
  uint64_t cumulative = 0;
  for (uint32_t i = 0; i < kBuckets; ++i)
  {
    cumulative += slot.buckets[i].load(std::memory_order_relaxed);
    if (cumulative >= target)
      return i == 0 ? 0 : (1ULL << i);
  }
  return slot.maxUs.load(std::memory_order_relaxed);
}

} // namespace

void PS4PerfInit()
{
  uint32_t mhz = kDefaultTscMHz;
#if defined(__ORBIS__)
  const int32_t frequency = sceKernelGetCpuFrequency();
  if (frequency > 1000000)
    mhz = static_cast<uint32_t>(frequency / 1000000);
  else if (frequency > 0)
    mhz = static_cast<uint32_t>(frequency);
#endif
  g_tscMHz.store(mhz, std::memory_order_relaxed);
}

void PS4PerfShutdown()
{
  PS4PerfDump();
}

void PS4PerfDump()
{
  const uint32_t mhz = g_tscMHz.load(std::memory_order_relaxed);
  std::string file;
  file += fmt::format("PS4PERF tsc_mhz={} slots={}\n", mhz, static_cast<int>(PS4_PERF_COUNT));
  CLog::Log(LOGINFO, "PS4PERF tsc_mhz={} slots={}", mhz, static_cast<int>(PS4_PERF_COUNT));
  for (auto& slot : g_slots)
  {
    const uint64_t samples = slot.samples.load(std::memory_order_relaxed);
    const uint64_t total = slot.totalUs.load(std::memory_order_relaxed);
    const uint64_t max = slot.maxUs.load(std::memory_order_relaxed);
    const uint64_t overruns = slot.overruns.load(std::memory_order_relaxed);
    const uint64_t events = slot.events.load(std::memory_order_relaxed);
    const uint64_t avg = samples ? total / samples : 0;
    const uint64_t p95 = Percentile(slot, 95);
    CLog::Log(LOGINFO,
              "PS4PERF slot={} samples={} avg_us={} max_us={} p95_us={} overruns={} events={}",
              slot.name ? slot.name : "?", samples, avg, max, p95, overruns, events);
    file += fmt::format(
        "PS4PERF slot={} samples={} avg_us={} max_us={} p95_us={} overruns={} events={}\n",
        slot.name ? slot.name : "?", samples, avg, max, p95, overruns, events);
  }

  const int fd = open("/data/kodi-ps4/perf.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
  if (fd >= 0)
  {
    const ssize_t ignored = write(fd, file.data(), file.size());
    (void)ignored;
    close(fd);
  }
}

uint64_t PS4PerfTsc()
{
  return ReadTsc();
}

uint64_t PS4PerfNowUs()
{
  return NowUs();
}

uint64_t PS4PerfTscToUs(uint64_t cycles)
{
  const uint32_t mhz = g_tscMHz.load(std::memory_order_relaxed);
  return mhz ? cycles / mhz : cycles / kDefaultTscMHz;
}

uint32_t PS4PerfTscMHz()
{
  return g_tscMHz.load(std::memory_order_relaxed);
}

void PS4PerfAddSample(Ps4PerfSlot slot, uint64_t us)
{
  if (slot >= PS4_PERF_COUNT)
    return;
  PerfSlot& entry = g_slots[slot];
  entry.samples.fetch_add(1, std::memory_order_relaxed);
  entry.totalUs.fetch_add(us, std::memory_order_relaxed);
  uint64_t current = entry.maxUs.load(std::memory_order_relaxed);
  while (us > current && !entry.maxUs.compare_exchange_weak(current, us, std::memory_order_relaxed))
  {
  }
  if (entry.budgetUs != 0 && us > entry.budgetUs)
    entry.overruns.fetch_add(1, std::memory_order_relaxed);
  entry.buckets[BucketFor(us)].fetch_add(1, std::memory_order_relaxed);
}

void PS4PerfAddCounter(Ps4PerfSlot slot, uint64_t count)
{
  if (slot >= PS4_PERF_COUNT)
    return;
  g_slots[slot].events.fetch_add(count, std::memory_order_relaxed);
}

#endif // PS4_DIAG
