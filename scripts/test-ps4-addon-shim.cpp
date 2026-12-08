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

ps4shim::Allocator MakeAllocator()
{
  return ps4shim::Allocator{ps4shim::kAllocatorVersion, sizeof(ps4shim::Allocator),
                            HostMalloc, HostFree, HostCalloc, HostRealloc, HostPosixMemalign};
}

} // namespace

int main()
{
  static_assert(sizeof(void*) == 8, "64-bit pointers");
  static_assert(sizeof(ps4shim::Allocator) == 48, "allocator table size");

  const std::uint64_t pattern = 0x1122334455667788ULL;
  Check(ps4shim::PointerBitsProbe(pattern) == pattern, "64-bit assembly round-trip");

  void* early = ps4shim::Malloc(48);
  Check(early != nullptr, "bootstrap malloc");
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

  if (g_failures != 0)
  {
    std::fprintf(stderr, "%d shim checks failed\n", g_failures);
    return 1;
  }
  std::printf("addon-shim PASS\n");
  return 0;
}
