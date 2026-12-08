/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PS4KState.h"

#include "PS4Perf.h"

#if defined(__ORBIS__) && PS4_DIAG

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <pthread.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>

/* FreeBSD 9's kern.proc.all record (kinfo_proc, amd64).  The values are the
 * ones ps4-kit calibrates on the console; the first int of the sysctl result
 * is each record's own size. */
namespace
{
constexpr int kRecordPid = 72;
constexpr int kRecordTid = 600;
constexpr int kRecordName = 394;
constexpr int kRecordStat = 388;
constexpr int kRecordOnCpu = 392;
constexpr int kRecordLastCpu = 393;
constexpr int kRecordSleepMsg = 411;
constexpr int kRecordLockName = 438;
constexpr int kRecordSleepTime = 316;
constexpr int kRecordRuntime = 328;
constexpr int kRecordFlags = 376;
constexpr unsigned kLockBlock = 0x4;
constexpr size_t kBufferSize = 2 * 1024 * 1024;

extern "C" int pthread_getthreadid_np(void);

/* OpenOrbis' syscall() returns ENOSYS; ps4-kit issues the FreeBSD syscall
 * instruction directly.  sysctl(2) is not a libc wrapper on Orbis either. */
long RawSysctl(int* mib, unsigned int len, void* old, size_t* oldlen)
{
  register long r10 __asm__("r10") = reinterpret_cast<long>(oldlen);
  register long r8 __asm__("r8") = 0;
  register long r9 __asm__("r9") = 0;
  long rax = 202 /* SYS___sysctl */;
  long rdx = reinterpret_cast<long>(old);
  long rdi = reinterpret_cast<long>(mib);
  long rsi = len;
  unsigned char failed = 0;
  /* A FreeBSD system call's fast return restores none of r8-r11 (nor rcx). */
  __asm__ volatile("syscall\n\tsetc %1"
                   : "+a"(rax), "=qm"(failed), "+d"(rdx), "+r"(r10), "+r"(r8), "+r"(r9), "+D"(rdi),
                     "+S"(rsi)
                   :
                   : "rcx", "r11", "memory", "cc");
  return failed ? -rax : 0;
}

int ReadInt(const unsigned char* record, int offset)
{
  int value = 0;
  std::memcpy(&value, record + offset, sizeof(value));
  return value;
}

void CopyField(char* out, size_t size, const unsigned char* record, int offset, size_t field)
{
  if (size == 0)
    return;
  const size_t count = field < size - 1 ? field : size - 1;
  std::memcpy(out, record + offset, count);
  out[count] = '\0';
  for (size_t i = 0; i < count; ++i)
  {
    if (out[i] < 0x20 || out[i] > 0x7e)
      out[i] = '?';
  }
}

const char* StateName(unsigned char state)
{
  switch (state)
  {
    case 1:
      return "idle";
    case 2:
      return "run/ready";
    case 3:
      return "asleep";
    case 4:
      return "stopped";
    case 5:
      return "zombie";
    case 6:
      return "dead";
    case 7:
      return "on-lock";
    default:
      return "?";
  }
}

void WriteLine(int fd, const char* line, int length)
{
  if (fd >= 0 && length > 0)
    (void)write(fd, line, static_cast<size_t>(length));
}
} // namespace

