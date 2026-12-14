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
#include <string>

/* Linux-style /proc synthesis for the PS4 runtime (KERN-01).
 *
 * Orbis has no /proc: add-ons reading /proc/meminfo or files under
 * /proc/self through POSIX open() get ENOENT even though the same values
 * are available natively (sysctl, sceKernel direct/flex pools,
 * getrusage).  PS4ProcFs renders the handful of files those readers
 * actually parse from a Snapshot of real kernel/runtime values into a
 * real ./proc tree in the sandbox root, refreshed by a small thread;
 * every other path keeps the old behaviour.  Real files (rather than
 * linker --wrap interception, whose bindings the Orbis archive order
 * defeats and whose stat variant crashed the 0.1.4bl boot) work for
 * every consumer: Python, Kodi C++ and binary add-ons alike.  The
 * builders are pure and host-testable; only the snapshot gathering and
 * the file rendering need Orbis. */
namespace ps4procfs
{

enum class FileKind
{
  None,
  MemInfo,
  CpuInfo,
  Stat,
  Uptime,
  LoadAvg,
  SelfStatus,
  SelfStat,
  SelfStatm,
  SelfCmdline,
  ProcDir,
  SelfDir,
};

/* Map a path to the synthetic file it names, or None to leave the call
 * untouched.  selfPid is getpid() of the calling process: only the
 * process's own /proc/<pid>/ entries are served.  Duplicate slashes and
 * one trailing slash are tolerated. */
FileKind Classify(const char* path, int selfPid);

struct Snapshot
{
  uint64_t physMemBytes{0};     // MemTotal source (already resolved)
  uint64_t directAvailBytes{0}; // MemFree/MemAvailable source
  uint64_t pageSize{16384};
  uint32_t ncpu{0};
  uint32_t freqMhz{0};
  std::string model;
  uint64_t bootTimeSec{0};
  uint64_t nowSec{0};
  double loadavg[3]{0.0, 0.0, 0.0};
  int pid{0};
  int ppid{0};
  int uid{0};
  int gid{0};
  int procState{0}; // FreeBSD ki_stat byte from the kern.proc record
  std::string comm;
  uint64_t rssPeakBytes{0}; // ru_maxrss: peak, the only RSS the kernel reports
  uint64_t processCount{0};
};

/* Render one synthetic file.  Returns false for None and the directory
 * kinds, which carry no content. */
bool Build(FileKind kind, const Snapshot& snap, std::string& out);

/* FreeBSD ki_stat byte -> Linux /proc state letter. */
char LinuxStateChar(int freebsdStat);

/* Parse one kern.proc.pid record (kinfo_proc, amd64).  The first int is
 * the record size; field offsets are the ones calibrated on the console
 * for PS4KState (pid@72, ppid@76, stat@388, name@394[16]).  The record
 * is rejected unless its size is sane, fits the buffer, and its pid
 * matches the requested one: offsets that do not hold must not produce
 * plausible-looking garbage. */
bool ParseProcRecord(const unsigned char* data,
                     std::size_t len,
                     int pid,
                     int* ppid,
                     int* state,
                     std::string& comm);

/* Orbis only: create the /proc tree and render the first snapshot.
 * Called once from PS4RuntimeStart; a /data/kodi-ps4/procfs-off marker
 * (or a sandbox that refuses mkdir) leaves /proc absent, as before. */
#if defined(__ORBIS__)
void Init();
#endif

} // namespace ps4procfs
