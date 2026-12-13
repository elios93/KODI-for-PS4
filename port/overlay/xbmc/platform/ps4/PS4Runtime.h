/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <stddef.h>

#ifndef PS4_DIAG
#define PS4_DIAG 1
#endif

/* Phase A runtime skeleton: telemetry, safety and the hybrid memory
 * allocator.  Platform init calls PS4RuntimeStart() once; the runtime does
 * not change Kodi behaviour. PS4_RUNTIME=0 disables telemetry/safety;
 * the hybrid allocator remains available for PS4BulkAlloc. */

void PS4RuntimeStart();
void PS4RuntimeShutdown();
bool PS4RuntimeStarted();

/* FreeBSD sysctlbyname() against the PS4 kernel: OpenOrbis' sys/sysctl.h is
 * a stub that always fails, so the runtime resolves the dotted name to a
 * MIB path through the kernel's CTL_SYSCTL_NAME2OID node and issues the
 * __sysctl syscall directly.  Returns 0 on success, -1 with errno set. */
extern "C" int PS4SysctlByName(const char* name, void* oldp, size_t* oldlenp, const void* newp,
                               size_t newlen);

/* True once platform shutdown starts.  Port-specific callbacks (curl debug,
 * TLS trace, net canary) must stop logging before CLog/ServiceBroker are
 * destroyed; otherwise a late callback dereferences a dead logger. */
bool PS4RuntimeShuttingDown();

/* Early boot trace: one line per init step, written with write(2) so it
 * survives a crash before Kodi's logger exists.  reset truncates the file.
 * Release builds compile the call out so neither the path nor the step
 * literals reach the artifact. */
#if PS4_DIAG
void PS4RuntimeBootTrace(const char* step, bool reset = false);
#else
inline void PS4RuntimeBootTrace(const char*, bool = false) {}
#endif

/* Log model, CPU, memory and video profile after ProbeHardwareProfileEarly(). */
void PS4RuntimeLogProfile();

/* F1.1: platform telemetry hooks.  They do not change behaviour; they log a
 * memory snapshot and make the event visible in ram.log/diag.log so every
 * add-on/playback/install can be correlated with flex/direct usage. */
void PS4RuntimeMemoryEvent(const char* event, const char* detail = nullptr);
void PS4RuntimeAddonEvent(const char* addonId, const char* event);
void PS4RuntimeOwnerDump(const char* reason);
bool PS4RuntimeReclaim(const char* reason);

/* RT-05: generic PRX/SPRX module host.  The handle is opaque; loading the
 * same path is reference-counted, and resolve/unload reject unknown handles.
 * This is the platform loader used by SoLoader/DllDynamic for binary add-ons. */
bool PS4ModuleLoad(const char* path, void** handle);
bool PS4ModuleResolve(void* handle, const char* symbol, void** address);
void PS4ModuleUnload(void* handle);

/* F2.3: owner context.  Add-on create/instance/destroy and Python execution
 * push their ID on a per-thread stack; PS4RamHeap stores the owner index in
 * each arena block and accounts bytes to that owner even when the block is
 * freed from another thread.  Push/pop nest (Create -> CreateInstance). */
void PS4RuntimeOwnerPush(const char* addonId);
/* Push an already resolved owner index.  The pthread trampoline uses this to
 * keep worker threads created inside an add-on accounted to that add-on. */
void PS4RuntimeOwnerPushIndex(int ownerIndex);
void PS4RuntimeOwnerPop();
int PS4RuntimeOwnerCurrent();

class PS4OwnerScope
{
public:
  explicit PS4OwnerScope(const char* addonId) : m_active(addonId != nullptr && addonId[0] != '\0')
  {
    if (m_active)
      PS4RuntimeOwnerPush(addonId);
  }

  ~PS4OwnerScope()
  {
    if (m_active)
      PS4RuntimeOwnerPop();
  }

  PS4OwnerScope(const PS4OwnerScope&) = delete;
  PS4OwnerScope& operator=(const PS4OwnerScope&) = delete;

private:
  bool m_active;
};
