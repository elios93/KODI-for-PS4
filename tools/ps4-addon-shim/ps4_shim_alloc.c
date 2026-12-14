/*
 * PS4 add-on allocator shim (C).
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

#include <errno.h>
#include <string.h>

#define PS4_BOOTSTRAP_SIZE (64 * 1024)
#define PS4_BOOTSTRAP_MAGIC 0x5053345348494d31ULL /* "PS4SHIM1" */
#define PS4_BOOTSTRAP_ALIGN 16

struct ps4_bootstrap_header
{
  uint64_t magic;
  uint64_t size;
};

static _Alignas(PS4_BOOTSTRAP_ALIGN) unsigned char g_bootstrap[PS4_BOOTSTRAP_SIZE];
static size_t g_bootstrapUsed;
static struct ps4shim_allocator g_allocator;
static int g_active;

static int is_in_bootstrap_arena(const void* ptr)
{
  const uintptr_t address = (uintptr_t)ptr;
  const uintptr_t begin = (uintptr_t)g_bootstrap;
  return address >= begin && address < begin + sizeof(g_bootstrap);
}

static void* bootstrap_alloc(size_t size, size_t alignment)
{
  if (size == 0)
    size = 1;
  if (alignment < PS4_BOOTSTRAP_ALIGN)
    alignment = PS4_BOOTSTRAP_ALIGN;
  if (alignment > 4096 || (alignment & (alignment - 1)) != 0)
    return NULL;
  /* Overflow guard: reject any request that cannot fit the arena before
   * doing pointer arithmetic, so payload + size can never wrap. */
  if (size > PS4_BOOTSTRAP_SIZE)
    return NULL;

  const uintptr_t base = (uintptr_t)g_bootstrap;
  const uintptr_t arenaEnd = base + sizeof(g_bootstrap);

  /* Reserve the range with a CAS loop: allocations before module_start are
   * expected on the loader thread, but a racing early thread must never be
   * handed an overlapping range. */
  size_t used = __atomic_load_n(&g_bootstrapUsed, __ATOMIC_RELAXED);
  for (;;)
  {
    const uintptr_t raw = base + used;
    const uintptr_t payload =
        (raw + sizeof(struct ps4_bootstrap_header) + alignment - 1) & ~(uintptr_t)(alignment - 1);
    const uintptr_t end = payload + size;
    if (end > arenaEnd)
      return NULL;

    const size_t newUsed = (size_t)(end - base);
    if (__atomic_compare_exchange_n(&g_bootstrapUsed, &used, newUsed, 0, __ATOMIC_RELAXED,
                                    __ATOMIC_RELAXED))
    {
      struct ps4_bootstrap_header* header =
          (struct ps4_bootstrap_header*)(payload - sizeof(struct ps4_bootstrap_header));
      header->magic = PS4_BOOTSTRAP_MAGIC;
      header->size = size;
      return (void*)payload;
    }
    /* CAS failed: `used` now holds the current value; retry. */
  }
}

static int bootstrap_size(const void* ptr, size_t* size)
{
  if (!is_in_bootstrap_arena(ptr))
    return 0;
  const struct ps4_bootstrap_header* header = (const struct ps4_bootstrap_header*)(
      (const unsigned char*)ptr - sizeof(struct ps4_bootstrap_header));
  if (header->magic != PS4_BOOTSTRAP_MAGIC)
    return 0;
  *size = (size_t)header->size;
  return 1;
}

static const struct ps4shim_allocator* active_allocator(void)
{
  return __atomic_load_n(&g_active, __ATOMIC_ACQUIRE) ? &g_allocator : NULL;
}

int ps4shim_set_allocator(const struct ps4shim_allocator* table)
{
  if (table == NULL || table->version != PS4SHIM_ALLOCATOR_VERSION ||
      table->size < PS4SHIM_ALLOCATOR_MIN_SIZE || table->malloc == NULL || table->free == NULL)
    return -1;

  /* Copy only what the host actually provided: a 48-byte v1 table must not
   * be over-read into the optional 56-byte fields. */
  struct ps4shim_allocator copy;
  memset(&copy, 0, sizeof(copy));
  const size_t copyBytes =
      table->size < sizeof(struct ps4shim_allocator) ? table->size : sizeof(struct ps4shim_allocator);
  memcpy(&copy, table, copyBytes);
  g_allocator = copy;
  __atomic_store_n(&g_active, 1, __ATOMIC_RELEASE);
  return 0;
}

int ps4shim_allocator_active(void)
{
  return __atomic_load_n(&g_active, __ATOMIC_ACQUIRE);
}

int ps4shim_is_bootstrap_pointer(const void* ptr)
{
  return is_in_bootstrap_arena(ptr);
}

