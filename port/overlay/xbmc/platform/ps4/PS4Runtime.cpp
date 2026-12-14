/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PS4Runtime.h"

#include "PS4AddonAllocator.h"
#include "PS4BulkMemory.h"
#include "PS4HardwareProfile.h"
#include "PS4Journal.h"
#include "PS4KState.h"
#include "PS4MemCanary.h"
#include "PS4ModuleFile.h"
#include "PS4OwnerHooks.h"
#include "PS4OwnerLimits.h"
#include "PS4OwnerRegistry.h"
#include "PS4Perf.h"
#include "PS4ProcFs.h"
#include "PS4RamHeap.h"
#include "PS4SelfSymbols.h"
#include "PS4RamProbe.h"
#include "PS4Safety.h"
#include "PS4Time.h"
#include "ServiceBroker.h"
#include "messaging/ApplicationMessenger.h"
#include "utils/MemUtils.h"
#include "utils/log.h"

#include <atomic>
#include <cerrno>
#include <chrono>
#include <thread>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>

#include <fcntl.h>
#include <malloc.h>
#include <sys/stat.h>
#include <pthread.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <unistd.h>

#if defined(__ORBIS__)
#include <orbis/libkernel.h>

extern "C" void PS4CryptoSetDirectAllocator();
/* Kernel objects (threads, mutexes, condition variables) live in a pool
 * separate from flexible/direct memory.  OpenOrbis may not declare this. */
extern "C" int sceKernelInternalMemoryGetAvailableSize(size_t* size);

/* OpenOrbis' sysconf() returns stub values for the memory and CPU queries
 * (page size -1, a handful of physical pages).  CPython's os.sysconf() and
 * Kodi's hardware profile both use them, so translate the queries to the
 * native pools.  The direct pool is the memory the application can use. */
extern "C" long __real_sysconf(int name);

/* The direct-pool size is fixed for the process lifetime; cache it so
 * os.sysconf() does not repeat the kernel query on every call. */
static uint64_t PS4DirectTotalBytes()
{
  static std::atomic<uint64_t> cached{0};
  uint64_t total = cached.load(std::memory_order_relaxed);
  if (total == 0)
  {
    total = sceKernelGetDirectMemorySize();
    if (total != 0)
      cached.store(total, std::memory_order_relaxed);
  }
  return total;
}

extern "C" long __wrap_sysconf(int name)
{
  constexpr long kPageSize = 16384;
  switch (name)
  {
    case _SC_PAGESIZE:
      return kPageSize;

    case _SC_PHYS_PAGES:
    {
      const uint64_t total = PS4DirectTotalBytes();
      if (total > 0)
        return static_cast<long>(total / static_cast<uint64_t>(kPageSize));
      break;
    }

    case _SC_AVPHYS_PAGES:
    {
      const uint64_t total = PS4DirectTotalBytes();
      if (total == 0)
        break;
      const uint64_t available = KODI::MEMORY::GetAvailableDirectMemorySize();
      return static_cast<long>(available / static_cast<uint64_t>(kPageSize));
    }

    case _SC_NPROCESSORS_CONF:
    case _SC_NPROCESSORS_ONLN:
      /* Both PS4 models expose eight Jaguar cores; the Orbis value is 0. */
      return 8;

    default:
      break;
  }
  return __real_sysconf(name);
}
#endif

