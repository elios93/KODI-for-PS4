/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PS4MemCanary.h"

#include "PS4DiagLog.h"
#include "PS4Runtime.h"

#if defined(__ORBIS__)

#include "PS4AllocTrace.h"
#include "PS4BulkMemory.h"
#include "PS4RamHeap.h"
#include "ServiceBroker.h"
#include "GUILargeTextureManager.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindow.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/TextureManager.h"
#include "guilib/WindowIDs.h"
#include "messaging/ApplicationMessenger.h"
#include "pvr/PVRManager.h"
#include "pvr/channels/PVRChannelGroupsContainer.h"
#include "utils/MemUtils.h"
#include "utils/log.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <pthread.h>
#include <sys/resource.h>
#include <unistd.h>

#include <orbis/libkernel.h>

namespace
{
int g_memFd = -1;
bool g_memEnabled = false;
bool g_memStarted = false;

bool MemCanaryEnabled()
{
  if (getenv("PS4_MEM_CANARY") != nullptr)
    return true;
  return access("/data/kodi-ps4/mem-canary", F_OK) == 0;
}

long long LimitValue(int resource)
{
  struct rlimit limit = {};
  if (getrlimit(resource, &limit) != 0)
    return -1;
  if (limit.rlim_cur == RLIM_INFINITY)
    return -2;
  return static_cast<long long>(limit.rlim_cur);
}

/* /proc/self/statm is not reliable on Orbis (it returns 0), so keep the
 * getrusage value as a second, clearly labelled metric.  ru_maxrss is the
 * peak resident set, not the current one. */
uint64_t RssMaxBytes()
{
  struct rusage usage = {};
  if (getrusage(RUSAGE_SELF, &usage) != 0 || usage.ru_maxrss <= 0)
    return 0;
  return static_cast<uint64_t>(usage.ru_maxrss) * 1024;
}

void StartFreshLog()
{
  (void)rename("/data/kodi-ps4/mem.log", "/data/kodi-ps4/mem.old.log");
}

void* MemCanaryThread(void*)
{
  int ticks = 0;
  for (;;)
  {
    ps4diag::PollCommands();
    PS4MemCanaryLog("tick");

    /* Persist the in-memory ring every 10 s: a crash loses the ring, and the
     * crash handler cannot be relied on to dump it. */
    static int ringTicks = 0;
    if (++ringTicks >= 10)
    {
      ringTicks = 0;
      if (ps4diag::Level() >= 2)
        ps4diag::DumpRing("/data/kodi-ps4/diag-ring-last.txt");
    }
    /* Diagnostic: /data/kodi-ps4/ram-stats logs per-domain heap usage every
     * five seconds so the console can show where add-on/PVR memory lands. */
    if (++ticks >= 5)
    {
      ticks = 0;
      if (access("/data/kodi-ps4/ram-stats", F_OK) == 0)
      {
        ps4_ram_log_stats("stats");
        /* Every 30 s, attribute the last window to tags: a texture burst, a
         * PVR load or a download shows up here even when the GUI dominates
         * the cumulative numbers. */
        static int tagTicks = 0;
        if (++tagTicks >= 6)
        {
          tagTicks = 0;
          ps4_ram_log_tags("stats");
        }
      }

      /* F1.1: emit one event when flexible memory crosses the low-water
       * mark, not every tick.  The supervisor will use this edge to decide
       * when to reclaim; today it only records the pressure transition. */
      static bool lowPressure = false;
      const bool nowLow = KODI::MEMORY::GetAvailableFlexibleMemorySize() <
                          64ULL * 1024ULL * 1024ULL;
      if (nowLow != lowPressure)
      {
        lowPressure = nowLow;
        PS4RuntimeMemoryEvent(nowLow ? "pressure-low" : "pressure-ok");
      }
    }
    struct timespec ts = {1, 0};
    nanosleep(&ts, nullptr);
  }
  return nullptr;
}
} // namespace

void PS4MemCanaryStart()
{
  if (g_memStarted)
    return;
  g_memStarted = true;
  g_memEnabled = MemCanaryEnabled();
  if (!g_memEnabled)
    return;

  /* One file per session: the previous log is kept as mem.old.log so a
   * crash can be compared with the boot that produced it. */
  StartFreshLog();
  g_memFd = open("/data/kodi-ps4/mem.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (g_memFd < 0)
  {
    g_memEnabled = false;
    return;
  }

  PS4MemMapStart();

  pthread_attr_t attr;
  pthread_t thread;
  if (pthread_attr_init(&attr) == 0)
  {
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&attr, 2 * 1024 * 1024);
    if (pthread_create(&thread, &attr, MemCanaryThread, nullptr) != 0)
    {
      g_memEnabled = false;
      close(g_memFd);
      g_memFd = -1;
    }
    pthread_attr_destroy(&attr);
  }
  PS4MemCanaryLog("start");
}

