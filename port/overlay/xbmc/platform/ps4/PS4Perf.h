/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstdint>

#ifndef PS4_DIAG
#define PS4_DIAG 1
#endif

/* Lightweight cycle/telemetry layer for the PS4 runtime.
 *
 * The hot path only does relaxed atomics; formatting and logging happen in
 * PS4PerfDump().  TSC is calibrated from sceKernelGetCpuFrequency() when
 * available and falls back to the nominal Jaguar clock for host builds.
 */

enum Ps4PerfSlot : uint32_t
{
  PS4_PERF_FRAME = 0,
  PS4_PERF_DECODE,
  PS4_PERF_RENDER,
  PS4_PERF_AUDIO,
  PS4_PERF_IO,
  PS4_PERF_PVR,
  PS4_PERF_PYTHON,
  PS4_PERF_TEXTURE,
  PS4_PERF_INSTALL,
  PS4_PERF_COUNT
};

#if PS4_DIAG

void PS4PerfInit();
void PS4PerfShutdown();
void PS4PerfDump();

uint64_t PS4PerfTsc();
uint64_t PS4PerfNowUs();
uint64_t PS4PerfTscToUs(uint64_t cycles);
uint32_t PS4PerfTscMHz();

void PS4PerfAddSample(Ps4PerfSlot slot, uint64_t us);
void PS4PerfAddCounter(Ps4PerfSlot slot, uint64_t count = 1);

class PS4PerfScope
{
public:
  explicit PS4PerfScope(Ps4PerfSlot slot) : m_slot(slot), m_start(PS4PerfTsc()) {}
  ~PS4PerfScope()
  {
    if (m_slot < PS4_PERF_COUNT)
      PS4PerfAddSample(m_slot, PS4PerfTscToUs(PS4PerfTsc() - m_start));
  }

  PS4PerfScope(const PS4PerfScope&) = delete;
  PS4PerfScope& operator=(const PS4PerfScope&) = delete;

private:
  Ps4PerfSlot m_slot;
  uint64_t m_start;
};

#endif // PS4_DIAG
