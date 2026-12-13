// Host test for the PS4 /proc synthesis layer (KERN-01).
// The builders are pure: they render Linux-format /proc files from a
// Snapshot of real kernel/runtime values, so they can be verified without
// the Orbis toolchain.  Bounds are checked the way the kernel record and
// the generated files are consumed: no overflow, no fabricated fields
// beyond what the snapshot carries, unknown paths stay ENOENT (None).

#include "xbmc/platform/ps4/PS4ProcFs.h"

#include <cstdint>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
int g_failures = 0;

void Check(bool condition, const char* what)
{
  if (!condition)
  {
    std::cerr << "FAIL: " << what << "\n";
    ++g_failures;
  }
  else
  {
    std::cout << "ok: " << what << "\n";
  }
}

bool HasLine(const std::string& text, const std::string& needle)
{
  return text.find(needle) != std::string::npos;
}

ps4procfs::Snapshot FakeSnapshot()
{
  ps4procfs::Snapshot snap;
  snap.physMemBytes = 4831838208ULL;    // 294912 pages x 16 KiB (live value)
  snap.directAvailBytes = 4620288000ULL; // < MemTotal, e.g. mid-session
  snap.pageSize = 16384;
  snap.ncpu = 8;
  snap.freqMhz = 1600;
  snap.model = "AMD Jaguar";
  snap.bootTimeSec = 1797000000ULL;
  snap.nowSec = 1797003600ULL;
  snap.loadavg[0] = 0.52;
  snap.loadavg[1] = 0.10;
  snap.loadavg[2] = 0.01;
  snap.pid = 77;
  snap.ppid = 1;
  snap.uid = 1000;
  snap.gid = 1000;
  snap.procState = 3; // asleep (FreeBSD)
  snap.comm = "eboot.bin";
  snap.rssPeakBytes = 700ULL * 1024 * 1024;
  snap.processCount = 120;
  return snap;
}

void TestClassify()
{
  using ps4procfs::FileKind;
  const int self = 77;
  Check(ps4procfs::Classify("/proc/meminfo", self) == FileKind::MemInfo, "classify meminfo");
  Check(ps4procfs::Classify("/proc/cpuinfo", self) == FileKind::CpuInfo, "classify cpuinfo");
  Check(ps4procfs::Classify("/proc/stat", self) == FileKind::Stat, "classify stat");
  Check(ps4procfs::Classify("/proc/uptime", self) == FileKind::Uptime, "classify uptime");
  Check(ps4procfs::Classify("/proc/loadavg", self) == FileKind::LoadAvg, "classify loadavg");
  Check(ps4procfs::Classify("/proc/self/status", self) == FileKind::SelfStatus, "classify self/status");
  Check(ps4procfs::Classify("/proc/self/stat", self) == FileKind::SelfStat, "classify self/stat");
  Check(ps4procfs::Classify("/proc/self/statm", self) == FileKind::SelfStatm, "classify self/statm");
  Check(ps4procfs::Classify("/proc/self/cmdline", self) == FileKind::SelfCmdline, "classify self/cmdline");
  Check(ps4procfs::Classify("/proc/77/status", self) == FileKind::SelfStatus, "classify own pid/status");
  Check(ps4procfs::Classify("/proc/77", self) == FileKind::SelfDir, "classify own pid dir");
  Check(ps4procfs::Classify("/proc", self) == FileKind::ProcDir, "classify /proc dir");
  Check(ps4procfs::Classify("/proc/self", self) == FileKind::SelfDir, "classify /proc/self dir");
  // Duplicate slashes collapse (normalizers pass them).
  Check(ps4procfs::Classify("/proc//meminfo", self) == FileKind::MemInfo, "classify // meminfo");
  Check(ps4procfs::Classify("/proc/meminfo/", self) == FileKind::MemInfo, "classify trailing slash");

  Check(ps4procfs::Classify("/proc/net/tcp", self) == FileKind::None, "net/tcp stays None");
  Check(ps4procfs::Classify("/proc/self/maps", self) == FileKind::None, "maps stays None");
  Check(ps4procfs::Classify("/proc/self/environ", self) == FileKind::None, "environ stays None");
  Check(ps4procfs::Classify("/proc/version", self) == FileKind::None, "version stays None");
  Check(ps4procfs::Classify("/proc/78/status", self) == FileKind::None, "other pid stays None");
  Check(ps4procfs::Classify("/proc/999999/status", self) == FileKind::None, "huge pid stays None");
  Check(ps4procfs::Classify("/proc/77x/status", self) == FileKind::None, "pid junk stays None");
  Check(ps4procfs::Classify("proc/meminfo", self) == FileKind::None, "relative stays None");
  Check(ps4procfs::Classify("/etc/passwd", self) == FileKind::None, "etc stays None");
  Check(ps4procfs::Classify("", self) == FileKind::None, "empty stays None");
  Check(ps4procfs::Classify(nullptr, self) == FileKind::None, "null stays None");
}