void PS4MemCanaryLog(const char* tag)
{
  if (!g_memEnabled || g_memFd < 0)
    return;

  const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::system_clock::now().time_since_epoch())
                         .count();

  /* Phase markers also record the virtual mapping of the stack, heap and
   * data segment: flexible/direct/stack/pooled/committed, range and name.
   * This distinguishes an exhausted heap from a fragmented/flexible one. */
  if (tag && strcmp(tag, "tick") != 0)
  {
    const auto page = [&](const char* label, const void* address)
    {
      if (!address || address == reinterpret_cast<void*>(-1))
        return;
      OrbisKernelVirtualQueryInfo info{};
      if (sceKernelVirtualQuery(address, 0, &info, sizeof(info)) != 0)
        return;
      char line[320];
      const int length = snprintf(
          line, sizeof(line),
          "PS4PAGE t=%lld tag=%s label=%s addr=%p start=%p end=%p off=0x%llx "
          "flex=%u direct=%u stack=%u pooled=%u committed=%u name=%.32s\n",
          static_cast<long long>(nowMs), tag, label, address, info.unk01, info.unk02,
          static_cast<unsigned long long>(info.offset), info.isFlexibleMemory,
          info.isDirectMemory, info.isStack, info.isPooledMemory, info.isCommitted,
          info.name);
      if (length > 0)
      {
        const size_t total = static_cast<size_t>(length) < sizeof(line)
                                 ? static_cast<size_t>(length)
                                 : sizeof(line) - 1;
        (void)write(g_memFd, line, total);
      }
    };
    page("stack", &tag);
    page("heap", sbrk(0));
    page("data", &g_memFd);
  }

  const uint64_t flex = KODI::MEMORY::GetAvailableFlexibleMemorySize();
  const uint64_t direct = KODI::MEMORY::GetAvailableDirectMemorySize();
  const uint64_t rss = KODI::MEMORY::GetCurrentRssBytes();
  const uint64_t rssMax = RssMaxBytes();
  const void* brkPtr = sbrk(0);
  char brk[32];
  if (brkPtr == reinterpret_cast<void*>(-1))
    snprintf(brk, sizeof(brk), "n/a");
  else
    snprintf(brk, sizeof(brk), "0x%llx",
             static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(brkPtr)));
#ifdef RLIMIT_DATA
  const long long data = LimitValue(RLIMIT_DATA);
#else
  const long long data = -3;
#endif
#ifdef RLIMIT_AS
  const long long as = LimitValue(RLIMIT_AS);
#else
  const long long as = -3;
#endif

  char line[448];
  const int length = snprintf(
      line, sizeof(line),
      "PS4MEM ts=%llu t=%lld tag=%s flex=%lluKB direct=%lluKB rss=%lluKB rssmax=%lluKB "
      "brk=%s data=%lld as=%lld\n",
      static_cast<unsigned long long>(ps4diag::WallMs()), static_cast<long long>(nowMs),
      tag ? tag : "?",
      static_cast<unsigned long long>(flex / 1024),
      static_cast<unsigned long long>(direct / 1024),
      static_cast<unsigned long long>(rss / 1024),
      static_cast<unsigned long long>(rssMax / 1024), brk, data, as);
  if (length > 0)
  {
    const size_t total = static_cast<size_t>(length) < sizeof(line)
                             ? static_cast<size_t>(length)
                             : sizeof(line) - 1;
    (void)write(g_memFd, line, total);

    /* Ticks go to the crash ring only; phase markers also reach diag.log. */
    if (total > 0 && line[total - 1] == '\n')
      line[total - 1] = '\0';
    if (tag && strcmp(tag, "tick") == 0)
      ps4diag::LineRing("mem", "%s", line);
    else
      ps4diag::Line("mem", "%s", line);
  }

  /* A memory map snapshot on every phase marker is cheap enough (the table
   * is fixed and the log is written once) and gives the delta that a pure
   * flex reading cannot show.  Ticks are excluded to avoid log spam. */
  if (tag && strcmp(tag, "tick") != 0)
    PS4MemMapSnapshot(tag);
}

void PS4MemoryReleaseForPlayback()
{
  const uint64_t flexible = KODI::MEMORY::GetAvailableFlexibleMemorySize();
  /* flex=0 is exactly when the release is needed; the old `flexible == 0`
   * early return skipped the cleanup under the worst pressure. */
  if (flexible >= 192ULL * 1024ULL * 1024ULL)
    return;

  /* Home/TextureManager cleanup takes the graphics context and must run on
   * the GUI thread.  CAddonInstallJob::DoWork runs on a CJobManager worker;
   * doing GUI work there can deadlock while the GUI thread waits for the
   * install job.  Skip it off-thread instead of risking a freeze. */
  const auto messenger = CServiceBroker::GetAppMessenger();
  if (!messenger || !messenger->IsGUIThread())
  {
    PS4MemCanaryLog("playback-release-skip-non-gui");
    CLog::Log(LOGINFO,
              "PS4 playback: flex={} MB; skipping GUI release on non-GUI thread",
              flexible / (1024ULL * 1024ULL));
    return;
  }

  PS4MemCanaryLog("playback-release-before");
  CLog::Log(LOGINFO,
            "PS4 playback: flex={} MB; releasing Home/PVR resources before opening video",
            flexible / (1024ULL * 1024ULL));

  if (CGUIComponent* gui = CServiceBroker::GetGUI())
  {
    gui->GetLargeTextureManager().CleanupUnusedImages(true);
    gui->GetTextureManager().FreeUnusedTextures(0);
    if (CGUIWindow* home = gui->GetWindowManager().GetWindow(WINDOW_HOME))
      home->FreeResources(true);
  }

  PS4MemCanaryLog("playback-release-after");
}