namespace
{

std::atomic<bool> g_started{false};
std::atomic<bool> g_shuttingDown{false};

struct PS4ModuleEntry
{
  uint32_t handle{0};
  std::string path;
  int refs{0};
  bool loaded{false};
};

std::mutex g_moduleMutex;
std::map<std::string, PS4ModuleEntry> g_modules;

/* Passed as argp to sceKernelLoadStartModule().  The add-on CRT copies it
 * before .init_array and uses it for operator new/delete, so objects created
 * by the add-on live on Kodi's heap and can be freed by Kodi. */
std::uint64_t AddonMallocUsableSize(void* ptr)
{
  /* Host allocations handed to add-ons usually live in the RAM arena or a
   * bulk block, whose metadata does not sit where musl expects its chunk
   * header: ::malloc_usable_size() would return garbage for them (the same
   * fault __wrap_realloc guards against).  Ask the owning allocator first. */
  if (ptr == nullptr)
    return 0;
  if (ps4_ram_owns(ptr))
    return static_cast<std::uint64_t>(ps4_ram_usable_size(ptr));
  if (const size_t bulkSize = ps4_bulk_usable_size(ptr); bulkSize != 0)
    return static_cast<std::uint64_t>(bulkSize);
  return static_cast<std::uint64_t>(::malloc_usable_size(ptr));
}

/* dlopen family for add-ons, backed by the PS4 module host.  Add-ons that
 * dlopen their own payloads resolve
 * these through the CRT table; a plain dlopen does not exist for SELF
 * modules on Orbis.  The error text lives in a fixed buffer: handing out
 * std::string storage let a second thread's SetDlError reallocate and free
 * the buffer while the first caller was still reading it.  A fixed buffer
 * is never freed, so concurrent readers see at worst the previous message
 * (dlerror strings may be overwritten by the next call, per POSIX). */
std::mutex g_dlErrorMutex;
char g_dlErrorBuf[256] = {};

void SetDlError(const std::string& message)
{
  std::lock_guard lock(g_dlErrorMutex);
  std::snprintf(g_dlErrorBuf, sizeof(g_dlErrorBuf), "%s", message.c_str());
}

extern "C" void* __real_dlsym(void* handle, const char* symbol);

/* RTLD_DEFAULT sentinel: dlopen(NULL) must yield a valid handle for
 * the main program (POSIX); ctypes' PyDLL(None) relies on it. */
char g_mainDlHandleAnchor;

void* AddonDlOpen(const char* path, int /*flags*/)
{
  if (path == nullptr || path[0] == '\0')
    return &g_mainDlHandleAnchor;
  void* handle = nullptr;
  if (!PS4ModuleLoad(path, &handle))
  {
    SetDlError(std::string("dlopen: cannot load ") + path);
    return nullptr;
  }
  return handle;
}

void* AddonDlSym(void* handle, const char* symbol)
{
  if (symbol == nullptr || symbol[0] == '\0')
  {
    SetDlError("dlsym: cannot resolve (null)");
    return nullptr;
  }
  if (handle == nullptr || handle == &g_mainDlHandleAnchor)
  {
    /* The Orbis kernel loads the main program itself, so musl's dlsym does
     * not see its .dynsym (ctypes.CDLL(None) resolved nothing).  Search our
     * own dynamic table first and keep dlsym as the fallback. */
    void* address = ps4self::Resolve(reinterpret_cast<uintptr_t>(&AddonDlSym), symbol);
    if (address == nullptr)
      address = __real_dlsym(RTLD_DEFAULT, symbol);
    if (address == nullptr)
      SetDlError(std::string("dlsym: cannot resolve ") + symbol);
    return address;
  }
  void* address = nullptr;
  if (!PS4ModuleResolve(handle, symbol, &address))
  {
    SetDlError(std::string("dlsym: cannot resolve ") + symbol);
    return nullptr;
  }
  return address;
}

int AddonDlClose(void* handle)
{
  if (handle != nullptr && handle != &g_mainDlHandleAnchor)
    PS4ModuleUnload(handle);
  return 0;
}

char* AddonDlError()
{
  std::lock_guard lock(g_dlErrorMutex);
  return g_dlErrorBuf;
}

extern "C" void* __wrap_dlopen(const char* path, int flags)
{
  return AddonDlOpen(path, flags);
}

extern "C" void* __wrap_dlsym(void* handle, const char* symbol)
{
  return AddonDlSym(handle, symbol);
}

extern "C" int __wrap_dlclose(void* handle)
{
  return AddonDlClose(handle);
}

extern "C" char* __wrap_dlerror(void)
{
  return AddonDlError();
}

/* Add-on allocations go through the ownership-tracked arena instead of the
 * host libc flex heap.  A flex/mmap musl chunk can sit with its chunk
 * header in an unmapped guard page (payload exactly at a mapping base):
 * freeing it through plain musl free() then dereferences [ptr-8] in the
 * gap and SIGSEGVs — the rc_client_destroy stop crash (GAME-02b).  Arena
 * blocks are recognized by ps4_ram_owns() on the way out, bulk blocks by
 * their header check in ps4_heap_free(), so every pointer handed to an
 * add-on through this table has a matching tracked free.  The libc
 * fallbacks only fire when the arena cannot satisfy the request. */
void* AddonMalloc(std::size_t size)
{
  if (void* pointer =
          ps4_ram_alloc_ex(size != 0 ? size : 1, "addon-malloc", PS4_RAM_DEFAULT,
                           PS4_RAM_DOMAIN_P2))
    return pointer;
  return std::malloc(size);
}

void AddonFree(void* pointer)
{
  ps4_heap_free(pointer);
}

void* AddonCalloc(std::size_t count, std::size_t size)
{
  if (size != 0 && count > SIZE_MAX / size)
  {
    errno = ENOMEM;
    return nullptr;
  }
  const std::size_t total = count * size;
  if (void* pointer = ps4_ram_alloc_ex(total != 0 ? total : 1, "addon-calloc",
                                       PS4_RAM_DEFAULT, PS4_RAM_DOMAIN_P2))
  {
    std::memset(pointer, 0, total);
    return pointer;
  }
  return std::calloc(count, size);
}

void* AddonRealloc(void* pointer, std::size_t size)
{
  if (pointer == nullptr)
    return AddonMalloc(size);
  if (size == 0)
  {
    AddonFree(pointer);
    return nullptr;
  }
  if (ps4_bulk_usable_size(pointer) != 0)
    return ps4_bulk_realloc(pointer, size, "addon-realloc");
  return ps4_heap_realloc(pointer, size, "addon-realloc");
}

int AddonPosixMemalign(void** memptr, std::size_t alignment, std::size_t size)
{
  if (memptr == nullptr)
    return EINVAL;
  *memptr = nullptr;
  if (void* pointer = ps4_ram_alloc_aligned(size != 0 ? size : 1, alignment,
                                            "addon-memalign", PS4_RAM_DEFAULT,
                                            PS4_RAM_DOMAIN_P2))
  {
    *memptr = pointer;
    return 0;
  }
  return ::posix_memalign(memptr, alignment, size);
}

PS4Addon::Allocator g_addonAllocator{PS4Addon::ALLOCATOR_VERSION,
                                     sizeof(PS4Addon::Allocator),
                                     AddonMalloc,
                                     AddonFree,
                                     AddonCalloc,
                                     AddonRealloc,
                                     AddonPosixMemalign,
                                     AddonMallocUsableSize,
                                     AddonDlOpen,
                                     AddonDlSym,
                                     AddonDlClose,
                                     AddonDlError};

using ModuleFileInfo = PS4ModuleFileInfo;

const char* ModuleFileFormat(const ModuleFileInfo& file)
{
  if (file.self)
    return file.elf ? "self" : "self(no-elf)";
  return file.elf ? "elf" : "unknown";
}

const char* ModuleErrorName(uint32_t rc)
{
  switch (rc)
  {
    case 0x80020001:
      return "EPERM";
    case 0x80020002:
      return "ENOENT";
    case 0x80020008:
      return "ENOEXEC";
    case 0x8002000c:
      return "ENOMEM";
    case 0x8002000d:
      return "EACCES";
    default:
      return "UNKNOWN";
  }
}

ModuleFileInfo InspectModuleFile(const char* path)
{
  return PS4InspectModuleFile(path);
}

/* Lifecycle owner registry: one entry per add-on ID.  It records create,
 * instance, destroy and memory transitions so the runtime can detect
 * orphaned destroys or duplicate creates before they turn into a double
 * free, and can hold each add-on to a direct-memory budget. */
ps4owner::Registry g_ownerRegistry;

constexpr int kOwnerStackDepth = 16;
constexpr uint64_t kMegabyte = 1024ULL * 1024ULL;

struct ThreadOwnerStack
{
  int index[kOwnerStackDepth];
  int depth{0};
};

pthread_key_t g_ownerKey;
pthread_once_t g_ownerKeyOnce = PTHREAD_ONCE_INIT;
std::atomic<bool> g_ownerKeyValid{false};
std::atomic<bool> g_ownerHooksInstalled{false};

void DestroyThreadOwnerStack(void* value)
{
  std::free(value);
}

void CreateOwnerKey()
{
  g_ownerKeyValid.store(pthread_key_create(&g_ownerKey, DestroyThreadOwnerStack) == 0,
                        std::memory_order_relaxed);
}

ThreadOwnerStack* PeekThreadOwnerStack()
{
  pthread_once(&g_ownerKeyOnce, CreateOwnerKey);
  if (!g_ownerKeyValid.load(std::memory_order_relaxed))
    return nullptr;
  return static_cast<ThreadOwnerStack*>(pthread_getspecific(g_ownerKey));
}

ThreadOwnerStack* GetThreadOwnerStack()
{
  auto* stack = PeekThreadOwnerStack();
  if (stack != nullptr)
    return stack;

  stack = static_cast<ThreadOwnerStack*>(std::calloc(1, sizeof(ThreadOwnerStack)));
  if (stack == nullptr)
    return nullptr;
  if (pthread_setspecific(g_ownerKey, stack) != 0)
  {
    std::free(stack);
    return nullptr;
  }
  return stack;
}

int EnsureOwner(const char* addonId)
{
  const char* id = (addonId != nullptr && addonId[0] != '\0') ? addonId : "?";
  bool created = false;
  const int index = g_ownerRegistry.FindOrCreate(id, &created);
  if (index < 0 || !created)
    return index;

  uint64_t softBytes = 0;
  uint64_t hardBytes = 0;
  ps4owner::LoadOwnerLimits("/data/kodi-ps4/owner-limits.conf", id, &softBytes, &hardBytes);
  g_ownerRegistry.SetLimits(index, softBytes, hardBytes);
  CLog::Log(LOGINFO, "PS4OWNER limits id={} soft_mb={} hard_mb={}", id,
            static_cast<unsigned long long>(softBytes / kMegabyte),
            static_cast<unsigned long long>(hardBytes / kMegabyte));
  return index;
}

int OwnerHookIndex()
{
  auto* stack = PeekThreadOwnerStack();
  if (stack == nullptr || stack->depth <= 0)
    return -1;
  return stack->index[stack->depth - 1];
}

int OwnerHookAdmit(int owner, uint64_t bytes, int* softHit)
{
  return g_ownerRegistry.Admit(owner, bytes, softHit) ? 1 : 0;
}

void OwnerHookAccount(int owner, int64_t bytes)
{
  g_ownerRegistry.Account(owner, bytes);
}

void InstallOwnerHooks()
{
  bool expected = false;
  if (g_ownerHooksInstalled.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
    PS4OwnerHooksInstall(OwnerHookIndex, OwnerHookAdmit, OwnerHookAccount);
}

bool RuntimeEnabled()
{
  const char* env = std::getenv("PS4_RUNTIME");
  return env == nullptr || env[0] == '\0' || std::strcmp(env, "0") != 0;
}

} // namespace

#if PS4_DIAG
void PS4RuntimeBootTrace(const char* step, bool reset)
{
  const int flags = O_WRONLY | O_CREAT | (reset ? O_TRUNC : O_APPEND);
  const int fd = open("/data/kodi-ps4/boot-trace.log", flags, 0644);
  if (fd < 0)
    return;

  char line[160];
  const int length =
      std::snprintf(line, sizeof(line), "t=%llu step=%s\n",
                    static_cast<unsigned long long>(kodi::ps4::NowUs()),
                    step != nullptr ? step : "?");
  if (length > 0)
  {
    const size_t total =
        static_cast<size_t>(length) < sizeof(line) ? static_cast<size_t>(length) : sizeof(line) - 1;
    (void)write(fd, line, total);
  }
  close(fd);
}
#endif

void PS4RuntimeStart()
{
  PS4RuntimeBootTrace("runtime-enter");

  if (!RuntimeEnabled())
  {
    PS4RuntimeBootTrace("runtime-disabled");
    return;
  }

  bool expected = false;
  if (!g_started.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
  {
    PS4RuntimeBootTrace("runtime-already");
    return;
  }

  g_shuttingDown.store(false, std::memory_order_relaxed);
  /* The journal is the runtime's own event record; it stays bounded and
   * allocates nothing, so starting it before the rest is safe. */
  ps4journal::Init();
  const auto bootStart = std::chrono::steady_clock::now();
  InstallOwnerHooks();
#if PS4_DIAG
  PS4PerfInit();
#endif
  PS4RuntimeBootTrace("perf-ok");
  PS4SafetyInit();
  PS4RuntimeBootTrace("safety-ok");
  PS4RamHeapInit();
  PS4RuntimeBootTrace("heap-ok");
#if defined(__ORBIS__)
  PS4CryptoSetDirectAllocator();
  PS4RuntimeBootTrace("crypto-ok");
#endif
  PS4BulkMemoryInit();
  PS4RuntimeBootTrace("bulk-ok");
  PS4RamProbeStart();
  PS4RuntimeBootTrace("probe-ok");
  KODI::PLATFORM::PS4::StartKernelStateWatcher();
  PS4RuntimeBootTrace("kstate-ok");
#if defined(__ORBIS__)
  ps4procfs::Init();
  PS4RuntimeBootTrace("procfs-ok");
#endif

#if PS4_DIAG
  const uint32_t tscMHz = PS4PerfTscMHz();
#else
  const uint32_t tscMHz = 0;
#endif
  CLog::Log(LOGINFO, "PS4RUNTIME start tsc_mhz={} flex_kb={} direct_kb={}", tscMHz,
            KODI::MEMORY::GetAvailableFlexibleMemorySize() / 1024,
            KODI::MEMORY::GetAvailableDirectMemorySize() / 1024);
  ps4journal::Event("runtime", 6, "evt=start tsc_mhz=%u flex_kb=%llu direct_kb=%llu",
                    tscMHz,
                    static_cast<unsigned long long>(
                        KODI::MEMORY::GetAvailableFlexibleMemorySize() / 1024),
                    static_cast<unsigned long long>(
                        KODI::MEMORY::GetAvailableDirectMemorySize() / 1024));
  CLog::Log(LOGINFO, "PS4RUNTIME sysconf page={} phys_pages={} avail_pages={} cores={}",
            sysconf(_SC_PAGESIZE), sysconf(_SC_PHYS_PAGES), sysconf(_SC_AVPHYS_PAGES),
            sysconf(_SC_NPROCESSORS_ONLN));
#if PS4_DIAG
  /* Diagnostics only (sysctl conversation + pthread canaries): they
   * solely log, so run them off the critical path on a detached thread.
   * Release builds skip them entirely. */
  std::thread([]() {
  /* Prove the FreeBSD sysctl conversation once per boot: OpenOrbis' header
   * stub fails silently, so these values must come from the kernel itself
   * (name resolved through CTL_SYSCTL_NAME2OID, read via syscall 202). */
  {
    char model[64] = {};
    size_t modelLen = sizeof(model);
    const int modelRc = PS4SysctlByName("hw.model", model, &modelLen, nullptr, 0);
    int ncpu = 0;
    size_t ncpuLen = sizeof(ncpu);
    const int ncpuRc = PS4SysctlByName("hw.ncpu", &ncpu, &ncpuLen, nullptr, 0);
    long pagesize = 0;
    size_t pageLen = sizeof(pagesize);
    const int pageRc = PS4SysctlByName("hw.pagesize", &pagesize, &pageLen, nullptr, 0);
    CLog::Log(LOGINFO,
              "PS4RUNTIME sysctl hw.model='{}' rc={} hw.ncpu={} rc={} hw.pagesize={} rc={} errno={}",
              modelRc == 0 ? model : "", modelRc, ncpuRc == 0 ? ncpu : -1, ncpuRc,
              pageRc == 0 ? pagesize : -1L, pageRc, errno);
    /* Per-CPU tick counters + frequency, when the kernel exposes them: the
     * raw material for measuring real CPU headroom instead of estimating. */
    long cpTimes[64] = {};
    size_t cpLen = sizeof(cpTimes);
    const int cpRc = PS4SysctlByName("kern.cp_times", cpTimes, &cpLen, nullptr, 0);
    int freq = 0;
    size_t freqLen = sizeof(freq);
    const int freqRc = PS4SysctlByName("dev.cpu.0.freq", &freq, &freqLen, nullptr, 0);
    unsigned long long cpTotal = 0;
    if (cpRc == 0)
      for (size_t i = 0; i < cpLen / sizeof(long); ++i)
        cpTotal += static_cast<unsigned long long>(cpTimes[i]);
    CLog::Log(LOGINFO, "PS4RUNTIME sysctl kern.cp_times rc={} ticks={} dev.cpu.0.freq={} rc={}",
              cpRc, cpTotal, freqRc == 0 ? freq : -1, freqRc);
    /* Canary probe: the imported system pthread_mutex/cond implementations
     * may expect larger objects than the musl-sized types the headers
     * declare (the same class of mismatch as pthread_once).  Measure how
     * many bytes past each object init/lock/destroy actually write. */
    {
      struct CanaryMutex
      {
        unsigned char pre[32];
        pthread_mutex_t mutex;
        unsigned char post[128];
      };
      auto* probe = new CanaryMutex{};
      std::memset(probe, 0xAA, sizeof(*probe));
      const int initRc = pthread_mutex_init(&probe->mutex, nullptr);
      const int lockRc = pthread_mutex_lock(&probe->mutex);
      const int unlockRc = pthread_mutex_unlock(&probe->mutex);
      const int destroyRc = pthread_mutex_destroy(&probe->mutex);
      size_t overflow = sizeof(probe->post);
      for (size_t i = 0; i < sizeof(probe->post); ++i)
      {
        if (probe->post[i] != 0xAA)
        {
          overflow = i;
          break;
        }
      }
      CLog::Log(LOGINFO,
                "PS4RUNTIME pthread mutex sizeof={} cond_sizeof={} init={} lock={} unlock={} "
                "destroy={} overflow_at={}",
                sizeof(pthread_mutex_t), sizeof(pthread_cond_t), initRc, lockRc, unlockRc,
                destroyRc, overflow == sizeof(probe->post) ? -1 : static_cast<int>(overflow));
      delete probe;

      struct CanaryCond
      {
        unsigned char pre[32];
        pthread_cond_t cond;
        unsigned char post[128];
      };
      auto* cprobe = new CanaryCond{};
      std::memset(cprobe, 0xAA, sizeof(*cprobe));
      const int condInitRc = pthread_cond_init(&cprobe->cond, nullptr);
      const int condDestroyRc = pthread_cond_destroy(&cprobe->cond);
      size_t condOverflow = sizeof(cprobe->post);
      for (size_t i = 0; i < sizeof(cprobe->post); ++i)
      {
        if (cprobe->post[i] != 0xAA)
        {
          condOverflow = i;
          break;
        }
      }
      CLog::Log(LOGINFO, "PS4RUNTIME pthread cond init={} destroy={} overflow_at={}", condInitRc,
                condDestroyRc,
                condOverflow == sizeof(cprobe->post) ? -1 : static_cast<int>(condOverflow));
      delete cprobe;
    }
  }
  }).detach();
#endif
  CLog::Log(LOGINFO, "PS4RUNTIME stages total_us={}",
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - bootStart)
                .count());
  PS4RuntimeBootTrace("runtime-ok");
}

void PS4RuntimeShutdown()
{
  /* Set this before the started check: callbacks must stop logging even if
   * the runtime was disabled, because CLog/ServiceBroker are about to die. */
  g_shuttingDown.store(true, std::memory_order_release);
  if (!g_started.exchange(false, std::memory_order_acq_rel))
    return;

  PS4RuntimeOwnerDump("shutdown");
  PS4BulkMemoryShutdown();
  PS4SafetyShutdown();
#if PS4_DIAG
  PS4PerfShutdown();
#endif
  CLog::Log(LOGINFO, "PS4RUNTIME stop");
  ps4journal::Event("runtime", 6, "evt=stop");
  ps4journal::Shutdown();
}

bool PS4RuntimeShuttingDown()
{
  return g_shuttingDown.load(std::memory_order_acquire);
}

bool PS4RuntimeStarted()
{
  return g_started.load(std::memory_order_relaxed);
}

bool PS4ModuleLoad(const char* path, void** handle)
{
  if (path == nullptr || path[0] == '\0' || handle == nullptr)
    return false;
  *handle = nullptr;

  std::lock_guard<std::mutex> lock(g_moduleMutex);
  const auto existing = g_modules.find(path);
  if (existing != g_modules.end() && existing->second.loaded)
  {
    existing->second.refs++;
    *handle = reinterpret_cast<void*>(static_cast<uintptr_t>(existing->second.handle));
    CLog::Log(LOGDEBUG, "PS4MODULE reuse path={} refs={}", existing->second.path,
              existing->second.refs);
    ps4journal::Event("module", 7, "evt=reuse path=%s refs=%d", existing->second.path.c_str(),
                      existing->second.refs);
    return true;
  }

#if defined(__ORBIS__)
  /* Zip-installed add-ons land with 0644 permissions, and the kernel
   * module loader refuses them with EACCES (0x8002000d) in that state -
   * the manually uploaded PVR add-on only ever loaded because it arrived
   * with 0777.  Ensure an execute bit before loading.  Ask the kernel with
   * access(X_OK) instead of reading st_mode: the PS4 kernel's stat layout
   * does not match the SDK struct stat (see the st_size workaround in
   * PosixFile), so st_mode cannot be trusted here. */
  if (::access(path, X_OK) != 0)
    (void)::chmod(path, 0755);
  const uint32_t raw = sceKernelLoadStartModule(path, sizeof(g_addonAllocator), &g_addonAllocator,
                                                0, nullptr, nullptr);
  if (static_cast<int32_t>(raw) < 0)
  {
    const ModuleFileInfo file = InspectModuleFile(path);
    CLog::Log(LOGERROR,
              "PS4MODULE load failed path={} rc=0x{:08x} ({}) size={} magic=0x{:08x} "
              "elf={} type=0x{:04x} machine=0x{:04x} phnum={} tls={} format={} elf_off=0x{:x}",
              path, raw, ModuleErrorName(raw), file.size, file.magic, file.elf, file.type,
              file.machine, file.phnum, file.tls, ModuleFileFormat(file), file.elfOffset);
    ps4journal::Event("module", 3, "evt=load-fail path=%s rc=0x%08x size=%zu", path, raw,
                      file.size);
    return false;
  }

  PS4ModuleEntry entry;
  entry.handle = raw;
  entry.path = path;
  entry.refs = 1;
  entry.loaded = true;
  g_modules[path] = entry;
  *handle = reinterpret_cast<void*>(static_cast<uintptr_t>(raw));
  const ModuleFileInfo file = InspectModuleFile(path);
  CLog::Log(LOGINFO,
            "PS4MODULE loaded path={} handle={} size={} type=0x{:04x} machine=0x{:04x} "
            "phnum={} tls={} format={} elf_off=0x{:x} alloc=bridge",
            path, static_cast<int32_t>(raw), file.size, file.type, file.machine, file.phnum,
            file.tls, ModuleFileFormat(file), file.elfOffset);
  ps4journal::Event("module", 6, "evt=load path=%s handle=%d size=%zu tls=%d", path,
                    static_cast<int32_t>(raw), file.size, file.tls ? 1 : 0);
  return true;
#else
  CLog::Log(LOGERROR, "PS4MODULE load unsupported path={}", path);
  return false;
#endif
}

bool PS4ModuleResolve(void* handle, const char* symbol, void** address)
{
  if (handle == nullptr || symbol == nullptr || symbol[0] == '\0' || address == nullptr)
    return false;
  *address = nullptr;
  const uint32_t raw = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(handle));

