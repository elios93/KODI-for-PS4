/*
 * C++ operator new/delete for PS4 add-ons (thin glue over the C CRT).
 *
 * The allocation policy (host table vs bootstrap arena, and the guard
 * that keeps bootstrap pointers away from the host free()) lives in
 * ps4-addon-crt.c; this TU only provides the C++ allocation operators
 * that the C file cannot define.
 */

#include <cstddef>
#include <new>

extern "C" void* ps4crt_host_malloc(std::size_t size);
extern "C" void ps4crt_host_free(void* ptr);
extern "C" void* ps4crt_host_aligned_malloc(std::size_t size, std::size_t alignment);

void* operator new(std::size_t size)
{
  if (void* ptr = ps4crt_host_malloc(size))
    return ptr;
  throw std::bad_alloc();
}

void* operator new[](std::size_t size)
{
  return ::operator new(size);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept
{
  return ps4crt_host_malloc(size);
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept
{
  return ps4crt_host_malloc(size);
}

void* operator new(std::size_t size, std::align_val_t alignment)
{
  void* ptr = ps4crt_host_aligned_malloc(size, static_cast<std::size_t>(alignment));
  if (ptr != nullptr)
    return ptr;
  throw std::bad_alloc();
}

void* operator new[](std::size_t size, std::align_val_t alignment)
{
  return ::operator new(size, alignment);
}

void* operator new(std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept
{
  return ps4crt_host_aligned_malloc(size, static_cast<std::size_t>(alignment));
}

void operator delete(void* ptr) noexcept
{
  ps4crt_host_free(ptr);
}

void operator delete[](void* ptr) noexcept
{
  ps4crt_host_free(ptr);
}

void operator delete(void* ptr, std::size_t) noexcept
{
  ps4crt_host_free(ptr);
}

void operator delete[](void* ptr, std::size_t) noexcept
{
  ps4crt_host_free(ptr);
}

void operator delete(void* ptr, std::align_val_t) noexcept
{
  ps4crt_host_free(ptr);
}

void operator delete[](void* ptr, std::align_val_t) noexcept
{
  ps4crt_host_free(ptr);
}
