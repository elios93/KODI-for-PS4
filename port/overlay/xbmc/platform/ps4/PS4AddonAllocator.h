/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace PS4Addon
{

/* ABI between the PS4 host and the add-on CRT.
 *
 * A PS4 SELF cannot import malloc/free from the main executable: the SELF
 * loader resolves imports against system libraries only, and Kodi's static
 * libc is not one of them.  Add-ons linked against their own static libc
 * therefore have a private heap.  When Kodi frees a std::string or a
 * std::vector allocated by the add-on, it calls its own free() on a pointer
 * from that private heap, corrupting the process.
 *
 * PS4ModuleLoad() passes this table to sceKernelLoadStartModule(); the
 * add-on CRT copies it before running .init_array.  The validated recipe
 * routes operator new/delete through it; the optional C allocator wrappers
 * (PS4_ADDON_HOSTALLOC_WRAP) are still experimental.  The table must stay
 * layout-compatible with scripts/ps4-addon-crt.cpp.
 */
constexpr std::uint32_t ALLOCATOR_VERSION = 1;

struct Allocator
{
  std::uint32_t version;
  std::uint32_t size;
  void* (*malloc)(std::size_t);
  void (*free)(void*);
  void* (*calloc)(std::size_t, std::size_t);
  void* (*realloc)(void*, std::size_t);
  int (*posix_memalign)(void**, std::size_t, std::size_t);
};

} // namespace PS4Addon
