/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstddef>

#ifndef PS4_DIAG
#define PS4_DIAG 1
#endif

/* Diagnostic only: when /data/kodi-ps4/mem-canary (or PS4_MEM_CANARY=1)
 * exists, a helper thread appends the flexible/direct memory, the program
 * break and the data/address-space limits to /data/kodi-ps4/mem.log once a
 * second.  Explicit PS4MemCanaryLog() calls mark the app phases (startup
 * window, PVR client, curl); the log is written with a pre-opened fd so it
 * survives the allocation pressure that triggers the trace. */
#if PS4_DIAG
void PS4MemCanaryStart();
void PS4MemCanaryLog(const char* tag);
#else
/* Macros, not inline functions: the release audit rejects the probe name
 * anywhere in the artifact, including an out-of-line symbol. */
#define PS4MemCanaryStart() ((void)0)
#define PS4MemCanaryLog(tag) ((void)0)
#endif

/* Release GUI/Home resources before opening a video when the flexible heap
 * is low.  The Home PVR widgets keep hundreds of channel/EPG items alive
 * while fullscreen video plays; the H.264 decoder then cannot allocate its
 * frame buffers.  This is a pressure-only path (flex < 192 MB). */
void PS4MemoryReleaseForPlayback();

/* Release inactive windows, textures and channel-logo images before an
 * add-on install.  Called on the GUI thread, where those resources can be
 * unloaded safely; the install job itself runs on a worker thread. */
void PS4MemoryReleaseForAddonInstall();

/* Free skin XML, controls, textures and PVR logo caches for windows that
 * are not active.  Safe on the GUI thread; used by the periodic memory
 * guard and before an add-on install. */
void PS4MemoryReleaseInactiveWindows(bool cleanupPvrImages = false);
