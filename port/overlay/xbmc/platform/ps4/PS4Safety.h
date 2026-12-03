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

/* Small safety helpers shared by the PS4 runtime and the buffers that opt
 * in to canaries.  No allocation, no logging in the hot path. */

void PS4SafetyInit();
void PS4SafetyShutdown();
bool PS4SafetyEnabled();

/* Overflow-safe range check: offset + len must fit in size. */
bool PS4SafetyRangeOk(const void* base, size_t size, size_t offset, size_t len);

/* The caller reserves eight bytes after the payload. */
uint64_t PS4SafetyCanaryWrite(void* base, size_t size);
bool PS4SafetyCanaryCheck(const void* base, size_t size, uint64_t expected);

/* Cooperative heartbeat; a watchdog can compare the age with its deadline. */
void PS4SafetyBeat();
uint64_t PS4SafetyHeartbeatAgeMs();
