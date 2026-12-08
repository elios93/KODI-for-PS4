/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>

/* Process-wide thread/stack budget.
 *
 * The runtime wraps pthread_create to give every thread a bounded stack.  This
 * budget adds a second, global bound: a runaway thread leak or a burst of
 * 1 MiB stacks cannot drain the flexible pool before the allocator sees the
 * pressure.  A zero limit means "unlimited"; the counters are still kept so
 * the diagnostic log can show the real high-water mark.
 *
 * The class is standalone and header-only so the admission rules can be
 * tested on the host without Kodi or the Orbis toolchain.
 */
namespace ps4thread
{
constexpr size_t kDefaultMaxThreads = 128;
constexpr uint64_t kDefaultMaxStackMb = 128;
constexpr uint64_t kMegabyte = 1024ULL * 1024ULL;

struct Snapshot
{
  size_t live{0};
  size_t peakLive{0};
  uint64_t stackBytes{0};
  uint64_t peakStackBytes{0};
  uint64_t rejected{0};
  size_t maxThreads{0};
  uint64_t maxStackBytes{0};
};

class Budget
{
public:
  explicit Budget(size_t maxThreads = kDefaultMaxThreads,
                  uint64_t maxStackBytes = kDefaultMaxStackMb * kMegabyte)
      : m_maxThreads(maxThreads), m_maxStackBytes(maxStackBytes)
  {
  }

  void SetLimits(size_t maxThreads, uint64_t maxStackBytes)
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_maxThreads = maxThreads;
    m_maxStackBytes = maxStackBytes;
  }

  /* Returns false when the new thread would exceed either limit.  The caller
   * must not create the thread in that case; it should propagate EAGAIN so
   * Kodi can retry after a reclaim instead of aborting the process. */
  bool Reserve(uint64_t stackBytes)
  {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_maxThreads != 0 && m_live >= m_maxThreads)
    {
      ++m_rejected;
      return false;
    }

    if (m_maxStackBytes != 0 &&
        (stackBytes > m_maxStackBytes || m_stackBytes > m_maxStackBytes - stackBytes))
    {
      ++m_rejected;
      return false;
    }

    ++m_live;
    if (m_live > m_peakLive)
      m_peakLive = m_live;

    m_stackBytes += stackBytes;
    if (m_stackBytes > m_peakStackBytes)
      m_peakStackBytes = m_stackBytes;
    return true;
  }

  void Release(uint64_t stackBytes)
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_live > 0)
      --m_live;
    if (m_stackBytes >= stackBytes)
      m_stackBytes -= stackBytes;
    else
      m_stackBytes = 0;
  }

  Snapshot Get() const
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    Snapshot snapshot;
    snapshot.live = m_live;
    snapshot.peakLive = m_peakLive;
    snapshot.stackBytes = m_stackBytes;
    snapshot.peakStackBytes = m_peakStackBytes;
    snapshot.rejected = m_rejected;
    snapshot.maxThreads = m_maxThreads;
    snapshot.maxStackBytes = m_maxStackBytes;
    return snapshot;
  }

  bool Limited() const
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_maxThreads != 0 || m_maxStackBytes != 0;
  }

private:
  mutable std::mutex m_mutex;
  size_t m_maxThreads{0};
  uint64_t m_maxStackBytes{0};
  size_t m_live{0};
  size_t m_peakLive{0};
  uint64_t m_stackBytes{0};
  uint64_t m_peakStackBytes{0};
  uint64_t m_rejected{0};
};
} // namespace ps4thread