void TestMeminfo()
{
  const auto snap = FakeSnapshot();
  std::string out;
  Check(ps4procfs::Build(ps4procfs::FileKind::MemInfo, snap, out), "meminfo builds");
  // 4831838208 / 1024 = 4718592 kB; 4620288000 / 1024 = 4512000 kB.
  Check(HasLine(out, "MemTotal:       4718592 kB"), "meminfo MemTotal");
  Check(HasLine(out, "MemFree:        4512000 kB"), "meminfo MemFree == direct avail");
  Check(HasLine(out, "MemAvailable:   4512000 kB"), "meminfo MemAvailable");
  Check(HasLine(out, "SwapTotal:"), "meminfo SwapTotal present");
  Check(HasLine(out, "SwapFree:"), "meminfo SwapFree present");

  // Overflow discipline: absurd inputs saturate instead of wrapping.
  auto huge = snap;
  huge.physMemBytes = UINT64_MAX;
  huge.directAvailBytes = UINT64_MAX;
  Check(ps4procfs::Build(ps4procfs::FileKind::MemInfo, huge, out), "meminfo huge builds");
  Check(out.find("MemTotal:") != std::string::npos, "meminfo huge has MemTotal");
  // MemFree must never exceed MemTotal.
  auto skewed = snap;
  skewed.directAvailBytes = skewed.physMemBytes * 2;
  Check(ps4procfs::Build(ps4procfs::FileKind::MemInfo, skewed, out), "meminfo skewed builds");
  Check(HasLine(out, "MemFree:        4718592 kB"), "meminfo MemFree clamped to MemTotal");
}

void TestOtherFiles()
{
  const auto snap = FakeSnapshot();
  std::string out;

  {
    auto padded = snap;
    padded.model = "Jaguar   ";
    Check(ps4procfs::Build(ps4procfs::FileKind::CpuInfo, padded, out), "cpuinfo padded builds");
    Check(HasLine(out, "model name\t: Jaguar\n"), "cpuinfo model trailing spaces trimmed");
  }

  Check(ps4procfs::Build(ps4procfs::FileKind::CpuInfo, snap, out), "cpuinfo builds");
  Check(HasLine(out, "processor\t: 0"), "cpuinfo processor 0");
  Check(HasLine(out, "processor\t: 7"), "cpuinfo processor 7");
  Check(!HasLine(out, "processor\t: 8"), "cpuinfo no processor 8");
  Check(HasLine(out, "model name\t: AMD Jaguar"), "cpuinfo model");
  Check(HasLine(out, "cpu MHz\t\t: 1600.000"), "cpuinfo MHz");

  Check(ps4procfs::Build(ps4procfs::FileKind::Stat, snap, out), "stat builds");
  Check(HasLine(out, "cpu  0 0 0 0 0 0 0 0"), "stat aggregate cpu");
  Check(HasLine(out, "cpu7 0 0 0 0 0 0 0 0"), "stat cpu7");
  Check(HasLine(out, "btime 1797000000"), "stat btime");
  Check(HasLine(out, "processes 120"), "stat processes");
  Check(HasLine(out, "procs_running 1"), "stat procs_running");

  Check(ps4procfs::Build(ps4procfs::FileKind::Uptime, snap, out), "uptime builds");
  Check(out == "3600.00 0.00\n", "uptime value");

  Check(ps4procfs::Build(ps4procfs::FileKind::LoadAvg, snap, out), "loadavg builds");
  Check(out == "0.52 0.10 0.01 1/120 77\n", "loadavg value");

  Check(ps4procfs::Build(ps4procfs::FileKind::SelfStatus, snap, out), "status builds");
  Check(HasLine(out, "Name:\teboot.bin"), "status Name");
  Check(HasLine(out, "State:\tS (eboot.bin)"), "status State asleep -> S");
  Check(HasLine(out, "Pid:\t77"), "status Pid");
  Check(HasLine(out, "PPid:\t1"), "status PPid");
  Check(HasLine(out, "Uid:\t1000\t1000\t1000\t1000"), "status Uid");
  Check(HasLine(out, "VmRSS:\t 716800 kB"), "status VmRSS peak kB");

  Check(ps4procfs::Build(ps4procfs::FileKind::SelfStat, snap, out), "self/stat builds");
  {
    std::istringstream stream(out);
    std::vector<std::string> tokens;
    std::string token;
    while (stream >> token)
      tokens.push_back(token);
    Check(tokens.size() == 52, "self/stat has 52 fields");
    Check(!tokens.empty() && tokens[0] == "77", "self/stat pid");
    Check(tokens.size() > 2 && tokens[2] == "S", "self/stat state S");
    Check(tokens.size() > 3 && tokens[3] == "1", "self/stat ppid");
  }

  Check(ps4procfs::Build(ps4procfs::FileKind::SelfStatm, snap, out), "statm builds");
  {
    // 700 MiB / 16 KiB = 44800 pages; Kodi's GetCurrentRssBytes reads the
    // first two fields, size then resident.
    std::istringstream stream(out);
    unsigned long size = 0, resident = 0;
    Check(static_cast<bool>(stream >> size >> resident), "statm parses two fields");
    Check(resident == 44800, "statm resident pages");
    Check(size >= resident, "statm size >= resident");
  }

  Check(ps4procfs::Build(ps4procfs::FileKind::SelfCmdline, snap, out), "cmdline builds");
  Check(out.empty(), "cmdline empty");

  Check(!ps4procfs::Build(ps4procfs::FileKind::None, snap, out), "None does not build");
  Check(!ps4procfs::Build(ps4procfs::FileKind::ProcDir, snap, out), "ProcDir does not build");
}

