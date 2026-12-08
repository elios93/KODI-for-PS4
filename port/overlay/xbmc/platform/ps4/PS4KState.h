#pragma once

namespace KODI::PLATFORM::PS4
{

/* Dump the kernel's view of every thread of this process (FreeBSD 9
 * kern.proc.all): state, core, sleep message, kernel lock, CPU time and
 * priority.  It uses no stdio and no C++ allocation, so a diagnostic thread
 * can call it while the application is stalled. */
void DumpKernelThreadStates(const char* path, const char* reason);

/* If /data/kodi-ps4/thread-dump exists, remove it and write
 * /data/kodi-ps4/thread-state.log.  Called from a dedicated watcher thread so a
 * PC can request a dump through FTP even when the Python/TTY worker is stuck. */
void MaybeDumpKernelThreadStates();

/* Start the watcher thread (idempotent).  It polls the marker every second and
 * does not depend on the memory canary being enabled. */
void StartKernelStateWatcher();

} // namespace KODI::PLATFORM::PS4
