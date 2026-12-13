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

/* Hybrid flex/direct allocator for the PS4 runtime.
 *
 * Small and short-lived objects stay in the flexible heap; buffers above
 * the auto threshold go to direct memory.  The caller can force either
 * pool, request a Garlic mapping for GPU-only data and mark a buffer as
 * transient.  The allocator never migrates live pointers: realloc that
 * crosses the threshold allocates in the other pool, copies and frees.
 */

#ifdef __cplusplus
extern "C"
{
#endif

  enum Ps4BulkDomain
  {
    PS4_BULK_DOMAIN_P0 = 0, /* Kodi core/UI */
    PS4_BULK_DOMAIN_P1, /* PVR/EPG */
    PS4_BULK_DOMAIN_P2, /* Python/addons */
    PS4_BULK_DOMAIN_P3, /* video */
    PS4_BULK_DOMAIN_P4, /* textures */
    PS4_BULK_DOMAIN_P5, /* add-on install */
    PS4_BULK_DOMAIN_COUNT
  };

  enum Ps4BulkFlags
  {
    PS4_BULK_AUTO = 0,
    PS4_BULK_FLEX = 1u << 0,
    PS4_BULK_DIRECT = 1u << 1,
    PS4_BULK_GPU_READ = 1u << 2,
    PS4_BULK_TRANSIENT = 1u << 3
  };

  enum Ps4BulkPressure
  {
    PS4_BULK_PRESSURE_FLEX_LOW = 1u << 0,
    PS4_BULK_PRESSURE_FLEX_CRITICAL = 1u << 1,
    PS4_BULK_PRESSURE_DIRECT_LOW = 1u << 2
  };

  void PS4BulkMemoryInit();
  void PS4BulkMemoryShutdown();

  /* Returned data is at least 64-byte aligned (128 bytes with the current
   * header); direct bases are 2 MiB or 64 KiB aligned.  There is no per-call
   * alignment parameter: GNM resources that need 256 B/4 KiB alignment use
   * memalloc_alloc() with GNM_ALIGNMENT_* instead. */
  void* ps4_bulk_alloc(size_t bytes, const char* tag);
  void* ps4_bulk_alloc_ex(size_t bytes, const char* tag, unsigned flags, int domain);
  void* ps4_bulk_realloc(void* ptr, size_t bytes, const char* tag);
  void ps4_bulk_free(void* ptr);
  /* Requested size of a bulk allocation, or 0 when ptr is not a valid bulk
   * allocation.  Validates alignment and mapping before dereferencing. */
  size_t ps4_bulk_usable_size(void* ptr);

  void ps4_bulk_trim();
  size_t ps4_bulk_used(int domain);
  unsigned ps4_bulk_pressure();
  int ps4_bulk_reserve(int domain, size_t bytes);
  void ps4_bulk_session_begin(const char* name);
  void ps4_bulk_session_end();
  void ps4_bulk_log_stats(const char* reason);

  /* True when the environment or the marker file enables the AUTO routing.
 * Phase A keeps the legacy PS4BulkAlloc on flex unless this is enabled, so
 * PVR/add-on behaviour does not change before console validation. */
  bool ps4_bulk_auto_enabled();

#ifdef __cplusplus
}
#endif