  std::lock_guard<std::mutex> lock(g_moduleMutex);
  for (auto& item : g_modules)
  {
    if (item.second.handle != raw || !item.second.loaded)
      continue;
#if defined(__ORBIS__)
    void* resolved = nullptr;
    const int32_t rc = sceKernelDlsym(static_cast<int32_t>(raw), symbol, &resolved);
    if (rc != 0 || resolved == nullptr)
    {
      CLog::Log(LOGERROR, "PS4MODULE resolve failed path={} symbol={} rc=0x{:08x}",
                item.second.path, symbol, static_cast<uint32_t>(rc));
      return false;
    }
    *address = resolved;
    return true;
#else
    return false;
#endif
  }

  CLog::Log(LOGERROR, "PS4MODULE resolve unknown handle=0x{:08x} symbol={}", raw, symbol);
  return false;
}

void PS4ModuleUnload(void* handle)
{
  if (handle == nullptr)
    return;
  const uint32_t raw = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(handle));

  std::lock_guard<std::mutex> lock(g_moduleMutex);
  for (auto item = g_modules.begin(); item != g_modules.end(); ++item)
  {
    if (item->second.handle != raw)
      continue;
    if (item->second.refs > 1)
    {
      item->second.refs--;
      CLog::Log(LOGDEBUG, "PS4MODULE release path={} refs={}", item->second.path, item->second.refs);
      ps4journal::Event("module", 7, "evt=release path=%s refs=%d", item->second.path.c_str(),
                        item->second.refs);
      return;
    }
#if defined(__ORBIS__)
    const int32_t rc = sceKernelStopUnloadModule(static_cast<OrbisKernelModule>(raw), 0, nullptr, 0,
                                                 nullptr, nullptr);
    if (rc != 0)
    {
      /* Keep the entry: the module is still loaded.  Forgetting it here
       * would make the next load create a second reference while the first
       * one is still alive.  A later unload can retry. */
      CLog::Log(LOGERROR, "PS4MODULE unload failed path={} rc=0x{:08x}", item->second.path,
                static_cast<uint32_t>(rc));
      ps4journal::Event("module", 3, "evt=unload-fail path=%s rc=0x%08x",
                        item->second.path.c_str(), static_cast<uint32_t>(rc));
      return;
    }
    CLog::Log(LOGINFO, "PS4MODULE unloaded path={}", item->second.path);
    ps4journal::Event("module", 6, "evt=unload path=%s", item->second.path.c_str());
#endif
    g_modules.erase(item);
    return;
  }
  CLog::Log(LOGERROR, "PS4MODULE unload unknown handle=0x{:08x}", raw);
}

