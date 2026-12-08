/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

/* Number of iovec entries a sendfile header/trailer vector contributes.
 *
 * CPython 3.14's os_sendfile_impl() sets sf.headers/sf.trailers to NULL but
 * leaves sf.hdr_cnt/sf.trl_cnt uninitialized when the caller passes no
 * headers or trailers.  The kernel ignores the count for a NULL vector; a
 * userspace fallback must do the same or it walks a NULL pointer with stack
 * garbage.  Keep the rule in one place so the host regression test and the
 * console wrapper cannot drift. */
inline int PS4SendfileVectorCount(const void* vector, int declared)
{
  if (vector == nullptr || declared <= 0)
    return 0;
  return declared;
}
