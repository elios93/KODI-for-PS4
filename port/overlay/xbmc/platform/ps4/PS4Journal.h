/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

/* Runtime journal: the port's own systemd-journald equivalent.
 *
 * The runtime records structured events (boot, module load/unload, owner
 * lifecycle, quotas, crash) as one line per entry in a bounded ring of
 * segment files.  It never blocks on the filesystem for long, never
 * allocates, and stays usable from a signal handler through EventSignal().
 *
 * Files live in $PS4_JOURNAL_DIR (default /data/kodi-ps4/journal):
 *   journal.NNNNNN.log   segments, 4 MiB each, at most 8 (ring, oldest
 *                        overwritten first)
 *   journal-level        optional level file 0..7 (syslog priorities)
 *   journal-on           optional marker: enable at level 6
 *
 * Level resolution: $PS4_JOURNAL_LEVEL, then <dir>/journal-level, then the
 * <dir>/journal-on marker, then the build default (info in diagnostic
 * builds, off in release to keep the no-diagnostics policy).  Entries at
 * or below the level are written (lower priority number = more severe).
 *
 * Read them with scripts/ps4-journalctl.py (unit/priority/boot filters).
 */

#include "PS4JournalCore.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef PS4_DIAG
#define PS4_DIAG 1
#endif

namespace ps4journal
{

inline constexpr size_t kDirBytes = 192;
inline constexpr size_t kMsgBytes = 512;

inline char g_dir[kDirBytes] = "/data/kodi-ps4/journal";
inline char g_boot[kMaxBootBytes + 1] = {};
inline std::atomic<int> g_level{-1};
inline std::atomic<bool> g_inited{false};
inline std::atomic<uint64_t> g_seq{0};
inline std::atomic_flag g_lock = ATOMIC_FLAG_INIT;
inline int g_fd = -1;
inline int g_segment = 0;
inline size_t g_segmentSize = 0;

inline uint64_t WallMs()
{
  struct timespec ts = {};
  if (clock_gettime(CLOCK_REALTIME, &ts) != 0)
    return 0;
  return static_cast<uint64_t>(ts.tv_sec) * 1000ULL + static_cast<uint64_t>(ts.tv_nsec) / 1000000ULL;
}

inline uint64_t UpMs()
{
  struct timespec ts = {};
  if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
    return 0;
  return static_cast<uint64_t>(ts.tv_sec) * 1000ULL + static_cast<uint64_t>(ts.tv_nsec) / 1000000ULL;
}

inline uint64_t ThreadId()
{
#if defined(__x86_64__) || defined(__i386__)
  return reinterpret_cast<uintptr_t>(__builtin_thread_pointer());
#else
  return static_cast<uint64_t>(getpid());
#endif
}

/* Override the journal directory (tests).  Ignored after Init(). */
inline void SetDirectory(const char* dir)
{
  if (dir == nullptr || dir[0] == '\0' || g_inited.load(std::memory_order_relaxed))
    return;
  std::snprintf(g_dir, sizeof(g_dir), "%s", dir);
}

inline int ReadLevelFile()
{
  char path[kDirBytes + 32];
  std::snprintf(path, sizeof(path), "%s/journal-level", g_dir);
  const int fd = open(path, O_RDONLY);
  if (fd < 0)
    return -1;
  char buffer[16] = {};
  const ssize_t count = read(fd, buffer, sizeof(buffer) - 1);
  close(fd);
  if (count <= 0)
    return -1;
  return std::atoi(buffer);
}

inline bool MarkerPresent()
{
  char path[kDirBytes + 32];
  std::snprintf(path, sizeof(path), "%s/journal-on", g_dir);
  return access(path, F_OK) == 0;
}

inline int Level()
{
  const int cached = g_level.load(std::memory_order_relaxed);
  if (cached >= 0)
    return cached;

  int level = -1;
  if (const char* env = std::getenv("PS4_JOURNAL_LEVEL"))
    level = std::atoi(env);
  else
    level = ReadLevelFile();
  if (level < 0 && MarkerPresent())
    level = 6;
  if (level < 0)
  {
#if PS4_DIAG
    level = 6;
#else
    level = 0;
#endif
  }
  if (level > 7)
    level = 7;
  g_level.store(level, std::memory_order_relaxed);
  return level;
}

inline void Lock()
{
  while (g_lock.test_and_set(std::memory_order_acquire))
  {
  }
}

inline void Unlock()
{
  g_lock.clear(std::memory_order_release);
}

inline void SegmentPath(int slot, char* out, size_t outSize)
{
  char name[32];
  if (SegmentName(slot, name, sizeof(name)) <= 0)
  {
    out[0] = '\0';
    return;
  }
  std::snprintf(out, outSize, "%s/%s", g_dir, name);
}

/* Caller holds the lock. */
inline void WriteLocked(const char* line, size_t length)
{
  if (g_fd < 0)
    return;
  if (ShouldRotate(g_segmentSize, length))
  {
    close(g_fd);
    g_segment = NextSegment(g_segment);
    g_segmentSize = 0;
    char path[kDirBytes + 40];
    SegmentPath(g_segment, path, sizeof(path));
    g_fd = path[0] != '\0' ? open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644) : -1;
    if (g_fd < 0)
      return;
  }
  const ssize_t written = write(g_fd, line, length);
  if (written > 0)
    g_segmentSize += static_cast<size_t>(written);
}

