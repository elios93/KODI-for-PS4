/*
 * PS4 add-on CRT.
 *
 * This file is linked into every SELF/PRX add-on built with the Kodi PS4
 * recipe.  It has two jobs:
 *
 *  1. Run the ELF .init_array.  sceKernelLoadStartModule() calls _init,
 *     not DT_INIT_ARRAY; without this the add-on's C++ static objects
 *     (including every `static const std::string`) stay zero-initialised.
 *
 *  2. Route C++ operator new/delete and the C allocator symbols through the
 *     table that Kodi passes in module_start().  A SELF cannot import the
 *     main executable's malloc/free, so otherwise the add-on has a private
 *     heap and Kodi corrupts its own heap when it frees an add-on-created
 *     std::string, std::vector, PVR channel/provider, or C allocation.
 *
 * Both sides must agree on PS4AddonAllocator.h.  If the host does not pass a
 * compatible table (or an older Kodi loads the module), the CRT falls back to
 * the add-on's static libc, preserving the previous behaviour.
 */

#include "PS4AddonAllocator.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>

#include <stdlib.h>

extern "C" void __cxa_finalize(void*) __attribute__((weak));
extern "C" void* __dso_handle;
extern "C" int posix_memalign(void**, std::size_t, std::size_t);

/* Optional C-allocator shim (libps4addonshim.a).  Older add-ons built
 * without the shim do not reference this symbol. */
extern "C" int ps4_shim_set_allocator(const void*) __attribute__((weak));

/* Experimental C-allocator path.  The default recipe keeps the add-on's
 * static libc heap; the operator new/delete bridge above is always active.
 * Defining PS4_ADDON_HOSTALLOC_WRAP exposes __wrap_malloc/free/... and
 * requires the linker flags --wrap=...; it is not used by the validated
 * recipe (see docs/sessions/2026-12-07-crash-delayed-heap.md). */
#if defined(PS4_ADDON_HOSTALLOC_WRAP)
extern "C" void* __real_malloc(std::size_t);
extern "C" void __real_free(void*);
extern "C" void* __real_calloc(std::size_t, std::size_t);
extern "C" void* __real_realloc(void*, std::size_t);
extern "C" int __real_posix_memalign(void**, std::size_t, std::size_t);
#endif

using init_fn = void (*)(void);

extern init_fn __init_array_start[];
extern init_fn __init_array_end[];
extern init_fn __fini_array_start[];
extern init_fn __fini_array_end[];

namespace
{

PS4Addon::Allocator g_allocator{};
bool g_hasAllocator = false;

void run_init_array()
{
  for (init_fn* fn = __init_array_start; fn < __init_array_end; ++fn)
  {
    if (*fn != nullptr)
      (*fn)();
  }
}

void run_fini_array()
{
  for (init_fn* fn = __fini_array_end; fn > __fini_array_start; --fn)
  {
    if (*(fn - 1) != nullptr)
      (*(fn - 1))();
  }
}

void* fallback_malloc(std::size_t size)
{
  return std::malloc(size != 0 ? size : 1);
}

void fallback_free(void* ptr)
{
  std::free(ptr);
}

void* host_malloc(std::size_t size)
{
  if (g_hasAllocator)
    return g_allocator.malloc(size != 0 ? size : 1);
  return fallback_malloc(size);
}

void host_free(void* ptr)
{
  if (ptr == nullptr)
    return;

  if (g_hasAllocator)
    g_allocator.free(ptr);
  else
    fallback_free(ptr);
}

void* host_aligned_malloc(std::size_t size, std::size_t alignment)
{
  void* ptr = nullptr;

  if (g_hasAllocator)
  {
    if (g_allocator.posix_memalign(&ptr, alignment, size != 0 ? size : 1) != 0)
      return nullptr;
    return ptr;
  }

  if (::posix_memalign(&ptr, alignment, size != 0 ? size : 1) != 0)
    return nullptr;
  return ptr;
}

} // namespace

extern "C" int module_start(std::size_t args, const void* argp)
{
  if (argp != nullptr && args >= sizeof(PS4Addon::Allocator))
  {
    const auto* table = static_cast<const PS4Addon::Allocator*>(argp);
    if (table->version == PS4Addon::ALLOCATOR_VERSION && table->size >= sizeof(PS4Addon::Allocator) &&
        table->malloc != nullptr && table->free != nullptr)
    {
      g_allocator = *table;
      g_hasAllocator = true;
      if (ps4_shim_set_allocator != nullptr)
        ps4_shim_set_allocator(table);
    }
  }

  /*
   * The constructor list runs after the allocator is installed: several
   * add-ons construct namespace-scope std::string objects here.
   */
  run_init_array();
  return 0;
}