void TestStateChar()
{
  Check(ps4procfs::LinuxStateChar(2) == 'R', "state run -> R");
  Check(ps4procfs::LinuxStateChar(3) == 'S', "state sleep -> S");
  Check(ps4procfs::LinuxStateChar(4) == 'T', "state stop -> T");
  Check(ps4procfs::LinuxStateChar(5) == 'Z', "state zombie -> Z");
  Check(ps4procfs::LinuxStateChar(6) == 'X', "state dead -> X");
  Check(ps4procfs::LinuxStateChar(1) == 'S', "state idle -> S");
  Check(ps4procfs::LinuxStateChar(99) == 'S', "state unknown -> S");
}

void PutInt(unsigned char* rec, int off, int value)
{
  std::memcpy(rec + off, &value, sizeof(value));
}

void TestParseProcRecord()
{
  // kinfo_proc record, offsets calibrated on the console (PS4KState /
  // telnet ps): pid@72 ppid@76 stat@388 name@394[16], size == first int.
  unsigned char rec[2048];
  std::memset(rec, 0, sizeof(rec));
  PutInt(rec, 0, 1432);
  PutInt(rec, 72, 77);
  PutInt(rec, 76, 42);
  rec[388] = 2;
  std::memcpy(rec + 394, "eboot.bin", 9);

  int ppid = -1;
  int state = -1;
  std::string comm;
  Check(ps4procfs::ParseProcRecord(rec, sizeof(rec), 77, &ppid, &state, comm),
        "record parses");
  Check(ppid == 42, "record ppid");
  Check(state == 2, "record state");
  Check(comm == "eboot.bin", "record comm");

  Check(!ps4procfs::ParseProcRecord(rec, sizeof(rec), 78, &ppid, &state, comm),
        "record pid mismatch rejected");
  Check(!ps4procfs::ParseProcRecord(rec, 100, 77, &ppid, &state, comm),
        "record truncated rejected");
  Check(!ps4procfs::ParseProcRecord(nullptr, sizeof(rec), 77, &ppid, &state, comm),
        "record null rejected");

  unsigned char bad[2048];
  std::memset(bad, 0, sizeof(bad));
  PutInt(bad, 0, 16); // absurd record size
  PutInt(bad, 72, 77);
  Check(!ps4procfs::ParseProcRecord(bad, sizeof(bad), 77, &ppid, &state, comm),
        "record absurd size rejected");

  // Non-printable name bytes are neutralized, name stays NUL-terminated.
  unsigned char dirty[2048];
  std::memcpy(dirty, rec, sizeof(rec));
  dirty[394] = '\x01';
  dirty[395] = '\x7f';
  Check(ps4procfs::ParseProcRecord(dirty, sizeof(dirty), 77, &ppid, &state, comm),
        "dirty record parses");
  Check(comm.size() >= 2 && comm[0] == '?' && comm[1] == '?', "dirty comm sanitized");
}
} // namespace

int main()
{
  TestClassify();
  TestMeminfo();
  TestOtherFiles();
  TestStateChar();
  TestParseProcRecord();
  if (g_failures != 0)
  {
    std::cerr << g_failures << " procfs checks FAILED\n";
    return 1;
  }
  std::cout << "all procfs checks passed\n";
  return 0;
}