uint64_t ps4shim_usable_size(void* ptr)
{
  size_t size = 0;
  if (bootstrap_size(ptr, &size))
    return (uint64_t)size;

  const struct ps4shim_allocator* table = active_allocator();
  if (table != NULL && table->size >= PS4SHIM_ALLOCATOR_USABLE_SIZE_OFFSET + sizeof(uint64_t) &&
      table->malloc_usable_size != NULL)
    return table->malloc_usable_size(ptr);
  return 0;
}

void* ps4shim_malloc(size_t size)
{
  if (size == 0)
    size = 1;

  const struct ps4shim_allocator* table = active_allocator();
  if (table != NULL)
  {
    void* ptr = table->malloc(size);
    if (ptr == NULL)
      errno = ENOMEM;
    return ptr;
  }

  void* ptr = bootstrap_alloc(size, PS4_BOOTSTRAP_ALIGN);
  if (ptr == NULL)
    errno = ENOMEM;
  return ptr;
}

void ps4shim_free(void* ptr)
{
  if (ptr == NULL || is_in_bootstrap_arena(ptr))
    return;

  const struct ps4shim_allocator* table = active_allocator();
  if (table != NULL)
    table->free(ptr);
}

void* ps4shim_calloc(size_t count, size_t size)
{
  if (count != 0 && size > (size_t)-1 / count)
  {
    errno = ENOMEM;
    return NULL;
  }

  const size_t total = count * size;
  const struct ps4shim_allocator* table = active_allocator();
  if (table != NULL && table->calloc != NULL)
    return table->calloc(count, size);

  void* ptr = ps4shim_malloc(total);
  if (ptr != NULL)
    memset(ptr, 0, total);
  return ptr;
}

void* ps4shim_realloc(void* ptr, size_t size)
{
  if (ptr == NULL)
    return ps4shim_malloc(size);
  if (size == 0)
  {
    ps4shim_free(ptr);
    return NULL;
  }

  size_t oldSize = 0;
  if (bootstrap_size(ptr, &oldSize))
  {
    void* replacement = ps4shim_malloc(size);
    if (replacement == NULL)
      return NULL;
    memcpy(replacement, ptr, oldSize < size ? oldSize : size);
    return replacement;
  }

  const struct ps4shim_allocator* table = active_allocator();
  if (table != NULL)
  {
    if (table->realloc != NULL)
      return table->realloc(ptr, size);
    errno = ENOMEM;
    return NULL;
  }

  return NULL;
}

int ps4shim_posix_memalign(void** memptr, size_t alignment, size_t size)
{
  if (memptr == NULL)
    return EINVAL;
  *memptr = NULL;
  if (alignment == 0 || (alignment & (alignment - 1)) != 0 ||
      alignment % sizeof(void*) != 0)
    return EINVAL;

  const struct ps4shim_allocator* table = active_allocator();
  if (table != NULL)
  {
    if (table->posix_memalign != NULL)
      return table->posix_memalign(memptr, alignment, size);
    return ENOMEM;
  }

  if (alignment > 4096)
    return ENOMEM;
  void* ptr = bootstrap_alloc(size, alignment);
  if (ptr == NULL)
    return ENOMEM;
  *memptr = ptr;
  return 0;
}

uint64_t ps4shim_pointer_bits_probe(uint64_t value)
{
  uint64_t result = 0;
  ps4_shim_store_u64(&result, value);
  return ps4_shim_load_u64(&result);
}

int ps4_shim_set_allocator(const void* table)
{
  return ps4shim_set_allocator((const struct ps4shim_allocator*)table);
}

int ps4_shim_is_bootstrap(const void* ptr)
{
  return ps4shim_is_bootstrap_pointer(ptr);
}

#ifndef PS4_SHIM_NO_C_SYMBOLS

void* malloc(size_t size)
{
  return ps4shim_malloc(size);
}

void free(void* ptr)
{
  ps4shim_free(ptr);
}

void* calloc(size_t count, size_t size)
{
  return ps4shim_calloc(count, size);
}

void* realloc(void* ptr, size_t size)
{
  return ps4shim_realloc(ptr, size);
}

int posix_memalign(void** memptr, size_t alignment, size_t size)
{
  return ps4shim_posix_memalign(memptr, alignment, size);
}

void* aligned_alloc(size_t alignment, size_t size)
{
  void* ptr = NULL;
  if (ps4shim_posix_memalign(&ptr, alignment, size) != 0)
    return NULL;
  return ptr;
}

void* memalign(size_t alignment, size_t size)
{
  return aligned_alloc(alignment, size);
}

void* valloc(size_t size)
{
  return aligned_alloc(16384, size);
}

size_t malloc_usable_size(void* ptr)
{
  return (size_t)ps4shim_usable_size(ptr);
}

#endif /* PS4_SHIM_NO_C_SYMBOLS */