void PS4MemoryReleaseInactiveWindows(bool cleanupPvrImages)
{
  if (CGUIComponent* gui = CServiceBroker::GetGUI())
  {
    CGUIWindowManager& wm = gui->GetWindowManager();
    const int active = wm.GetActiveWindow();
    /* Heavy windows keep their skin XML, controls and images alive after
     * the user leaves them.  Free the inactive ones; the active window is
     * the Add-on browser or a dialog and must stay intact. */
    for (const int id : {WINDOW_HOME, WINDOW_TV_CHANNELS, WINDOW_TV_GUIDE,
                         WINDOW_WEATHER, WINDOW_FULLSCREEN_VIDEO, WINDOW_VIDEO_NAV,
                         WINDOW_MUSIC_NAV, WINDOW_PROGRAMS, WINDOW_PICTURES})
    {
      if (id == active)
        continue;
      if (CGUIWindow* window = wm.GetWindow(id))
        window->FreeResources(true);
    }

    gui->GetLargeTextureManager().CleanupUnusedImages(true);
    gui->GetTextureManager().FreeUnusedTextures(0);
  }

  /* Channel logos are cached as textures by the PVR windows.  Drop the
   * stale image references only on the install path; the periodic guard
   * must not touch the texture DB every two seconds. */
  if (cleanupPvrImages)
  {
    PVR::CPVRManager& pvr = CServiceBroker::GetPVRManager();
    if (pvr.IsStarted())
    {
      if (auto groups = pvr.ChannelGroups())
        groups->CleanupCachedImages();
    }
  }
}

void PS4MemoryReleaseForAddonInstall()
{
  /* The install job runs on a worker thread, but GUI/window resources can
   * only be unloaded on the GUI thread.  CAddonInstaller::DoInstall calls
   * this before queuing the job when it is on the GUI thread. */
  PS4MemoryReleaseForPlayback();
  PS4MemoryReleaseInactiveWindows(true);

  /* The 64 MB emergency reserve is held out of the flexible pool.  A small
   * add-on install can need only a few MB, but the fixed 64 MB guard used
   * to abort before the reserve was ever considered.  Release it for the
   * install; CAddonInstallJob restores it when the job returns. */
  if (KODI::MEMORY::GetAvailableFlexibleMemorySize() < 128ULL * 1024ULL * 1024ULL)
  {
    (void)PS4HeapReserveRelease();
    (void)PS4MemoryReserveRelease();
    PS4MemCanaryLog("addon-install-reserve-released");
  }
  PS4MemCanaryLog("addon-install-release-after");
}

/* Memory-policy entry points used by the PS4 pvr.iptvsimple patches.  The
 * add-on declares them weak so it still builds on other platforms; the
 * release wrapper provides a conservative flexible-heap check instead of
 * the dynamic per-domain budgets used by the diagnostic series. */
extern "C" size_t PS4MemoryLoadBudget(size_t requested, const char* /*tag*/)
{
  /* Playlist/EPG buffers above the 256 KB flex/direct threshold are served
   * by the direct arena (operator new or PS4BulkAlloc), so a low flexible
   * pool must not veto them: with flex around 14 MB the old 16 MB guard
   * denied even the 65 KB M3U.  Keep a ceiling so a bogus size cannot ask
   * the allocator for the whole arena; the add-on already catches
   * std::bad_alloc and reports "out of memory". */
  constexpr size_t kMaxLoad = 512ULL * 1024ULL * 1024ULL;
  return requested <= kMaxLoad ? requested : 0;
}

extern "C" size_t PS4MemoryLoadLimit()
{
  /* LZMA dictionary/decoder ceiling for EPG xz data; the decompressed
   * buffer itself is allocated with PS4BulkAlloc (direct arena). */
  return 256ULL * 1024ULL * 1024ULL;
}

extern "C" void* PS4BulkAlloc(size_t bytes, const char* tag)
{
  /* Phase A: keep the legacy behaviour (flex) unless the auto routing is
   * explicitly enabled with PS4_BULK_AUTO=1 or /data/kodi-ps4/bulk-auto.
   * Phase B switches PVR/EPG and add-ons to AUTO after console validation. */
  const unsigned flags = ps4_bulk_auto_enabled() ? PS4_BULK_AUTO : PS4_BULK_FLEX;
  return ps4_bulk_alloc_ex(bytes, tag, flags, PS4_BULK_DOMAIN_P1);
}

extern "C" void* PS4BulkResize(void* ptr, size_t bytes, const char* tag)
{
  return ps4_bulk_realloc(ptr, bytes, tag);
}

extern "C" void PS4BulkFree(void* ptr)
{
  ps4_bulk_free(ptr);
}

#else

void PS4MemCanaryStart() {}
void PS4MemCanaryLog(const char*) {}

#endif
