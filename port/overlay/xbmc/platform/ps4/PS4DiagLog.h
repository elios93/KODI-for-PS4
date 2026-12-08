/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

/* Header-only structured diagnostics for the PS4 port.
 *
 * Goals (learned from the 0.1.3 series):
 *  - every line carries wall clock, monotonic uptime, sequence, thread and
 *    category, so kodi.log, ram.log, mem.log and the crash report can be
 *    correlated without guessing;
 *  - a 1 MiB in-memory ring keeps the last events and can be dumped on
 *    crash or on demand, when the filesystem log is incomplete;
 *  - a file command channel (/data/kodi-ps4/diag-cmd.txt) lets the host ask
 *    for heap/tag/ring dumps without rebuilding or navigating the UI;
 *  - level 0 disables everything, level 1 writes the file, level 2 also
 *    mirrors into the ring.
 *
 * The module is header-only on purpose: adding a .cpp would require touching
 * the Kodi CMake source list in the port patch. */

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef PS4_DIAG
#define PS4_DIAG 1
#endif

/* Implemented by PS4RamHeap.cpp; weak so the header also links in builds
 * without the diagnostic heap. */
extern "C" void ps4_ram_log_stats(const char* reason) __attribute__((weak));
extern "C" void ps4_ram_log_tags(const char* reason) __attribute__((weak));

#if PS4_DIAG

namespace ps4diag
{
inline constexpr size_t kRingBytes = 1u << 20;
inline constexpr size_t kLineBytes = 640;

inline char g_ring[kRingBytes];
inline std::atomic<size_t> g_ringPos{0};
inline std::atomic_flag g_ringLock = ATOMIC_FLAG_INIT;
inline std::atomic<uint64_t> g_seq{0};
inline std::atomic<int> g_level{-1};
inline std::atomic<bool> g_inited{false};
inline int g_fd = -1;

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

inline int ReadLevelFile()
{
  const int fd = open("/data/kodi-ps4/diag-level", O_RDONLY);
  if (fd < 0)
    return -1;
  char buffer[16] = {};
  const ssize_t count = read(fd, buffer, sizeof(buffer) - 1);
  close(fd);
  if (count <= 0)
    return -1;
  return std::atoi(buffer);
}

inline int Level()
{
  const int cached = g_level.load(std::memory_order_relaxed);
  if (cached >= 0)
    return cached;

  int level = 1;
  if (const char* env = std::getenv("PS4_DIAG_LEVEL"))
    level = std::atoi(env);
  else
  {
    const int file = ReadLevelFile();
    if (file >= 0)
      level = file;
  }
  if (level < 0)
    level = 0;
  if (level > 2)
    level = 2;
  g_level.store(level, std::memory_order_relaxed);
  return level;
}

inline const char* BuildId()
{
  static char id[80] = {};
  if (id[0] != '\0')
    return id;
  if (const char* env = std::getenv("PS4_DIAG_BUILD"))
  {
    std::snprintf(id, sizeof(id), "%s", env);
    return id;
  }
  std::snprintf(id, sizeof(id), "%s %s", __DATE__, __TIME__);
  return id;
}

inline void RingWrite(const char* data, size_t length)
{
  while (g_ringLock.test_and_set(std::memory_order_acquire))
  {
  }
  size_t pos = g_ringPos.load(std::memory_order_relaxed);
  const char* source = data;
  size_t remaining = length;
  while (remaining > 0)
  {
    const size_t chunk = remaining < (kRingBytes - pos) ? remaining : (kRingBytes - pos);
    std::memcpy(g_ring + pos, source, chunk);
    pos = (pos + chunk) % kRingBytes;
    source += chunk;
    remaining -= chunk;
  }
  g_ringPos.store(pos, std::memory_order_relaxed);
  g_ringLock.clear(std::memory_order_release);
}

inline void DumpRing(const char* path)
{
  const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0)
    return;
  const size_t pos = g_ringPos.load(std::memory_order_relaxed);
  if (pos < kRingBytes)
    (void)write(fd, g_ring + pos, kRingBytes - pos);
  if (pos > 0)
    (void)write(fd, g_ring, pos);
  close(fd);
}

/* Keep the diagnostic files bounded: a previous session is kept as
 * *.old.log so a crash can be compared with the boot that produced it. */