namespace KODI::PLATFORM::PS4
{

void DumpKernelThreadStates(const char* path, const char* reason)
{
  if (path == nullptr)
    return;

  unsigned char* buffer = static_cast<unsigned char*>(std::malloc(kBufferSize));
  if (buffer == nullptr)
    return;

  int mib[3] = {1 /* CTL_KERN */, 14 /* KERN_PROC */, 0 /* KERN_PROC_ALL */};
  size_t length = kBufferSize;
  const long result = RawSysctl(mib, 3, buffer, &length);
  const int savedErrno = result != 0 ? static_cast<int>(-result) : 0;

  const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd >= 0)
  {
    char line[512];
    int used = std::snprintf(line, sizeof(line),
                             "# thread-state reason=%s pid=%d self_tid=%d sysctl=%ld errno=%d\n",
                             reason ? reason : "?", static_cast<int>(getpid()),
                             pthread_getthreadid_np(), result, savedErrno);
    WriteLine(fd, line, used);

    if (result != 0)
    {
      used = std::snprintf(line, sizeof(line), "# sysctl failed: %s\n", std::strerror(savedErrno));
      WriteLine(fd, line, used);
    }
    else
    {
      int recordSize = 0;
      if (length >= sizeof(recordSize))
        std::memcpy(&recordSize, buffer, sizeof(recordSize));

      if (recordSize < 1024 || recordSize > 4096)
      {
        used = std::snprintf(line, sizeof(line),
                             "# unexpected record size %d (bytes=%zu); no dump\n", recordSize,
                             length);
        WriteLine(fd, line, used);
      }
      else
      {
        const size_t count = length / static_cast<size_t>(recordSize);
        const int pid = static_cast<int>(getpid());
        const int selfTid = pthread_getthreadid_np();

        /* FreeBSD 9 layout check, without renaming the thread: the calling
         * thread must have its own record with our pid and lwpid.  If it is
         * not there, the offsets do not hold and the dump would be garbage. */
        const unsigned char* self = nullptr;
        for (size_t i = 0; i < count && self == nullptr; ++i)
        {
          const unsigned char* record = buffer + i * static_cast<size_t>(recordSize);
          if (ReadInt(record, kRecordPid) == pid && ReadInt(record, kRecordTid) == selfTid)
            self = record;
        }

        used = std::snprintf(line, sizeof(line),
                             "# records=%zu record_size=%d layout=%s\n", count, recordSize,
                             self != nullptr ? "confirmed" : "unconfirmed");
        WriteLine(fd, line, used);

        if (self == nullptr)
        {
          used = std::snprintf(
              line, sizeof(line),
              "# no record with pid=%d tid=%d at pid=%d/tid=%d: offsets do not match\n", pid,
              selfTid, kRecordPid, kRecordTid);
          WriteLine(fd, line, used);
          close(fd);
          std::free(buffer);
          return;
        }
        else
        {
          char selfName[24];
          CopyField(selfName, sizeof(selfName), self, kRecordName, 16);
          used = std::snprintf(line, sizeof(line),
                               "# layout holds: self name=%.16s stat=%d\n", selfName,
                               static_cast<int>(self[kRecordStat]));
          WriteLine(fd, line, used);
        }

        for (size_t i = 0; i < count; ++i)
        {
          const unsigned char* record = buffer + i * static_cast<size_t>(recordSize);
          if (ReadInt(record, kRecordPid) != pid)
            continue;

          const int tid = ReadInt(record, kRecordTid);
          char name[24];
          char sleepMsg[16];
          char lockName[16];
          CopyField(name, sizeof(name), record, kRecordName, 16);
          CopyField(sleepMsg, sizeof(sleepMsg), record, kRecordSleepMsg, 8);
          CopyField(lockName, sizeof(lockName), record, kRecordLockName, 8);

          const int stat = record[kRecordStat];
          const int oncpu = record[kRecordOnCpu];
          const int lastcpu = record[kRecordLastCpu];
          const int sleepTime = ReadInt(record, kRecordSleepTime);
          unsigned long long runtime = 0;
          std::memcpy(&runtime, record + kRecordRuntime, sizeof(runtime));
          int flags = 0;
          std::memcpy(&flags, record + kRecordFlags, sizeof(flags));
          const bool onLock = stat == 7 || (flags & kLockBlock) != 0;

          used = std::snprintf(
              line, sizeof(line),
              "tid=%d%s name=%.16s stat=%d(%s) oncpu=%d lastcpu=%d sleep=%ds "
              "wmesg=%.8s lock=%.8s on_lock=%d runtime_us=%llu\n",
              tid, tid == selfTid ? " self" : "", name, stat, StateName(stat), oncpu, lastcpu,
              sleepTime, sleepMsg, lockName, onLock ? 1 : 0, runtime);
          WriteLine(fd, line, used);
        }
      }
    }
    close(fd);
  }

  std::free(buffer);
}


