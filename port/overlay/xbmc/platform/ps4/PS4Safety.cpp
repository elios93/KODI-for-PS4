/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PS4Safety.h"

#include "PS4AllocTrace.h"
#include "PS4Perf.h"

#include <atomic>
#include <cstdlib>
#include <cstring>

#include <unistd.h>

#if PS4_DIAG

namespace
{

constexpr uint64_t kSafetyCanary = 0x5053345341464554ULL; /* PS4SAFET */

std::atomic<bool> g_enabled{false};
std::atomic<uint64_t> g_lastBeatUs{0};

} // namespace

void PS4SafetyInit()
{
  bool enabled = false;
  if (const char* env = std::getenv("PS4_SAFETY"))
    enabled = env[0] != '\0' && std::strcmp(env, "0") != 0;
  if (!enabled && access("/data/kodi-ps4/safety", F_OK) == 0)
    enabled = true;
  g_enabled.store(enabled, std::memory_order_relaxed);
  g_lastBeatUs.store(PS4PerfNowUs(), std::memory_order_relaxed);
}

void PS4SafetyShutdown()
{
  g_enabled.store(false, std::memory_order_relaxed);
}

bool PS4SafetyEnabled()
{
  return g_enabled.load(std::memory_order_relaxed);
}

bool PS4SafetyRangeOk(const void* base, size_t size, size_t offset, size_t len)
{
  if (base == nullptr && size != 0)
    return false;
  if (offset > size)
    return false;
  return len <= size - offset;
}

uint64_t PS4SafetyCanaryWrite(void* base, size_t size)
{
  if (!base)
    return 0;
  std::memcpy(static_cast<char*>(base) + size, &kSafetyCanary, sizeof(kSafetyCanary));
  return kSafetyCanary;
}

bool PS4SafetyCanaryCheck(const void* base, size_t size, uint64_t expected)
{
  if (!base)
    return false;
  uint64_t value = 0;
  std::memcpy(&value, static_cast<const char*>(base) + size, sizeof(value));
  if (value != expected)
  {
    PS4CrashLogStack("safety-canary");
    return false;
  }
  return true;
}

void PS4SafetyBeat()
{
  g_lastBeatUs.store(PS4PerfNowUs(), std::memory_order_relaxed);
}

uint64_t PS4SafetyHeartbeatAgeMs()
{
  const uint64_t last = g_lastBeatUs.load(std::memory_order_relaxed);
  if (last == 0)
    return 0;
  const uint64_t now = PS4PerfNowUs();
  return now > last ? (now - last) / 1000 : 0;
}

#else

void PS4SafetyInit() {}
void PS4SafetyShutdown() {}
bool PS4SafetyEnabled()
{
  return false;
}
bool PS4SafetyRangeOk(const void* base, size_t size, size_t offset, size_t len)
{
  if (base == nullptr && size != 0)
    return false;
  if (offset > size)
    return false;
  return len <= size - offset;
}
uint64_t PS4SafetyCanaryWrite(void*, size_t)
{
  return 0;
}
bool PS4SafetyCanaryCheck(const void*, size_t, uint64_t)
{
  return true;
}
void PS4SafetyBeat() {}
uint64_t PS4SafetyHeartbeatAgeMs()
{
  return 0;
}

#endif // PS4_DIAG

