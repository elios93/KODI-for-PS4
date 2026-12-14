/*
 * PS4 add-on shim ABI.
 *
 * The shim is linked into a SELF/PRX add-on in place of the allocator
 * objects of its static libc.  The host passes an allocator table to
 * module_start(); the shim forwards malloc/free/calloc/realloc/posix_memalign
 * to that table so add-on and Kodi share one heap.  A small bootstrap arena
 * covers allocations made by libc before module_start().
 *
 * The table struct is defined once in C terms (struct ps4shim_allocator)
 * so the shim implementation is plain C; C++ callers use the ps4shim
 * namespace wrappers below.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#define PS4SHIM_ALLOCATOR_VERSION 1u
#define PS4SHIM_ALLOCATOR_MIN_SIZE 48u
#define PS4SHIM_ALLOCATOR_USABLE_SIZE_OFFSET 48u
#define PS4SHIM_ALLOCATOR_DLOPEN_OFFSET 56u

#ifdef __cplusplus
extern "C" {
#endif

/* Must stay layout-compatible with struct ps4_addon_allocator in
 * port/overlay/xbmc/platform/ps4/PS4AddonAllocator.h.
 *
 * ABI evolution: version stays 1.  Optional fields are present only when
 * the host reports a size covering them: malloc_usable_size at size >= 56,
 * the dlopen family at size >= 88; a v1 table of 48 bytes remains valid
 * and leaves them null.  Receivers must copy only min(reported size,
 * sizeof(Allocator)) bytes, never the whole struct blindly, so a new
 * receiver never over-reads an old host table (and vice versa). */
struct ps4shim_allocator
{
  uint32_t version;
  uint32_t size;
  void* (*malloc)(size_t);
  void (*free)(void*);
  void* (*calloc)(size_t, size_t);
  void* (*realloc)(void*, size_t);
  int (*posix_memalign)(void**, size_t, size_t);
  /* Optional (size >= 56): host malloc_usable_size, or null. */
  uint64_t (*malloc_usable_size)(void*);
  /* Optional (size >= 88): host module loader (PS4ModuleHost), or null. */
  void* (*dlopen)(const char*, int);
  void* (*dlsym)(void*, const char*);
  int (*dlclose)(void*);
  char* (*dlerror)(void);
};

/* Installed by module_start() before the add-on runs .init_array. */
int ps4shim_set_allocator(const struct ps4shim_allocator* table);
int ps4shim_allocator_active(void);

void* ps4shim_malloc(size_t size);
void ps4shim_free(void* ptr);
void* ps4shim_calloc(size_t count, size_t size);
void* ps4shim_realloc(void* ptr, size_t size);
int ps4shim_posix_memalign(void** memptr, size_t alignment, size_t size);

/* Usable size of a shim allocation, or of a bootstrap allocation.
 * Returns 0 for foreign pointers and for host pointers when the
 * installed table has no usable-size field (48-byte v1 table). */
uint64_t ps4shim_usable_size(void* ptr);

/* True when ptr belongs to the pre-module_start bootstrap arena. */
int ps4shim_is_bootstrap_pointer(const void* ptr);

/* 64-bit assembly round-trip used by the host test and the add-on smoke test. */
uint64_t ps4shim_pointer_bits_probe(uint64_t value);

int ps4_shim_set_allocator(const void* table);
int ps4_shim_is_bootstrap(const void* ptr);

/* Assembly helpers (64-bit load/store). */
void ps4_shim_store_u64(uint64_t* dst, uint64_t value);
uint64_t ps4_shim_load_u64(const uint64_t* src);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
#include <cstddef>
#include <cstdint>

namespace ps4shim
{

constexpr std::uint32_t kAllocatorVersion = PS4SHIM_ALLOCATOR_VERSION;
inline constexpr std::uint32_t kAllocatorMinSize = PS4SHIM_ALLOCATOR_MIN_SIZE;
inline constexpr std::uint32_t kAllocatorUsableSizeOffset = PS4SHIM_ALLOCATOR_USABLE_SIZE_OFFSET;
inline constexpr std::uint32_t kAllocatorDlopenOffset = PS4SHIM_ALLOCATOR_DLOPEN_OFFSET;

using Allocator = ps4shim_allocator;

static_assert(sizeof(void*) == 8, "PS4 shim requires 64-bit pointers");
static_assert(sizeof(std::size_t) == 8, "PS4 shim requires 64-bit size_t");
static_assert(sizeof(Allocator) == 88, "allocator table size changed");
static_assert(offsetof(Allocator, version) == 0, "allocator.version offset");
static_assert(offsetof(Allocator, size) == 4, "allocator.size offset");
static_assert(offsetof(Allocator, malloc) == 8, "allocator.malloc offset");
static_assert(offsetof(Allocator, free) == 16, "allocator.free offset");
static_assert(offsetof(Allocator, calloc) == 24, "allocator.calloc offset");
static_assert(offsetof(Allocator, realloc) == 32, "allocator.realloc offset");
static_assert(offsetof(Allocator, posix_memalign) == 40, "allocator.posix_memalign offset");
static_assert(offsetof(Allocator, malloc_usable_size) == kAllocatorUsableSizeOffset,
              "allocator.malloc_usable_size offset");
static_assert(offsetof(Allocator, dlopen) == kAllocatorDlopenOffset, "allocator.dlopen offset");
static_assert(offsetof(Allocator, dlsym) == kAllocatorDlopenOffset + 8, "allocator.dlsym offset");
static_assert(offsetof(Allocator, dlclose) == kAllocatorDlopenOffset + 16,
              "allocator.dlclose offset");
static_assert(offsetof(Allocator, dlerror) == kAllocatorDlopenOffset + 24,
              "allocator.dlerror offset");

inline int SetAllocator(const Allocator* table) noexcept
{
  return ps4shim_set_allocator(table);
}
inline bool AllocatorActive() noexcept
{
  return ps4shim_allocator_active() != 0;
}
inline void* Malloc(std::size_t size) noexcept
{
  return ps4shim_malloc(size);
}
inline void Free(void* ptr) noexcept
{
  ps4shim_free(ptr);
}
inline void* Calloc(std::size_t count, std::size_t size) noexcept
{
  return ps4shim_calloc(count, size);
}
inline void* Realloc(void* ptr, std::size_t size) noexcept
{
  return ps4shim_realloc(ptr, size);
}
inline int PosixMemalign(void** memptr, std::size_t alignment, std::size_t size) noexcept
{
  return ps4shim_posix_memalign(memptr, alignment, size);
}
inline std::uint64_t UsableSize(void* ptr) noexcept
{
  return ps4shim_usable_size(ptr);
}
inline bool IsBootstrapPointer(const void* ptr) noexcept
{
  return ps4shim_is_bootstrap_pointer(ptr) != 0;
}
inline std::uint64_t PointerBitsProbe(std::uint64_t value) noexcept
{
  return ps4shim_pointer_bits_probe(value);
}

} // namespace ps4shim
#else
_Static_assert(sizeof(void*) == 8, "PS4 shim requires 64-bit pointers");
_Static_assert(sizeof(struct ps4shim_allocator) == 88, "allocator table size changed");
_Static_assert(offsetof(struct ps4shim_allocator, malloc) == 8, "allocator.malloc offset");
_Static_assert(offsetof(struct ps4shim_allocator, dlopen) == 56, "allocator.dlopen offset");
_Static_assert(offsetof(struct ps4shim_allocator, dlerror) == 80, "allocator.dlerror offset");
#endif
