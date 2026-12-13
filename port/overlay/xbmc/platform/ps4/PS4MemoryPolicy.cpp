/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

/* Runtime memory policy (playback/add-on release and bulk allocation).
 *
 * Kept separate from PS4MemCanary.cpp: the canary and its log are
 * diagnostic-only and are not compiled into the release artifact, while
 * these entry points are always part of the runtime. */

#include "PS4MemCanary.h"

#include "PS4AllocTrace.h"
#include "PS4BulkMemory.h"
#include "PS4RamHeap.h"
#include "PS4Runtime.h"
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

#include <cstdint>

#if defined(__ORBIS__)
#include <unistd.h>

void PS4MemoryReleaseForPlayback()
{
  const uint64_t flexible = KODI::MEMORY::GetAvailableFlexibleMemorySize();
  /* flex=0 is exactly when the release is needed; the old `flexible == 0`
   * early return skipped the cleanup under the worst pressure. */
  constexpr uint64_t kReleaseBelowBytes = 192ULL * 1024ULL * 1024ULL;
  if (access("/data/kodi-ps4/playback-release-off", F_OK) == 0)
  {
    CLog::Log(LOGINFO, "PS4 playback: release skipped marker=playback-release-off flex={} MB",
              flexible / (1024ULL * 1024ULL));
    return;
  }
  if (flexible >= kReleaseBelowBytes)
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
    CGUIWindowManager& wm = gui->GetWindowManager();
    const int active = wm.GetActiveWindow();
    /* Freeing the active Home while playback starts leaves the window with
     * no controls/textures when it is shown again: black screen and a lost
     * focus pointer.  Keep the active window intact; only release textures
     * that have been unused for at least a second. */
    gui->GetLargeTextureManager().CleanupUnusedImages(false);
    gui->GetTextureManager().FreeUnusedTextures(1000);
    if (active != WINDOW_HOME)
    {
      if (CGUIWindow* home = wm.GetWindow(WINDOW_HOME))
        home->FreeResources(true);
    }
    /* LOGO-01: an inactive TV guide keeps every channel logo texture alive
     * (~200 KB each).  Release its resources and the PVR logo cache before
     * playback, then drop now-unreferenced textures without the grace
     * period.  The active window is never freed, as with Home above. */
    if (active != WINDOW_TV_GUIDE)
    {
      if (CGUIWindow* guide = wm.GetWindow(WINDOW_TV_GUIDE))
        guide->FreeResources(true);
    }
    PVR::CPVRManager& pvr = CServiceBroker::GetPVRManager();
    if (pvr.IsStarted())
    {
      if (auto groups = pvr.ChannelGroups())
        groups->CleanupCachedImages();
    }
    gui->GetTextureManager().FreeUnusedTextures(0);
    CLog::Log(LOGINFO,
              "PS4 playback: release active_window={} home_freed={} (deferred textures)",
              active, active != WINDOW_HOME ? 1 : 0);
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

/* Memory-policy entry points used by packaged PVR add-ons.  They declare
 * them weak so the same source builds on other platforms; the release
 * wrapper provides a conservative flexible-heap check instead of the
 * dynamic per-domain budgets used by the diagnostic series. */
extern "C" size_t PS4MemoryLoadBudget(size_t requested, const char* /*tag*/)
{
  /* Playlist/EPG buffers above the 256 KB flex/direct threshold are served
   * by the direct arena (operator new or PS4BulkAlloc), so a low flexible
   * pool must not veto them: with flex around 14 MB the old 16 MB guard
   * denied even a 65 KB playlist.  Keep a ceiling so a bogus size cannot
   * ask the allocator for the whole arena; the add-on already catches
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

#endif // defined(__ORBIS__)
