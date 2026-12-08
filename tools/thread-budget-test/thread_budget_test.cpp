/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PS4ThreadBudget.h"

#include <cassert>
#include <cstdint>
#include <thread>
#include <vector>

namespace
{
constexpr uint64_t kMb = 1024ULL * 1024ULL;

void LifecycleTest()
{
  ps4thread::Budget budget(2, 4 * kMb);
  assert(budget.Limited());
  assert(budget.Get().live == 0);
  assert(budget.Get().stackBytes == 0);

  assert(budget.Reserve(kMb));
  assert(budget.Reserve(kMb));
  assert(budget.Get().live == 2);
  assert(budget.Get().stackBytes == 2 * kMb);
  assert(budget.Get().peakLive == 2);

  budget.Release(kMb);
  budget.Release(kMb);
  assert(budget.Get().live == 0);
  assert(budget.Get().stackBytes == 0);
  assert(budget.Get().peakLive == 2);
  assert(budget.Get().peakStackBytes == 2 * kMb);
}

void ThreadLimitTest()
{
  ps4thread::Budget budget(2, 0);
  assert(budget.Reserve(kMb));
  assert(budget.Reserve(kMb));
  assert(!budget.Reserve(kMb));
  assert(budget.Get().rejected == 1);
  assert(budget.Get().live == 2);

  budget.Release(kMb);
  assert(budget.Reserve(kMb));
  assert(budget.Get().live == 2);
}

void StackLimitTest()
{
  ps4thread::Budget budget(0, 1000);
  assert(budget.Reserve(600));
  assert(budget.Reserve(400));
  assert(!budget.Reserve(1));
  assert(budget.Get().rejected == 1);
  assert(budget.Get().stackBytes == 1000);

  budget.Release(600);
  budget.Release(400);
  assert(budget.Get().live == 0);
  assert(budget.Get().stackBytes == 0);
}

void UnlimitedTest()
{
  ps4thread::Budget budget(0, 0);
  assert(!budget.Limited());
  assert(budget.Reserve(0));
  assert(budget.Reserve(512 * kMb));
  assert(budget.Get().live == 2);
  assert(budget.Get().rejected == 0);
  budget.Release(512 * kMb);
  budget.Release(0);
  assert(budget.Get().live == 0);
}

void UnderflowTest()
{
  ps4thread::Budget budget(8, 8 * kMb);
  budget.Release(kMb);
  assert(budget.Get().live == 0);
  assert(budget.Get().stackBytes == 0);
  assert(budget.Reserve(kMb));
  budget.Release(8 * kMb);
  assert(budget.Get().live == 0);
  assert(budget.Get().stackBytes == 0);
}

void LowerLimitTest()
{
  ps4thread::Budget budget(8, 8 * kMb);
  assert(budget.Reserve(4 * kMb));
  budget.SetLimits(1, 2 * kMb);
  assert(!budget.Reserve(kMb));
  assert(budget.Get().rejected == 1);
  budget.Release(4 * kMb);
}

void ConcurrentTest()
{
  ps4thread::Budget budget(64, 64 * kMb);
  std::vector<std::thread> workers;
  for (int i = 0; i < 8; ++i)
  {
    workers.emplace_back([&budget]()
    {
      for (int j = 0; j < 1000; ++j)
      {
        assert(budget.Reserve(kMb));
        budget.Release(kMb);
      }
    });
  }
  for (auto& worker : workers)
    worker.join();

  assert(budget.Get().live == 0);
  assert(budget.Get().stackBytes == 0);
  assert(budget.Get().rejected == 0);
  assert(budget.Get().peakLive <= 8);
}
} // namespace

int main()
{
  LifecycleTest();
  ThreadLimitTest();
  StackLimitTest();
  UnlimitedTest();
  UnderflowTest();
  LowerLimitTest();
  ConcurrentTest();
  return 0;
}