inline void RotateIfLarge(const char* path, const char* oldPath, off_t limit)
{
  struct stat st = {};
  if (stat(path, &st) == 0 && st.st_size > limit)
    (void)rename(path, oldPath);
}

inline void Init()
{
  bool expected = false;
  if (!g_inited.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
    return;
  const int level = Level();
  if (level <= 0)
    return;
  RotateIfLarge("/data/kodi-ps4/diag.log", "/data/kodi-ps4/diag.old.log", 32 * 1024 * 1024);
  g_fd = open("/data/kodi-ps4/diag.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
  if (g_fd < 0)
    return;
  char line[kLineBytes];
  const int length = std::snprintf(
      line, sizeof(line),
      "ts=%llu up=%llu seq=0 tid=0 cat=diag evt=session build=\"%s\" pid=%d level=%d "
      "ram-heap=%d ram-stats=%d bulk-auto=%d mem-canary=%d\n",
      static_cast<unsigned long long>(WallMs()), static_cast<unsigned long long>(UpMs()),
      BuildId(), static_cast<int>(getpid()), level,
      access("/data/kodi-ps4/ram-heap", F_OK) == 0 ? 1 : 0,
      access("/data/kodi-ps4/ram-stats", F_OK) == 0 ? 1 : 0,
      access("/data/kodi-ps4/bulk-auto", F_OK) == 0 ? 1 : 0,
      access("/data/kodi-ps4/mem-canary", F_OK) == 0 ? 1 : 0);
  if (length > 0)
    (void)write(g_fd, line, static_cast<size_t>(length));
}

/* Write one structured event.  Safe from any thread; uses write(2) so it does
 * not allocate and cannot recurse into operator new. */
inline void Line(const char* category, const char* format, ...)
{
  const int level = Level();
  if (level <= 0)
    return;
  Init();

  char message[448];
  va_list args;
  va_start(args, format);
  const int written = std::vsnprintf(message, sizeof(message), format, args);
  va_end(args);
  if (written <= 0)
    return;

  const uint64_t seq = g_seq.fetch_add(1, std::memory_order_relaxed);
  char line[kLineBytes];
  const int length = std::snprintf(
      line, sizeof(line), "ts=%llu up=%llu seq=%llu tid=%llx cat=%s %s\n",
      static_cast<unsigned long long>(WallMs()), static_cast<unsigned long long>(UpMs()),
      static_cast<unsigned long long>(seq), static_cast<unsigned long long>(ThreadId()),
      category, message);
  if (length <= 0)
    return;
  const size_t total =
      static_cast<size_t>(length) < sizeof(line) ? static_cast<size_t>(length) : sizeof(line) - 1;

  if (g_fd >= 0)
    (void)write(g_fd, line, total);
  if (level >= 2)
    RingWrite(line, total);
}

/* Ring-only variant for high-frequency ticks: keeps the crash context
 * without flooding diag.log. */
inline void LineRing(const char* category, const char* format, ...)
{
  if (Level() < 2)
    return;
  char message[448];
  va_list args;
  va_start(args, format);
  const int written = std::vsnprintf(message, sizeof(message), format, args);
  va_end(args);
  if (written <= 0)
    return;
  const uint64_t seq = g_seq.fetch_add(1, std::memory_order_relaxed);
  char line[kLineBytes];
  const int length = std::snprintf(
      line, sizeof(line), "ts=%llu up=%llu seq=%llu tid=%llx cat=%s %s\n",
      static_cast<unsigned long long>(WallMs()), static_cast<unsigned long long>(UpMs()),
      static_cast<unsigned long long>(seq), static_cast<unsigned long long>(ThreadId()),
      category, message);
  if (length > 0)
    RingWrite(line, static_cast<size_t>(length) < sizeof(line) ? static_cast<size_t>(length)
                                                               : sizeof(line) - 1);
}

inline void WriteOut(const char* text)
{
  const int fd = open("/data/kodi-ps4/diag-out.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0)
    return;
  char header[192];
  const int length = std::snprintf(header, sizeof(header), "ts=%llu up=%llu build=\"%s\" pid=%d\n",
                                   static_cast<unsigned long long>(WallMs()),
                                   static_cast<unsigned long long>(UpMs()), BuildId(),
                                   static_cast<int>(getpid()));
  if (length > 0)
    (void)write(fd, header, static_cast<size_t>(length));
  if (text && text[0] != '\0')
    (void)write(fd, text, std::strlen(text));
  close(fd);
}

inline bool ReadCommand(char* buffer, size_t size)
{
  const int fd = open("/data/kodi-ps4/diag-cmd.txt", O_RDONLY);
  if (fd < 0)
    return false;
  const ssize_t count = read(fd, buffer, size - 1);
  close(fd);
  if (count <= 0)
    return false;
  buffer[count] = '\0';
  char* end = buffer + count;
  while (end > buffer && (end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' '))
    *--end = '\0';
  return buffer[0] != '\0';
}

/* Polled from the memory-canary thread once per second.  The command string
 * is compared with the previous one so a file left on disk does not replay. */
inline void PollCommands()
{
  static char last[128] = {};
  char command[128] = {};
  if (!ReadCommand(command, sizeof(command)))
    return;
  if (std::strcmp(command, last) == 0)
    return;
  std::snprintf(last, sizeof(last), "%s", command);

  Line("diag", "evt=cmd text=\"%s\"", command);

  if (std::strcmp(command, "heap") == 0)
  {
    if (ps4_ram_log_stats)
      ps4_ram_log_stats("diag-cmd");
    WriteOut("ok: heap stats written to ram.log\n");
  }
  else if (std::strcmp(command, "tags") == 0)
  {
    if (ps4_ram_log_tags)
      ps4_ram_log_tags("diag-cmd");
    WriteOut("ok: tag stats written to ram.log\n");
  }
  else if (std::strcmp(command, "ring") == 0)
  {
    DumpRing("/data/kodi-ps4/diag-ring.txt");
    WriteOut("ok: ring written to diag-ring.txt\n");
  }
  else if (std::strcmp(command, "version") == 0)
  {
    char text[320];
    std::snprintf(text, sizeof(text),
                  "build=\"%s\" pid=%d uptime_ms=%llu level=%d\n"
                  "ram-heap=%d ram-stats=%d bulk-auto=%d mem-canary=%d diag=%d\n",
                  BuildId(), static_cast<int>(getpid()),
                  static_cast<unsigned long long>(UpMs()), Level(),
                  access("/data/kodi-ps4/ram-heap", F_OK) == 0 ? 1 : 0,
                  access("/data/kodi-ps4/ram-stats", F_OK) == 0 ? 1 : 0,
                  access("/data/kodi-ps4/bulk-auto", F_OK) == 0 ? 1 : 0,
                  access("/data/kodi-ps4/mem-canary", F_OK) == 0 ? 1 : 0,
                  access("/data/kodi-ps4/diag-level", F_OK) == 0 ? 1 : 0);
    WriteOut(text);
  }
  else
  {
    WriteOut("unknown command: use heap | tags | ring | version\n");
  }
}

} // namespace ps4diag

#else // PS4_DIAG

/* Release build: keep the same call sites and the clock helpers used by
 * runtime code, but compile out every file, ring and command channel. */
namespace ps4diag
{
inline constexpr int kRingBytes = 0;
inline constexpr int kLineBytes = 0;

inline uint64_t WallMs()
{
  struct timespec ts = {};
  if (clock_gettime(CLOCK_REALTIME, &ts) != 0)
    return 0;
  return static_cast<uint64_t>(ts.tv_sec) * 1000ULL +
         static_cast<uint64_t>(ts.tv_nsec) / 1000000ULL;
}

inline uint64_t UpMs()
{
  struct timespec ts = {};
  if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
    return 0;
  return static_cast<uint64_t>(ts.tv_sec) * 1000ULL +
         static_cast<uint64_t>(ts.tv_nsec) / 1000000ULL;
}

inline uint64_t ThreadId()
{
#if defined(__x86_64__) || defined(__i386__)
  return reinterpret_cast<uintptr_t>(__builtin_thread_pointer());
#else
  return static_cast<uint64_t>(getpid());
#endif
}

inline int Level()
{
  return 0;
}

inline void Init() {}
inline void Line(const char*, const char*, ...) {}
inline void LineRing(const char*, const char*, ...) {}
inline void WriteOut(const char*) {}
inline void DumpRing(const char*) {}
inline void PollCommands() {}
inline void RotateIfLarge(const char*, const char*, off_t) {}
} // namespace ps4diag

#endif // PS4_DIAG