namespace
{
uint64_t NowUs()
{
  timeval tv{};
  gettimeofday(&tv, nullptr);
  return static_cast<uint64_t>(tv.tv_sec) * 1000000ULL + static_cast<uint64_t>(tv.tv_usec);
}

uint64_t MonoUs()
{
  timespec ts{};
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<uint64_t>(ts.tv_sec) * 1000000ULL +
         static_cast<uint64_t>(ts.tv_nsec) / 1000ULL;
}

void WriteSleepResult(int fd, const char* name, uint64_t reqUs, uint64_t wallUs, uint64_t monoUs,
                      long rc, int err)
{
  char line[192];
  const int length = std::snprintf(line, sizeof(line),
                                   "%s req_us=%llu wall_us=%llu mono_us=%llu rc=%ld errno=%d\n",
                                   name, static_cast<unsigned long long>(reqUs),
                                   static_cast<unsigned long long>(wallUs),
                                   static_cast<unsigned long long>(monoUs), rc, err);
  if (length > 0)
    (void)write(fd, line, static_cast<size_t>(length));
}

void MaybeRunSleepTest()
{
  constexpr const char* kMarker = "/data/kodi-ps4/sleep-test";
  if (access(kMarker, F_OK) != 0)
    return;

  (void)unlink(kMarker);
  const int fd = open("/data/kodi-ps4/sleep-test.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0)
    return;

  constexpr uint64_t kReqUs = 10000; // 10 ms: if the timer scales, it is visible
  timespec ts{};
  ts.tv_sec = 0;
  ts.tv_nsec = static_cast<long>(kReqUs * 1000ULL);
  timeval tv{};
  tv.tv_sec = 0;
  tv.tv_usec = static_cast<suseconds_t>(kReqUs);

  {
    const uint64_t wall = NowUs();
    const uint64_t mono = MonoUs();
    errno = 0;
    const long rc = nanosleep(&ts, nullptr);
    WriteSleepResult(fd, "nanosleep", kReqUs, NowUs() - wall, MonoUs() - mono, rc, errno);
  }
  {
    const uint64_t wall = NowUs();
    const uint64_t mono = MonoUs();
    errno = 0;
    const long rc = usleep(static_cast<useconds_t>(kReqUs));
    WriteSleepResult(fd, "usleep", kReqUs, NowUs() - wall, MonoUs() - mono, rc, errno);
  }
  {
    const uint64_t wall = NowUs();
    const uint64_t mono = MonoUs();
    errno = 0;
    const long rc = select(0, nullptr, nullptr, nullptr, &tv);
    WriteSleepResult(fd, "select", kReqUs, NowUs() - wall, MonoUs() - mono, rc, errno);
  }
  {
    const uint64_t wall = NowUs();
    const uint64_t mono = MonoUs();
    errno = 0;
    const long rc = clock_nanosleep(CLOCK_MONOTONIC, 0, &ts, nullptr);
    WriteSleepResult(fd, "clock_nanosleep", kReqUs, NowUs() - wall, MonoUs() - mono, rc, errno);
  }
  {
    timespec absolute = {};
    clock_gettime(CLOCK_MONOTONIC, &absolute);
    absolute.tv_nsec += static_cast<long>(kReqUs * 1000ULL);
    while (absolute.tv_nsec >= 1000000000L)
    {
      absolute.tv_nsec -= 1000000000L;
      ++absolute.tv_sec;
    }
    const uint64_t wall = NowUs();
    const uint64_t mono = MonoUs();
    errno = 0;
    const long rc = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &absolute, nullptr);
    WriteSleepResult(fd, "clock_nanosleep_abs", kReqUs, NowUs() - wall, MonoUs() - mono, rc, errno);
  }
  {
    const uint64_t wall = NowUs();
    const uint64_t mono = MonoUs();
    volatile uint64_t spins = 0;
    while (MonoUs() - mono < kReqUs)
      spins = spins + 1;
    WriteSleepResult(fd, "busy", kReqUs, NowUs() - wall, MonoUs() - mono, 0, 0);
  }

  close(fd);
}
} // namespace

void MaybeDumpPerf()
{
  constexpr const char* kMarker = "/data/kodi-ps4/perf-dump";
  if (access(kMarker, F_OK) != 0)
    return;

  (void)unlink(kMarker);
  PS4PerfDump();
}

void MaybeDumpKernelThreadStates()
{
  constexpr const char* kMarker = "/data/kodi-ps4/thread-dump";
  if (access(kMarker, F_OK) != 0)
    return;

  (void)unlink(kMarker);
  DumpKernelThreadStates("/data/kodi-ps4/thread-state.log", "manual");
}

namespace
{
void* KernelStateWatch(void*)
{
  for (;;)
  {
    MaybeDumpKernelThreadStates();
    MaybeDumpPerf();
    MaybeRunSleepTest();
    usleep(1000000);
  }
  return nullptr;
}
} // namespace

void StartKernelStateWatcher()
{
  static bool started = false;
  if (started)
    return;
  started = true;

  pthread_attr_t attr;
  pthread_t thread;
  if (pthread_attr_init(&attr) == 0)
  {
    (void)pthread_attr_setstacksize(&attr, 512 * 1024);
    if (pthread_create(&thread, &attr, KernelStateWatch, nullptr) == 0)
      (void)pthread_detach(thread);
    (void)pthread_attr_destroy(&attr);
  }
}

} // namespace KODI::PLATFORM::PS4

#else

namespace KODI::PLATFORM::PS4
{
void DumpKernelThreadStates(const char*, const char*) {}
void MaybeDumpKernelThreadStates() {}
void StartKernelStateWatcher() {}
} // namespace KODI::PLATFORM::PS4

#endif // defined(__ORBIS__) && PS4_DIAG
