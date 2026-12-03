/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

/* Diagnostic paging probe for the PS4 memory model.  It is opt-in with
 * /data/kodi-ps4/ram-probe or PS4_RAM_PROBE=1 and writes
 * /data/kodi-ps4/ram-probe.log.  It must not be part of a release build. */
void PS4RamProbeStart();