inline void Init()
{
  bool expected = false;
  if (!g_inited.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
    return;
  if (Level() <= 0)
    return;

  (void)mkdir(g_dir, 0755);

  std::snprintf(g_boot, sizeof(g_boot), "%08llx-%x",
                static_cast<unsigned long long>(WallMs() & 0xffffffffULL),
                static_cast<unsigned>(getpid()));

  /* Continue in the newest existing segment; a full one rotates on the
   * first write. */
  g_segment = 0;
  g_segmentSize = 0;
  for (int slot = 0; slot < kMaxSegments; ++slot)
  {
    char path[kDirBytes + 40];
    SegmentPath(slot, path, sizeof(path));
    struct stat st = {};
    if (path[0] != '\0' && stat(path, &st) == 0 && st.st_size >= 0)
    {
      g_segment = slot;
      g_segmentSize = static_cast<size_t>(st.st_size);
    }
  }
  char path[kDirBytes + 40];
  SegmentPath(g_segment, path, sizeof(path));
  g_fd = path[0] != '\0' ? open(path, O_WRONLY | O_CREAT | O_APPEND, 0644) : -1;
}

inline void Shutdown()
{
  if (!g_inited.load(std::memory_order_relaxed))
    return;
  Lock();
  if (g_fd >= 0)
  {
    close(g_fd);
    g_fd = -1;
  }
  Unlock();
}

/* Record one runtime event.  unit is a free-form source token (subsystem or
 * add-on id supplied by the caller), priority a syslog priority 0..7. */
inline void Event(const char* unit, int priority, const char* format, ...)
{
  const int level = Level();
  if (level <= 0 || priority > level)
    return;
  Init();
  if (g_fd < 0)
    return;

  char message[kMsgBytes];
  va_list args;
  va_start(args, format);
  const int written = std::vsnprintf(message, sizeof(message), format, args);
  va_end(args);
  if (written <= 0)
    return;

  char line[kMaxLineBytes];
  const int length =
      FormatEntry(line, sizeof(line), WallMs(), UpMs(), g_boot, priority, unit != nullptr ? unit : "runtime",
                  ThreadId(), g_seq.fetch_add(1, std::memory_order_relaxed), message,
                  static_cast<size_t>(written) < sizeof(message) ? static_cast<size_t>(written)
                                                                : sizeof(message) - 1);
  if (length <= 0)
    return;
  Lock();
  WriteLocked(line, static_cast<size_t>(length));
  Unlock();
}

/* Signal-handler variant: never blocks on the journal lock.  Configuration
 * is not resolved here (Level() may read files); call Init() first. */
inline void EventSignal(const char* unit, int priority, const char* text)
{
  if (g_level.load(std::memory_order_relaxed) <= 0 || priority > g_level.load(std::memory_order_relaxed))
    return;
  if (g_lock.test_and_set(std::memory_order_acquire))
    return;

  char line[kMaxLineBytes];
  const int length = FormatEntry(
      line, sizeof(line), WallMs(), UpMs(), g_boot[0] != '\0' ? g_boot : "?", priority,
      unit != nullptr ? unit : "runtime", ThreadId(), g_seq.fetch_add(1, std::memory_order_relaxed),
      text != nullptr ? text : "", text != nullptr ? std::strlen(text) : 0);
  if (length > 0)
    WriteLocked(line, static_cast<size_t>(length));
  g_lock.clear(std::memory_order_release);
}

} // namespace ps4journal
