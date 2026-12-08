/*
 * PS4 add-on allocator shim.
 *
 * Link the add-on with libc-hostalloc.a (its allocator objects removed) and
 * this archive.  The strong malloc/free symbols here are the only allocator
 * definitions left, so both add-on code and its static libc use the Kodi
 * table installed by module_start().  Before that point a small static arena
 * serves libc startup; those pointers are never handed to Kodi's free().
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "ps4_shim.h"

#include <cerrno>
#include <cstring>

namespace
{

constexpr std::size_t kBootstrapSize = 64 * 1024;
constexpr std::uint64_t kBootstrapMagic = 0x5053345348494d31ULL; // "PS4SHIM1"
constexpr std::size_t kBootstrapAlign = 16;

struct BootstrapHeader
{
  std::uint64_t magic;
  std::uint64_t size;
};

alignas(kBootstrapAlign) unsigned char g_bootstrap[kBootstrapSize];
std::size_t g_bootstrapUsed = 0;

ps4shim::Allocator g_allocator{};
bool g_active = false;

bool IsBootstrapPointer(const void* ptr)
{
  const auto address = reinterpret_cast<std::uintptr_t>(ptr);
  const auto begin = reinterpret_cast<std::uintptr_t>(g_bootstrap);
  return address >= begin && address < begin + sizeof(g_bootstrap);
}

void* BootstrapAlloc(std::size_t size, std::size_t alignment)
{
  if (size == 0)
    size = 1;
  if (alignment < kBootstrapAlign)
    alignment = kBootstrapAlign;
  if (alignment > 4096 || (alignment & (alignment - 1)) != 0)
    return nullptr;

  const std::uintptr_t raw = reinterpret_cast<std::uintptr_t>(g_bootstrap) + g_bootstrapUsed;
  const std::uintptr_t payload = (raw + sizeof(BootstrapHeader) + alignment - 1) & ~(alignment - 1);
  const std::uintptr_t end = payload + size;
  if (end > reinterpret_cast<std::uintptr_t>(g_bootstrap) + sizeof(g_bootstrap))
    return nullptr;

  auto* header = reinterpret_cast<BootstrapHeader*>(payload - sizeof(BootstrapHeader));
  header->magic = kBootstrapMagic;
  header->size = size;
  g_bootstrapUsed = end - reinterpret_cast<std::uintptr_t>(g_bootstrap);
  return reinterpret_cast<void*>(payload);
}

bool BootstrapSize(const void* ptr, std::size_t* size)
{
  if (!IsBootstrapPointer(ptr))
    return false;
  const auto* header =
      reinterpret_cast<const BootstrapHeader*>(static_cast<const unsigned char*>(ptr) -
                                               sizeof(BootstrapHeader));
  if (header->magic != kBootstrapMagic)
    return false;
  *size = static_cast<std::size_t>(header->size);
  return true;
}

const ps4shim::Allocator* ActiveAllocator()
{
  return __atomic_load_n(&g_active, __ATOMIC_ACQUIRE) ? &g_allocator : nullptr;
}

} // namespace

namespace ps4shim
{

int SetAllocator(const Allocator* table) noexcept
{
  if (table == nullptr || table->version != kAllocatorVersion ||
      table->size < sizeof(Allocator) || table->malloc == nullptr || table->free == nullptr)
    return -1;

  g_allocator = *table;
  __atomic_store_n(&g_active, true, __ATOMIC_RELEASE);
  return 0;
}

bool AllocatorActive() noexcept
{
  return __atomic_load_n(&g_active, __ATOMIC_ACQUIRE);
}

void* Malloc(std::size_t size) noexcept
{
  if (size == 0)
    size = 1;

  if (const auto* table = ActiveAllocator())
  {
    void* ptr = table->malloc(size);
    if (ptr == nullptr)
      errno = ENOMEM;
    return ptr;
  }

  void* ptr = BootstrapAlloc(size, kBootstrapAlign);
  if (ptr == nullptr)
    errno = ENOMEM;
  return ptr;
}

void Free(void* ptr) noexcept
{
  if (ptr == nullptr || IsBootstrapPointer(ptr))
    return;

  if (const auto* table = ActiveAllocator())
    table->free(ptr);
}

void* Calloc(std::size_t count, std::size_t size) noexcept
{
  if (count != 0 && size > static_cast<std::size_t>(-1) / count)
  {
    errno = ENOMEM;
    return nullptr;
  }

  const std::size_t total = count * size;
  if (const auto* table = ActiveAllocator())
  {
    if (table->calloc != nullptr)
      return table->calloc(count, size);
  }

  void* ptr = Malloc(total);
  if (ptr != nullptr)
    std::memset(ptr, 0, total);
  return ptr;
}

void* Realloc(void* ptr, std::size_t size) noexcept
{
  if (ptr == nullptr)
    return Malloc(size);
  if (size == 0)
  {
    Free(ptr);
    return nullptr;
  }

  std::size_t oldSize = 0;
  if (BootstrapSize(ptr, &oldSize))
  {
    void* replacement = Malloc(size);
    if (replacement == nullptr)
      return nullptr;
    std::memcpy(replacement, ptr, oldSize < size ? oldSize : size);
    return replacement;
  }

  if (const auto* table = ActiveAllocator())
  {
    if (table->realloc != nullptr)
      return table->realloc(ptr, size);
    errno = ENOMEM;
    return nullptr;
  }

  return nullptr;
}

int PosixMemalign(void** memptr, std::size_t alignment, std::size_t size) noexcept
{
  if (memptr == nullptr)
    return EINVAL;
  *memptr = nullptr;
  if (alignment == 0 || (alignment & (alignment - 1)) != 0 ||
      alignment % sizeof(void*) != 0)
    return EINVAL;

  if (const auto* table = ActiveAllocator())
  {
    if (table->posix_memalign != nullptr)
      return table->posix_memalign(memptr, alignment, size);
    return ENOMEM;
  }

  if (alignment > 4096)
    return ENOMEM;
  void* ptr = BootstrapAlloc(size, alignment);
  if (ptr == nullptr)
    return ENOMEM;
  *memptr = ptr;
  return 0;
}

std::uint64_t PointerBitsProbe(std::uint64_t value) noexcept
{
  std::uint64_t result = 0;
  ps4_shim_store_u64(&result, value);
  return ps4_shim_load_u64(&result);
}

} // namespace ps4shim

extern "C" int ps4_shim_set_allocator(const void* table) noexcept
{
  return ps4shim::SetAllocator(static_cast<const ps4shim::Allocator*>(table));
}

#ifndef PS4_SHIM_NO_C_SYMBOLS

extern "C" void* malloc(std::size_t size) noexcept
{
  return ps4shim::Malloc(size);
}

extern "C" void free(void* ptr) noexcept
{
  ps4shim::Free(ptr);
}

extern "C" void* calloc(std::size_t count, std::size_t size) noexcept
{
  return ps4shim::Calloc(count, size);
}

extern "C" void* realloc(void* ptr, std::size_t size) noexcept
{
  return ps4shim::Realloc(ptr, size);
}

extern "C" int posix_memalign(void** memptr, std::size_t alignment, std::size_t size) noexcept
{
  return ps4shim::PosixMemalign(memptr, alignment, size);
}

extern "C" void* aligned_alloc(std::size_t alignment, std::size_t size) noexcept
{
  void* ptr = nullptr;
  if (ps4shim::PosixMemalign(&ptr, alignment, size) != 0)
    return nullptr;
  return ptr;
}

extern "C" void* memalign(std::size_t alignment, std::size_t size) noexcept
{
  return aligned_alloc(alignment, size);
}

extern "C" void* valloc(std::size_t size) noexcept
{
  return aligned_alloc(16384, size);
}

extern "C" std::size_t malloc_usable_size(void* ptr) noexcept
{
  std::size_t size = 0;
  if (BootstrapSize(ptr, &size))
    return size;
  return 0;
}

#endif // PS4_SHIM_NO_C_SYMBOLS
