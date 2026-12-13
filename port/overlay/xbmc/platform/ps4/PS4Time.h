/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstdint>

#include <sys/time.h>

#include "utils/TimeUtils.h"

namespace kodi::ps4
{

/*! \brief Monotonic wall-clock milliseconds.
 *
 * `std::steady_clock` is CLOCK_MONOTONIC on Orbis, which advances 6-15x
 * slower than wall time (measured on console), so every PS4 helper uses
 * the same CLOCK_MONOTONIC_RAW source as the rest of the port.
 */
inline uint64_t NowMs()
{
  return static_cast<uint64_t>(CurrentHostCounter() / 1000000);
}

/*! \brief Wall-clock microseconds.
 *
 * Release-safe timing helper for the runtime, bulk allocator and safety
 * checks.  Diagnostic probes (PS4Perf) build on top of it, but the release
 * package must not carry the PS4Perf symbols or the perf.log path.
 */
inline uint64_t NowUs()
{
  timeval tv = {};
  if (gettimeofday(&tv, nullptr) != 0)
    return 0;
  return static_cast<uint64_t>(tv.tv_sec) * 1000000ULL + static_cast<uint64_t>(tv.tv_usec);
}

} // namespace kodi::ps4
