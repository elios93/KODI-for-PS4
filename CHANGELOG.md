# Changelog

All published packages of the Kodi PS4 port. The Kodi base is the
official **22.0-RC2 Piers** release
(`d686683a55d50e576dd282f53fb2bf9914931b38`).

## [0.1.5-alpha-1] — 2026-12-07 — source snapshot

Source-only pre-release; not a binary release. The latest validated local
candidate is `0.1.4ay`, not published. Planned binary label for this
source line is `0.1.5a1`.

- Fixes the playback stop/start deadlock by releasing the GUI graphics
  context and frame-move guard while a busy dialog waits for the player
  (upstream backport `fbd28c7792`).
- Keeps the active Home window loaded during the pre-playback memory
  release, so returning from video no longer shows a black Home or loses
  the controller focus/selector.
- Adds a native `libSceHttp` connection pool for FFmpeg HLS: clean-EOF
  reuse, a 30 s TTL and one fresh retry; measured 82.6% reuse with no
  request errors.
- Improves the SELF/ELF module inspector and `sysconf` translation, and
  unifies the add-on/Kodi host heap through the add-on shim.
- Fixes `sendfile` for CPython 3.14 (plain and with headers/trailers),
  `stat`, ZIP paths, SQLite through the trace VFS and Python init
  degradation.
- Adds the `PS4_DIAG=OFF` release path and a strict audit with no probes,
  canaries, diagnostic logs or build paths.
- Console validation of `0.1.4ay`: repeated playback start/stop,
  Stop/Select/Stop, Home/focus/Back, conformance boot PASS, `crash.log`
  0 B. The second-add-on matrix and the slim `0.1.5a1` package remain
  pending.
- Documentation and privacy cleanup for the public snapshot.

## [0.1.4w] — development candidate (superseded)

**APP_VER:** `0.1.4w`. Built locally with 0 errors / 0 warnings and
`pkg_validate` PASS; installed and validated on console for the runtime
debt and the PRX no-TLS lifecycle. **Not published**; pending the real
binary add-on matrix and release validation.

- Carries the validated Python/`stat` fixes and the direct-memory
  System Info/install guard.
- Adds the `getcwd` shim, the ZIP cache mutex/encoded-path fix, the
  `ps4-trace` VFS for CPython SQLite and Python init degradation.
- Runtime-only: no static PVR, no game cores and no per-add-on patches.
- Console validation: boot, `getcwd`, `stat`, SQLite, ZIP with/without
  spaces (session logs pending archive) and PRX
  `load → create → instance → destroy → unload` with `crash.log` 0 B.
  The full add-on matrix remains pending.

## [0.1.4a] — 2026-12-03 — runtime environment official

- First official runtime-only release: no static PVR and no game cores.
- Generic PRX/SPRX loader integrated in `SoLoader`.
- Boot, clean Quit, `crash.log` empty and no coredump/SIGSYS.

## [0.1.3] — 2026-11-30 — validated release

- CPython 2-byte `wchar_t` ABI fix and bytecode-cache workaround.
- `pvr.iptvsimple` 22.6.5 for M3U/HLS/TS and EPG.
- H.264 through Videodec2, stereo PCM through `sceAudioOut`, native
  HTTP(S) transport and PS4 app launching.

`0.1.4v`, `0.1.4w` and `0.1.4ay` are development candidates and are not
published. Previous development builds are diagnostic cuts and are not
releases. Binary packages are distributed separately from this
code-only repository.