extern "C" int module_stop(std::size_t args, const void* argp)
{
  (void)args;
  (void)argp;

  run_fini_array();

  /*
   * C++ destructors registered through __cxa_atexit belong to this module.
   * Run them while the code is still mapped.
   */
  if (__cxa_finalize != nullptr)
    __cxa_finalize(&__dso_handle);

  return 0;
}

/* ------------------------------------------------------------------------- */
/* operator new/delete                                                       */
/* ------------------------------------------------------------------------- */

void* operator new(std::size_t size)
{
  if (void* ptr = host_malloc(size))
    return ptr;
  throw std::bad_alloc();
}

void* operator new[](std::size_t size)
{
  return ::operator new(size);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept
{
  return host_malloc(size);
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept
{
  return host_malloc(size);
}

void* operator new(std::size_t size, std::align_val_t alignment)
{
  if (void* ptr = host_aligned_malloc(size, static_cast<std::size_t>(alignment)))
    return ptr;
  throw std::bad_alloc();
}

void* operator new[](std::size_t size, std::align_val_t alignment)
{
  return ::operator new(size, alignment);
}

void* operator new(std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept
{
  return host_aligned_malloc(size, static_cast<std::size_t>(alignment));
}

void* operator new[](std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept
{
  return host_aligned_malloc(size, static_cast<std::size_t>(alignment));
}

void operator delete(void* ptr) noexcept
{
  host_free(ptr);
}

void operator delete[](void* ptr) noexcept
{
  host_free(ptr);
}

void operator delete(void* ptr, std::size_t) noexcept
{
  host_free(ptr);
}

void operator delete[](void* ptr, std::size_t) noexcept
{
  host_free(ptr);
}

void operator delete(void* ptr, const std::nothrow_t&) noexcept
{
  host_free(ptr);
}

void operator delete[](void* ptr, const std::nothrow_t&) noexcept
{
  host_free(ptr);
}

void operator delete(void* ptr, std::align_val_t) noexcept
{
  host_free(ptr);
}

void operator delete[](void* ptr, std::align_val_t) noexcept
{
  host_free(ptr);
}

void operator delete(void* ptr, std::size_t, std::align_val_t) noexcept
{
  host_free(ptr);
}

void operator delete[](void* ptr, std::size_t, std::align_val_t) noexcept
{
  host_free(ptr);
}

void operator delete(void* ptr, std::align_val_t, const std::nothrow_t&) noexcept
{
  host_free(ptr);
}

void operator delete[](void* ptr, std::align_val_t, const std::nothrow_t&) noexcept
{
  host_free(ptr);
}

/* ------------------------------------------------------------------------- */
/* C allocator (experimental; opt-in with PS4_ADDON_HOSTALLOC_WRAP)           */
/* ------------------------------------------------------------------------- */

#if defined(PS4_ADDON_HOSTALLOC_WRAP)

/* Link with --wrap=malloc --wrap=free --wrap=calloc --wrap=realloc
 * --wrap=posix_memalign.  The --real symbols stay in the module's static
 * libc for the pre-module_start fallback. */

extern "C" void* __wrap_malloc(std::size_t size)
{
  return host_malloc(size);
}

extern "C" void __wrap_free(void* ptr)
{
  host_free(ptr);
}

extern "C" void* __wrap_calloc(std::size_t count, std::size_t size)
{
  if (g_hasAllocator && g_allocator.calloc != nullptr)
    return g_allocator.calloc(count, size);
  return __real_calloc(count, size);
}

extern "C" void* __wrap_realloc(void* ptr, std::size_t size)
{
  if (g_hasAllocator && g_allocator.realloc != nullptr)
    return g_allocator.realloc(ptr, size);
  return __real_realloc(ptr, size);
}

extern "C" int __wrap_posix_memalign(void** memptr, std::size_t alignment, std::size_t size)
{
  if (g_hasAllocator && g_allocator.posix_memalign != nullptr)
    return g_allocator.posix_memalign(memptr, alignment, size);
  return __real_posix_memalign(memptr, alignment, size);
}

#endif // PS4_ADDON_HOSTALLOC_WRAP
