/*
 * PS4 add-on shim ABI.
 *
 * The shim is linked into a SELF/PRX add-on in place of the allocator
 * objects of its static libc.  The host passes an allocator table to
 * module_start(); the shim forwards malloc/free/calloc/realloc/posix_memalign
 * to that table so add-on and Kodi share one heap.  A small bootstrap arena
 * covers allocations made by libc before module_start().
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace ps4shim
{

constexpr std::uint32_t kAllocatorVersion = 1;

/* Must stay layout-compatible with PS4Addon::Allocator in
 * port/overlay/xbmc/platform/ps4/PS4AddonAllocator.h. */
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

static_assert(sizeof(void*) == 8, "PS4 shim requires 64-bit pointers");
static_assert(sizeof(std::size_t) == 8, "PS4 shim requires 64-bit size_t");
static_assert(sizeof(Allocator) == 48, "allocator table size changed");
static_assert(offsetof(Allocator, version) == 0, "allocator.version offset");
static_assert(offsetof(Allocator, size) == 4, "allocator.size offset");
static_assert(offsetof(Allocator, malloc) == 8, "allocator.malloc offset");
static_assert(offsetof(Allocator, free) == 16, "allocator.free offset");
static_assert(offsetof(Allocator, calloc) == 24, "allocator.calloc offset");
static_assert(offsetof(Allocator, realloc) == 32, "allocator.realloc offset");
static_assert(offsetof(Allocator, posix_memalign) == 40, "allocator.posix_memalign offset");

/* Installed by module_start() before the add-on runs .init_array. */
int SetAllocator(const Allocator* table) noexcept;
bool AllocatorActive() noexcept;

void* Malloc(std::size_t size) noexcept;
void Free(void* ptr) noexcept;
void* Calloc(std::size_t count, std::size_t size) noexcept;
void* Realloc(void* ptr, std::size_t size) noexcept;
int PosixMemalign(void** memptr, std::size_t alignment, std::size_t size) noexcept;

/* 64-bit assembly round-trip used by the host test and the add-on smoke test. */
std::uint64_t PointerBitsProbe(std::uint64_t value) noexcept;

} // namespace ps4shim

extern "C" int ps4_shim_set_allocator(const void* table) noexcept;

/* Assembly helpers (64-bit load/store). */
extern "C" void ps4_shim_store_u64(std::uint64_t* dst, std::uint64_t value) noexcept;
extern "C" std::uint64_t ps4_shim_load_u64(const std::uint64_t* src) noexcept;
