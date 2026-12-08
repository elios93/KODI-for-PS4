/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstdint>

/* Minimal ELF/SELF inspector for the module loader diagnostics.
 *
 * sceKernelLoadStartModule() loads SELF files, but the SELF header is not an
 * ELF header: the real ELF (and its PT_TLS) starts at an offset inside the
 * SELF.  Reading only the first 64 bytes reports the SELF wrapper type and
 * hides TLS, which is exactly the information needed to debug a module load
 * failure.  This helper validates the embedded ELF and parses its program
 * headers without allocating. */
struct PS4ModuleFileInfo
{
  int64_t size{-1};
  uint32_t magic{0};
  uint16_t type{0};
  uint16_t machine{0};
  uint16_t phnum{0};
  uint32_t elfOffset{0};
  bool elf{false};
  bool self{false};
  bool tls{false};
};

PS4ModuleFileInfo PS4InspectModuleFile(const char* path);