void PS4RuntimeLogProfile()
{
  if (!PS4RuntimeStarted())
    return;

  const auto& profile = KODI::PLATFORM::PS4::GetHardwareProfile();
  if (!profile.valid)
  {
    CLog::Log(LOGWARNING, "PS4RUNTIME profile invalid");
    return;
  }

  CLog::Log(LOGINFO,
            "PS4RUNTIME profile model={} neo={} cpu={} cores={} cpu_mhz={} flex_mb={} "
            "direct_mb={}/{} video={}x{}@{:.2f} hdr10={}",
            profile.model, profile.neo, profile.cpuModel, profile.cpuCores, profile.cpuFreqMHz,
            profile.memoryFlexibleFreeMB, profile.memoryDirectFreeMB, profile.memoryDirectTotalMB,
            profile.videoWidth, profile.videoHeight, profile.refreshRate, profile.hdr10);

  size_t internal = 0;
  const int internalRc = sceKernelInternalMemoryGetAvailableSize(&internal);
  CLog::Log(LOGINFO, "PS4RUNTIME internal_kb={} rc=0x{:08x}",
            internalRc == 0 ? internal / 1024 : 0,
            static_cast<uint32_t>(internalRc));
}

void PS4RuntimeMemoryEvent(const char* event, const char* detail)
{
  if (!PS4RuntimeStarted() || event == nullptr || event[0] == '\0')
    return;

  const uint64_t flex = KODI::MEMORY::GetAvailableFlexibleMemorySize();
  const uint64_t direct = KODI::MEMORY::GetAvailableDirectMemorySize();

  if (detail != nullptr && detail[0] != '\0')
  {
    CLog::Log(LOGINFO, "PS4RUNTIME memory event={} detail={} flex_mb={} direct_mb={}", event,
              detail, flex / (1024ULL * 1024ULL), direct / (1024ULL * 1024ULL));
  }
  else
  {
    CLog::Log(LOGINFO, "PS4RUNTIME memory event={} flex_mb={} direct_mb={}", event,
              flex / (1024ULL * 1024ULL), direct / (1024ULL * 1024ULL));
  }

  /* Keep the per-domain snapshot next to the event in ram.log; this is the
   * data the F1 supervisor will use for budgets and reclaim decisions. */
  ps4_ram_log_stats(event);
}

