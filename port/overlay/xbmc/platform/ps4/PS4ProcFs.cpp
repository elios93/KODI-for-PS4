/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PS4ProcFs.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace ps4procfs
{
namespace
{

std::string Normalize(const char* path)
{
  std::string out;
  if (path == nullptr)
    return out;
  bool lastWasSlash = false;
  for (const char* p = path; *p != '\0'; ++p)
  {
    if (*p == '/')
    {
      if (lastWasSlash)
        continue;
      lastWasSlash = true;
    }
    else
    {
      lastWasSlash = false;
    }
    out.push_back(*p);
  }
  while (out.size() > 1 && out.back() == '/')
    out.pop_back();
  return out;
}

FileKind SelfFile(const std::string& rest)
{
  if (rest == "status")
    return FileKind::SelfStatus;
  if (rest == "stat")
    return FileKind::SelfStat;
  if (rest == "statm")
    return FileKind::SelfStatm;
  if (rest == "cmdline")
    return FileKind::SelfCmdline;
  return FileKind::None;
}

uint64_t KiB(uint64_t bytes)
{
  return bytes / 1024;
}

uint32_t ClampCpu(uint32_t ncpu)
{
  if (ncpu == 0)
    return 1;
  return std::min<uint32_t>(ncpu, 64);
}

uint64_t ClampCount(uint64_t count)
{
  return count == 0 ? 1 : count;
}

std::string Sanitize(const std::string& text, const char* fallback)
{
  std::string out;
  out.reserve(text.size());
  for (unsigned char c : text)
  {
    if (c == '\0')
      break;
    out.push_back(c < 0x20 || c > 0x7e || c == '(' || c == ')' ? '?' : static_cast<char>(c));
  }
  while (!out.empty() && out.back() == ' ')
    out.pop_back();
  return out.empty() ? std::string(fallback) : out;
}

void Appendf(std::string& out, const char* format, ...)
{
  char buffer[512];
  va_list args;
  va_start(args, format);
  const int length = std::vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  if (length <= 0)
    return;
  const size_t used =
      static_cast<size_t>(length) < sizeof(buffer) ? static_cast<size_t>(length) : sizeof(buffer) - 1;
  out.append(buffer, used);
}

int32_t ReadInt32(const unsigned char* data, int offset)
{
  int32_t value = 0;
  std::memcpy(&value, data + offset, sizeof(value));
  return value;
}

} // namespace

FileKind Classify(const char* path, int selfPid)
{
  // Fast reject without allocating: open/stat/access are called all over
  // the runtime, and only /proc paths can be synthetic.
  if (path == nullptr || path[0] != '/' || std::strncmp(path, "/proc", 5) != 0 ||
      (path[5] != '/' && path[5] != '\0'))
    return FileKind::None;
  const std::string normalized = Normalize(path);
  if (normalized.empty() || normalized[0] != '/')
    return FileKind::None;
  if (normalized == "/proc")
    return FileKind::ProcDir;
  if (normalized == "/proc/self")
    return FileKind::SelfDir;

  if (normalized == "/proc/meminfo")
    return FileKind::MemInfo;
  if (normalized == "/proc/cpuinfo")
    return FileKind::CpuInfo;
  if (normalized == "/proc/stat")
    return FileKind::Stat;
  if (normalized == "/proc/uptime")
    return FileKind::Uptime;
  if (normalized == "/proc/loadavg")
    return FileKind::LoadAvg;

  const std::string selfPrefix = "/proc/self/";
  if (normalized.rfind(selfPrefix, 0) == 0)
    return SelfFile(normalized.substr(selfPrefix.size()));

  const std::string procPrefix = "/proc/";
  if (normalized.rfind(procPrefix, 0) == 0)
  {
    const size_t slash = normalized.find('/', procPrefix.size());
    const std::string pidText =
        slash == std::string::npos ? normalized.substr(procPrefix.size())
                                    : normalized.substr(procPrefix.size(), slash - procPrefix.size());
    if (pidText.empty() || pidText.size() > 6)
      return FileKind::None;
    int pid = 0;
    for (char c : pidText)
    {
      if (c < '0' || c > '9')
        return FileKind::None;
      pid = pid * 10 + (c - '0');
    }
    if (pid != selfPid || selfPid <= 0)
      return FileKind::None;
    if (slash == std::string::npos)
      return FileKind::SelfDir;
    return SelfFile(normalized.substr(slash + 1));
  }
  return FileKind::None;
}

char LinuxStateChar(int freebsdStat)
{
  switch (freebsdStat)
  {
    case 2: // run/ready
      return 'R';
    case 4: // stopped
      return 'T';
    case 5: // zombie
      return 'Z';
    case 6: // dead
      return 'X';
    default: // idle(1), asleep(3), on-lock(7), unknown
      return 'S';
  }
}

bool ParseProcRecord(const unsigned char* data, std::size_t len, int pid, int* ppid, int* state,
                     std::string& comm)
{
  if (data == nullptr || ppid == nullptr || state == nullptr || pid <= 0)
    return false;
  if (len < 410)
    return false;
  const int32_t recordSize = ReadInt32(data, 0);
  if (recordSize < 1024 || recordSize > 4096)
    return false;
  if (static_cast<size_t>(recordSize) > len)
    return false;
  if (ReadInt32(data, 72) != pid)
    return false;

  *ppid = ReadInt32(data, 76);
  *state = data[388];
  comm.clear();
  for (int i = 0; i < 16; ++i)
  {
    const unsigned char c = data[394 + i];
    if (c == '\0')
      break;
    comm.push_back(c < 0x20 || c > 0x7e ? '?' : static_cast<char>(c));
  }
  return true;
}

bool Build(FileKind kind, const Snapshot& snap, std::string& out)
{
  out.clear();
  const uint64_t pageSize = snap.pageSize != 0 ? snap.pageSize : 16384;
  const uint32_t ncpu = ClampCpu(snap.ncpu);
  const uint64_t rssPages = snap.rssPeakBytes / pageSize;
  const std::string comm = Sanitize(snap.comm, "eboot.bin");

  switch (kind)
  {
    case FileKind::MemInfo:
    {
      const uint64_t total = snap.physMemBytes != 0 ? snap.physMemBytes : snap.directAvailBytes;
      const uint64_t freeBytes = std::min(snap.directAvailBytes, total);
      Appendf(out, "%-16s%llu kB\n", "MemTotal:", static_cast<unsigned long long>(KiB(total)));
      Appendf(out, "%-16s%llu kB\n", "MemFree:", static_cast<unsigned long long>(KiB(freeBytes)));
      Appendf(out, "%-16s%llu kB\n", "MemAvailable:", static_cast<unsigned long long>(KiB(freeBytes)));
      Appendf(out, "%-16s%llu kB\n", "Buffers:", 0ULL);
      Appendf(out, "%-16s%llu kB\n", "Cached:", 0ULL);
      Appendf(out, "%-16s%llu kB\n", "SwapCached:", 0ULL);
      Appendf(out, "%-16s%llu kB\n", "SwapTotal:", 0ULL);
      Appendf(out, "%-16s%llu kB\n", "SwapFree:", 0ULL);
      Appendf(out, "%-16s%llu kB\n", "Shmem:", 0ULL);
      return true;
    }

    case FileKind::CpuInfo:
    {
      const std::string model = Sanitize(snap.model, "X86_64");
      for (uint32_t cpu = 0; cpu < ncpu; ++cpu)
      {
        Appendf(out, "processor\t: %u\n", cpu);
        Appendf(out, "model name\t: %s\n", model.c_str());
        if (snap.freqMhz != 0)
          Appendf(out, "cpu MHz\t\t: %.3f\n", static_cast<double>(snap.freqMhz));
        out.push_back('\n');
      }
      return true;
    }

    case FileKind::Stat:
    {
      out += "cpu  0 0 0 0 0 0 0 0\n";
      for (uint32_t cpu = 0; cpu < ncpu; ++cpu)
        Appendf(out, "cpu%u 0 0 0 0 0 0 0 0\n", cpu);
      out += "intr 0\nctxt 0\n";
      Appendf(out, "btime %llu\n", static_cast<unsigned long long>(snap.bootTimeSec));
      Appendf(out, "processes %llu\n", static_cast<unsigned long long>(ClampCount(snap.processCount)));
      out += "procs_running 1\nprocs_blocked 0\n";
      return true;
    }

    case FileKind::Uptime:
    {
      const uint64_t up = snap.nowSec >= snap.bootTimeSec ? snap.nowSec - snap.bootTimeSec : 0;
      Appendf(out, "%llu.00 0.00\n", static_cast<unsigned long long>(up));
      return true;
    }

    case FileKind::LoadAvg:
    {
      Appendf(out, "%.2f %.2f %.2f 1/%llu %d\n", snap.loadavg[0], snap.loadavg[1], snap.loadavg[2],
              static_cast<unsigned long long>(ClampCount(snap.processCount)), snap.pid);
      return true;
    }

    case FileKind::SelfStatus:
    {
      Appendf(out, "Name:\t%s\n", comm.c_str());
      Appendf(out, "State:\t%c (%s)\n", LinuxStateChar(snap.procState), comm.c_str());
      Appendf(out, "Tgid:\t%d\n", snap.pid);
      out += "Ngid:\t0\n";
      Appendf(out, "Pid:\t%d\n", snap.pid);
      Appendf(out, "PPid:\t%d\n", snap.ppid);
      Appendf(out, "Uid:\t%d\t%d\t%d\t%d\n", snap.uid, snap.uid, snap.uid, snap.uid);
      Appendf(out, "Gid:\t%d\t%d\t%d\t%d\n", snap.gid, snap.gid, snap.gid, snap.gid);
      Appendf(out, "VmRSS:\t %llu kB\n", static_cast<unsigned long long>(KiB(snap.rssPeakBytes)));
      return true;
    }

    case FileKind::SelfStat:
    {
      std::string fields[52];
      fields[0] = std::to_string(snap.pid);
      fields[1] = "(" + comm + ")";
      fields[2] = std::string(1, LinuxStateChar(snap.procState));
      fields[3] = std::to_string(snap.ppid);
      fields[7] = "-1";
      fields[22] = std::to_string(snap.rssPeakBytes);
      fields[23] = std::to_string(rssPages);
      for (int i = 0; i < 52; ++i)
      {
        if (i != 0)
          out.push_back(' ');
        out += fields[i].empty() ? "0" : fields[i];
      }
      out.push_back('\n');
      return true;
    }

    case FileKind::SelfStatm:
    {
      Appendf(out, "%llu %llu 0 0 0 0 0\n", static_cast<unsigned long long>(rssPages),
              static_cast<unsigned long long>(rssPages));
      return true;
    }

    case FileKind::SelfCmdline:
      return true;

    case FileKind::None:
    case FileKind::ProcDir:
    case FileKind::SelfDir:
      return false;
  }
  return false;
}

} // namespace ps4procfs

