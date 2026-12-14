/*
 * Host ABI test for the PS4 add-on shim.
 *
 * The strong C allocator symbols are disabled for this build so the host
 * libc keeps working; the test calls the shim API directly.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "ps4_shim.h"
#include "xbmc/platform/ps4/PS4AddonAllocator.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>

static_assert(sizeof(PS4Addon::Allocator) == sizeof(ps4shim::Allocator),
              "host/shim allocator table size mismatch");
static_assert(alignof(PS4Addon::Allocator) == alignof(ps4shim::Allocator),
              "host/shim allocator alignment mismatch");
static_assert(offsetof(PS4Addon::Allocator, malloc) == offsetof(ps4shim::Allocator, malloc),
              "host/shim malloc offset mismatch");
static_assert(offsetof(PS4Addon::Allocator, free) == offsetof(ps4shim::Allocator, free),
              "host/shim free offset mismatch");
static_assert(offsetof(PS4Addon::Allocator, posix_memalign) ==
                  offsetof(ps4shim::Allocator, posix_memalign),
              "host/shim posix_memalign offset mismatch");

namespace
{

int g_failures = 0;
int g_hostAllocs = 0;
int g_hostFrees = 0;
int g_hostUsableCalls = 0;

void Check(bool condition, const char* what)
{
  if (condition)
    return;
  std::fprintf(stderr, "FAIL: %s\n", what);
  ++g_failures;
}

void* HostMalloc(std::size_t size)
{
  ++g_hostAllocs;
  return std::malloc(size);
}

void HostFree(void* ptr)
{
  ++g_hostFrees;
  std::free(ptr);
}

void* HostCalloc(std::size_t count, std::size_t size)
{
  ++g_hostAllocs;
  return std::calloc(count, size);
}

void* HostRealloc(void* ptr, std::size_t size)
{
  ++g_hostAllocs;
  return std::realloc(ptr, size);
}

int HostPosixMemalign(void** memptr, std::size_t alignment, std::size_t size)
{
  ++g_hostAllocs;
  return ::posix_memalign(memptr, alignment, size);
}

std::uint64_t HostUsableSize(void* ptr)
{
  ++g_hostUsableCalls;
  return static_cast<std::uint64_t>(::malloc_usable_size(ptr));
}

ps4shim::Allocator MakeAllocator()
{
  return ps4shim::Allocator{ps4shim::kAllocatorVersion, sizeof(ps4shim::Allocator),
                            HostMalloc,   HostFree,        HostCalloc,       HostRealloc,
                            HostPosixMemalign, HostUsableSize,
                            nullptr, nullptr, nullptr, nullptr};
}

} // namespace

int main()
{
  static_assert(sizeof(void*) == 8, "64-bit pointers");
  static_assert(sizeof(ps4shim::Allocator) == 88, "allocator table size");
  static_assert(ps4shim::kAllocatorMinSize == 48, "v1 minimum table size");

  const std::uint64_t pattern = 0x1122334455667788ULL;
  Check(ps4shim::PointerBitsProbe(pattern) == pattern, "64-bit assembly round-trip");

  void* early = ps4shim::Malloc(48);
  Check(early != nullptr, "bootstrap malloc");
  Check(ps4shim::IsBootstrapPointer(early), "bootstrap pointer recognised");
  Check(ps4shim::UsableSize(early) == 48, "bootstrap usable size");
  /* Overflow guard: a wrapped payload+size must never be handed out. */
  Check(ps4shim::Malloc(static_cast<std::size_t>(-1)) == nullptr, "bootstrap overflow rejected");
  Check(ps4shim::Malloc(128 * 1024) == nullptr, "oversized bootstrap rejected");
  Check((reinterpret_cast<std::uintptr_t>(early) & 15) == 0, "bootstrap alignment");
  std::memset(early, 0x5a, 48);

  void* grown = ps4shim::Realloc(early, 96);
  Check(grown != nullptr, "bootstrap realloc");
  Check(static_cast<unsigned char*>(grown)[47] == 0x5a, "bootstrap realloc preserves data");
  ps4shim::Free(early); // must be a no-op, not a host free

  void* zeroed = ps4shim::Calloc(16, 4);
  Check(zeroed != nullptr, "bootstrap calloc");
  bool allZero = true;
  for (int i = 0; i < 64; ++i)
    allZero = allZero && static_cast<unsigned char*>(zeroed)[i] == 0;
  Check(allZero, "bootstrap calloc zeroes");

  void* aligned = nullptr;
  Check(ps4shim::PosixMemalign(&aligned, 64, 128) == 0, "bootstrap posix_memalign");
  Check(aligned != nullptr && (reinterpret_cast<std::uintptr_t>(aligned) & 63) == 0,
        "bootstrap posix alignment");

  ps4shim::Allocator table = MakeAllocator();
  Check(ps4shim::SetAllocator(&table) == 0, "install allocator");
  Check(ps4shim::AllocatorActive(), "allocator active");

  const int allocsBefore = g_hostAllocs;
  void* host = ps4shim::Malloc(128);
  Check(host != nullptr, "host malloc");
  Check(g_hostAllocs == allocsBefore + 1, "host malloc called");
  Check(!ps4shim::IsBootstrapPointer(host), "host pointer is not bootstrap");
  Check(ps4shim::UsableSize(host) >= 128, "host usable size forwarded (v2 table)");
  ps4shim::Free(host);
  Check(g_hostFrees == 1, "host free called");

  const int freesBefore = g_hostFrees;
  ps4shim::Free(early); // bootstrap pointer still must not reach the host
  ps4shim::Free(grown);
  Check(g_hostFrees == freesBefore, "bootstrap pointers are not host-freed");

  void* hostCalloc = ps4shim::Calloc(8, 8);
  Check(hostCalloc != nullptr, "host calloc");
  ps4shim::Free(hostCalloc);

  void* hostAligned = nullptr;
  Check(ps4shim::PosixMemalign(&hostAligned, 128, 256) == 0, "host posix_memalign");
  Check(hostAligned != nullptr && (reinterpret_cast<std::uintptr_t>(hostAligned) & 127) == 0,
        "host posix alignment");
  ps4shim::Free(hostAligned);

  ps4shim::Allocator bad{};
  bad.version = 99;
  Check(ps4shim::SetAllocator(&bad) != 0, "reject wrong allocator version");

  /* A 48-byte v1 table (size field says 48) must leave the optional
   * usable-size field unused even if memory beyond it contains a pointer. */
  ps4shim::Allocator legacy = MakeAllocator();
  legacy.size = ps4shim::kAllocatorMinSize;
  Check(ps4shim::SetAllocator(&legacy) == 0, "install legacy 48-byte table");
  const int usableBefore = g_hostUsableCalls;
  void* legacyPtr = ps4shim::Malloc(64);
  Check(legacyPtr != nullptr, "legacy table malloc");
  Check(ps4shim::UsableSize(legacyPtr) == 0, "legacy table has no usable size");
  Check(g_hostUsableCalls == usableBefore, "legacy table usable-size fn not called");
  ps4shim::Free(legacyPtr);

  if (g_failures != 0)
  {
    std::fprintf(stderr, "%d shim checks failed\n", g_failures);
    return 1;
  }
  std::printf("addon-shim PASS\n");
  return 0;
}