void PS4RuntimeOwnerPush(const char* addonId)
{
  if (!PS4RuntimeStarted())
    return;

  InstallOwnerHooks();
  const int index = EnsureOwner(addonId);

  auto* stack = GetThreadOwnerStack();
  if (stack == nullptr)
    return;

  if (stack->depth < kOwnerStackDepth)
    stack->index[stack->depth++] = index;
  else
    stack->index[kOwnerStackDepth - 1] = index;
}

void PS4RuntimeOwnerPushIndex(int ownerIndex)
{
  if (ownerIndex < 0 || !PS4RuntimeStarted())
    return;

  InstallOwnerHooks();
  auto* stack = GetThreadOwnerStack();
  if (stack == nullptr)
    return;

  if (stack->depth < kOwnerStackDepth)
    stack->index[stack->depth++] = ownerIndex;
  else
    stack->index[kOwnerStackDepth - 1] = ownerIndex;
}

void PS4RuntimeOwnerPop()
{
  auto* stack = PeekThreadOwnerStack();
  if (stack != nullptr && stack->depth > 0)
    --stack->depth;
}

int PS4RuntimeOwnerCurrent()
{
  return OwnerHookIndex();
}

void PS4RuntimeAddonEvent(const char* addonId, const char* event)
{
  if (!PS4RuntimeStarted() || event == nullptr || event[0] == '\0')
    return;

  const uint64_t flex = KODI::MEMORY::GetAvailableFlexibleMemorySize();
  const uint64_t direct = KODI::MEMORY::GetAvailableDirectMemorySize();

  const char* id = (addonId != nullptr && addonId[0] != '\0') ? addonId : "?";
  const int index = EnsureOwner(id);

  ps4owner::Transition transition;
  if (index >= 0)
  {
    if (std::strcmp(event, "create-begin") == 0)
      transition = g_ownerRegistry.CreateBegin(index);
    else if (std::strcmp(event, "instance-begin") == 0)
      transition = g_ownerRegistry.InstanceBegin(index);
    else if (std::strcmp(event, "instance-end") == 0)
      transition = g_ownerRegistry.InstanceEnd(index);
    else if (std::strcmp(event, "destroy") == 0)
      transition = g_ownerRegistry.Destroy(index);
    else
      (void)g_ownerRegistry.Snapshot(index, &transition.snapshot);
  }

  unsigned activeCount = 0;
  const size_t ownerCount = g_ownerRegistry.Count();
  for (size_t i = 0; i < ownerCount; ++i)
  {
    ps4owner::OwnerState state;
    if (g_ownerRegistry.SnapshotAt(i, &state) && state.active)
      ++activeCount;
  }

  const ps4owner::OwnerState& snapshot = transition.snapshot;
  CLog::Log(LOGINFO,
            "PS4OWNER id={} event={} active={} instances={} creates={} destroys={} bytes={} "
            "peak_bytes={} soft_mb={} hard_mb={} denied={}",
            id, event, snapshot.active ? 1 : 0, snapshot.instances, snapshot.creates,
            snapshot.destroys, static_cast<unsigned long long>(snapshot.bytes),
            static_cast<unsigned long long>(snapshot.peakBytes),
            static_cast<unsigned long long>(snapshot.softBytes / kMegabyte),
            static_cast<unsigned long long>(snapshot.hardBytes / kMegabyte),
            static_cast<unsigned long long>(snapshot.denied));
  CLog::Log(LOGINFO, "PS4RUNTIME addon={} event={} flex_mb={} direct_mb={}", id, event,
            flex / kMegabyte, direct / kMegabyte);
  ps4journal::Event(id, snapshot.denied != 0 ? 4 : 6,
                    "evt=%s active=%d instances=%d creates=%d destroys=%d bytes=%llu "
                    "peak_bytes=%llu denied=%llu flex_kb=%llu",
                    event, snapshot.active ? 1 : 0, snapshot.instances, snapshot.creates,
                    snapshot.destroys, static_cast<unsigned long long>(snapshot.bytes),
                    static_cast<unsigned long long>(snapshot.peakBytes),
                    static_cast<unsigned long long>(snapshot.denied),
                    static_cast<unsigned long long>(flex / 1024));

  if (transition.duplicateCreate)
    CLog::Log(LOGERROR, "PS4OWNER duplicate create id={} active={}", id, activeCount);
  if (transition.orphanDestroy)
    CLog::Log(LOGERROR, "PS4OWNER orphan destroy id={} creates={} destroys={}", id,
              snapshot.creates, snapshot.destroys);
  if (transition.orphanInstance)
    CLog::Log(LOGERROR, "PS4OWNER orphan instance-end id={} instances={}", id, snapshot.instances);
  if (snapshot.denied != 0)
    CLog::Log(LOGWARNING, "PS4OWNER quota denied id={} denied={} last_size={}", id,
              static_cast<unsigned long long>(snapshot.denied),
              static_cast<unsigned long long>(snapshot.lastDeniedSize));

  ps4_ram_log_stats(event);
}