#if defined(__ORBIS__)

#include "PS4Runtime.h"
#include "utils/MemUtils.h"
#include "utils/log.h"

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <dirent.h>
#include <map>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <pthread.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

#include <orbis/libkernel.h>

extern "C" int __wrap_sysctl(const int* mib, unsigned int len, void* oldp, size_t* oldlenp,
                             const void* newp, std::size_t newlen);

namespace
{

template <typename T>
bool SysctlValue(const char* name, T& value)
{
  size_t length = sizeof(value);
  value = T{};
  return PS4SysctlByName(name, &value, &length, nullptr, 0) == 0 && length == sizeof(value);
}

/* FreeBSD vm.loadavg: fixpt_t (scaled long) averages plus the scale. */
struct LoadAvgValue
{
  int64_t ldavg[3];
  int64_t fscale;
};

struct BootTimeValue
{
  int64_t sec;
  int64_t usec;
};

void FillProcRecordInfo(ps4procfs::Snapshot& snap)
{
  // First try the single-process node; fall back to scanning kern.proc.all
  // for our pid.  Either way ParseProcRecord validates the record before
  // any field is trusted.
  unsigned char buffer[4096];
  size_t length = sizeof(buffer);
  char name[64];
  std::snprintf(name, sizeof(name), "kern.proc.pid.%d", snap.pid);
  int ppid = 0;
  int state = 0;
  std::string comm;
  if (PS4SysctlByName(name, buffer, &length, nullptr, 0) == 0 &&
      ps4procfs::ParseProcRecord(buffer, length, snap.pid, &ppid, &state, comm))
  {
    snap.ppid = ppid;
    snap.procState = state;
    snap.comm = comm;
    return;
  }

  constexpr size_t kAllSize = 2 * 1024 * 1024;
  unsigned char* all = static_cast<unsigned char*>(std::malloc(kAllSize));
  if (all == nullptr)
    return;
  length = kAllSize;
  const int mib[3] = {1 /* CTL_KERN */, 14 /* KERN_PROC */, 0 /* KERN_PROC_ALL */};
  if (__wrap_sysctl(mib, 3, all, &length, nullptr, 0) == 0 && length >= 4)
  {
    int32_t recordSize = 0;
    std::memcpy(&recordSize, all, sizeof(recordSize));
    if (recordSize >= 1024 && recordSize <= 4096)
    {
      const size_t count = length / static_cast<size_t>(recordSize);
      int seen[1024];
      size_t seenCount = 0;
      bool filled = false;
      for (size_t i = 0; i < count; ++i)
      {
        const unsigned char* rec = all + i * static_cast<size_t>(recordSize);
        int recPid = 0;
        std::memcpy(&recPid, rec + 72, sizeof(recPid));
        if (recPid > 0 && seenCount < sizeof(seen) / sizeof(seen[0]))
        {
          bool known = false;
          for (size_t j = 0; j < seenCount && !known; ++j)
            known = seen[j] == recPid;
          if (!known)
            seen[seenCount++] = recPid;
        }
        if (filled || recPid != snap.pid)
          continue;
        if (!ps4procfs::ParseProcRecord(rec, static_cast<size_t>(recordSize), snap.pid, &ppid,
                                        &state, comm))
          continue;
        // Prefer the main-thread record (tid == pid) for ppid/state;
        // kern.proc.all records are per-thread, so the first pid match
        // may be an arbitrary worker thread.
        int recTid = 0;
        if (static_cast<size_t>(recordSize) > 604)
          std::memcpy(&recTid, rec + 600, sizeof(recTid));
        snap.ppid = ppid;
        snap.procState = state;
        snap.comm = comm;
        filled = recTid == snap.pid;
      }
      if (seenCount > 0)
        snap.processCount = seenCount;
    }
  }
  std::free(all);
}

uint64_t ProcessCount()
{
  static const uint64_t cached = [] {
    size_t totalBytes = 0;
    if (PS4SysctlByName("kern.proc.all", nullptr, &totalBytes, nullptr, 0) != 0 || totalBytes == 0)
      return uint64_t{0};
    int32_t recordSize = 0;
    size_t firstLen = sizeof(recordSize);
    if (PS4SysctlByName("kern.proc.all", &recordSize, &firstLen, nullptr, 0) != 0 ||
        recordSize < 1024 || recordSize > 4096)
      return uint64_t{0};
    return static_cast<uint64_t>(totalBytes / static_cast<size_t>(recordSize));
  }();
  return cached;
}

ps4procfs::Snapshot GatherSnapshot()
{
  ps4procfs::Snapshot snap;
  snap.pid = static_cast<int>(getpid());
  snap.uid = static_cast<int>(getuid());
  snap.gid = static_cast<int>(getgid());

  const long pagesize = sysconf(_SC_PAGESIZE);
  if (pagesize > 0)
    snap.pageSize = static_cast<uint64_t>(pagesize);
  const long ncpu = sysconf(_SC_NPROCESSORS_ONLN);
  if (ncpu > 0)
    snap.ncpu = static_cast<uint32_t>(ncpu);

  uint64_t physmem = 0;
  if (SysctlValue<uint64_t>("hw.physmem", physmem) && physmem != 0)
    snap.physMemBytes = physmem;
  else
    snap.physMemBytes = sceKernelGetDirectMemorySize();
  snap.directAvailBytes = KODI::MEMORY::GetAvailableDirectMemorySize();

  uint32_t freq = 0;
  if (SysctlValue<uint32_t>("dev.cpu.0.freq", freq) && freq >= 1 && freq <= 10000)
    snap.freqMhz = freq;

  char model[256] = {};
  size_t modelLen = sizeof(model) - 1;
  if (PS4SysctlByName("hw.model", model, &modelLen, nullptr, 0) == 0)
  {
    model[sizeof(model) - 1] = '\0';
    snap.model = model;
  }

  snap.nowSec = static_cast<uint64_t>(time(nullptr));
  BootTimeValue boot{};
  if (SysctlValue<BootTimeValue>("kern.boottime", boot) && boot.sec > 0)
  {
    snap.bootTimeSec = static_cast<uint64_t>(boot.sec);
  }
  else
  {
    struct timespec up {};
    snap.bootTimeSec = snap.nowSec;
    if (clock_gettime(CLOCK_MONOTONIC, &up) == 0 && up.tv_sec > 0 &&
        static_cast<uint64_t>(up.tv_sec) < snap.nowSec)
      snap.bootTimeSec = snap.nowSec - static_cast<uint64_t>(up.tv_sec);
  }

  LoadAvgValue load{};
  if (SysctlValue<LoadAvgValue>("vm.loadavg", load) && load.fscale > 0 && load.fscale <= (1LL << 30))
  {
    for (int i = 0; i < 3; ++i)
    {
      const double value = static_cast<double>(load.ldavg[i]) / static_cast<double>(load.fscale);
      snap.loadavg[i] = value >= 0.0 && value < 10000.0 ? value : 0.0;
    }
  }

  struct rusage usage {};
  if (getrusage(RUSAGE_SELF, &usage) == 0 && usage.ru_maxrss > 0)
    snap.rssPeakBytes = static_cast<uint64_t>(usage.ru_maxrss) * 1024ULL;

  snap.processCount = ProcessCount();
  FillProcRecordInfo(snap);
  // The record name is a per-thread name; the process name on PS4 is the
  // title executable.
  snap.comm = "eboot.bin";
  return snap;
}

// In-place rewrite, deliberately not tmp+rename: the sandbox root
// filesystem allocates a block per file and leaks blocks on rename over
// an existing destination (observed ENOSPC after a few refresh cycles
// of the tmp+rename version).  Rewriting the same inode costs no new
// blocks; changes are skipped by the caller-side cache, so steady state
// writes nothing most cycles.  No O_TRUNC up front: the content is
// written from offset 0 and the file truncated afterwards, so a failed
// write leaves the previous content instead of an empty file.
bool WriteFileInPlace(const char* dir, const char* name, const std::string& content)
{
  char dst[256];
  const int dstLen = std::snprintf(dst, sizeof(dst), "%s/%s", dir, name);
  if (dstLen < 0 || dstLen >= static_cast<int>(sizeof(dst)))
    return false;
  const int fd = open(dst, O_WRONLY | O_CREAT, 0644);
  if (fd < 0)
    return false;
  size_t written = 0;
  bool ok = true;
  while (written < content.size())
  {
    const ssize_t count = write(fd, content.data() + written, content.size() - written);
    if (count < 0)
    {
      if (errno == EINTR)
        continue;
      ok = false;
      break;
    }
    written += static_cast<size_t>(count);
  }
  if (ok && ftruncate(fd, static_cast<off_t>(content.size())) != 0)
    ok = false;
  if (close(fd) != 0)
    ok = false;
  return ok;
}

// Remove the tree Init created (best effort).  Used when the sandbox
// root filesystem cannot actually hold the files (ENOSPC from quota
// leaked by earlier builds): absent /proc (the pre-feature behaviour)
// is better than empty files that parsers misread as valid.
void CleanupTree(const char* pidDir)
{
  const char* dirs[] = {"/proc/self", pidDir, "/proc"};
  char path[256];
  for (const char* dir : dirs)
  {
    DIR* handle = opendir(dir);
    if (handle == nullptr)
      continue;
    while (struct dirent* entry = readdir(handle))
    {
      if (entry->d_name[0] == '.' && entry->d_name[1] == '\0')
        continue;
      if (entry->d_name[0] == '.' && entry->d_name[1] == '.' && entry->d_name[2] == '\0')
        continue;
      if (std::strcmp(dir, "/proc") == 0 &&
          (std::strcmp(entry->d_name, "self") == 0 ||
           (entry->d_name[0] >= '0' && entry->d_name[0] <= '9')))
        continue; // subdirectories, handled below
      std::snprintf(path, sizeof(path), "%s/%s", dir, entry->d_name);
      (void)unlink(path);
    }
    closedir(handle);
  }
  (void)rmdir(pidDir);
  (void)rmdir("/proc/self");
  (void)rmdir("/proc");
}

bool Refresh(const ps4procfs::Snapshot& snap, std::map<std::string, std::string>& lastWritten)
{
  struct Item
  {
    ps4procfs::FileKind kind;
    const char* name;
  };
  static constexpr Item kTopLevel[] = {
      {ps4procfs::FileKind::MemInfo, "meminfo"}, {ps4procfs::FileKind::CpuInfo, "cpuinfo"},
      {ps4procfs::FileKind::Stat, "stat"}, {ps4procfs::FileKind::Uptime, "uptime"},
      {ps4procfs::FileKind::LoadAvg, "loadavg"},
  };
  static constexpr Item kSelf[] = {
      {ps4procfs::FileKind::SelfStatus, "status"},
      {ps4procfs::FileKind::SelfStat, "stat"},
      {ps4procfs::FileKind::SelfStatm, "statm"},
      {ps4procfs::FileKind::SelfCmdline, "cmdline"},
  };

  bool any = false;
  std::string content;
  const auto emit = [&](const char* dir, ps4procfs::FileKind kind, const char* name) {
    content.clear();
    if (!ps4procfs::Build(kind, snap, content))
      return;
    char key[256];
    const int keyLen = std::snprintf(key, sizeof(key), "%s/%s", dir, name);
    if (keyLen < 0 || keyLen >= static_cast<int>(sizeof(key)))
      return;
    const auto it = lastWritten.find(key);
    if (it != lastWritten.end() && it->second == content)
      return;
    if (WriteFileInPlace(dir, name, content))
    {
      lastWritten[key] = content;
      any = true;
    }
  };
  for (const Item& item : kTopLevel)
    emit("/proc", item.kind, item.name);
  char pidDir[64];
  std::snprintf(pidDir, sizeof(pidDir), "/proc/%d", snap.pid);
  const char* selfDirs[] = {"/proc/self", pidDir};
  for (const char* dir : selfDirs)
    for (const Item& item : kSelf)
      emit(dir, item.kind, item.name);
  return any;
}

void* RefreshThread(void*)
{
  std::map<std::string, std::string> lastWritten;
  for (;;)
  {
    struct timespec ts = {10, 0};
    nanosleep(&ts, nullptr);
    (void)Refresh(GatherSnapshot(), lastWritten);
  }
  return nullptr;
}

} // namespace

