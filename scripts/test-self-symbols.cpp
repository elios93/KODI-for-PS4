/* Host test for PS4SelfSymbols.h: locating this image's own ELF header and
 * resolving symbols from its .dynsym, the way AddonDlSym must do on Orbis
 * where musl's dlsym(RTLD_DEFAULT) cannot see the kernel-loaded program.
 *
 * The test binary is linked with -rdynamic so its own globals (main,
 * check_symbols, ...) are exported to .dynsym, exactly like the Kodi eboot.
 */

#include "PS4SelfSymbols.h"

#include <cstdio>
#include <dlfcn.h>

static int failures = 0;

#define CHECK(cond, what)                                                     \
  do                                                                          \
  {                                                                           \
    if (!(cond))                                                              \
    {                                                                         \
      std::fprintf(stderr, "FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__);    \
      ++failures;                                                             \
    }                                                                         \
  } while (0)

int main(); /* address compared below, before its definition */

extern "C" __attribute__((noinline, used)) int exported_probe(int value)
{
  return value + 1;
}

static void check_symbols()
{
  const unsigned char* ehdr = reinterpret_cast<const unsigned char*>(
      ps4self::FindHeader(reinterpret_cast<uintptr_t>(&check_symbols)));
  CHECK(ehdr != nullptr, "finds this image's ELF header");
  CHECK(ehdr != nullptr && ehdr[0] == 0x7f && ehdr[1] == 'E' && ehdr[2] == 'L' && ehdr[3] == 'F',
        "header starts with the ELF magic");
  CHECK(ehdr != nullptr && ehdr == reinterpret_cast<const unsigned char*>(
                                   reinterpret_cast<uintptr_t>(ehdr) & ~uintptr_t{0xfff}),
        "header is page aligned");

  void* main_sym = ps4self::Resolve(reinterpret_cast<uintptr_t>(&check_symbols), "main");
  CHECK(main_sym == reinterpret_cast<void*>(&main), "resolves main to its address");
  CHECK(main_sym == dlsym(RTLD_DEFAULT, "main"), "matches dlsym(RTLD_DEFAULT) on the host");

  void* probe = ps4self::Resolve(reinterpret_cast<uintptr_t>(&check_symbols), "exported_probe");
  CHECK(probe == reinterpret_cast<void*>(&exported_probe), "resolves exported_probe");

  CHECK(ps4self::Resolve(reinterpret_cast<uintptr_t>(&check_symbols), "no_such_symbol_ps4") == nullptr,
        "unknown symbol resolves to null");
  CHECK(ps4self::Resolve(reinterpret_cast<uintptr_t>(&check_symbols), nullptr) == nullptr,
        "null symbol resolves to null");

  /* Bounds: a garbled header must be rejected instead of trusted. */
  unsigned char scratch[4096];
  for (unsigned i = 0; i < sizeof(scratch); ++i)
    scratch[i] = 0;
  CHECK(ps4self::ParseHeader(scratch, reinterpret_cast<uintptr_t>(&check_symbols)) == nullptr,
        "non-ELF candidate rejected");
  scratch[0] = 0x7f;
  scratch[1] = 'E';
  scratch[2] = 'L';
  scratch[3] = 'F';
  scratch[4] = 2; /* ELFCLASS64 */
  scratch[5] = 1; /* little endian */
  scratch[6] = 1; /* version */
  CHECK(ps4self::ParseHeader(scratch, reinterpret_cast<uintptr_t>(&check_symbols)) == nullptr,
        "header without program headers rejected");
}

int main()
{
  check_symbols();
  if (failures == 0)
    std::printf("test-self-symbols: PASS\n");
  return failures == 0 ? 0 : 1;
}