void PS4RuntimeOwnerDump(const char* reason)
{
  ps4owner::OwnerState owners[ps4owner::kMaxOwners];
  size_t count = 0;
  unsigned active = 0;
  const size_t ownerCount = g_ownerRegistry.Count();
  for (size_t i = 0; i < ownerCount && count < ps4owner::kMaxOwners; ++i)
  {
    if (!g_ownerRegistry.SnapshotAt(i, &owners[count]))
      continue;
    if (owners[count].active)
      ++active;
    ++count;
  }

  CLog::Log(LOGINFO, "PS4OWNER dump reason={} owners={} active={}",
            reason != nullptr ? reason : "?", count, active);
  ps4journal::Event("runtime", 6, "evt=owner-dump reason=%s owners=%zu active=%u",
                    reason != nullptr ? reason : "?", count, active);
  for (size_t i = 0; i < count; ++i)
  {
    const ps4owner::OwnerState& owner = owners[i];
    CLog::Log(LOGINFO,
              "PS4OWNER owner id={} active={} instances={} peak={} creates={} destroys={} "
              "bytes={} peak_bytes={} soft_mb={} hard_mb={} denied={}",
              owner.id, owner.active ? 1 : 0, owner.instances, owner.peakInstances, owner.creates,
              owner.destroys, static_cast<unsigned long long>(owner.bytes),
              static_cast<unsigned long long>(owner.peakBytes),
              static_cast<unsigned long long>(owner.softBytes / kMegabyte),
              static_cast<unsigned long long>(owner.hardBytes / kMegabyte),
              static_cast<unsigned long long>(owner.denied));
  }
}

