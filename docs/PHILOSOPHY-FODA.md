# Runtime philosophy — Kodi PS4

**Updated:** 2026-12-03 · **Base:** Kodi 22.0 RC2 Piers
`d686683a55d5`

## 1. What this project is

A **runtime environment for Orbis that runs Kodi**, not a port of one
game or one add-on.

> Wine does not patch every `.exe`: it implements the Windows ABI.
> This project does not patch every add-on: it implements the Orbis ABI
> and the Kodi host.

Kodi keeps its logic, UI, add-on manager and settings. The port supplies:

- the Orbis ABI and C/C++ runtime compatibility;
- the loader, memory, threading and process integration;
- the GLES/EGL to GNM graphics translator;
- the network, TLS, DNS, audio, video and input translators;
- CPython integration and the 2-byte `wchar_t` ABI shims.

## 2. Rules

1. **Kodi stays Kodi.** Do not change Kodi logic, UI or behaviour to make
   a particular add-on work.
2. **No per-add-on or per-game patches.** If an add-on fails, fix the
   host/runtime: ABI, loader, memory, threads, POSIX translation.
3. **Generic package.** The PKG contains no playlists, EPG data,
   artwork, provider URLs, credentials, console addresses or user paths.
4. **Latest official Kodi.** The base is the latest official release,
   release candidate or tag. Do not mix `master` by habit; document any
   exception and pin the commit.
5. **Console validation.** Nothing is published before it has been
   tested on a PS4 and the logs reviewed.
6. **No hidden warnings.** Third-party warnings must not be mixed with
   runtime warnings; the runtime build targets 0 errors and 0 warnings.
7. **HDR is not cosmetic.** Announce HDR only with a compatible display,
   a 10-bit swapchain and BT.2020/PQ metadata. Otherwise tone-map to SDR.

## 3. What success means

- Kodi starts reliably and keeps its normal UI and add-on manager.
- Binary and Python add-ons load, create instances, use callbacks and
  unload without patches.
- Memory and threads stay within budget under real add-on workloads.
- Shutdown is clean: no hang, no SIGSEGV and no system coredump.
- A generic PKG works on any PS4; user configuration stays in `userdata`.

## 4. Scope: FODA

### Strengths

- Clean separation between Kodi and the Orbis runtime.
- Reproducible build from an official Kodi base plus a patch series.
- Native GNM/VideoOut path and native HTTP/TLS translators.
- Console evidence drives each runtime change.

### Opportunities

- Generic PRX/SPRX loader and multi-instance add-on host.
- Full binary/Python add-on support without per-add-on builds.
- Dynamic memory/thread budgets for heavy add-on workloads.
- Hardware video and HDR improvements through the same translators.

### Weaknesses

- The OpenOrbis toolchain has incomplete headers and an older libc++.
- `dlopen()` is a stub; add-ons need a host loader.
- Some libraries and add-ons assume desktop POSIX behaviour.
- The full add-on matrix is not yet validated.

### Threats

- Per-add-on patches would make the port unmaintainable; this is
  explicitly out of scope.
- Hiding warnings or bypassing memory bounds would turn build problems
  into runtime corruption.
- Publishing untested builds would break the “Kodi stays Kodi” rule.

## 5. Deprecated approaches

- Patching `pvr.iptvsimple`, `game.libretro` or any specific add-on.
- Static built-in tables as the primary add-on path; they are only a
  fallback.
- Shipping test playlists, provider artwork or a console-specific
  configuration in the PKG.
- Global suppression of compiler warnings.
- Announcing HDR without the full display/swapchain/metadata contract.