namespace ps4procfs
{

static void InitSync()
{
  static std::atomic<bool> started{false};
  if (started.exchange(true))
    return;
  if (access("/data/kodi-ps4/procfs-off", F_OK) == 0)
  {
    CLog::Log(LOGINFO, "PS4PROCFS disabled by /data/kodi-ps4/procfs-off marker");
    return;
  }
  const int pid = static_cast<int>(getpid());
  char pidDir[64];
  std::snprintf(pidDir, sizeof(pidDir), "/proc/%d", pid);
  const char* dirs[] = {"/proc", "/proc/self", pidDir};
  for (const char* dir : dirs)
  {
    // 0755, not 0555: the owner must be able to create the files inside.
    // chmod also repairs trees an earlier build left read-only.
    if (mkdir(dir, 0755) != 0 && errno != EEXIST)
    {
      CLog::Log(LOGERROR, "PS4PROCFS mkdir {} failed errno={}", dir, errno);
      return;
    }
    (void)chmod(dir, 0755);
  }
  // Reclaim blocks from trees previous launches left behind: the sandbox
  // root filesystem is tiny and allocates a block per file.  Stale pid
  // directories and leftover tmp files from the rename-based version go.
  {
    static constexpr const char* kNames[] = {"status", "stat", "statm", "cmdline",
                                             ".kn.status.tmp", ".kn.stat.tmp", ".kn.statm.tmp",
                                             ".kn.cmdline.tmp", ".kn.meminfo.tmp", ".kn.cpuinfo.tmp",
                                             ".kn.uptime.tmp", ".kn.loadavg.tmp"};
    if (DIR* proc = opendir("/proc"))
    {
      while (struct dirent* entry = readdir(proc))
      {
        char* end = nullptr;
        const long value = std::strtol(entry->d_name, &end, 10);
        if (end == entry->d_name || *end != '\0' || value == pid || value <= 0)
          continue;
        char path[256];
        for (const char* name : kNames)
        {
          std::snprintf(path, sizeof(path), "/proc/%s/%s", entry->d_name, name);
          (void)unlink(path);
        }
      }
      closedir(proc);
    }
    const char* dirs2[] = {"/proc", "/proc/self", pidDir};
    char path[256];
    for (const char* dir : dirs2)
    {
      for (const char* name : kNames)
      {
        std::snprintf(path, sizeof(path), "%s/%s", dir, name);
        if (name[0] == '.')
          (void)unlink(path);
      }
    }
    if (DIR* proc = opendir("/proc"))
    {
      while (struct dirent* entry = readdir(proc))
      {
        char* end = nullptr;
        const long value = std::strtol(entry->d_name, &end, 10);
        if (end == entry->d_name || *end != '\0' || value == pid || value <= 0)
          continue;
        std::snprintf(path, sizeof(path), "/proc/%s", entry->d_name);
        (void)rmdir(path);
      }
      closedir(proc);
    }
  }
  // Probe writability before rendering: on a sandbox whose root quota
  // was already exhausted by leaked blocks from earlier builds, file
  // creation succeeds but writes fail ENOSPC, leaving empty files.
  // Detect that here, clean the tree up, and stay absent instead.
  {
    int probeErrno = 0;
    const int fd = open("/proc/.kn.probe", O_WRONLY | O_CREAT, 0644);
    bool probeOk = false;
    if (fd >= 0)
    {
      probeOk = write(fd, "x\n", 2) == 2;
      if (close(fd) != 0)
        probeOk = false;
      probeErrno = errno;
    }
    else
    {
      probeErrno = errno;
    }
    (void)unlink("/proc/.kn.probe");
    if (!probeOk)
    {
      CleanupTree(pidDir);
      CLog::Log(LOGERROR,
                "PS4PROCFS disabled: /proc not writable errno={} (sandbox quota exhausted?); "
                "tree removed, /proc absent as before",
                probeErrno);
      return;
    }
  }
  std::map<std::string, std::string> lastWritten;
  if (!Refresh(GatherSnapshot(), lastWritten))
  {
    CleanupTree(pidDir);
    CLog::Log(LOGERROR, "PS4PROCFS initial render failed; tree removed, /proc absent");
    return;
  }
  CLog::Log(LOGINFO, "PS4PROCFS ready pid={} (meminfo cpuinfo stat uptime loadavg self)", pid);

  pthread_attr_t attr;
  pthread_t thread;
  if (pthread_attr_init(&attr) != 0)
    return;
  (void)pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
  (void)pthread_attr_setstacksize(&attr, 256 * 1024);
  if (pthread_create(&thread, &attr, RefreshThread, nullptr) != 0)
    CLog::Log(LOGERROR, "PS4PROCFS refresh thread failed; files are a boot snapshot");
  pthread_attr_destroy(&attr);
}

void Init()
{
  /* systemd-style activation: /proc is created off the critical path;
   * early readers tolerate ENOENT exactly as before KERN-01 existed.
   * Falls back to synchronous creation if the thread cannot spawn. */
  static std::atomic<bool> spawned{false};
  if (spawned.exchange(true))
    return;
  pthread_attr_t attr;
  pthread_t thread;
  if (pthread_attr_init(&attr) != 0)
  {
    InitSync();
    return;
  }
  (void)pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
  (void)pthread_attr_setstacksize(&attr, 256 * 1024);
  if (pthread_create(&thread, &attr,
                     [](void*) -> void* {
                       InitSync();
                       return nullptr;
                     },
                     nullptr) != 0)
    InitSync();
  pthread_attr_destroy(&attr);
}

} // namespace ps4procfs

#endif // defined(__ORBIS__)