bool PS4RuntimeReclaim(const char* reason)
{
  if (!PS4RuntimeStarted())
    return false;

  /* Opt-out marker for the diagnostic series; release builds should use the
   * final policy instead of this guard. */
  if (access("/data/kodi-ps4/runtime-reclaim-off", F_OK) == 0)
  {
    CLog::Log(LOGINFO, "PS4RUNTIME reclaim skipped reason={} marker=runtime-reclaim-off",
              reason != nullptr ? reason : "?");
    return false;
  }

  const char* why = (reason != nullptr && reason[0] != '\0') ? reason : "pressure";
  PS4RuntimeMemoryEvent("reclaim-begin", why);

  bool guiThread = false;
  if (auto messenger = CServiceBroker::GetAppMessenger())
    guiThread = messenger->IsGUIThread();

  if (guiThread)
  {
    /* Drop inactive windows, unused textures and the PVR logo cache.  The
     * active window and referenced/visible textures are preserved. */
    if (CServiceBroker::GetGUI() != nullptr)
      PS4MemoryReleaseInactiveWindows(true);
    else
      CLog::Log(LOGINFO, "PS4RUNTIME reclaim reason={} skip-window-cleanup=no-gui", why);
  }
  else
  {
    CLog::Log(LOGINFO, "PS4RUNTIME reclaim reason={} skip-window-cleanup=non-gui", why);
  }

  /* Return empty direct segments to the kernel; the cache is only two
   * segments and this is cheap under pressure. */
  ps4_ram_trim();

  PS4RuntimeMemoryEvent("reclaim-end", why);
  return true;
}

/* Orbis has no process CWD: getcwd() returns ENOSYS.  CPython exposes
 * os.getcwd()/os.path.abspath() through libc, so a Python add-on that uses
 * a relative path fails even though Kodi itself only uses absolute paths.
 * Keep the real call for hosts that implement it and provide a stable,
 * generic app-root answer when the syscall is unavailable. */
extern "C" char* __real_getcwd(char* buf, size_t size);

extern "C" char* __wrap_getcwd(char* buf, size_t size)
{
  char* result = __real_getcwd(buf, size);
  if (result != nullptr)
    return result;

  if (errno != ENOSYS)
    return nullptr;

  static constexpr char kOrbisCwd[] = "/app0";
  constexpr size_t kOrbisCwdSize = sizeof(kOrbisCwd); // includes the NUL

  if (buf == nullptr)
  {
    auto* allocated = static_cast<char*>(std::malloc(kOrbisCwdSize));
    if (allocated == nullptr)
    {
      errno = ENOMEM;
      return nullptr;
    }
    std::memcpy(allocated, kOrbisCwd, kOrbisCwdSize);
    return allocated;
  }

  if (size < kOrbisCwdSize)
  {
    errno = ERANGE;
    return nullptr;
  }

  std::memcpy(buf, kOrbisCwd, kOrbisCwdSize);
  return buf;
}
